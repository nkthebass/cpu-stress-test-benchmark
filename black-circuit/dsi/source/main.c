/*
 * Black Circuit: Site Director - Nintendo DS / DSi adapter (BlocksDS + libnds).
 *
 * Top screen: the site map, drawn by the shared code into a 16-bit bitmap
 * (BG3), or a room's CCTV feed: the 3D engine draws a 256x144 feed (BG0)
 * between two 24 px status strips in the same bitmap.
 * Bottom screen: the shared console UI as a 16-bit bitmap on the sub engine.
 *
 * VRAM: A and D = textures (2 KB each, 4bpp; 128 fit), F = texture palettes,
 *       B = main BG bitmap, C = sub BG bitmap.
 *
 * The ARM9 has no FPU, so actors are posed by the geometry engine (one matrix
 * per part) and lit per triangle with integer dot products in part space.
 * The DS draws at most 2048 triangles a frame; actors stop being added when
 * the budget left after the room runs out.
 */
#include <nds.h>
#include <fat.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../core/bc_core.h"
#include "../../shared/bc_app.h"
#include "../../shared/bc_assets.h"
#include "../../shared/bc_pose.h"
#include "../../shared/bc_render.h"
#include "../../shared/bc_scene.h"
#include "../../shared/bc_sound.h"

#define FEED_Y 24
#define FEED_H 144
#define TRIANGLE_BUDGET 1950

static int textures[BC_MAX_SURFACES];
static uint16_t lightColor[128];          /* light 0-127 -> RGB15 vertex colour */
static uint16_t hudPixels[256 * 192] __attribute__((aligned(32)));    /* shared HUD canvas (0 = clear) */
static uint16_t bottomPixels[256 * 192] __attribute__((aligned(32))); /* shared console canvas */
static uint16_t *mainBitmap, *subBitmap;
static int trianglesLeft;

/* ------------------------------------------------------------------ helpers */
/* The shared code is built with BC_CANVAS_BGR555, so canvases are already in
   the 2D engine's format (bit 15 set = opaque, 0 = transparent). */
static void present(const uint16_t *src, uint16_t *dst) {
    DC_FlushRange(src, 256 * 192 * 2);
    dmaCopyWords(3, src, dst, 256 * 192 * 2);
}

static int f32(float v) { return (int)(v * 4096.f + (v < 0 ? -.5f : .5f)); }

/* Column-vector bc_mat34 -> GX 4x3 (row-vector, translation in the last row). */
static void to_gx(const bc_mat34 *m, m4x3 *out) {
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++) out->m[r * 3 + c] = f32(m->m[c][r]);
    for (c = 0; c < 3; c++) out->m[9 + c] = f32(m->m[c][3]);
}

/* ------------------------------------------------------------------ static meshes */
static void draw_static(const bc_mesh *m) {
    int b, i;
    glPushMatrix();
    glScalef32(4 << 12, 4 << 12, 4 << 12); /* v16 is 1/4096; mesh units are 1/1024 */
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    for (b = 0; b < m->batchCount && trianglesLeft > 0; b++) {
        const bc_batch *batch = &m->batches[b];
        const bc_vertex *v = &m->vertices[batch->first];
        int count = batch->count < trianglesLeft ? batch->count : trianglesLeft;
        trianglesLeft -= count;
        glBindTexture(0, textures[batch->surface]);
        GFX_BEGIN = GL_TRIANGLES;
        for (i = 0; i < count * 3; i++, v++) {
            GFX_COLOR = lightColor[v->light & 127];
            GFX_TEX_COORD = (uint16_t)v->u | ((uint32_t)(uint16_t)v->v << 16);
            GFX_VERTEX16 = (uint16_t)v->x | ((uint32_t)(uint16_t)v->y << 16);
            GFX_VERTEX16 = (uint16_t)v->z;
        }
    }
    glPopMatrix(1);
}

/* ------------------------------------------------------------------ actors */
typedef struct {
    int sun[3], fill[3]; /* light directions in part space, scaled so dot(n*127, d) >> 13 gives the term */
} part_light;

