/*
 * Drives the shared front end with random touches and buttons for several
 * game days on both bottom-screen sizes, drawing every screen, to catch
 * crashes and out-of-bounds drawing (build with -fsanitize=address,undefined).
 * Usage: fuzz_app [frames]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../shared/bc_app.h"
#include "../shared/bc_assets.h"
#include "../shared/bc_render.h"
#include "../shared/bc_scene.h"

/* Walks every mesh the DS feed would draw, as dsi/source/main.c does:
   statics, the tar pool and each actor's parts, reading every vertex. */
static unsigned walk_mesh(const bc_mesh *m) {
    unsigned sum = 0;
    int b, i;
    if (!m) { fprintf(stderr, "fuzz: NULL mesh in the feed\n"); abort(); }
    for (b = 0; b < m->batchCount; b++) {
        const bc_batch *batch = &m->batches[b];
        if (batch->surface >= BC_SURFACE_COUNT) { fprintf(stderr, "fuzz: bad surface\n"); abort(); }
        for (i = 0; i < batch->count * 3; i++) sum += (unsigned)m->vertices[batch->first + i].x;
    }
    return sum;
}

static unsigned walk_feed(const bc_app *app) {
    static bc_feed feed, posed;
    static bc_vertex storage[12000];
    static bc_batch batchStorage[256];
    bc_mat34 m[8];
    const bc_mesh *meshes[8];
    unsigned sum = 0;
    int i, p, parts;
    feed.maxVertices = feed.maxBatches = 0; /* the DS: actors drawn by the geometry engine */
    bc_feed_build(&feed, app, 256.f / 144.f);
    if (!feed.scene) return 0;
    for (i = 0; i < feed.staticCount; i++) sum += walk_mesh(feed.statics[i]);
    for (i = 0; i < feed.actorCount; i++) {
        if (feed.actors[i].pool == 1) sum += walk_mesh(&BC_TAR_POOL);
        parts = bc_actor_parts(&feed.actors[i], m, meshes);
        for (p = 0; p < parts; p++) sum += walk_mesh(meshes[p]);
    }
    posed.vertices = storage; /* the 3DS and PC: actors posed on the CPU */
    posed.maxVertices = (int)(sizeof storage / sizeof storage[0]);
    posed.batches = batchStorage;
    posed.maxBatches = (int)(sizeof batchStorage / sizeof batchStorage[0]);
    bc_feed_build(&posed, app, 400.f / 240.f);
    return sum;
}

static uint16_t top[400 * 240], bottom[320 * 240];

int main(int argc, char **argv) {
    static bc_app app;
    int frames = argc > 1 ? atoi(argv[1]) : 200000, size, f, days = 0, saves = 0;
    unsigned feedSum = 0;
    uint32_t r = 12345;
    for (size = 0; size < 2; size++) {
        int bw = size ? 320 : 256, bh = size ? 240 : 192;
        bc_canvas tc = {top, size ? 400 : 256, size ? 240 : 192, size ? 400 : 256}, bc = {bottom, bw, bh, bw};
        bc_app_init(&app, bw, bh, 0, 0, 7 + size);
        int holdFrames = 0, hx = 0, hy = 0, menus = 0;
        for (f = 0; f < frames; f++) {
            bc_input in = {0};
            r = r * 1664525u + 1013904223u;
            if (holdFrames > 0) { /* a long press in progress */
                holdFrames--;
                in.touching = 1;
                in.tx = hx;
                in.ty = hy;
            } else if ((r >> 24) < 40) {
                in.touchDown = in.touching = 1;
                in.tx = hx = (int)((r >> 4) % (uint32_t)bw);
                in.ty = hy = (int)((r >> 12) % (uint32_t)bh);
                if ((r >> 2) % 8 == 0) holdFrames = 30;
            } else if ((r >> 24) < 44 && app.mode == BC_MODE_PLAY) {
                bc_app_open_menu(&app, (int)((r >> 5) % BC_ROOMS));
            } else if ((r >> 24) < 70) {
                in.down = 1u << ((r >> 8) % 12);
                if (in.down == BC_KEY_START && app.mode == BC_MODE_PLAY && (r >> 20) % 4) in.down = BC_KEY_A;
            }
            in.held = in.down;
            if (app.mode == BC_MODE_TITLE && (r >> 16) % 50 == 0) { in.touchDown = 0; in.down = BC_KEY_START; }
            bc_app_update(&app, &in, 16 + (int)((r >> 3) % 40));
            if (app.saveNeeded) {
                static unsigned char copy[sizeof app.saved];
                saves++;
                app.saveNeeded = 0;
                memcpy(copy, bc_app_save_data(&app), sizeof copy);
            }
            if (app.mode == BC_MODE_REPORT) days++;
            if (app.menuRoom >= 0) menus++;
            (void)bc_app_take_cue(&app);
            if (f % 3 == 0) {
                bc_draw_top(&app, &tc, size == 0, 24, 144);
                bc_draw_bottom(&app, &bc);
                feedSum += walk_feed(&app);
            }
        }
        printf("%dx%d: mode %d, day %d, status %d, %d frames with a menu open\n", bw, bh, app.mode, app.game.day, app.game.status, menus);
    }
    printf("fuzz: %d saves, %d report frames, feed checksum %u, no crashes\n", saves, days, feedSum);
    return 0;
}
