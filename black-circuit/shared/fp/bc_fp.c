/* Black Circuit 3D - first-person front end. See bc_fp.h. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "bc_fp.h"

#define C_TEXT BC_RGB(237, 240, 228)
#define C_MUTED BC_RGB(150, 164, 152)
#define C_DIM BC_RGB(78, 88, 82)
#define C_EDGE BC_RGB(74, 90, 82)
#define C_PANEL BC_RGB(27, 34, 31)
#define C_BG BC_RGB(16, 20, 18)
#define C_PAD BC_RGB(20, 26, 23)
#define C_GREEN BC_RGB(170, 220, 160)
#define C_ORANGE BC_RGB(240, 180, 119)
#define C_RED BC_RGB(255, 110, 90)
#define C_FOCUS BC_RGB(255, 214, 90)
#define C_CYAN BC_RGB(120, 210, 220)
#define C_SHADOW BC_RGB(8, 10, 8)

#define START_ROOM BC_R_DCELLS
#define WALK_SPEED 3.0f  /* m/s */
#define RUN_SPEED 5.2f
#define STYLUS_TURN 0.0095f /* radians per pixel */

static const char *const ZONE[BC_ZONES] = {"LIGHT CONTAINMENT", "HEAVY CONTAINMENT", "ENTRANCE ZONE"};

static void say(bc_fp *g, const char *text) {
    snprintf(g->message, sizeof g->message, "%s", text);
    g->messageMs = 2600;
}

void bc_fp_init(bc_fp *g, bc_vertex *pool, int poolSize, uint32_t seed) {
    int p;
    memset(g, 0, sizeof *g);
    bc_init(&g->sim, seed);
    p = bc_join(&g->sim, BC_ROLE_GUARD);
    if (p >= 0) g->sim.unit[p].room = g->sim.unit[p].from = g->sim.unit[p].dest = START_ROOM;
    bc_site_build(&g->site, &g->sim, 1 << BC_LCZ, pool, poolSize);
    bc_walker_place(&g->walker, &g->site, START_ROOM);
    g->door = -1;
    g->mapPick = -1;
    g->bannerRoom = START_ROOM;
    g->mode = BC_FP_TITLE;
}

static void clamp_pitch(bc_walker *w) {
    if (w->pitch > 1.15f) w->pitch = 1.15f;
    if (w->pitch < -1.15f) w->pitch = -1.15f;
}

/* Pause map geometry: cells of the 9 x 8 grid. */
static void map_cell(int gx, int gy, int *x, int *y, int *size) {
    *size = 30;
    *x = 25 + gx * 30;
    *y = 22 + gy * 26;
}

static int map_room_at(int px, int py) {
    int r;
    for (r = 0; r < BC_ROOMS; r++) {
        int x, y, sz;
        map_cell(BC_ROOM[r].x, BC_ROOM[r].y, &x, &y, &sz);
        if (px >= x && px < x + sz - 4 && py >= y && py < y + 22) return r;
    }
    return -1;
}

static void play(bc_fp *g, const bc_fp_input *in, float dt) {
    bc_walker *w = &g->walker;
    int before = w->room, p;
    float speed = (in->held & BC_KEY_B) ? RUN_SPEED : WALK_SPEED, mx = in->moveX, my = in->moveY, len;
    /* look: stylus drag on the look pad, mouse, or the D-Pad */
    if (in->touching && in->ty >= BC_FP_LOOK_TOP && in->ty < BC_FP_LOOK_BOTTOM) {
        if (g->dragging) {
            w->yaw += (in->tx - g->lastTx) * STYLUS_TURN;
            w->pitch -= (in->ty - g->lastTy) * STYLUS_TURN;
        }
        g->dragging = 1;
        g->lastTx = in->tx;
        g->lastTy = in->ty;
    } else {
        g->dragging = 0;
    }
    w->yaw += in->lookX;
    w->pitch -= in->lookY;
    if (in->held & BC_KEY_LEFT) w->yaw -= 2.2f * dt;
    if (in->held & BC_KEY_RIGHT) w->yaw += 2.2f * dt;
    if (in->held & BC_KEY_UP) w->pitch += 1.4f * dt;
    if (in->held & BC_KEY_DOWN) w->pitch -= 1.4f * dt;
    clamp_pitch(w);
    if (w->yaw > 3.14159265f) w->yaw -= 6.2831853f;
    if (w->yaw < -3.14159265f) w->yaw += 6.2831853f;
    /* move */
    len = sqrtf(mx * mx + my * my);
    if (len > 1) { mx /= len; my /= len; }
    if (len > .05f) bc_walker_move(w, &g->site, my * speed * dt, mx * speed * dt);
    else w->speed = 0;
    if (w->room != before) {
        p = bc_player(&g->sim);
        if (p >= 0 && !bc_player_move(&g->sim, w->room)) g->sim.unit[p].room = (uint8_t)w->room; /* keep them together */
        g->bannerRoom = w->room;
        g->bannerMs = 2500;
    }
    /* doors */
    g->door = bc_walker_door(w, &g->site);
    if ((in->down & BC_KEY_A) && g->door >= 0) {
        const bc_door *d = &g->site.door[g->door];
        if (d->sealed) say(g, "SEALED: HEAVY CONTAINMENT IS NOT BUILT YET");
        else if (!bc_door_toggle(&g->site, &g->sim, g->door)) say(g, "LOCKED: CHECKPOINT LOCKDOWN");
    }
    bc_site_update(&g->site, &g->sim, dt);
    /* the site keeps running: one tick every BC_FP_TICK_MS */
    g->tickMs += (int)(dt * 1000);
    while (g->tickMs >= BC_FP_TICK_MS) {
        g->tickMs -= BC_FP_TICK_MS;
        if (g->sim.status == BC_DAY_OVER) bc_order(&g->sim, BC_O_NEXTDAY, 0, 0);
        bc_tick(&g->sim);
    }
    if (in->down & BC_KEY_SELECT) g->stats ^= 1;
    if (in->down & BC_KEY_START) { g->mode = BC_FP_MAP; g->mapPick = -1; }
    /* the MAP button on the bottom screen */
    if (in->touchDown && in->ty >= BC_FP_LOOK_BOTTOM && in->tx >= 250) { g->mode = BC_FP_MAP; g->mapPick = -1; }
}