static void draw_part(const bc_mesh *m, const bc_mat34 *pose, const float sunDir[3], const float fillDir[3], int base) {
    m4x3 gx;
    part_light pl;
    int b, t, k;
    /* light directions into part space: R^T * d */
    for (k = 0; k < 3; k++) {
        pl.sun[k] = (int)((pose->m[0][k] * sunDir[0] + pose->m[1][k] * sunDir[1] + pose->m[2][k] * sunDir[2]) * 31 * 256);
        pl.fill[k] = (int)((pose->m[0][k] * fillDir[0] + pose->m[1][k] * fillDir[1] + pose->m[2][k] * fillDir[2]) * 23 * 256);
    }
    to_gx(pose, &gx);
    glPushMatrix();
    glMultMatrix4x3(&gx);
    glScalef32(4 << 12, 4 << 12, 4 << 12);
    for (b = 0; b < m->batchCount && trianglesLeft > 0; b++) {
        const bc_batch *batch = &m->batches[b];
        const bc_vertex *v = &m->vertices[batch->first];
        int emissive = (int)(BC_SURFACE[batch->surface].emissive * 45);
        int count = batch->count < trianglesLeft ? batch->count : trianglesLeft;
        trianglesLeft -= count;
        glBindTexture(0, textures[batch->surface]);
        GFX_BEGIN = GL_TRIANGLES;
        for (t = 0; t < count; t++) {
            int s = (v->nx * pl.sun[0] + v->ny * pl.sun[1] + v->nz * pl.sun[2]) >> 15;
            int f = (v->nx * pl.fill[0] + v->ny * pl.fill[1] + v->nz * pl.fill[2]) >> 15;
            int light = base + emissive + (s > 0 ? s : 0) + (f > 0 ? f : 0);
            GFX_COLOR = lightColor[light < 9 ? 9 : light > 127 ? 127 : light];
            for (k = 0; k < 3; k++, v++) {
                GFX_TEX_COORD = (uint16_t)v->u | ((uint32_t)(uint16_t)v->v << 16);
                GFX_VERTEX16 = (uint16_t)v->x | ((uint32_t)(uint16_t)v->y << 16);
                GFX_VERTEX16 = (uint16_t)v->z;
            }
        }
    }
    glPopMatrix(1);
}

static void direction(const float from[3], const float to[3], float out[3]) {
    float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (l < 1e-4f) l = 1;
    out[0] = d[0] / l; out[1] = d[1] / l; out[2] = d[2] / l;
}

static void draw_actor(const bc_actor *a, const bc_feed *feed, float flash) {
    bc_mat34 m[8];
    const bc_mesh *meshes[8];
    const bc_camera *c = &feed->camera;
    float center[3] = {a->x, a->y + .9f, a->z}, sunDir[3], fillDir[3];
    float depth = (center[0] - c->eye[0]) * c->forward[0] + (center[1] - c->eye[1]) * c->forward[1] +
                  (center[2] - c->eye[2]) * c->forward[2];
    int base = (int)(57 + flash * 25 - 2.02f * (depth > .25f ? depth : .25f)), parts, p;
    direction(center, feed->scene->sun, sunDir);
    direction(center, feed->scene->point, fillDir);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK);
    if (a->pool == 1) {
        bc_pose(&m[0], a->x, 0, a->z, 0, 0, 0, 0, 0);
        draw_part(&BC_TAR_POOL, &m[0], sunDir, fillDir, base);
    }
    parts = bc_actor_parts(a, m, meshes);
    for (p = 0; p < parts; p++) draw_part(meshes[p], &m[p], sunDir, fillDir, base);
}

/* ------------------------------------------------------------------ feed */
static void draw_feed(const bc_app *app) {
    static bc_feed feed;
    const bc_camera *c;
    bc_mat34 view;
    m4x3 gx;
    float nearZ = .1f, top;
    int i;

    feed.maxVertices = 0; /* actors are drawn here, not built on the CPU */
    feed.maxBatches = 0;
    bc_feed_build(&feed, app, 256.f / 144.f);
    if (!feed.scene) return; /* the site map covers the screen */
    c = &feed.camera;

    top = nearZ * feed.tanHalfY;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustumf32(f32(-top * 256.f / 144.f), f32(top * 256.f / 144.f), f32(-top), f32(top), f32(nearZ), f32(40));
    glMatrixMode(GL_MODELVIEW);
    {
        const float *rows[3] = {c->right, c->up, c->forward};
        int r;
        for (r = 0; r < 3; r++) {
            float sign = r == 2 ? -1.f : 1.f;
            view.m[r][0] = sign * rows[r][0];
            view.m[r][1] = sign * rows[r][1];
            view.m[r][2] = sign * rows[r][2];
            view.m[r][3] = -sign * (rows[r][0] * c->eye[0] + rows[r][1] * c->eye[1] + rows[r][2] * c->eye[2]);
        }
    }
    to_gx(&view, &gx);
    glLoadMatrix4x3(&gx);

    trianglesLeft = TRIANGLE_BUDGET;
    for (i = 0; i < feed.staticCount; i++) draw_static(feed.statics[i]);
    for (i = 0; i < feed.actorCount && trianglesLeft > 0; i++) draw_actor(&feed.actors[i], &feed, feed.flash);
}

