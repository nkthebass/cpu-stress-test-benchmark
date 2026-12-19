// Drives the first-person front end with random input for a few simulated
// hours, drawing every frame, to catch crashes under ASan/UBSan.
// cc -std=c99 -g -fsanitize=address,undefined tests/fuzz_fp.c shared/fp/*.c shared/fp/generated/*.c
//    shared/bc_app.c shared/bc_scene.c core/bc_core.c shared/generated/bc_assets_data.c shared/generated/bc_tex_3ds.c -lm
#include <stdio.h>
#include <stdlib.h>
#include "../shared/fp/bc_fp.h"
#include "../shared/fp/bc_soft.h"

static bc_vertex pool[BC_FP_POOL];
static bc_draw draws[BC_FP_MAX_DRAWS];
static uint16_t view[400 * 240], top[400 * 240], bottom[320 * 240];
static float depth[400 * 240];

int main(void) {
    static bc_fp g;
    bc_canvas t = {top, 400, 240, 400}, b = {bottom, 320, 240, 320};
    int seed, frame, rooms = 0;
    for (seed = 1; seed <= 6; seed++) {
        unsigned seen = 0, seenHigh = 0;
        srand(seed);
        bc_fp_init(&g, pool, BC_FP_POOL, (uint32_t)seed);
        for (frame = 0; frame < 8000; frame++) {
            bc_fp_input in = {0};
            bc_camera cam;
            int n;
            in.moveX = (rand() % 3 - 1) * .7f;
            in.moveY = rand() % 4 ? 1.f : -1.f;
            in.lookX = (rand() % 200 - 100) / 1000.f;
            in.lookY = (rand() % 100 - 50) / 1000.f;
            in.held = (unsigned)rand() & 0xFFF;
            in.down = rand() % 8 ? (rand() % 3 ? BC_KEY_A : 0) : (unsigned)rand() & 0xFFF;
            in.touching = rand() % 4 == 0;
            in.touchDown = in.touching && rand() % 2;
            in.tx = rand() % 320;
            in.ty = rand() % 240;
            bc_fp_update(&g, &in, 16 + rand() % 40);
            if (g.walker.room < 32) seen |= 1u << g.walker.room; else seenHigh |= 1u << (g.walker.room - 32);
            if (frame % 20 == 0) {
                n = bc_fp_view(&g, draws, BC_FP_MAX_DRAWS, &cam, 400 / 240.f);
                bc_soft_render(view, depth, 400, 240, &cam, bc_fp_tan_half_y(&g), draws, n);
            }
            bc_fp_draw_overlay(&g, &t);
            bc_fp_draw_bottom(&g, &b);
        }
        rooms = __builtin_popcount(seen) + __builtin_popcount(seenHigh);
        printf("seed %d: day %d, %d rooms visited\n", seed, g.sim.day, rooms);
    }
    puts("fuzz_fp: no crashes");
    return 0;
}
