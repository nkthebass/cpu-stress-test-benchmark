/*
 * Black Circuit: Site Director - PC adapter (WebAssembly, runs in a browser).
 *
 * The same core and front end as the handhelds. The 3D feed is drawn by a
 * small software rasterizer from the 3DS texture data; both screens are
 * returned to the page as RGBA buffers (top 400x240, bottom 320x240).
 * The page (web/Black_Circuit_Director.html) handles input, audio and saving.
 */
#include <math.h>
#include <string.h>
#include "../shared/bc_app.h"
#include "../shared/bc_assets.h"
#include "../shared/bc_render.h"
#include "../shared/bc_sound.h"

#define EXPORT(name) __attribute__((export_name(#name)))
#define TW 400
#define TH 240
#define BW 320
#define BH 240
#define MAX_VERTICES 24000
#define MAX_BATCHES 512
#define NEAR .1f

static bc_app app;
static uint16_t topHud[TW * TH], bottom565[BW * BH], feed565[TW * TH];
static float depth[TW * TH];
static uint32_t topRGBA[TW * TH], bottomRGBA[BW * BH];
static bc_vertex actorVertices[MAX_VERTICES];
static bc_batch actorBatches[MAX_BATCHES];
static unsigned char saveBuffer[sizeof app.saved];
static int16_t soundBuffer[22050 * 2];

/* ------------------------------------------------------------------ software feed */
typedef struct { float x, y, z, u, v, l; } screen_vertex; /* z holds 1/depth */

static uint16_t texel(int surface, int u, int v) {
    static const uint8_t morton[8] = {0, 1, 4, 5, 16, 17, 20, 21};
    u &= 63;
    v &= 63;
    return BC_TEX_3DS[surface][(((v >> 3) * 8 + (u >> 3)) << 6) + morton[u & 7] + (morton[v & 7] << 1)];
}

static void raster(const screen_vertex *a, const screen_vertex *b, const screen_vertex *c, int surface) {
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    int x0, x1, y0, y1, x, y;
    float inv;
    if (fabsf(area) < 1e-3f) return;
    inv = 1 / area;
    x0 = (int)fmaxf(0, floorf(fminf(a->x, fminf(b->x, c->x))));
    x1 = (int)fminf(TW - 1, ceilf(fmaxf(a->x, fmaxf(b->x, c->x))));
    y0 = (int)fmaxf(0, floorf(fminf(a->y, fminf(b->y, c->y))));
    y1 = (int)fminf(TH - 1, ceilf(fmaxf(a->y, fmaxf(b->y, c->y))));
    if (x0 > x1 || y0 > y1) return;
    for (y = y0; y <= y1; y++) {
        float py = y + .5f, px = x0 + .5f;
        /* barycentric weights at the row start and their steps per pixel */
        float wa = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) * inv;
        float wb = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) * inv;
        float da = -(c->y - b->y) * inv, db = -(a->y - c->y) * inv;
        uint16_t *out = feed565 + y * TW;
        float *zb = depth + y * TW;
        for (x = x0; x <= x1; x++, wa += da, wb += db) {
            float wc = 1 - wa - wb, q, u, v, l;
            uint16_t t;
            int r, g, bl;
            if (wa < 0 || wb < 0 || wc < 0) continue;
            q = wa * a->z + wb * b->z + wc * c->z;
            if (q <= zb[x]) continue;
            zb[x] = q;
            u = (wa * a->u + wb * b->u + wc * c->u) / q;
            v = (wa * a->v + wb * b->v + wc * c->v) / q;
            l = (wa * a->l + wb * b->l + wc * c->l) * (1 / 77.f);
            t = texel(surface, (int)floorf(u), (int)floorf(v));
            r = (int)(((t >> 11) & 31) * 8 * l);
            g = (int)(((t >> 5) & 63) * 4 * l);
            bl = (int)((t & 31) * 8 * l);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (bl > 255) bl = 255;
            out[x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (bl >> 3));
        }
    }
}

static void draw_vertices(const bc_feed *f, const bc_vertex *verts, const bc_batch *batches, int batchCount) {
    const bc_camera *cam = &f->camera;
    float focal = TW * f->scene->focal;
    int b, t, k, j;
    for (b = 0; b < batchCount; b++) {
        const bc_batch *batch = &batches[b];
        for (t = 0; t < batch->count; t++) {
            const bc_vertex *v = &verts[batch->first + t * 3];
            float in[3][6], out[4][6];
            int count = 0;
            for (k = 0; k < 3; k++) {
                float o[3] = {v[k].x / 1024.f - cam->eye[0], v[k].y / 1024.f - cam->eye[1], v[k].z / 1024.f - cam->eye[2]};
                in[k][0] = o[0] * cam->right[0] + o[1] * cam->right[1] + o[2] * cam->right[2];
                in[k][1] = o[0] * cam->up[0] + o[1] * cam->up[1] + o[2] * cam->up[2];
                in[k][2] = o[0] * cam->forward[0] + o[1] * cam->forward[1] + o[2] * cam->forward[2];
                in[k][3] = v[k].u / (float)BC_UV_ONE;
                in[k][4] = v[k].v / (float)BC_UV_ONE;
                in[k][5] = v[k].light;
            }
            if (in[0][2] < NEAR && in[1][2] < NEAR && in[2][2] < NEAR) continue;
            for (k = 0; k < 3; k++) {
                const float *p = in[(k + 2) % 3], *q = in[k];
                if ((p[2] >= NEAR) != (q[2] >= NEAR)) {
                    float s = (NEAR - p[2]) / (q[2] - p[2]);
                    for (j = 0; j < 6; j++) out[count][j] = p[j] + (q[j] - p[j]) * s;
                    count++;
                }
                if (q[2] >= NEAR) { memcpy(out[count], q, sizeof out[0]); count++; }
            }
            for (k = 1; k + 1 < count; k++) {
                screen_vertex s[3];
                int idx[3] = {0, k, k + 1};
                for (j = 0; j < 3; j++) {
                    const float *q = out[idx[j]];
                    s[j].z = 1 / q[2];
                    s[j].x = TW * .5f + q[0] * s[j].z * focal;
                    s[j].y = TH * .5f - q[1] * s[j].z * focal;
                    s[j].u = q[3] * s[j].z;
                    s[j].v = q[4] * s[j].z;
                    s[j].l = q[5];
                }
                raster(&s[0], &s[1], &s[2], batch->surface);
            }
        }
    }
}

