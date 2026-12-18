/*
 * Black Circuit 3D - PC preview adapter (WebAssembly). Runs the same
 * first-person front end as the 3DS build (shared/fp) and draws the view with
 * the software renderer. The page (web/Black_Circuit_3D.html) handles input.
 */
#include <string.h>
#include "../shared/fp/bc_fp.h"
#include "../shared/fp/bc_soft.h"

#define EXPORT(name) __attribute__((export_name(#name)))
#define TW 400
#define TH 240
#define BW 320
#define BH 240
#define POOL BC_FP_POOL
#define MAX_DRAWS BC_FP_MAX_DRAWS

static bc_fp game;
static bc_vertex pool[POOL];
static bc_draw draws[MAX_DRAWS];
static uint16_t view565[TW * TH], overlay[TW * TH], bottom565[BW * BH];
static float depth[TW * TH];
static uint32_t topRGBA[TW * TH], bottomRGBA[BW * BH];

static uint32_t rgba(uint16_t c) {
    uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

EXPORT(web_top) uint32_t *web_top(void) { return topRGBA; }
EXPORT(web_bottom) uint32_t *web_bottom(void) { return bottomRGBA; }
EXPORT(web_init) void web_init(uint32_t seed) { bc_fp_init(&game, pool, POOL, seed); }

/* Sounds: the page copies the PCM out once, then plays each frame's queue with Web Audio. */
EXPORT(web_sound_count) int web_sound_count(void) { return BC_SFX_COUNT; }
EXPORT(web_sound_rate) int web_sound_rate(void) { return BC_SFX_RATE; }
EXPORT(web_sound_pcm) const int16_t *web_sound_pcm(int id) { return id >= 0 && id < BC_SFX_COUNT ? BC_SFX[id].pcm : 0; }
EXPORT(web_sound_frames) int web_sound_frames(int id) { return id >= 0 && id < BC_SFX_COUNT ? BC_SFX[id].frames : 0; }
EXPORT(web_queue_count) int web_queue_count(void) { return game.soundCount; }
EXPORT(web_queue_id) int web_queue_id(int i) { return game.sounds[i].id; }
EXPORT(web_queue_volume) int web_queue_volume(int i) { return (int)(game.sounds[i].volume * 1000); } /* thousandths */
EXPORT(web_queue_pan) int web_queue_pan(int i) { return (int)(game.sounds[i].pan * 1000); }

/* move/look are in thousandths (move -1000..1000, look in milliradians). */
EXPORT(web_frame) void web_frame(int elapsedMs, unsigned down, unsigned held, int moveX, int moveY, int lookX, int lookY,
                                 int touchDown, int touching, int tx, int ty) {
    bc_fp_input in;
    bc_canvas top = {overlay, TW, TH, TW}, bot = {bottom565, BW, BH, BW};
    bc_camera cam;
    int n, i;
    in.moveX = moveX / 1000.f;
    in.moveY = moveY / 1000.f;
    in.lookX = lookX / 1000.f;
    in.lookY = lookY / 1000.f;
    in.down = down;
    in.held = held;
    in.touchDown = touchDown;
    in.touching = touching;
    in.tx = tx;
    in.ty = ty;
    bc_fp_update(&game, &in, elapsedMs);
    n = bc_fp_view(&game, draws, MAX_DRAWS, &cam, (float)TW / TH);
    bc_soft_render(view565, depth, TW, TH, &cam, bc_fp_tan_half_y(&game), draws, n);
    bc_fp_draw_overlay(&game, &top);
    for (i = 0; i < TW * TH; i++) topRGBA[i] = rgba(overlay[i] ? overlay[i] : view565[i]);
    bc_fp_draw_bottom(&game, &bot);
    for (i = 0; i < BW * BH; i++) bottomRGBA[i] = rgba(bottom565[i]);
}
