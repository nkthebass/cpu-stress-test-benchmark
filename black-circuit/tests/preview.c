/*
 * Host preview: renders the handheld screens from the exported assets with a
 * small software rasterizer, so meshes, actor placement and the 2D UI can be
 * checked without hardware. Writes PPM images.
 * Usage: preview <out-dir>
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/bc_core.h"
#include "../shared/bc_app.h"
#include "../shared/bc_assets.h"
#include "../shared/bc_pose.h"
#include "../shared/bc_scene.h"

#define TW 400
#define TH 240
static uint16_t top[TW * TH], hud[TW * TH], bottom[320 * 240];
static float depth[TW * TH];
static int VW, VH, VY; /* viewport */

static int morton(int x, int y) {
    return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
}
static uint16_t texel(int surface, int u, int v) {
    u &= 63; v &= 63;
    return BC_TEX_3DS[surface][(((v >> 3) * 8 + (u >> 3)) << 6) + morton(u & 7, v & 7)];
}

typedef struct { float x, y, z, u, v, l; } sv;

static void raster(sv a, sv b, sv c, int surface) {
    float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    int x0, x1, y0, y1, x, y;
    if (fabsf(area) < 0.01f) return;
    x0 = (int)fmaxf(0, floorf(fminf(a.x, fminf(b.x, c.x))));
    x1 = (int)fminf(VW - 1, ceilf(fmaxf(a.x, fmaxf(b.x, c.x))));
    y0 = (int)fmaxf(0, floorf(fminf(a.y, fminf(b.y, c.y))));
    y1 = (int)fminf(VH - 1, ceilf(fmaxf(a.y, fmaxf(b.y, c.y))));
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float px = x + .5f, py = y + .5f;
            float wa = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area;
            float wb = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area;
            float wc = 1 - wa - wb, q, u, v, l;
            uint16_t t;
            int r, g, bl, i = (y + VY) * TW + x;
            if (wa < 0 || wb < 0 || wc < 0) continue;
            q = wa * a.z + wb * b.z + wc * c.z; /* 1/depth */
            if (q <= depth[i]) continue;
            depth[i] = q;
            u = (wa * a.u * a.z + wb * b.u * b.z + wc * c.u * c.z) / q;
            v = (wa * a.v * a.z + wb * b.v * b.z + wc * c.v * c.z) / q;
            l = (wa * a.l + wb * b.l + wc * c.l) / 77.f;
            t = texel(surface, (int)floorf(u / 16), (int)floorf(v / 16));
            r = (int)(((t >> 11) & 31) * 8 * l); g = (int)(((t >> 5) & 63) * 4 * l); bl = (int)((t & 31) * 8 * l);
            r = r > 255 ? 255 : r;
            g = g > 255 ? 255 : g;
            bl = bl > 255 ? 255 : bl;
            top[i] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (bl >> 3));
        }
}