/* ------------------------------------------------------------------ audio */
#define SOUND_RATE 16384
static int16_t soundBuffer[2][SOUND_RATE];
static int soundNext;

static void audio_play(int cue) {
    int n;
    if (!cue) return;
    n = bc_sound_render(cue, soundBuffer[soundNext], SOUND_RATE, SOUND_RATE);
    if (n <= 0) return;
    DC_FlushRange(soundBuffer[soundNext], n * sizeof(int16_t));
    soundPlaySample(soundBuffer[soundNext], SoundFormat_16Bit, n * sizeof(int16_t), SOUND_RATE, 110, 64, false, 0);
    soundNext ^= 1;
}

/* ------------------------------------------------------------------ save */
static char savePath[256];

static void save_setup(int argc, char **argv) {
    if (!fatInitDefault()) return;
    if (argc > 0 && argv && argv[0] && strchr(argv[0], '/')) {
        /* next to the .nds file */
        size_t len;
        strncpy(savePath, argv[0], sizeof savePath - 1);
        len = strlen(savePath);
        if (len > 4 && !strcasecmp(savePath + len - 4, ".nds")) strcpy(savePath + len - 4, ".sav");
        else savePath[0] = 0;
    }
    if (!savePath[0]) strcpy(savePath, isDSiMode() ? "sd:/BlackCircuitDirector.sav" : "fat:/BlackCircuitDirector.sav");
}

/* The save is the whole campaign state, written at the end of each day and on quit. */
static void *load_save(int *size) {
    static unsigned char data[sizeof(((bc_app *)0)->saved)];
    FILE *f;
    *size = 0;
    if (!savePath[0] || !(f = fopen(savePath, "rb"))) return 0;
    *size = (int)fread(data, 1, sizeof data, f);
    fclose(f);
    return data;
}

static void write_save(const bc_app *app) {
    FILE *f;
    if (!savePath[0] || !(f = fopen(savePath, "wb"))) return;
    fwrite(bc_app_save_data(app), 1, (size_t)bc_app_save_size(), f);
    fclose(f);
}

/* ------------------------------------------------------------------ input */
static void read_input(bc_input *in) {
    static const struct { u32 nds; unsigned bc; } map[] = {
        {KEY_A, BC_KEY_A}, {KEY_B, BC_KEY_B}, {KEY_X, BC_KEY_X}, {KEY_Y, BC_KEY_Y},
        {KEY_L, BC_KEY_L}, {KEY_R, BC_KEY_R}, {KEY_START, BC_KEY_START}, {KEY_SELECT, BC_KEY_SELECT},
        {KEY_UP, BC_KEY_UP}, {KEY_DOWN, BC_KEY_DOWN}, {KEY_LEFT, BC_KEY_LEFT}, {KEY_RIGHT, BC_KEY_RIGHT},
    };
    static int lidWasClosed;
    u32 down, held;
    unsigned i;
    scanKeys();
    down = keysDown();
    held = keysHeld();
    memset(in, 0, sizeof *in);
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (down & map[i].nds) in->down |= map[i].bc;
        if (held & map[i].nds) in->held |= map[i].bc;
    }
    if (held & KEY_TOUCH) {
        touchPosition t;
        touchRead(&t);
        in->touchDown = (down & KEY_TOUCH) != 0;
        in->touching = 1;
        in->tx = t.px;
        in->ty = t.py;
    }
    if ((held & KEY_LID) && !lidWasClosed) in->suspend = 1; /* closing the lid pauses the shift */
    lidWasClosed = (held & KEY_LID) != 0;
}

/* ------------------------------------------------------------------ setup */
volatile int bcTexturesLoaded; /* textures that got VRAM, read by tests/ds_drive.py */

