/*
 * Handheld front end shared by the 3DS and DS adapters: screen flow, input
 * mapping, clock accumulation and software-drawn 2D screens (bottom screen UI,
 * top-screen HUD). The rules stay in core/; rendering of the 3D feed, audio and
 * file access stay in each platform adapter.
 */
#ifndef BC_APP_H
#define BC_APP_H

#include <stdint.h>
#include "../core/bc_core.h"

/* ------------------------------------------------------------------ canvas */
/* 16-bit pixels (RGB565, or BGR555 with BC_CANVAS_BGR555). 0 is transparent when a canvas is used as an overlay. */
typedef struct {
    uint16_t *px;
    int w, h, stride;
} bc_canvas;

#ifdef BC_CANVAS_BGR555
/* DS: canvases hold the 2D engine's native BGR555 with bit 15 set (opaque), so they copy straight to VRAM. */
#define BC_RGB(r, g, b) ((uint16_t)(((r) >> 3) | (((g) >> 3) << 5) | (((b) >> 3) << 10) | 0x8000))
#else
/* RGB565; the low green bit is forced on so no colour is 0. */
#define BC_RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3) | 0x0020))
#endif
void bc_fill(bc_canvas *c, int x, int y, int w, int h, uint16_t color);
void bc_frame(bc_canvas *c, int x, int y, int w, int h, uint16_t color, int thickness);
int bc_text(bc_canvas *c, int x, int y, const char *text, uint16_t color, int scale); /* returns width */
int bc_text_width(const char *text, int scale);

/* ------------------------------------------------------------------- input */
enum {
    BC_KEY_A = 1 << 0, BC_KEY_B = 1 << 1, BC_KEY_X = 1 << 2, BC_KEY_Y = 1 << 3,
    BC_KEY_L = 1 << 4, BC_KEY_R = 1 << 5, BC_KEY_START = 1 << 6, BC_KEY_SELECT = 1 << 7,
    BC_KEY_UP = 1 << 8, BC_KEY_DOWN = 1 << 9, BC_KEY_LEFT = 1 << 10, BC_KEY_RIGHT = 1 << 11
};

typedef struct {
    unsigned down, held; /* BC_KEY_* newly pressed this frame / held */
    int touchDown;       /* 1 on the first frame of a touch */
    int tx, ty;          /* touch position in bottom-screen pixels */
    int suspend;         /* the system is suspending (lid closed, HOME menu) */
} bc_input;

/* -------------------------------------------------------------------- app */
enum { BC_MODE_SPLASH = 0, BC_MODE_TITLE, BC_MODE_PLAY, BC_MODE_PAUSE, BC_MODE_END, BC_MODE_CREDITS };
enum { BC_VIEW_BOOTH = 0, BC_VIEW_MONITOR = 1 };

#define BC_MAX_ITEMS 32

typedef struct {
    int x, y, w, h;
    int id; /* see BC_ITEM_* */
} bc_item;

enum {
    BC_ITEM_CAM = 0,        /* + room 0-11 */
    BC_ITEM_CMD = 16,       /* + command 0-9 */
    BC_ITEM_VIEW = 32, BC_ITEM_PAUSE, BC_ITEM_START, BC_ITEM_CREDITS, BC_ITEM_RESUME, BC_ITEM_QUIT,
    BC_ITEM_NEXT, BC_ITEM_BACK,
    BC_ITEM_NIGHT = 48      /* + night 1-6 */
};

typedef struct {
    bc_state game;
    int mode, view, unlocked, chosen;
    int focus;               /* index into items */
    int clockMs;             /* elapsed ms within the current tick */
    int frame, frameMs;      /* 10 Hz animation clock */
    int modeMs;              /* time in the current mode */
    float look;              /* booth look angle, radians */
    int lastEvent, eventMs;  /* radio ticker */
    int cue;                 /* BC_CUE_* waiting for the audio adapter */
    int saveNeeded;          /* unlocked changed */
    int creditsScroll;
    uint32_t seed;
    bc_item items[BC_MAX_ITEMS];
    int itemCount;
    int screenW, screenH;    /* bottom screen */
} bc_app;

void bc_app_init(bc_app *app, int bottomW, int bottomH, int unlocked, uint32_t seed);
/* Advance by elapsedMs of real time and apply this frame's input. */
void bc_app_update(bc_app *app, const bc_input *in, int elapsedMs);
/* Take the most recent sound cue (BC_CUE_*), or 0. */
int bc_app_take_cue(bc_app *app);

/* Fraction of the current simulation second, for animation. */
float bc_app_fraction(const bc_app *app);
/* What the top screen should render: -1 booth, else camera room; -2 for no signal. */
int bc_app_top_view(const bc_app *app);

/* 2D drawing */
void bc_draw_bottom(bc_app *app, bc_canvas *c);
/* Top-screen HUD. strips: 1 draws status bars above and below a 16:9 feed (DS);
   0 overlays the whole screen (3DS). feedY/feedH give the feed rectangle. */
void bc_draw_hud(bc_app *app, bc_canvas *c, int strips, int feedY, int feedH);

extern const char *const BC_CREDITS[];

#endif
