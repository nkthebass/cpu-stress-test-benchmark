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
#include "../shared/bc_render.h"
#include "bot.h"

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
            }
        }
    }
}

static void render_top(bc_app *app, int strips) {
    static bc_feed feed;
    bc_mat34 m[8];
    const bc_mesh *meshes[8];
    float focal;
    int i, p, parts;
    for (i = 0; i < TW * TH; i++) { top[i] = 0x0882; depth[i] = 0; }
    VW = strips ? 256 : 400; VH = strips ? 144 : 240; VY = strips ? 24 : 0;
    feed.maxVertices = 0;
    bc_feed_build(&feed, app, (float)VW / VH);
    if (!feed.scene) return;
    focal = VW * feed.scene->focal;
    for (i = 0; i < feed.staticCount; i++) draw_mesh(feed.statics[i], &feed.camera, focal, 0, feed.scene);
    for (i = 0; i < feed.actorCount; i++) {
        const bc_actor *a = &feed.actors[i];
        if (a->pool == 1) { bc_pose(&m[0], a->x, 0, a->z, 0, 0, 0, 0, 0); draw_mesh(&BC_TAR_POOL, &feed.camera, focal, &m[0], feed.scene); }
        parts = bc_actor_parts(a, m, meshes);
        for (p = 0; p < parts; p++) draw_mesh(meshes[p], &feed.camera, focal, &m[p], feed.scene);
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
    bc_draw_top(app, &hc, 0, 0, 240);
    snprintf(path, sizeof path, "%s/%s_3ds_top.ppm", dir, name);
    save(path, top, 400, 240, TW, hud);
    /* DS top */
    render_top(app, 1);
    memset(hud, 0, sizeof hud);
    bc_draw_top(app, &hs, 1, 24, 144);
    snprintf(path, sizeof path, "%s/%s_nds_top.ppm", dir, name);
    save(path, top, 256, 192, TW, hud);
    /* bottom */
    app->screenW = bw; app->screenH = bh;
    bc_draw_bottom(app, &bc);
    snprintf(path, sizeof path, "%s/%s_bottom_%dx%d.ppm", dir, name, bw, bh);
    save(path, bottom, bw, bh, bw, 0);
}

static void press(bc_app *app, unsigned key) {
    bc_input in = {0};
    in.down = key;
    bc_app_update(app, &in, 16);
}

static void tab(bc_app *app, int t) {
    bc_input in = {0};
    app->tab = t;
    bc_app_update(app, &in, 16);
}

static void cam(bc_app *app, const char *dir, int room, const char *name) {
    app->room = room;
    app->top = BC_TOP_CCTV;
    shot(app, dir, name, 256, 192);
}

/* Put a test on camera: slot 7 runs `test` with free staff pulled into its room. */
static void stage_test(bc_app *app, int test, int timer) {
    bc_state *g = &app->game;
    bc_sched *t = &g->sched[BC_SCHEDULE - 1];
    int room = bc_test_room(test), type, i;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (g->unit[i].task == BC_SCHEDULE - 1) { g->unit[i].task = -1; g->unit[i].state = BC_ST_IDLE; g->unit[i].room = g->unit[i].home; }
    t->state = BC_SCH_RUNNING; t->test = (uint8_t)test; t->room = (uint8_t)room; t->timer = (int16_t)timer;
    for (type = 0; type < BC_CREW; type++) {
        int need = BC_TEST[test].need[type];
        for (i = 0; i < BC_MAX_UNITS && need; i++) {
            bc_unit *u = &g->unit[i];
            if (u->alive && u->type == type && u->state == BC_ST_IDLE && u->task < 0 && !u->mole) {
                u->task = BC_SCHEDULE - 1; u->state = BC_ST_TASK; u->room = u->dest = (uint8_t)room; need--;
            }
        }
    }
    for (i = 0; i < BC_MAX_UNITS; i++) app->prevRoom[i] = g->unit[i].room;
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    static bc_app app;
    bc_input none = {0};
    int i;
    bc_app_init(&app, 256, 192, 0, 0, 99);
    shot(&app, dir, "splash", 256, 192);
    for (i = 0; i < 12; i++) bc_app_update(&app, &none, 250);
    shot(&app, dir, "title", 256, 192);
    shot(&app, dir, "title", 320, 240);
    press(&app, BC_KEY_START);
    /* let the scripted director run the site for a few days */
    while (app.game.day < 4 || app.game.tick < 50) {
        if (app.game.status == BC_DAY_OVER) bc_order(&app.game, BC_O_NEXTDAY, 0, 0);
        if (app.game.status != BC_RUNNING) break;
        bot_step(&app.game);
        for (i = 0; i < BC_MAX_UNITS; i++) app.prevRoom[i] = app.game.unit[i].room;
        bc_tick(&app.game);
    }
    /* stage an eventful moment */
    app.game.scp[BC_S173].state = BC_BREACHED; app.game.scp[BC_S173].room = BC_R_LCZHALL;
    app.game.scp[BC_S049].state = BC_BREACHED; app.game.scp[BC_S049].room = BC_R_HCZHALL;
    app.game.contaminated[BC_R_HCZJUNC] = 1;
    app.game.locked[BC_R_CHECKEZ] = 1;
    for (i = 0; i < 3; i++) { bc_order(&app.game, BC_O_SEND, BC_U_MTF, BC_R_LCZHALL); bc_order(&app.game, BC_O_SEND, BC_U_GUARD, BC_R_HCZHALL); }
    for (i = 0; i < 3; i++) { bc_tick(&app.game); }
    for (i = 0; i < BC_MAX_UNITS; i++) app.prevRoom[i] = app.game.unit[i].room;
    bc_tick(&app.game);
    app.clockMs = 900;
    app.room = BC_R_LCZHALL;
    tab(&app, BC_TAB_SITE);
    shot(&app, dir, "site", 256, 192);
    shot(&app, dir, "site", 320, 240);
    app.boardPick = 1; app.startTick = app.game.tick + 3;
    /* the O5 queue on the board: one granted, one waiting, one not asked, one forbidden */
    {
        static const struct { int test, o5, votes; } rows[] = {{9, BC_O5_GRANTED, 9}, {10, BC_O5_PENDING, 0}, {22, BC_O5_NONE, 0}, {5, BC_O5_DENIED, 6}};
        int k;
        for (k = 0; k < 4; k++) {
            bc_board_item *b = &app.game.board[2 + k];
            b->test = (uint8_t)rows[k].test; b->used = 0; b->o5 = (uint8_t)rows[k].o5; b->votes = (uint8_t)rows[k].votes;
        }
        for (k = 0; k < BC_SCPS; k++) if (app.game.scp[k].state == BC_BREACHED) { app.game.scp[k].state = BC_CONTAINED; app.game.scp[k].room = BC_SCP[k].cell; }
        app.boardPick = 4;
    }
    tab(&app, BC_TAB_TESTS);
    shot(&app, dir, "tests", 256, 192);
    shot(&app, dir, "tests", 320, 240);
    tab(&app, BC_TAB_PLAN);
    shot(&app, dir, "plan", 256, 192);
    { /* Class E: five exposed after an SCP-012 test, four in beds, one on the way */
        int k = 0;
        for (i = 0; i < BC_MAX_UNITS && k < 5; i++)
            if (app.game.unit[i].alive && (app.game.unit[i].type == BC_U_RESEARCHER || app.game.unit[i].type == BC_U_GUARD)) {
                app.game.unit[i].classE = BC_S012 + 1;
                app.game.unit[i].screen = (uint8_t)k;
                app.game.unit[i].room = k < 4 ? BC_R_MEDBAY : BC_R_EZJUNC;
                app.game.unit[i].state = BC_ST_IDLE;
                k++;
            }
        app.game.dayExposed = 5;
        app.game.dayReassigned = 1;
        app.room = BC_R_MEDBAY;
        tab(&app, BC_TAB_SITE);
        shot(&app, dir, "medbay", 256, 192);
        tab(&app, BC_TAB_ALERT);
        shot(&app, dir, "alert_classe", 256, 192);
    }
    { /* SCP-008: an outbreak in HCZ Junction with a guard still inside, a bitten D-Class, two staff in isolation */
        int k = 0, d = 0;
        for (i = 0; i < BC_MAX_UNITS; i++) { app.game.unit[i].classE = 0; app.game.unit[i].screen = 0; }
        app.game.scp[BC_S008].state = BC_BREACHED;
        app.game.contaminated[BC_R_HCZJUNC] = app.game.contaminated[BC_R_LAB008] = 1;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            bc_unit *u = &app.game.unit[i];
            if (!u->alive) continue;
            if (k < 3 && (u->type == BC_U_RESEARCHER || u->type == BC_U_GUARD)) {
                u->room = k < 2 ? BC_R_MEDBAY : BC_R_HCZJUNC;
                u->state = BC_ST_IDLE;
                if (k < 2) { u->classE = BC_S008 + 1; u->screen = BC_ISOLATED; u->infected = 20; }
                k++;
            } else if (!d && u->type == BC_U_DCLASS) { u->infected = 9; d = 1; }
        }
        app.room = BC_R_HCZJUNC;
        tab(&app, BC_TAB_SITE);
        shot(&app, dir, "outbreak", 256, 192);
        shot(&app, dir, "outbreak", 320, 240);
        app.room = BC_R_MEDBAY;
        shot(&app, dir, "isolation", 256, 192);
        tab(&app, BC_TAB_ALERT);
        shot(&app, dir, "alert_008", 256, 192);
        for (i = 0; i < BC_MAX_UNITS; i++) { app.game.unit[i].classE = 0; app.game.unit[i].screen = 0; app.game.unit[i].infected = 0; }
        app.game.scp[BC_S008].state = BC_CONTAINED;
        app.game.contaminated[BC_R_HCZJUNC] = app.game.contaminated[BC_R_LAB008] = 0;
    }
    tab(&app, BC_TAB_STAFF);
    shot(&app, dir, "staff", 256, 192);
    shot(&app, dir, "staff", 320, 240);
    tab(&app, BC_TAB_LOG);
    shot(&app, dir, "log", 256, 192);
    tab(&app, BC_TAB_SITE);
    { /* every SCP in its cell, contained */
        static const char *const names[BC_SCPS] = {"cell_173", "cell_049", "cell_106", "cell_939", "cell_008", "cell_914", "cell_079", "cell_012", "cell_035"};
        bc_scp keep[BC_SCPS];
        int k;
        memcpy(keep, app.game.scp, sizeof keep);
        for (k = 0; k < BC_SCPS; k++) { app.game.scp[k].state = BC_CONTAINED; app.game.scp[k].room = BC_SCP[k].cell; app.game.scp[k].down = 0; }
        for (k = 0; k < BC_SCPS; k++) cam(&app, dir, BC_SCP[k].cell, names[k]);
        memcpy(app.game.scp, keep, sizeof keep);
    }
    cam(&app, dir, BC_R_LCZHALL, "cam_lczhall");
    cam(&app, dir, BC_R_HCZHALL, "cam_hczhall");
    cam(&app, dir, BC_R_DCELLS, "cam_dcells");
    cam(&app, dir, BC_R_BARRACKS, "cam_barracks");
    cam(&app, dir, BC_R_SECURITY, "cam_security");
    cam(&app, dir, BC_R_OFFICES, "cam_offices");
    cam(&app, dir, BC_R_CELL914, "cam_914");
    {
        static const struct { int test, timer; const char *name; } tests[] = {
            {0, 3, "test_clean_a"}, {0, 2, "test_clean_b"}, {1, 2, "test_blink"}, {1, 4, "test_blink_brief"},
            {4, 2, "test_049_interview"}, {5, 3, "test_049_cure"}, {9, 3, "test_939_record"},
            {8, 2, "test_939_rotation"}, {3, 1, "test_049_carcass"}, {21, 1, "test_035_case"},
        };
        int k, saved = app.game.scp[BC_S173].state, savedRoom = app.game.scp[BC_S173].room;
        app.game.scp[BC_S173].state = BC_CONTAINED; app.game.scp[BC_S173].room = BC_R_CELL173;
        for (k = 0; k < (int)(sizeof tests / sizeof tests[0]); k++) {
            stage_test(&app, tests[k].test, tests[k].timer);
            app.frame = 7 + k * 3;
            cam(&app, dir, bc_test_room(tests[k].test), tests[k].name);
        }
        app.game.sched[BC_SCHEDULE - 1].state = BC_SCH_EMPTY;
        stage_test(&app, 0, 0);
        app.game.sched[BC_SCHEDULE - 1].state = BC_SCH_EMPTY;
        app.game.scp[BC_S173].state = saved; app.game.scp[BC_S173].room = savedRoom;
    }
    /* a CI raid and an infected room */
    {
        bc_unit *u = &app.game.unit[BC_MAX_UNITS - 1];
        int k;
        for (k = 0; k < 3; k++) {
            u = &app.game.unit[BC_MAX_UNITS - 1 - k];
            memset(u, 0, sizeof *u);
            u->alive = 1; u->type = BC_U_CI; u->state = BC_ST_HOSTILE; u->room = BC_R_EZHALL; u->dest = BC_R_EZHALL; u->hp = 3; u->task = -1;
            u->goal = BC_R_SERVERS;
            u = &app.game.unit[BC_MAX_UNITS - 4 - k];
            memset(u, 0, sizeof *u);
            u->alive = 1; u->type = k == 2 ? BC_U_INSTANCE : BC_U_INSTANCE; u->state = BC_ST_HOSTILE; u->room = BC_R_HCZJUNC; u->dest = BC_R_HCZJUNC; u->hp = 2; u->task = -1;
            u->goal = k == 0 ? 35 : 0;
        }
        for (k = 0; k < BC_MAX_UNITS; k++) app.prevRoom[k] = app.game.unit[k].room;
    }
    cam(&app, dir, BC_R_EZHALL, "cam_ci");
    cam(&app, dir, BC_R_HCZJUNC, "cam_infected");
    cam(&app, dir, BC_R_CELL106, "cam_106");
    app.game.scp[BC_S939].state = BC_BREACHED; app.game.scp[BC_S939].room = BC_R_LCZHALL2;
    cam(&app, dir, BC_R_LCZHALL2, "cam_939");
    app.top = BC_TOP_MAP;
    shot(&app, dir, "map", 256, 192);
    { /* RED alert: Nu-7 on the loose 939's room; SCP-049's cell failing: Alpha-45 */
        app.game.alert = BC_ALERT_RED;
        app.game.funds = 900;
        app.game.forceCalls[BC_FORCE_NU7] = app.game.forceCalls[BC_FORCE_ALPHA45] = 1;
        app.game.scp[BC_S049].integrity = 32;
        app.room = BC_R_LCZHALL2;
        tab(&app, BC_TAB_SITE);
        shot(&app, dir, "red_nu7", 256, 192);
        app.game.alert = BC_ALERT_GREEN;
        app.room = BC_R_CELL049;
        shot(&app, dir, "alpha45", 256, 192);
        tab(&app, BC_TAB_ALERT);
        app.game.alert = BC_ALERT_RED;
        shot(&app, dir, "alert_red", 256, 192);
        app.game.alert = BC_ALERT_GREEN;
    }
    { /* the day's incident reports */
        static const struct { int kind, scp, start, len, deaths, staff, count, flaws; } R[] = {
            {BC_REP_RAID, -1, 14, 5, 1, 1, 4, 0},
            {BC_REP_BREACH, BC_S173, 31, 4, 0, 0, 0, 0},
            {BC_REP_EXPOSURE, BC_S012, 40, 0, 0, 0, 3, 0},
            {BC_REP_BREACH, BC_S939, 52, 22, 3, 2, 0, BC_FLAW_DEATHS | BC_FLAW_SLOW},
            {BC_REP_RIOT, -1, 66, 3, 0, 0, 5, BC_FLAW_ESCAPE},
            {BC_REP_FATALITY, -1, 80, 0, 1, 1, 0, BC_FLAW_DEATHS},
        };
        int k;
        app.game.reportCount = 6;
        for (k = 0; k < 6; k++) {
            bc_report *r = &app.game.report[k];
            memset(r, 0, sizeof *r);
            r->kind = (uint8_t)R[k].kind; r->scp = (int8_t)R[k].scp; r->start = (int16_t)R[k].start; r->end = (int16_t)(R[k].start + R[k].len);
            r->deaths = (uint8_t)R[k].deaths; r->staff = (uint8_t)R[k].staff; r->count = (uint8_t)R[k].count; r->flaws = (uint8_t)R[k].flaws;
        }
        app.game.weekBad = 2;
    }
    /* end of day */
    app.game.status = BC_DAY_OVER;
    bc_app_update(&app, &none, 16);
    shot(&app, dir, "report", 256, 192);
    app.game.status = BC_LOST; strcpy(app.game.reason, "The O5 Council has relieved you of command.");
    app.mode = BC_MODE_PLAY;
    bc_app_update(&app, &none, 16);
    shot(&app, dir, "end", 256, 192);
    press(&app, BC_KEY_B);
    printf("mode after end: %d (title %d)\n", app.mode, BC_MODE_TITLE);
    return 0;
}