void bc_fp_update(bc_fp *g, const bc_fp_input *in, int elapsedMs) {
    float dt = (elapsedMs > 100 ? 100 : elapsedMs < 0 ? 0 : elapsedMs) / 1000.f;
    g->frames++;
    g->fpsMs += elapsedMs;
    if (g->fpsMs >= 1000) { g->fps = g->frames * 1000 / g->fpsMs; g->frames = 0; g->fpsMs = 0; }
    if (g->bannerMs > 0) g->bannerMs -= elapsedMs;
    if (g->messageMs > 0) g->messageMs -= elapsedMs;
    g->clockMs += elapsedMs;
    switch (g->mode) {
    case BC_FP_TITLE:
        if ((in->down & (BC_KEY_A | BC_KEY_START)) || in->touchDown) { g->mode = BC_FP_PLAY; g->bannerMs = 2500; g->dragging = 0; }
        break;
    case BC_FP_PLAY:
        play(g, in, dt);
        break;
    case BC_FP_MAP: /* paused */
        if (in->down & (BC_KEY_START | BC_KEY_B)) { g->mode = BC_FP_PLAY; g->dragging = 0; }
        else if (in->touchDown) {
            if (in->ty >= 214 && in->tx >= 230) { g->mode = BC_FP_PLAY; g->dragging = 0; }
            else g->mapPick = map_room_at(in->tx, in->ty);
        }
        break;
    }
}

int bc_fp_view(bc_fp *g, bc_draw *out, int max, bc_camera *cam, float tanHalfX) {
    int n = bc_site_view(&g->site, &g->walker, tanHalfX, out, max), i;
    bc_walker_camera(&g->walker, cam);
    g->drawn = 0;
    for (i = 0; i < n; i++) g->drawn += out[i].triangles;
    return n;
}

/* ------------------------------------------------------------------ drawing */
static void centered(bc_canvas *c, int y, const char *text, uint16_t color, int scale) {
    int w = bc_text_width(text, scale), x = (c->w - w) / 2;
    bc_text(c, x + 1, y + 1, text, C_SHADOW, scale);
    bc_text(c, x, y, text, color, scale);
}

static void shadow_text(bc_canvas *c, int x, int y, const char *text, uint16_t color) {
    bc_text(c, x + 1, y + 1, text, C_SHADOW, 1);
    bc_text(c, x, y, text, color, 1);
}