static void render_feed(void) {
    static bc_feed feed;
    int i;
    for (i = 0; i < TW * TH; i++) { feed565[i] = 0x0882; depth[i] = 0; }
    feed.vertices = actorVertices;
    feed.maxVertices = MAX_VERTICES;
    feed.batches = actorBatches;
    feed.maxBatches = MAX_BATCHES;
    bc_feed_build(&feed, &app, (float)TW / TH);
    if (!feed.scene) return;
    for (i = 0; i < feed.staticCount; i++) draw_vertices(&feed, feed.statics[i]->vertices, feed.statics[i]->batches, feed.statics[i]->batchCount);
    draw_vertices(&feed, feed.vertices, feed.batches, feed.batchCount);
}

static uint32_t rgba(uint16_t c) {
    uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

/* ------------------------------------------------------------------ exports */
EXPORT(web_save_buffer) unsigned char *web_save_buffer(void) { return saveBuffer; }
EXPORT(web_save_size) int web_save_size(void) { return bc_app_save_size(); }
EXPORT(web_save_data) const void *web_save_data(void) { return bc_app_save_data(&app); }
EXPORT(web_top) uint32_t *web_top(void) { return topRGBA; }
EXPORT(web_bottom) uint32_t *web_bottom(void) { return bottomRGBA; }
EXPORT(web_sound_buffer) int16_t *web_sound_buffer(void) { return soundBuffer; }

/* haveSave: saveBuffer holds a save the page loaded. */
EXPORT(web_init) void web_init(uint32_t seed, int haveSave) {
    bc_app_init(&app, BW, BH, haveSave ? saveBuffer : 0, haveSave ? bc_app_save_size() : 0, seed);
}

EXPORT(web_sound) int web_sound(int cue, int rate) {
    return bc_sound_render(cue, soundBuffer, (int)(sizeof soundBuffer / sizeof soundBuffer[0]), rate);
}

/* Pointer over the bottom screen: focus what is under it. Returns 1 over something clickable. */
EXPORT(web_hover) int web_hover(int x, int y) {
    int before = app.focus, i;
    bc_app_hover(&app, x, y);
    for (i = 0; i < app.itemCount; i++) {
        const bc_item *it = &app.items[i];
        if (x >= it->x && x < it->x + it->w && y >= it->y && y < it->y + it->h) return 1;
    }
    (void)before;
    return 0;
}

/* Pointer over the top screen (x, y < 0 when it leaves). Returns 1 over something clickable. */
EXPORT(web_top_hover) int web_top_hover(int x, int y) {
    app.hoverRoom = x < 0 ? -1 : bc_app_top_room(&app, x, y, TW, TH);
    if (app.mode == BC_MODE_PLAY && app.top == BC_TOP_CCTV) return 1;
    return app.hoverRoom >= 0 || app.mode == BC_MODE_TITLE || app.mode == BC_MODE_SPLASH || app.mode == BC_MODE_PAUSE ||
           app.mode == BC_MODE_REPORT;
}

EXPORT(web_top_click) void web_top_click(int x, int y) { bc_app_top_touch(&app, x, y, TW, TH); }

/* Runs one frame. Returns the sound cue in bits 0-7 and 256 when the save should be written. */
/* Right click: a map room's orders menu (top: map coordinates, else bottom-screen coordinates). Returns 1 if it opened. */
EXPORT(web_menu) int web_menu(int onTop, int x, int y) {
    int room = onTop ? bc_app_top_room(&app, x, y, TW, TH) : bc_app_bottom_room(&app, x, y);
    if (room < 0) return 0;
    bc_app_open_menu(&app, room);
    return 1;
}

EXPORT(web_frame) int web_frame(int elapsedMs, unsigned down, unsigned held, int touchDown, int touching, int tx, int ty, int suspend) {
    bc_input in;
    bc_canvas top = {topHud, TW, TH, TW}, bot = {bottom565, BW, BH, BW};
    int result, i;
    in.down = down;
    in.held = held;
    in.touchDown = touchDown;
    in.touching = touching;
    in.tx = tx;
    in.ty = ty;
    in.suspend = suspend;
    bc_app_update(&app, &in, elapsedMs);
    result = bc_app_take_cue(&app);
    if (app.saveNeeded) {
        app.saveNeeded = 0;
        result |= 256;
    }
    if (bc_app_top_view(&app) >= 0) render_feed();
    bc_draw_top(&app, &top, 0, 0, TH);
    for (i = 0; i < TW * TH; i++) topRGBA[i] = rgba(topHud[i] ? topHud[i] : feed565[i]);
    bc_draw_bottom(&app, &bot);
    for (i = 0; i < BW * BH; i++) bottomRGBA[i] = rgba(bottom565[i]);
    return result;
}