static void draw_mesh(const bc_mesh *m, const bc_camera *cam, float focal, const bc_mat34 *xf, const bc_scene *scene) {
    int b, t, k;
    for (b = 0; b < m->batchCount; b++) {
        const bc_batch *batch = &m->batches[b];
        for (t = 0; t < batch->count; t++) {
            const bc_vertex *v = &m->vertices[batch->first + t * 3];
            float w[3][3], view[3][3], n[3], mid[3] = {0, 0, 0}, light = 0;
            sv s[3];
            int behind = 0;
            for (k = 0; k < 3; k++) {
                float p[3] = {v[k].x / 1024.f, v[k].y / 1024.f, v[k].z / 1024.f};
                if (xf) bc_apply(xf, p, w[k]); else memcpy(w[k], p, sizeof p);
            }
            if (xf) {
                float e1[3], e2[3], cr[3], len, toEye[3];
                for (k = 0; k < 3; k++) { e1[k] = w[1][k] - w[0][k]; e2[k] = w[2][k] - w[0][k]; toEye[k] = cam->eye[k] - w[0][k]; }
                cr[0] = e1[1] * e2[2] - e1[2] * e2[1]; cr[1] = e1[2] * e2[0] - e1[0] * e2[2]; cr[2] = e1[0] * e2[1] - e1[1] * e2[0];
                len = sqrtf(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]);
                if (len < 1e-6f || cr[0] * toEye[0] + cr[1] * toEye[1] + cr[2] * toEye[2] <= 0) continue;
                for (k = 0; k < 3; k++) { n[k] = cr[k] / len; mid[k] = (w[0][k] + w[1][k] + w[2][k]) / 3; }
                light = bc_face_light(scene, n, mid, BC_SURFACE[batch->surface].emissive, 0);
            }
            {
                /* view-space vertices: x, y, z, u, v, light; clipped against the near plane */
                float in[3][6], out[4][6];
                int count = 0, j;
                for (k = 0; k < 3; k++) {
                    float o[3] = {w[k][0] - cam->eye[0], w[k][1] - cam->eye[1], w[k][2] - cam->eye[2]};
                    view[k][0] = o[0] * cam->right[0] + o[1] * cam->right[1] + o[2] * cam->right[2];
                    view[k][1] = o[0] * cam->up[0] + o[1] * cam->up[1] + o[2] * cam->up[2];
                    view[k][2] = o[0] * cam->forward[0] + o[1] * cam->forward[1] + o[2] * cam->forward[2];
                    in[k][0] = view[k][0]; in[k][1] = view[k][1]; in[k][2] = view[k][2];
                    in[k][3] = v[k].u; in[k][4] = v[k].v;
                    in[k][5] = xf ? fmaxf(9, fminf(127, light - 2.02f * fmaxf(.25f, view[k][2]))) : v[k].light;
                }
                for (k = 0; k < 3; k++) {
                    const float *a = in[(k + 2) % 3], *b = in[k];
                    if ((a[2] >= .25f) != (b[2] >= .25f)) {
                        float t = (.25f - a[2]) / (b[2] - a[2]);
                        for (j = 0; j < 6; j++) out[count][j] = a[j] + (b[j] - a[j]) * t;
                        count++;
                    }
                    if (b[2] >= .25f) { memcpy(out[count], b, sizeof out[0]); count++; }
                }
                for (k = 0; k < count; k++) {
                    s[k % 3].z = 0; /* placeholder */
                }
                for (k = 1; k + 1 < count; k++) {
                    int idx[3] = {0, k, k + 1};
                    for (j = 0; j < 3; j++) {
                        const float *q = out[idx[j]];
                        s[j].z = 1 / q[2];
                        s[j].x = VW * .5f + q[0] * s[j].z * focal;
                        s[j].y = VH * .5f - q[1] * s[j].z * focal;
                        s[j].u = q[3]; s[j].v = q[4]; s[j].l = q[5];
                    }
                    raster(s[0], s[1], s[2], batch->surface);
                }
                (void)behind;
            }
        }
    }
}

static void render_top(bc_app *app, int strips) {
    const bc_state *s = &app->game;
    int view = bc_app_top_view(app), i, n, p, parts;
    const bc_scene *scene;
    bc_camera cam;
    bc_actor actors[BC_MAX_ACTORS];
    bc_mat34 m[8];
    const bc_mesh *meshes[8];
    float focal;
    for (i = 0; i < TW * TH; i++) { top[i] = 0x0882; depth[i] = 0; }
    VW = strips ? 256 : 400; VH = strips ? 144 : 240; VY = strips ? 24 : 0;
    if (view == -2) return;
    scene = view == -1 ? &BC_BOOTH_SCENE : &BC_SCENE[view];
    bc_camera_from(&cam, scene, view == -1 ? app->look : 0);
    focal = VW * scene->focal;
    draw_mesh(&scene->mesh, &cam, focal, 0, scene);
    if (view == -1) {
        if (s->doors[BC_DOOR_BOOTH]) draw_mesh(&BC_BOOTH_DOOR_SHUT, &cam, focal, 0, scene);
        draw_mesh(s->doors[BC_DOOR_VENT] ? &BC_BOOTH_VENT_SHUT : &BC_BOOTH_VENT_GRILLE, &cam, focal, 0, scene);
        n = bc_booth_actors(s, app->frame, actors);
    } else {
        if (bc_room_door_shut(s, view)) draw_mesh(&scene->shut, &cam, focal, 0, scene);
        n = bc_scene_actors(s, view, app->frame, bc_app_fraction(app), actors);
    }
    for (i = 0; i < n; i++) {
        if (actors[i].pool == 1) { bc_pose(&m[0], actors[i].x, 0, actors[i].z, 0, 0, 0, 0, 0); draw_mesh(&BC_TAR_POOL, &cam, focal, &m[0], scene); }
        parts = bc_actor_parts(&actors[i], m, meshes);
        for (p = 0; p < parts; p++) draw_mesh(meshes[p], &cam, focal, &m[p], scene);
    }
}

static void save(const char *path, const uint16_t *px, int w, int h, int stride, const uint16_t *overlay) {
    FILE *f = fopen(path, "wb");
    int x, y;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            uint16_t c = px[y * stride + x];
            if (overlay && overlay[y * stride + x]) c = overlay[y * stride + x];
            fputc(((c >> 11) & 31) << 3, f); fputc(((c >> 5) & 63) << 2, f); fputc((c & 31) << 3, f);
        }
    fclose(f);
}