void bc_fp_draw_overlay(bc_fp *g, bc_canvas *top) {
    char buf[80], clock[6];
    int i;
    for (i = 0; i < top->h; i++) memset(top->px + i * top->stride, 0, top->w * 2);
    if (g->mode == BC_FP_TITLE) {
        bc_fill(top, 0, 70, top->w, 100, C_BG);
        centered(top, 82, "BLACK CIRCUIT 3D", C_TEXT, 3);
        centered(top, 116, "WALK TEST: LIGHT CONTAINMENT", C_GREEN, 1);
        centered(top, 130, "An empty site to walk. People arrive in the next build.", C_MUTED, 1);
        centered(top, 150, (g->clockMs / 500) % 2 ? "PRESS START OR TAP" : "", C_FOCUS, 1);
        return;
    }
    if (g->mode == BC_FP_MAP) {
        bc_fill(top, 0, 96, top->w, 48, C_BG);
        centered(top, 104, "PAUSED", C_TEXT, 2);
        centered(top, 126, "START or B to go back", C_MUTED, 1);
        return;
    }
    /* crosshair */
    bc_fill(top, top->w / 2 - 1, top->h / 2 - 1, 3, 3, C_SHADOW);
    bc_fill(top, top->w / 2, top->h / 2, 1, 1, C_TEXT);
    /* entering a room */
    if (g->bannerMs > 0 && g->bannerRoom >= 0) {
        centered(top, 24, BC_ROOM[g->bannerRoom].name, C_TEXT, 2);
        centered(top, 44, ZONE[BC_ROOM[g->bannerRoom].zone], C_MUTED, 1);
    }
    /* door prompt, then messages */
    if (g->messageMs > 0) {
        centered(top, 176, g->message, C_ORANGE, 1);
    } else if (g->door >= 0) {
        const bc_door *d = &g->site.door[g->door];
        if (d->sealed) centered(top, 176, "SEALED", C_RED, 1);
        else if (bc_door_locked(&g->site, &g->sim, g->door)) centered(top, 176, "LOCKED", C_RED, 1);
        else centered(top, 176, d->target ? "A  CLOSE DOOR" : "A  OPEN DOOR", C_TEXT, 1);
    }
    bc_clock(g->sim.tick, clock);
    snprintf(buf, sizeof buf, "DAY %d  %s", g->sim.day, clock);
    shadow_text(top, 6, 6, buf, C_MUTED);
    if (g->stats) {
        snprintf(buf, sizeof buf, "%d FPS  %d TRIS  POOL %d", g->fps, g->drawn, g->site.poolUsed);
        shadow_text(top, 6, top->h - 14, buf, C_FOCUS);
    }
}

/* Small map of the grid: rooms, links, doors, the player. cell: pixels per tile. */
static void draw_map(bc_fp *g, bc_canvas *c, int ox, int oy, int cell, int gap, int big) {
    const bc_state *s = &g->sim;
    int r, i;
    for (r = 0; r < BC_ROOMS; r++) {
        int x = ox + BC_ROOM[r].x * cell, y = oy + BC_ROOM[r].y * cell, built = g->site.tile[r].built;
        for (i = 0; i < s->linkCount[r]; i++) {
            int o = s->links[r][i];
            if (o < r) continue;
            {
                int x2 = ox + BC_ROOM[o].x * cell, y2 = oy + BC_ROOM[o].y * cell, mx = (x + x2) / 2, my = (y + y2) / 2;
                uint16_t col = built && g->site.tile[o].built ? C_EDGE : C_DIM;
                if (x2 != x) bc_fill(c, (x < x2 ? x : x2) + cell / 2, my + cell / 2 - 1, cell, 2, col);
                else bc_fill(c, mx + cell / 2 - 1, (y < y2 ? y : y2) + cell / 2, 2, cell, col);
            }
        }
        bc_fill(c, x + gap, y + gap, cell - gap * 2, cell - gap * 2, !built ? C_SHADOW : r == g->walker.room ? C_SHADOW : C_PANEL);
        bc_frame(c, x + gap, y + gap, cell - gap * 2, cell - gap * 2, !built ? C_DIM : r == g->mapPick ? C_FOCUS : C_EDGE, 1);
        if (big && built) {
            const char *name = BC_ROOM[r].name[0] == 'S' && BC_ROOM[r].name[1] == 'C' ? BC_ROOM[r].name + 4 : BC_ROOM[r].name;
            char code[4] = {0, 0, 0, 0};
            for (i = 0; i < 3 && name[i] && name[i] != ' '; i++) code[i] = name[i]; /* short label: "173", "LCZ", "D-C" */
            bc_text(c, x + gap + 3, y + gap + 3, code, r == g->walker.room ? C_FOCUS : C_MUTED, 1);
        }
    }
    /* doors */
    for (i = 0; i < g->site.doorCount; i++) {
        const bc_door *d = &g->site.door[i];
        int x = ox + (int)(d->x / BC_TILE_SIZE * cell) - 1, y = oy + (int)(d->z / BC_TILE_SIZE * cell) - 1;
        uint16_t col = d->sealed ? C_RED : bc_door_locked(&g->site, s, i) ? C_ORANGE : d->open > .5f ? C_GREEN : C_MUTED;
        bc_fill(c, x, y, 3, 3, col);
    }
    /* the player: a dot and a short line where they look */
    {
        float px = ox + g->walker.x / BC_TILE_SIZE * cell, py = oy + g->walker.z / BC_TILE_SIZE * cell;
        int k;
        for (k = 1; k <= (big ? 8 : 5); k++)
            bc_fill(c, (int)(px + sinf(g->walker.yaw) * k), (int)(py - cosf(g->walker.yaw) * k), 1, 1, C_FOCUS);
        bc_fill(c, (int)px - 1, (int)py - 1, 3, 3, C_FOCUS);
    }
}

