/*
 * Handheld front end shared by the 3DS, DS and PC adapters: screen flow,
 * input mapping, the simulation clock and the software-drawn 2D screens
 * (bottom-screen director console, top-screen site map and CCTV overlay).
 * The rules stay in core/; the 3D feed, audio and file access stay in each
 * platform adapter.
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
    int touching;        /* 1 while the screen is touched (tx/ty follow the finger): a long press opens a room's menu */
    int tx, ty;          /* touch position in bottom-screen pixels */
    int suspend;         /* the system is suspending (lid closed, HOME menu) */
} bc_input;

/* -------------------------------------------------------------------- app */
enum { BC_MODE_SPLASH = 0, BC_MODE_TITLE, BC_MODE_PLAY, BC_MODE_PAUSE, BC_MODE_REPORT, BC_MODE_END, BC_MODE_CREDITS, BC_MODE_HELP };
enum { BC_TAB_SITE = 0, BC_TAB_ALERT, BC_TAB_TESTS, BC_TAB_PLAN, BC_TAB_STAFF, BC_TAB_LOG, BC_TABS };
enum { BC_TOP_MAP = 0, BC_TOP_CCTV };

#define BC_MAX_ITEMS 80

typedef struct {
    int x, y, w, h;
    int id; /* see BC_ITEM_* */
} bc_item;

enum {
    BC_ITEM_ROOM = 0,                 /* + room, on the site tab's minimap */
    BC_ITEM_TAB = 64,                 /* + tab */
    BC_ITEM_ACTION = 72,              /* + room action (BC_ACT_*) */
    BC_ITEM_BOARD = 96,               /* + board slot */
    BC_ITEM_SCHED = 104,              /* + schedule slot (cancel) */
    BC_ITEM_HIRE = 112,               /* + unit type */
    BC_ITEM_SPEED = 120, BC_ITEM_TOP, BC_ITEM_PAUSE,
    BC_ITEM_EARLIER, BC_ITEM_LATER, BC_ITEM_BOOK,
    BC_ITEM_NEW, BC_ITEM_CONTINUE, BC_ITEM_CREDITS, BC_ITEM_HELP,
    BC_ITEM_RESUME, BC_ITEM_QUIT, BC_ITEM_NEXTDAY, BC_ITEM_BACK, BC_ITEM_LOCKDOWN,
    BC_ITEM_LOG_UP, BC_ITEM_LOG_DOWN,
    BC_ITEM_MENU = 160,               /* + room menu entry (see menuOp) */
    BC_ITEM_THREAT = 192              /* + row on the alert tab */
};
#define BC_MAX_THREATS 12
#define BC_MENU_MAX 24

/* Room actions on the site tab. */
enum {
    BC_ACT_SEND_D = 0, BC_ACT_SEND_R, BC_ACT_SEND_G, BC_ACT_SEND_MTF, BC_ACT_RECALL, BC_ACT_DOOR, BC_ACT_TESLA,
    BC_ACT_DECON, BC_ACT_CHECK, BC_ACT_FEMUR, BC_ACT_BETA7, BC_ACT_NU7, BC_ACT_ALPHA45, BC_ACTS
};

typedef struct {
    bc_state game;
    int mode, tab, top, speed;   /* speed 0 paused, 1-3 */
    int room;                    /* selected room */
    int boardPick, startTick;    /* task board selection and the start time being set */
    int focus;                   /* index into items */
    int clockMs;                 /* elapsed ms within the current tick */
    int frame, frameMs;          /* 10 Hz animation clock */
    int modeMs;                  /* time in the current mode */
    int lastEvent, eventMs;      /* ticker */
    int cue;                     /* BC_CUE_* waiting for the audio adapter */
    int saveNeeded;              /* write the save file (the adapter clears it) */
    int haveSave, saveDay;       /* a campaign can be continued */
    int creditsScroll, logScroll, backMode;
    int hoverRoom;               /* room under the pointer on the top map (PC), or -1 */
    int menuRoom;                /* room whose orders menu is open, or -1 */
    int menuOp[BC_MENU_MAX];     /* menu entries: kind << 8 | argument */
    int menuCount;
    int pressRoom, pressTop, pressMs; /* long press on a minimap room */
    int revision;                /* changes whenever either 2D screen may look different */
    uint32_t seed;
    uint8_t prevRoom[BC_MAX_UNITS]; /* unit rooms before the last tick, for movement on the map */
    struct { char magic[4]; uint32_t size; bc_state game; } saved; /* the campaign on file */
    bc_item items[BC_MAX_ITEMS];
    int itemCount;
    int screenW, screenH;        /* bottom screen */
} bc_app;

/* save/saveSize: bytes the adapter read from its save file, or 0. */
void bc_app_init(bc_app *app, int bottomW, int bottomH, const void *save, int saveSize, uint32_t seed);
/* Advance by elapsedMs of real time and apply this frame's input. */
void bc_app_update(bc_app *app, const bc_input *in, int elapsedMs);
/* Take the most recent sound cue (BC_CUE_*), or 0. */
int bc_app_take_cue(bc_app *app);
/* When saveNeeded is set, the adapter writes bc_app_save_size() bytes from bc_app_save_data(). */
const void *bc_app_save_data(const bc_app *app);
int bc_app_save_size(void);

/* PC only: the pointer over the bottom screen focuses what is under it; a click on
   the top screen picks a map room (again: its CCTV), leaves the CCTV, or starts. */
void bc_app_hover(bc_app *app, int x, int y);
void bc_app_top_touch(bc_app *app, int x, int y, int topW, int topH);
int bc_app_top_room(const bc_app *app, int x, int y, int topW, int topH);
/* Open the orders menu for a room (right click on PC; long press or SELECT on handhelds). */
void bc_app_open_menu(bc_app *app, int room);
/* Bottom-screen point: the minimap room there, or -1. */
int bc_app_bottom_room(const bc_app *app, int x, int y);

/* Fraction of the current tick, for animation. */
float bc_app_fraction(const bc_app *app);
/* Room the top screen shows as a 3D feed, or -1 when it shows the site map. */
int bc_app_top_view(const bc_app *app);

/* 2D drawing */
void bc_draw_bottom(bc_app *app, bc_canvas *c);
/* Top screen. Over a CCTV feed it is an overlay (0 = see-through): strips 1 draws
   status bars above and below the feed (DS), 0 overlays the whole screen (3DS).
   feedY/feedH give the feed rectangle. The site map covers the whole screen. */
void bc_draw_top(bc_app *app, bc_canvas *c, int strips, int feedY, int feedH);

extern const char *const BC_CREDITS[];

#endif