static void shot(bc_app *app, const char *dir, const char *name, int bw, int bh) {
    char path[512];
    bc_canvas hc = {hud, 400, 240, TW}, hs = {hud, 256, 192, TW}, bc = {bottom, bw, bh, bw};
    /* 3DS top */
    render_top(app, 0);
    memset(hud, 0, sizeof hud);
    bc_draw_hud(app, &hc, 0, 0, 240);
    snprintf(path, sizeof path, "%s/%s_3ds_top.ppm", dir, name);
    save(path, top, 400, 240, TW, hud);
    /* DS top */
    render_top(app, 1);
    memset(hud, 0, sizeof hud);
    bc_draw_hud(app, &hs, 1, 24, 144);
    snprintf(path, sizeof path, "%s/%s_nds_top.ppm", dir, name);
    save(path, top, 256, 192, TW, hud);
    /* bottom */
    app->screenW = bw; app->screenH = bh;
    bc_draw_bottom(app, &bc);
    snprintf(path, sizeof path, "%s/%s_bottom_%dx%d.ppm", dir, name, bw, bh);
    save(path, bottom, bw, bh, bw, 0);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    static bc_app app;
    bc_input none = {0};
    int i;
    bc_app_init(&app, 256, 192, 6, 99);
    shot(&app, dir, "splash", 256, 192);
    for (i = 0; i < 12; i++) bc_app_update(&app, &none, 250);
    shot(&app, dir, "title", 256, 192);
    shot(&app, dir, "title", 320, 240);
    app.chosen = 6;
    { bc_input s = {0}; s.down = BC_KEY_START; bc_app_update(&app, &s, 16); }
    /* stage an eventful moment */
    for (i = 0; i < 70; i++) bc_tick(&app.game);
    app.game.status = BC_RUNNING;
    app.game.scp[BC_SCP049].room = BC_MEDICAL;
    app.game.scp[BC_SCP939].room = BC_VENTS;
    app.game.stage106 = 1; app.game.scp[BC_SCP106].room = BC_LAB008;
    app.game.outbreak = 1; app.game.contaminated[BC_LAB008] = 1; app.game.contaminated[BC_INTAKE] = 1;
    app.game.instance[0].alive = 1; app.game.instance[0].room = BC_INTAKE;
    app.game.people[2].status = BC_ACTIVE; app.game.people[2].stage = 0;
    app.game.guard.room = BC_INTAKE; app.game.guard.arrive = 0; app.game.guard.leave = 999;
    app.game.scp[BC_SCP173].room = BC_JUNCTION;
    app.game.doors[BC_DOOR_EXIT] = 1;
    { static const int rooms[] = {0, 2, 3, 4, 6, 7, 8, 9, 10, 11};
      for (i = 0; i < 10; i++) { char name[32]; bc_select(&app.game, rooms[i]); snprintf(name, sizeof name, "cam%02d", rooms[i] + 1); shot(&app, dir, name, 256, 192); } }
    bc_select(&app.game, BC_JUNCTION);
    shot(&app, dir, "play", 320, 240);
    app.view = BC_VIEW_BOOTH;
    app.game.scp[BC_SCP049].room = BC_BOOTH; app.game.scp[BC_SCP939].room = BC_BOOTH;
    app.look = .9f; shot(&app, dir, "booth_right", 256, 192);
    app.look = -.9f; shot(&app, dir, "booth_left", 256, 192);
    app.look = 0; shot(&app, dir, "booth", 256, 192);
    app.view = BC_VIEW_MONITOR;
    bc_select(&app.game, BC_RELAY); app.game.jam.room = BC_RELAY; app.game.jam.until = app.game.tick + 3;
    shot(&app, dir, "jam", 256, 192);
    app.game.status = BC_LOST; strcpy(app.game.reason, "SCP-049 entered the booth. \"You are not well.\"");
    { bc_input s = {0}; bc_app_update(&app, &s, 16); }
    shot(&app, dir, "end", 256, 192);
    { bc_input s = {0}; s.down = BC_KEY_B; bc_app_update(&app, &s, 16); s.down = BC_KEY_RIGHT; bc_app_update(&app, &s, 16); s.down = BC_KEY_A; bc_app_update(&app, &s, 16); }
    shot(&app, dir, "credits", 256, 192);
    printf("mode after credits navigation: %d\n", app.mode);
    return 0;
}