void bc_fp_draw_bottom(bc_fp *g, bc_canvas *c) {
    char buf[80], clock[6];
    int x, y;
    bc_fill(c, 0, 0, c->w, c->h, C_BG);
    if (g->mode == BC_FP_TITLE) {
        static const char *const lines[] = {
            "CIRCLE PAD   walk (B: run)",
            "STYLUS       drag to look",
            "D-PAD        turn and look",
            "A            open / close a door",
            "START        map (pauses)",
            "SELECT       frame counter",
        };
        int i;
        bc_text(c, 16, 16, "CONTROLS", C_GREEN, 2);
        for (i = 0; i < 6; i++) bc_text(c, 16, 50 + i * 16, lines[i], C_TEXT, 1);
        bc_text(c, 16, 160, "You are a Site-19 security guard.", C_MUTED, 1);
        bc_text(c, 16, 174, "Light Containment is empty for now:", C_MUTED, 1);
        bc_text(c, 16, 188, "the site still runs in the background.", C_MUTED, 1);
        return;
    }
    if (g->mode == BC_FP_MAP) {
        bc_text(c, 6, 6, "SITE MAP  (paused)", C_TEXT, 1);
        draw_map(g, c, 25, 22, 30, 2, 1);
        if (g->mapPick >= 0) {
            snprintf(buf, sizeof buf, "%s - %s", BC_ROOM[g->mapPick].name, g->site.tile[g->mapPick].built ? "walkable" : "not built yet");
            bc_text(c, 6, 222, buf, C_FOCUS, 1);
        } else {
            bc_text(c, 6, 222, "Tap a room", C_MUTED, 1);
        }
        bc_fill(c, 236, 214, 80, 22, C_PANEL);
        bc_frame(c, 236, 214, 80, 22, C_EDGE, 1);
        bc_text(c, 252, 222, "RESUME", C_TEXT, 1);
        return;
    }
    /* status strip */
    bc_clock(g->sim.tick, clock);
    snprintf(buf, sizeof buf, "DAY %d %s  SECURITY  %s", g->sim.day, clock, BC_ROOM[g->walker.room].name);
    bc_text(c, 6, 7, buf, C_TEXT, 1);
    bc_fill(c, 0, BC_FP_LOOK_TOP - 1, c->w, 1, C_EDGE);
    /* look pad: a faint grid that drifts with the view */
    bc_fill(c, 0, BC_FP_LOOK_TOP, c->w, BC_FP_LOOK_BOTTOM - BC_FP_LOOK_TOP, C_PAD);
    {
        int shift = (int)(g->walker.yaw / STYLUS_TURN) % 32, vshift = (int)(-g->walker.pitch / STYLUS_TURN) % 32;
        for (x = -shift % 32; x < c->w; x += 32)
            if (x >= 0) bc_fill(c, x, BC_FP_LOOK_TOP, 1, BC_FP_LOOK_BOTTOM - BC_FP_LOOK_TOP, C_BG);
        for (y = BC_FP_LOOK_TOP + ((vshift % 32) + 32) % 32; y < BC_FP_LOOK_BOTTOM; y += 32) bc_fill(c, 0, y, c->w, 1, C_BG);
    }
    bc_text(c, 8, BC_FP_LOOK_TOP + 8, g->dragging ? "" : "DRAG TO LOOK", C_DIM, 1);
    /* minimap, top right of the pad */
    bc_fill(c, c->w - 84, BC_FP_LOOK_TOP + 6, 78, 70, C_BG);
    draw_map(g, c, c->w - 82, BC_FP_LOOK_TOP + 8, 8, 1, 0);
    /* bottom strip: task and the MAP button */
    bc_fill(c, 0, BC_FP_LOOK_BOTTOM, c->w, 1, C_EDGE);
    bc_text(c, 6, BC_FP_LOOK_BOTTOM + 7, "TASK: walk Light Containment", C_MUTED, 1);
    bc_text(c, 6, BC_FP_LOOK_BOTTOM + 19, g->door >= 0 ? "A: door" : "", C_GREEN, 1);
    bc_fill(c, 252, BC_FP_LOOK_BOTTOM + 4, 64, 28, C_PANEL);
    bc_frame(c, 252, BC_FP_LOOK_BOTTOM + 4, 64, 28, C_EDGE, 1);
    bc_text(c, 273, BC_FP_LOOK_BOTTOM + 14, "MAP", C_TEXT, 1);
}