static void video_setup(void) {
    int i;
    videoSetMode(MODE_5_3D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_TEXTURE_SLOT0);
    vramSetBankD(VRAM_D_TEXTURE_SLOT1); /* A alone holds 64 textures */
    vramSetBankB(VRAM_B_MAIN_BG_0x06000000);
    vramSetBankC(VRAM_C_SUB_BG_0x06200000);
    vramSetBankF(VRAM_F_TEX_PALETTE);

    i = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    mainBitmap = bgGetGfxPtr(i);
    bgSetPriority(i, 0);
    bgSetPriority(0, 1);
    i = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    subBitmap = bgGetGfxPtr(i);

    glInit();
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ANTIALIAS);
    glClearColor(1, 2, 2, 31); /* the feed background 0x0882 */
    glClearPolyID(63);
    glClearDepth(GL_MAX_DEPTH);
    glViewport(0, FEED_Y, 255, FEED_Y + FEED_H - 1);

    /* textures[] must hold them all: one past its end is libc's clock pointer, and
       the next SD write (a save) would read the time through the overwritten pointer. */
    glGenTextures(BC_SURFACE_COUNT < BC_MAX_SURFACES ? BC_SURFACE_COUNT : BC_MAX_SURFACES, textures);
    for (i = 0; i < BC_SURFACE_COUNT && i < BC_MAX_SURFACES; i++) {
        glBindTexture(0, textures[i]);
        bcTexturesLoaded += glTexImage2D(0, 0, GL_RGB16, 64, 64, 0, TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T, BC_TEX_NDS[i]) != 0;
        glColorTableEXT(0, 0, 16, 0, 0, BC_PAL_NDS[i]);
    }
    /* vertex colour = light / 96; palettes are lit for BC_NDS_REFERENCE_LIGHT */
    for (i = 0; i < 128; i++) {
        int v = (i * 31 + BC_NDS_REFERENCE_LIGHT / 2) / BC_NDS_REFERENCE_LIGHT;
        if (v > 31) v = 31;
        lightColor[i] = RGB15(v, v, v);
    }
}

volatile uint32_t bcProfile[8]; /* ticks spent per section in the last frame, read by tests/ds_drive.py */

int main(int argc, char **argv) {
    static bc_app app;
    bc_canvas hud = {hudPixels, 256, 192, 256}, bottom = {bottomPixels, 256, 192, 256};
    uint64_t last;
    uint32_t carryTicks = 0;
    int dirty, redrawAll = 1;

    video_setup();
    soundEnable();
    save_setup(argc, argv);
    systemCounterSetup();

    {
        int size;
        const void *save = load_save(&size);
        bc_app_init(&app, 256, 192, save, size, (uint32_t)systemCounterGetTicks() ^ 0x9E3779B9u);
    }
    last = systemCounterGetTicks();

    for (;;) {
        bc_input in;
        uint64_t now = systemCounterGetTicks();
        uint32_t ticks = (uint32_t)(now - last) + carryTicks;
        int elapsed = (int)systemCounterTicksToMsec(ticks);
        carryTicks = ticks - systemCounterMsecsToTicks((uint32_t)elapsed); /* keep the remainder: no drift */
        last = now;

        read_input(&in);
        bcProfile[0] = (uint32_t)(systemCounterGetTicks() - now);
        bc_app_update(&app, &in, elapsed);
        audio_play(bc_app_take_cue(&app));
        if (app.saveNeeded) {
            write_save(&app);
            app.saveNeeded = 0;
        }

        bcProfile[1] = (uint32_t)(systemCounterGetTicks() - now);
        draw_feed(&app);
        glFlush(0);
        bcProfile[2] = (uint32_t)(systemCounterGetTicks() - now);
        {
            /* The 2D screens are redrawn only when what they show changes
               (at most at the 10 Hz animation rate during play). */
            static int shown;
            dirty = redrawAll || in.down || in.touchDown || app.revision != shown;
            shown = app.revision;
            redrawAll = 0;
        }
        if (dirty) {
            bc_draw_top(&app, &hud, 1, FEED_Y, FEED_H);
            bcProfile[3] = (uint32_t)(systemCounterGetTicks() - now);
            bc_draw_bottom(&app, &bottom);
        }
        bcProfile[4] = (uint32_t)(systemCounterGetTicks() - now);
        swiWaitForVBlank();
        bcProfile[5] = (uint32_t)(systemCounterGetTicks() - now);
        if (dirty) {
            present(hudPixels, mainBitmap);
            present(bottomPixels, subBitmap);
        }
        bcProfile[6] = (uint32_t)(systemCounterGetTicks() - now);
        bcProfile[7]++;
    }
    return 0;
}
