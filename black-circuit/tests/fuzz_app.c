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

static uint16_t top[400 * 240], bottom[320 * 240];

int main(int argc, char **argv) {
    static bc_app app;
    int frames = argc > 1 ? atoi(argv[1]) : 200000, size, f, days = 0, saves = 0;
    uint32_t r = 12345;
    for (size = 0; size < 2; size++) {
        int bw = size ? 320 : 256, bh = size ? 240 : 192;
        bc_canvas tc = {top, size ? 400 : 256, size ? 240 : 192, size ? 400 : 256}, bc = {bottom, bw, bh, bw};
        bc_app_init(&app, bw, bh, 0, 0, 7 + size);
        for (f = 0; f < frames; f++) {
            bc_input in = {0};
            r = r * 1664525u + 1013904223u;
            if ((r >> 24) < 40) {
                in.touchDown = 1;
                in.tx = (int)((r >> 4) % (uint32_t)bw);
                in.ty = (int)((r >> 12) % (uint32_t)bh);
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
            (void)bc_app_take_cue(&app);
            if (f % 3 == 0) {
                bc_draw_top(&app, &tc, size == 0, 24, 144);
                bc_draw_bottom(&app, &bc);
            }
        }
        printf("%dx%d: mode %d, day %d, status %d\n", bw, bh, app.mode, app.game.day, app.game.status);
    }
    printf("fuzz: %d saves, %d report frames, no crashes\n", saves, days);
    return 0;
}
