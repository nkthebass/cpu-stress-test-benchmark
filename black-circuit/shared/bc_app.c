/* Shared handheld front end. See bc_app.h. */
#include "bc_app.h"

#include <stdio.h>
#include <string.h>

#include "generated/bc_font_data.h"

#ifdef __GNUC__
typedef uint32_t __attribute__((__may_alias__)) pixel_pair; /* two canvas pixels written at once */
#else
typedef uint32_t pixel_pair;
#endif

/* ------------------------------------------------------------------ colours */
#define C_BG BC_RGB(17, 22, 16)
#define C_PANEL BC_RGB(27, 36, 28)
#define C_BUTTON BC_RGB(30, 42, 31)
#define C_EDGE BC_RGB(74, 90, 72)
#define C_MUTED BC_RGB(150, 164, 140)
#define C_TEXT BC_RGB(237, 240, 223)
#define C_GREEN BC_RGB(197, 220, 158)
#define C_ORANGE BC_RGB(240, 180, 119)
#define C_RED BC_RGB(255, 140, 112)
#define C_FOCUS BC_RGB(255, 214, 90)
#define C_HAZARD BC_RGB(54, 80, 30)
#define C_SELECT BC_RGB(52, 70, 48)
#define C_DIM BC_RGB(70, 80, 68)
#define C_SHADOW BC_RGB(8, 10, 8)
#define C_BLACK BC_RGB(4, 6, 5)

const char *const BC_CREDITS[] = {
    "BLACK CIRCUIT: LOCKDOWN",
    "",
    "An SCP security-console game.",
    "Original facility, rules, models",
    "and artwork.",
    "",
    "ADAPTED FROM THE SCP WIKI",
    "SCP-173 by Moto42",
    "SCP-049 by Gabriel Jade,",
    " rewritten by djkaktus and",
    " Gabriel Jade",
    "SCP-939 by Adam Smascher and",
    " EchoFourDelta",
    "SCP-106 by Dr Gears",
    "SCP-008 by Unknown Author",
    "SCP-079 by Unknown Author",
    "scpwiki.com",
    "",
    "LICENCE",
    "Licensed under CC BY-SA 3.0",
    "creativecommons.org/licenses/",
    " by-sa/3.0/",
    "The SCP-173 figure is an",
    "original design. No image",
    "from the SCP Wiki is used.",
    "",
    "The SCP-079 wiring fault,",
    "the facility layout, D-Class",
    "extraction and all game rules",
    "are new to this game.",
    "",
    "Built with devkitARM, libctru",
    "and Citro3D (3DS), and with",
    "BlocksDS and libnds (DS).",
    0,
};

/* ------------------------------------------------------------------ canvas */

void bc_fill(bc_canvas *c, int x, int y, int w, int h, uint16_t color) {
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->w) w = c->w - x;
    if (y + h > c->h) h = c->h - y;
    if (w <= 0 || h <= 0) return;
    for (j = 0; j < h; j++) {
        uint16_t *row = c->px + (y + j) * c->stride + x;
        i = 0;
        if (w >= 8) {
            /* write pairs of pixels once the row is word aligned */
            pixel_pair pair = color | ((uint32_t)color << 16), *words;
            if ((uintptr_t)row & 2) row[i++] = color;
            words = (pixel_pair *)(row + i);
            for (; i + 1 < w; i += 2) *words++ = pair;
        }
        for (; i < w; i++) row[i] = color;
    }
}

void bc_frame(bc_canvas *c, int x, int y, int w, int h, uint16_t color, int t) {
    bc_fill(c, x, y, w, t, color);
    bc_fill(c, x, y + h - t, w, t, color);
    bc_fill(c, x, y, t, h, color);
    bc_fill(c, x + w - t, y, t, h, color);
}

int bc_text_width(const char *text, int scale) {
    int n = (int)strlen(text);
    return n ? (n * 6 - 1) * scale : 0;
}

int bc_text(bc_canvas *c, int x, int y, const char *text, uint16_t color, int scale) {
    int start = x;
    for (; *text; text++) {
        int code = (unsigned char)*text, col, bit;
        if (code < 32 || code > 126) code = '?';
        if (scale == 1 && x >= 0 && y >= 0 && x + 5 <= c->w && y + 7 <= c->h) {
            /* fast path: the glyph is fully on the canvas */
            uint16_t *px = c->px + y * c->stride + x;
            for (col = 0; col < 5; col++) {
                int bits = BC_FONT5X7[(code - 32) * 5 + col];
                for (bit = 0; bit < 7; bit++)
                    if (bits & (1 << bit)) px[bit * c->stride + col] = color;
            }
        } else
            for (col = 0; col < 5; col++) {
                int bits = BC_FONT5X7[(code - 32) * 5 + col];
                for (bit = 0; bit < 7; bit++)
                    if (bits & (1 << bit)) bc_fill(c, x + col * scale, y + bit * scale, scale, scale, color);
            }
        x += 6 * scale;
    }
    return x - start;
}

static int text_shadow(bc_canvas *c, int x, int y, const char *text, uint16_t color, int scale) {
    bc_text(c, x + 1, y + 1, text, C_SHADOW, scale);
    return bc_text(c, x, y, text, color, scale);
}

static void text_center(bc_canvas *c, int cx, int y, const char *text, uint16_t color, int scale) {
    bc_text(c, cx - bc_text_width(text, scale) / 2, y, text, color, scale);
}

/* Clips text to a pixel width; the slice starts at a pixel offset (for tickers). */
static void text_clip(bc_canvas *c, int x, int y, int width, const char *text, uint16_t color, int offset) {
    bc_canvas sub = *c;
    int skip = offset / 6;
    if (skip > (int)strlen(text)) return;
    sub.px = c->px + y * c->stride + x;
    sub.w = width;
    sub.h = 7;
    if (y + 7 > c->h || x + width > c->w) return;
    bc_text(&sub, -(offset % 6), 0, text + skip, color, 1);
}

/* Word wrap into lines of at most cols characters. Returns the number of lines drawn. */
static int text_wrap(bc_canvas *c, int x, int y, int cols, int maxLines, const char *text, uint16_t color) {
    char line[64];
    int lines = 0;
    while (*text && lines < maxLines) {
        int len = (int)strlen(text), cut = len;
        if (cols > 63) cols = 63;
        if (len > cols) {
            cut = cols;
            while (cut > 0 && text[cut] != ' ') cut--;
            if (cut == 0) cut = cols;
        }
        memcpy(line, text, (size_t)cut);
        line[cut] = 0;
        bc_text(c, x, y + lines * 9, line, color, 1);
        lines++;
        text += cut;
        while (*text == ' ') text++;
    }
    return lines;
}

/* ------------------------------------------------------------------ layout */

static void add_item(bc_app *app, int x, int y, int w, int h, int id) {
    if (app->itemCount >= BC_MAX_ITEMS) return;
    app->items[app->itemCount].x = x;
    app->items[app->itemCount].y = y;
    app->items[app->itemCount].w = w;
    app->items[app->itemCount].h = h;
    app->items[app->itemCount].id = id;
    app->itemCount++;
}

typedef struct {
    int header, mapY, mapH, rowH, actY, actH, radioY, radioLines;
} bc_layout;

static bc_layout play_layout(const bc_app *app) {
    bc_layout l;
    int big = app->screenH >= 220;
    l.header = big ? 16 : 14;
    l.radioLines = big ? 2 : 1;
    l.actH = big ? 78 : 68;
    l.radioY = app->screenH - l.radioLines * 10 - (big ? 2 : 0);
    l.actY = l.radioY - l.actH;
    l.mapY = l.header;
    l.mapH = l.actY - l.mapY;
    l.rowH = (l.mapH - 10) / 3;
    return l;
}

static int cam_col(int room) { return (BC_ROOM[room].x - 12) / 25; }
static int cam_row(int room) { return (BC_ROOM[room].y - 14) / 30; }

static void layout(bc_app *app) {
    int W = app->screenW, H = app->screenH, i;
    app->itemCount = 0;
    switch (app->mode) {
    case BC_MODE_PLAY: {
        bc_layout l = play_layout(app);
        int colW = W / 4;
        for (i = 0; i < BC_ROOMS; i++)
            add_item(app, cam_col(i) * colW + 2, l.mapY + 1 + cam_row(i) * l.rowH, colW - 4, l.rowH - 2, BC_ITEM_CAM + i);
        for (i = 0; i < BC_COMMANDS; i++) {
            int c = i % 5, r = i / 5, x0 = c * W / 5, x1 = (c + 1) * W / 5;
            add_item(app, x0 + 1, l.actY + 1 + r * (l.actH / 2), x1 - x0 - 2, l.actH / 2 - 2, BC_ITEM_CMD + i);
        }
        add_item(app, W - 92, 1, 58, l.header - 2, BC_ITEM_VIEW);
        add_item(app, W - 32, 1, 30, l.header - 2, BC_ITEM_PAUSE);
        break;
    }
    case BC_MODE_TITLE: {
        int bw = (W - 16) / 3, bh = H >= 220 ? 30 : 24, top = H >= 220 ? 34 : 26;
        for (i = 0; i < BC_NIGHTS; i++)
            add_item(app, 4 + (i % 3) * (bw + 4), top + (i / 3) * (bh + 4), bw, bh, BC_ITEM_NIGHT + i + 1);
        add_item(app, 4, H - 30, W / 2 - 6, 26, BC_ITEM_START);
        add_item(app, W / 2 + 2, H - 30, W / 2 - 6, 26, BC_ITEM_CREDITS);
        break;
    }
    case BC_MODE_PAUSE:
        add_item(app, W / 2 - 70, H / 2 - 4, 140, 26, BC_ITEM_RESUME);
        add_item(app, W / 2 - 70, H / 2 + 28, 140, 26, BC_ITEM_QUIT);
        break;
    case BC_MODE_END:
        add_item(app, 4, H - 30, W / 2 - 6, 26, BC_ITEM_NEXT);
        add_item(app, W / 2 + 2, H - 30, W / 2 - 6, 26, BC_ITEM_QUIT);
        break;
    case BC_MODE_CREDITS:
        add_item(app, W / 2 - 50, H - 30, 100, 26, BC_ITEM_BACK);
        break;
    default:
        break;
    }
    if (app->focus >= app->itemCount) app->focus = app->itemCount ? app->itemCount - 1 : 0;
    (void)H;
}

static int find_item(const bc_app *app, int id) {
    int i;
    for (i = 0; i < app->itemCount; i++)
        if (app->items[i].id == id) return i;
    return -1;
}

/* Move focus to the nearest item in a direction. */
static void move_focus(bc_app *app, int dx, int dy) {
    const bc_item *cur;
    int best = -1, i;
    long bestScore = 0;
    if (!app->itemCount) return;
    cur = &app->items[app->focus];
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        int cx = (it->x + it->w / 2) - (cur->x + cur->w / 2);
        int cy = (it->y + it->h / 2) - (cur->y + cur->h / 2);
        int along = cx * dx + cy * dy, across = dx ? cy : cx;
        long score;
        if (i == app->focus || along <= 0) continue;
        if (across < 0) across = -across;
        score = (long)along + (long)across * 3;
        if (best < 0 || score < bestScore) {
            best = i;
            bestScore = score;
        }
    }
    if (best >= 0) app->focus = best;
}

/* -------------------------------------------------------------------- app */

static void set_mode(bc_app *app, int mode) {
    app->mode = mode;
    app->modeMs = 0;
    app->focus = 0;
    layout(app);
    if (mode == BC_MODE_TITLE) {
        int i = find_item(app, BC_ITEM_START);
        if (i >= 0) app->focus = i;
    }
    if (mode == BC_MODE_PLAY) {
        int i = find_item(app, BC_ITEM_CAM + app->game.room);
        if (i >= 0) app->focus = i;
    }
}

void bc_app_init(bc_app *app, int bottomW, int bottomH, int unlocked, uint32_t seed) {
    memset(app, 0, sizeof *app);
    app->screenW = bottomW;
    app->screenH = bottomH;
    app->unlocked = unlocked < 1 ? 1 : unlocked > BC_NIGHTS ? BC_NIGHTS : unlocked;
    app->chosen = app->unlocked;
    app->seed = seed ? seed : 1;
    bc_init(&app->game, app->chosen, 1);
    app->game.monitor = 0;
    app->view = BC_VIEW_BOOTH;
    set_mode(app, BC_MODE_SPLASH);
}

static uint32_t next_seed(bc_app *app) {
    app->seed = app->seed * 1664525u + 1013904223u;
    return app->seed ? app->seed : 1;
}

static void set_view(bc_app *app, int view) {
    app->view = view;
    app->look = 0;
    bc_set_monitor(&app->game, view == BC_VIEW_MONITOR);
}

static void begin_shift(bc_app *app) {
    int room = app->game.room;
    bc_init(&app->game, app->chosen, next_seed(app));
    bc_select(&app->game, room);
    set_view(app, BC_VIEW_MONITOR);
    app->clockMs = 0;
    app->lastEvent = 0;
    app->eventMs = 0;
    set_mode(app, BC_MODE_PLAY);
}

static void note_cues(bc_app *app, int before) {
    int i;
    for (i = 0; i < app->game.eventCount; i++) {
        const bc_event *e = &app->game.events[i];
        if (e->number <= before) break;
        if (e->cue) {
            app->cue = e->cue;
            break;
        }
    }
}

static void select_camera(bc_app *app, int room) {
    bc_select(&app->game, room);
    set_view(app, BC_VIEW_MONITOR);
    app->cue = BC_CUE_CLICK;
}

static void run_command(bc_app *app, int command) {
    int before = app->game.eventNumber;
    if (!bc_command_enabled(&app->game, command)) return;
    bc_command(&app->game, command);
    note_cues(app, before);
}

static void conclude(bc_app *app) {
    if (app->game.status == BC_RUNNING) return;
    if (app->game.status == BC_WON) {
        if (app->game.night < BC_NIGHTS && app->game.night + 1 > app->unlocked) {
            app->unlocked = app->game.night + 1;
            app->saveNeeded = 1;
        }
        app->chosen = app->game.night < BC_NIGHTS ? app->game.night + 1 : BC_NIGHTS;
    } else {
        app->chosen = app->game.night;
    }
    set_mode(app, BC_MODE_END);
}

static void activate(bc_app *app, int id) {
    if (id >= BC_ITEM_CAM && id < BC_ITEM_CAM + BC_ROOMS) {
        select_camera(app, id - BC_ITEM_CAM);
    } else if (id >= BC_ITEM_CMD && id < BC_ITEM_CMD + BC_COMMANDS) {
        run_command(app, id - BC_ITEM_CMD);
    } else if (id > BC_ITEM_NIGHT && id <= BC_ITEM_NIGHT + BC_NIGHTS) {
        if (id - BC_ITEM_NIGHT <= app->unlocked) {
            app->chosen = id - BC_ITEM_NIGHT;
            app->cue = BC_CUE_CLICK;
        }
    } else {
        switch (id) {
        case BC_ITEM_VIEW: set_view(app, app->view == BC_VIEW_BOOTH ? BC_VIEW_MONITOR : BC_VIEW_BOOTH); app->cue = BC_CUE_CLICK; break;
        case BC_ITEM_PAUSE: set_mode(app, BC_MODE_PAUSE); break;
        case BC_ITEM_START: case BC_ITEM_NEXT: begin_shift(app); break;
        case BC_ITEM_CREDITS: app->creditsScroll = 0; set_mode(app, BC_MODE_CREDITS); break;
        case BC_ITEM_RESUME: set_mode(app, BC_MODE_PLAY); break;
        case BC_ITEM_QUIT: case BC_ITEM_BACK:
            set_view(app, BC_VIEW_BOOTH);
            set_mode(app, BC_MODE_TITLE);
            break;
        }
    }
}

void bc_app_update(bc_app *app, const bc_input *in, int elapsedMs) {
    unsigned down = in->down;
    if (elapsedMs > 250) elapsedMs = 250;
    if (elapsedMs < 0) elapsedMs = 0;
    app->modeMs += elapsedMs;
    app->eventMs += elapsedMs;
    layout(app);

    if (app->mode == BC_MODE_SPLASH) {
        if (app->modeMs > 2600 || down || in->touchDown) set_mode(app, BC_MODE_TITLE);
        return;
    }
    if (app->mode == BC_MODE_PLAY && in->suspend) {
        set_mode(app, BC_MODE_PAUSE);
        return;
    }

    /* Touch: activate once on the first frame of a press. */
    if (in->touchDown) {
        int i;
        for (i = 0; i < app->itemCount; i++) {
            const bc_item *it = &app->items[i];
            if (in->tx >= it->x && in->tx < it->x + it->w && in->ty >= it->y && in->ty < it->y + it->h) {
                app->focus = i;
                activate(app, it->id);
                layout(app);
                break;
            }
        }
    }
    if (down & BC_KEY_UP) move_focus(app, 0, -1);
    if (down & BC_KEY_DOWN) move_focus(app, 0, 1);
    if (down & BC_KEY_LEFT) move_focus(app, -1, 0);
    if (down & BC_KEY_RIGHT) move_focus(app, 1, 0);
    if ((down & BC_KEY_A) && app->itemCount) {
        activate(app, app->items[app->focus].id);
        layout(app);
    }

    switch (app->mode) {
    case BC_MODE_TITLE:
        if (down & BC_KEY_START) begin_shift(app);
        else if (down & (BC_KEY_L | BC_KEY_R)) {
            int n = app->chosen + ((down & BC_KEY_R) ? 1 : -1);
            if (n >= 1 && n <= app->unlocked) app->chosen = n;
        }
        break;
    case BC_MODE_PAUSE:
        if (down & (BC_KEY_START | BC_KEY_B)) set_mode(app, BC_MODE_PLAY);
        break;
    case BC_MODE_END:
        if (down & BC_KEY_START) begin_shift(app);
        else if (down & BC_KEY_B) activate(app, BC_ITEM_QUIT);
        break;
    case BC_MODE_CREDITS:
        if (down & BC_KEY_B) activate(app, BC_ITEM_BACK);
        if (in->held & BC_KEY_DOWN) app->creditsScroll++;
        if ((in->held & BC_KEY_UP) && app->creditsScroll > 0) app->creditsScroll--;
        break;
    case BC_MODE_PLAY: {
        bc_state *s = &app->game;
        if (down & BC_KEY_START) {
            set_mode(app, BC_MODE_PAUSE);
            return;
        }
        if (down & BC_KEY_X) {
            set_view(app, app->view == BC_VIEW_BOOTH ? BC_VIEW_MONITOR : BC_VIEW_BOOTH);
            app->cue = BC_CUE_CLICK;
        }
        if (app->view == BC_VIEW_MONITOR) {
            if (down & BC_KEY_L) select_camera(app, (s->room + BC_ROOMS - 1) % BC_ROOMS);
            if (down & BC_KEY_R) select_camera(app, (s->room + 1) % BC_ROOMS);
        } else {
            float step = elapsedMs * 0.0016f;
            if (in->held & BC_KEY_L) app->look -= step;
            if (in->held & BC_KEY_R) app->look += step;
            if (app->look < -.95f) app->look = -.95f;
            if (app->look > .95f) app->look = .95f;
        }
        /* Simulation clock: one core tick per elapsed real second of play. */
        app->clockMs += elapsedMs;
        app->frameMs += elapsedMs;
        while (app->frameMs >= 100) {
            app->frameMs -= 100;
            app->frame++;
        }
        while (app->clockMs >= 1000 && s->status == BC_RUNNING) {
            int before = s->eventNumber;
            app->clockMs -= 1000;
            bc_tick(s);
            note_cues(app, before);
        }
        if (s->status != BC_RUNNING) conclude(app);
        break;
    }
    }
    if (app->mode == BC_MODE_PLAY) {
        int i = find_item(app, BC_ITEM_CAM + app->game.room);
        (void)i;
    }
}

int bc_app_take_cue(bc_app *app) {
    int cue = app->cue;
    app->cue = 0;
    return cue;
}

float bc_app_fraction(const bc_app *app) {
    return app->mode == BC_MODE_PLAY ? app->clockMs / 1000.f : 0;
}

int bc_app_top_view(const bc_app *app) {
    const bc_state *s = &app->game;
    if (app->mode == BC_MODE_SPLASH || app->mode == BC_MODE_TITLE || app->mode == BC_MODE_CREDITS ||
        app->view == BC_VIEW_BOOTH)
        return -1;
    if (bc_offline(s, s->room) || s->power == 0) return -2;
    return s->room;
}

/* ------------------------------------------------------------------ drawing */

static const char *const SHORT_CMD[BC_COMMANDS] = {"WEST DR", "EXIT DR", "TESLA", "GUARD", "RESTORE",
                                                   "BOOTH", "VENT", "LURE", "RECALL", "PURGE"};

static void percent(char *out, size_t size, int cost, int capacity) {
    snprintf(out, size, "%d%%", (cost * 100 + capacity / 2) / capacity);
}

static void command_status(const bc_state *s, int cmd, char *line1, char *line2, size_t size) {
    line1[0] = line2[0] = 0;
    if (!bc_command_used(s, cmd)) {
        snprintf(line1, size, "--");
        return;
    }
    switch (cmd) {
    case BC_CMD_WEST: case BC_CMD_EXIT: case BC_CMD_DOOR: case BC_CMD_VENT: {
        int door = cmd == BC_CMD_WEST ? BC_DOOR_WEST : cmd == BC_CMD_EXIT ? BC_DOOR_EXIT : cmd == BC_CMD_DOOR ? BC_DOOR_BOOTH : BC_DOOR_VENT;
        snprintf(line1, size, "%s", s->doors[door] ? "SEALED" : "OPEN");
        snprintf(line2, size, "%s", s->doors[door] ? "drain" : "");
        break;
    }
    case BC_CMD_TESLA:
        if (s->tick < s->gateReady) snprintf(line1, size, "COOL %d", s->gateReady - s->tick);
        else { snprintf(line1, size, "READY"); percent(line2, size, BC_COST[cmd], s->capacity); }
        break;
    case BC_CMD_GUARD:
        if (s->tick < s->guard.arrive) snprintf(line1, size, "GO CAM%02d", s->guard.room + 1);
        else if (s->tick < s->guard.leave) { snprintf(line1, size, "AT CAM%02d", s->guard.room + 1); snprintf(line2, size, "%ds", s->guard.leave - s->tick); }
        else if (s->tick < s->guard.ready) snprintf(line1, size, "BACK %d", s->guard.ready - s->tick);
        else { snprintf(line1, size, "TO CAM%02d", s->room + 1); percent(line2, size, BC_COST[cmd], s->capacity); }
        break;
    case BC_CMD_RESTORE:
        if (bc_offline(s, s->room)) { snprintf(line1, size, "JAMMED"); percent(line2, size, BC_COST[cmd], s->capacity); }
        else snprintf(line1, size, "OK");
        break;
    case BC_CMD_LURE:
        if (s->tick < s->lureReady) snprintf(line1, size, "COOL %d", s->lureReady - s->tick);
        else if (s->room == BC_VENTS || s->room == BC_INTAKE || s->room == BC_MEDICAL || s->room == BC_LAB008) {
            snprintf(line1, size, "CAM %02d", s->room + 1); percent(line2, size, BC_COST[cmd], s->capacity);
        } else snprintf(line1, size, "VENT CAMS");
        break;
    case BC_CMD_RECALL:
        if (s->tick < s->recallReady) snprintf(line1, size, "COOL %d", s->recallReady - s->tick);
        else if (s->stage106) { snprintf(line1, size, s->stage106 == 3 ? "NOW!" : "READY"); percent(line2, size, BC_COST[cmd], s->capacity); }
        else snprintf(line1, size, "IDLE");
        break;
    case BC_CMD_PURGE:
        if (s->tick < s->purgeReady) snprintf(line1, size, "COOL %d", s->purgeReady - s->tick);
        else if (s->outbreak) { snprintf(line1, size, "CAM %02d", s->room + 1); percent(line2, size, BC_COST[cmd], s->capacity); }
        else snprintf(line1, size, "NO BREACH");
        break;
    }
}

static int command_active(const bc_state *s, int cmd) {
    switch (cmd) {
    case BC_CMD_WEST: return s->doors[BC_DOOR_WEST];
    case BC_CMD_EXIT: return s->doors[BC_DOOR_EXIT];
    case BC_CMD_DOOR: return s->doors[BC_DOOR_BOOTH];
    case BC_CMD_VENT: return s->doors[BC_DOOR_VENT];
    case BC_CMD_RECALL: return s->stage106 == 3;
    default: return 0;
    }
}

static void button(bc_canvas *c, const bc_item *it, uint16_t fill, uint16_t edge, int focused) {
    bc_fill(c, it->x, it->y, it->w, it->h, fill);
    bc_frame(c, it->x, it->y, it->w, it->h, edge, 1);
    if (focused) bc_frame(c, it->x - 1, it->y - 1, it->w + 2, it->h + 2, C_FOCUS, 2);
}

static void line_between(bc_canvas *c, int x0, int y0, int x1, int y1, uint16_t color, int dashed) {
    int dx = x1 - x0, dy = y1 - y0, steps = dx < 0 ? -dx : dx, i;
    if ((dy < 0 ? -dy : dy) > steps) steps = dy < 0 ? -dy : dy;
    if (!steps) return;
    for (i = 0; i <= steps; i++) {
        if (dashed && (i / 3) % 2) continue;
        bc_fill(c, x0 + dx * i / steps, y0 + dy * i / steps, 1, 1, color);
    }
}

static const char TAG[4] = {'7', 'D', '9', '6'};
static const uint16_t TAG_COLOR[4] = {BC_RGB(200, 200, 180), BC_RGB(120, 110, 100), BC_RGB(220, 80, 60), BC_RGB(150, 110, 70)};

static void draw_ticker(bc_app *app, bc_canvas *c, int x, int y, int width, const bc_event *e, int index) {
    char text[96];
    char clock[6];
    int pixels, offset = 0, overflow;
    uint16_t color = e->tone == BC_TONE_ALERT ? C_ORANGE : e->tone == BC_TONE_OK ? C_GREEN : C_TEXT;
    bc_display_time(&app->game, e->tick, clock);
    snprintf(text, sizeof text, "%s %s", clock, e->message);
    pixels = bc_text_width(text, 1);
    overflow = pixels - width;
    if (overflow > 0 && index == 0) {
        int t = app->eventMs - 1200;
        if (t > 0) offset = t * 30 / 1000;
        if (offset > overflow + 60) offset = overflow + 60;
        if (offset > overflow) offset = overflow;
    }
    text_clip(c, x, y, width, text, color, offset);
}

static void draw_play(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    bc_layout l = play_layout(app);
    int W = app->screenW, colW = W / 4, i;
    char buf[48], a[24], b[24];
    /* header */
    bc_fill(c, 0, 0, W, l.header, C_PANEL);
    if (app->view == BC_VIEW_BOOTH) snprintf(buf, sizeof buf, "BOOTH  %s", s->cfg->title + 9);
    else snprintf(buf, sizeof buf, "CAM %02d %s", s->room + 1, BC_ROOM[s->room].name);
    buf[(W - 96) / 6] = 0;
    bc_text(c, 3, (l.header - 7) / 2, buf, C_TEXT, 1);
    /* map links */
    for (i = 0; i < BC_LINKS; i++) {
        const bc_link *k = &BC_LINK[i];
        int ax = cam_col(k->a) * colW + colW / 2, ay = l.mapY + cam_row(k->a) * l.rowH + l.rowH / 2;
        int bx, by;
        uint16_t color = k->duct ? BC_RGB(80, 110, 116) : BC_RGB(90, 110, 88);
        if (k->b == BC_BOOTH) { bx = W / 2; by = l.mapY + l.mapH - 5; }
        else { bx = cam_col(k->b) * colW + colW / 2; by = l.mapY + cam_row(k->b) * l.rowH + l.rowH / 2; }
        if (k->door && s->doors[k->door]) color = C_ORANGE;
        line_between(c, ax, ay, bx, by, color, k->duct);
    }
    {
        int bw = 36, bx = W / 2 - bw / 2, by = l.mapY + l.mapH - 9;
        uint16_t edge = (s->doors[BC_DOOR_BOOTH] || s->doors[BC_DOOR_VENT]) ? C_ORANGE : C_EDGE;
        bc_fill(c, bx, by, bw, 9, s->boothAir ? C_HAZARD : BC_RGB(40, 32, 22));
        bc_frame(c, bx, by, bw, 9, edge, 1);
        text_center(c, W / 2, by + 1, "BOOTH", C_ORANGE, 1);
    }
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        int focused = i == app->focus;
        if (it->id >= BC_ITEM_CAM && it->id < BC_ITEM_CAM + BC_ROOMS) {
            int room = it->id - BC_ITEM_CAM, t, tx;
            int selected = app->view == BC_VIEW_MONITOR && s->room == room;
            int jam = bc_offline(s, room);
            uint16_t fill = s->contaminated[room] ? C_HAZARD : selected ? C_SELECT : C_BUTTON;
            button(c, it, fill, selected ? C_GREEN : jam ? C_RED : C_EDGE, focused);
            snprintf(buf, sizeof buf, "%02d", room + 1);
            bc_text(c, it->x + 3, it->y + 2, buf, jam ? C_RED : selected ? C_GREEN : C_TEXT, 1);
            if (jam) bc_text(c, it->x + 18, it->y + 2, "NOSIG", C_RED, 1);
            else if (bc_guard_at(s, room) || (s->guard.room == room && s->tick < s->guard.arrive))
                bc_text(c, it->x + it->w - 21, it->y + 2, "SEC", C_GREEN, 1);
            bc_text(c, it->x + 3, it->y + (it->h >= 30 ? 12 : 11), BC_ROOM[room].shortName, jam ? C_RED : C_MUTED, 1);
            /* last confirmed sightings */
            tx = it->x + 3;
            for (t = 0; t < BC_SCP008; t++) {
                if (!bc_has(s, t) || s->scp[t].seenRoom != room) continue;
                bc_fill(c, tx, it->y + it->h - 10, 8, 9, TAG_COLOR[t]);
                buf[0] = TAG[t];
                buf[1] = 0;
                bc_text(c, tx + 2, it->y + it->h - 9, buf, C_BLACK, 1);
                tx += 10;
            }
            if (bc_instances_at(s, room)) {
                bc_fill(c, tx, it->y + it->h - 10, 8, 9, BC_RGB(127, 194, 74));
                bc_text(c, tx + 2, it->y + it->h - 9, "Z", C_BLACK, 1);
            }
        } else if (it->id >= BC_ITEM_CMD && it->id < BC_ITEM_CMD + BC_COMMANDS) {
            int cmd = it->id - BC_ITEM_CMD, enabled = bc_command_enabled(s, cmd), used = bc_command_used(s, cmd);
            int active = command_active(s, cmd);
            button(c, it, active ? BC_RGB(46, 38, 25) : C_BUTTON, active ? C_ORANGE : enabled ? C_EDGE : C_DIM, focused);
            bc_text(c, it->x + 3, it->y + 3, SHORT_CMD[cmd], used ? (enabled ? C_TEXT : C_MUTED) : C_DIM, 1);
            command_status(s, cmd, a, b, sizeof a);
            bc_text(c, it->x + 3, it->y + 13, a, active ? C_ORANGE : used ? C_GREEN : C_DIM, 1);
            bc_text(c, it->x + 3, it->y + 23, b, C_MUTED, 1);
        } else if (it->id == BC_ITEM_VIEW) {
            button(c, it, C_BUTTON, C_EDGE, focused);
            text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, app->view == BC_VIEW_BOOTH ? "X:CAMS" : "X:BOOTH", C_GREEN, 1);
        } else if (it->id == BC_ITEM_PAUSE) {
            button(c, it, C_BUTTON, C_EDGE, focused);
            text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, "II", C_TEXT, 1);
        }
    }
    /* radio */
    bc_fill(c, 0, l.radioY - 1, W, app->screenH - l.radioY + 1, C_BLACK);
    for (i = 0; i < l.radioLines; i++) {
        const bc_event *e = bc_event_at(s, i);
        if (e) draw_ticker(app, c, 3, l.radioY + 1 + i * 10, W - 6, e, i);
    }
    if (s->eventNumber != app->lastEvent) {
        app->lastEvent = s->eventNumber;
        app->eventMs = 0;
    }
}

static void draw_title(bc_app *app, bc_canvas *c) {
    int W = app->screenW, H = app->screenH, i;
    const bc_night *n = &BC_NIGHT[app->chosen - 1];
    char buf[64];
    bc_text(c, 4, 4, "BLACK CIRCUIT: LOCKDOWN", C_GREEN, 1);
    bc_text(c, 4, 14, "Select a shift. L/R or touch.", C_MUTED, 1);
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        int focused = i == app->focus;
        if (it->id > BC_ITEM_NIGHT && it->id <= BC_ITEM_NIGHT + BC_NIGHTS) {
            int night = it->id - BC_ITEM_NIGHT, locked = night > app->unlocked, chosen = night == app->chosen;
            const char *name = BC_NIGHT[night - 1].title + 9;
            button(c, it, chosen ? C_SELECT : C_BUTTON, chosen ? C_GREEN : C_EDGE, focused);
            snprintf(buf, sizeof buf, "NIGHT %d", night);
            bc_text(c, it->x + 3, it->y + 3, buf, locked ? C_DIM : chosen ? C_GREEN : C_TEXT, 1);
            snprintf(buf, sizeof buf, "%s", locked ? "LOCKED" : name);
            buf[(it->w - 4) / 6] = 0;
            bc_text(c, it->x + 3, it->y + it->h - 10, buf, locked ? C_DIM : C_MUTED, 1);
        } else {
            button(c, it, it->id == BC_ITEM_START ? BC_RGB(60, 80, 46) : C_BUTTON, it->id == BC_ITEM_START ? C_GREEN : C_EDGE, focused);
            text_center(c, it->x + it->w / 2, it->y + 9, it->id == BC_ITEM_START ? "START SHIFT" : "CREDITS", C_TEXT, 1);
        }
    }
    {
        int y = app->items[BC_NIGHTS - 1].y + app->items[BC_NIGHTS - 1].h + 6;
        bc_text(c, 4, y, n->title, C_ORANGE, 1);
        y += 11;
        y += 9 * text_wrap(c, 4, y, (W - 8) / 6, (H - 36 - y) / 9 - 1, n->brief, C_TEXT);
        snprintf(buf, sizeof buf, "Extract %d of %d D-Class. Hold to 06:00.", n->required, n->people);
        if (y + 8 < H - 34) text_wrap(c, 4, y, (W - 8) / 6, 2, buf, C_MUTED);
    }
}

static void draw_center_panel(bc_app *app, bc_canvas *c, const char *title, const char *body, uint16_t color) {
    int W = app->screenW, y = 10;
    text_center(c, W / 2, y, title, color, 2);
    y += 22;
    text_wrap(c, 6, y, (W - 12) / 6, 8, body, C_TEXT);
}

static void draw_items_simple(bc_app *app, bc_canvas *c) {
    int i;
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        const char *label = "";
        switch (it->id) {
        case BC_ITEM_RESUME: label = "RESUME"; break;
        case BC_ITEM_QUIT: label = "QUIT TO TITLE"; break;
        case BC_ITEM_NEXT: label = app->game.status == BC_WON ? (app->game.night < BC_NIGHTS ? "NEXT SHIFT" : "PLAY AGAIN") : "RETRY"; break;
        case BC_ITEM_BACK: label = "BACK"; break;
        }
        button(c, it, C_BUTTON, C_EDGE, i == app->focus);
        text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, label, C_TEXT, 1);
    }
}

void bc_draw_bottom(bc_app *app, bc_canvas *c) {
    int W = app->screenW, H = app->screenH;
    layout(app);
    bc_fill(c, 0, 0, W, H, C_BG);
    switch (app->mode) {
    case BC_MODE_SPLASH:
        text_center(c, W / 2, H / 2 - 20, "SCP FOUNDATION", C_MUTED, 1);
        text_center(c, W / 2, H / 2 - 6, "ANNEX 19-B", C_GREEN, 2);
        text_center(c, W / 2, H / 2 + 16, "SECURE. CONTAIN. PROTECT.", C_MUTED, 1);
        break;
    case BC_MODE_TITLE: draw_title(app, c); break;
    case BC_MODE_PLAY: draw_play(app, c); break;
    case BC_MODE_PAUSE:
        draw_center_panel(app, c, "PAUSED", "The simulation clock is stopped. START or B resumes.", C_GREEN);
        draw_items_simple(app, c);
        break;
    case BC_MODE_END: {
        char body[160];
        const bc_state *s = &app->game;
        snprintf(body, sizeof body, "%s Extracted %d of %d. Lost %d.%s", s->reason, bc_count(s, BC_RESCUED), s->peopleCount,
                 bc_count(s, BC_GONE),
                 s->status == BC_WON && s->night < BC_NIGHTS ? " The next night is unlocked." : "");
        draw_center_panel(app, c, s->status == BC_WON ? (s->night == BC_NIGHTS ? "SITE HELD" : "SHIFT CLEARED") : "SHIFT FAILED",
                          body, s->status == BC_WON ? C_GREEN : C_RED);
        draw_items_simple(app, c);
        break;
    }
    case BC_MODE_CREDITS: {
        int i, y = 4 - app->creditsScroll, lines = 0;
        while (BC_CREDITS[lines]) lines++;
        if (app->creditsScroll > lines * 9) app->creditsScroll = lines * 9;
        for (i = 0; i < lines; i++, y += 9)
            if (y >= 0 && y + 8 < H - 40) bc_text(c, 6, y, BC_CREDITS[i], i == 0 || BC_CREDITS[i][0] == 'A' || BC_CREDITS[i][0] == 'L' ? C_GREEN : C_TEXT, 1);
        bc_text(c, 6, H - 40, "D-pad scrolls. B returns.", C_MUTED, 1);
        draw_items_simple(app, c);
        break;
    }
    }
}

/* Static noise for the CCTV feed, drawn into the HUD layer. */
static void noise(bc_canvas *c, int y0, int h, int frame, int heavy) {
    uint32_t r = 227u + (uint32_t)frame * 137u;
    int i, count = heavy ? c->w * h / 24 : c->w * h / 220;
    for (i = 0; i < count; i++) {
        int x, y, w;
        r = r * 1664525u + 1013904223u;
        x = (int)((r >> 8) % (uint32_t)c->w);
        r = r * 1664525u + 1013904223u;
        y = y0 + (int)((r >> 8) % (uint32_t)h);
        w = 1 + (int)((r >> 4) % 3u);
        bc_fill(c, x, y, w, 1, (r >> 20) & 1 ? BC_RGB(200, 210, 196) : BC_RGB(10, 14, 16));
    }
    if (heavy || frame % 19 == 12) {
        r = r * 1664525u + 1013904223u;
        bc_fill(c, 0, y0 + (int)((r >> 8) % (uint32_t)(h - 3)), c->w, 1, BC_RGB(160, 178, 166));
    }
}

void bc_draw_hud(bc_app *app, bc_canvas *c, int strips, int feedY, int feedH) {
    const bc_state *s = &app->game;
    int W = c->w, H = c->h, top = bc_app_top_view(app);
    char clock[6], buf[64];
    uint16_t bar = s->power * 100 / s->capacity < 23 ? C_RED : C_GREEN;
    bc_fill(c, 0, 0, W, H, 0);
    if (app->mode == BC_MODE_SPLASH || app->mode == BC_MODE_TITLE || app->mode == BC_MODE_CREDITS) {
        if (strips) {
            bc_fill(c, 0, 0, W, feedY, C_BLACK);
            bc_fill(c, 0, feedY + feedH, W, H - feedY - feedH, C_BLACK);
        }
        text_center(c, W / 2 + 1, feedY + feedH / 2 - 21, "BLACK CIRCUIT", C_SHADOW, 3);
        text_center(c, W / 2, feedY + feedH / 2 - 22, "BLACK CIRCUIT", C_TEXT, 3);
        text_center(c, W / 2 + 1, feedY + feedH / 2 + 5, "LOCKDOWN", C_SHADOW, 2);
        text_center(c, W / 2, feedY + feedH / 2 + 4, "LOCKDOWN", C_ORANGE, 2);
        text_center(c, W / 2, feedY + feedH - 12, app->mode == BC_MODE_SPLASH ? "SCP FOUNDATION / ANNEX 19-B" : "PRESS START", C_GREEN, 1);
        return;
    }
    bc_display_time(s, s->tick, clock);
    if (strips) {
        bc_fill(c, 0, 0, W, feedY, C_BLACK);
        bc_fill(c, 0, feedY + feedH, W, H - feedY - feedH, C_BLACK);
    }
    /* top line: view name and clock */
    if (top == -1) snprintf(buf, sizeof buf, "BOOTH");
    else snprintf(buf, sizeof buf, "CAM-%02d %s", s->room + 1, BC_ROOM[s->room].name);
    if (strips) {
        bc_text(c, 4, 3, buf, C_TEXT, 1);
        snprintf(buf, sizeof buf, "NIGHT %d", s->night);
        bc_text(c, 4, 13, buf, C_MUTED, 1);
        bc_text(c, W - bc_text_width(clock, 2) - 4, 5, clock, C_TEXT, 2);
    } else {
        text_shadow(c, 8, 8, buf, C_TEXT, 1);
        snprintf(buf, sizeof buf, "NIGHT %d", s->night);
        text_shadow(c, 8, 18, buf, C_MUTED, 1);
        text_shadow(c, W - bc_text_width(clock, 2) - 8, 8, clock, C_TEXT, 2);
    }
    /* bottom line: charge and D-Class */
    {
        int y = strips ? feedY + feedH + 4 : H - 20;
        int pct = (s->power * 100 + s->capacity - 1) / s->capacity;
        int bw = strips ? 60 : 80;
        snprintf(buf, sizeof buf, "CHARGE %3d%%", pct);
        (strips ? bc_text : text_shadow)(c, strips ? 4 : 8, y, buf, bar, 1);
        bc_fill(c, (strips ? 4 : 8) + 72, y + 1, bw, 5, BC_RGB(52, 67, 50));
        bc_fill(c, (strips ? 4 : 8) + 72, y + 1, bw * pct / 100, 5, bar);
        snprintf(buf, sizeof buf, "D-CLASS %d/%d  LOST %d", bc_count(s, BC_RESCUED), s->peopleCount, bc_count(s, BC_GONE));
        (strips ? bc_text : text_shadow)(c, W - bc_text_width(buf, 1) - (strips ? 4 : 8), y, buf, C_TEXT, 1);
        snprintf(buf, sizeof buf, "LOAD %d.%d%%/S  NEED %d", bc_load(s) * 1000 / s->capacity / 10, bc_load(s) * 1000 / s->capacity % 10, s->cfg->required);
        (strips ? bc_text : text_shadow)(c, strips ? 4 : 8, y + 10, buf, C_MUTED, 1);
    }
    /* feed overlays */
    if (top == -2) {
        noise(c, feedY, feedH, app->frame, 1);
        text_center(c, W / 2, feedY + feedH / 2 - 4, s->power ? "NO SIGNAL" : "GRID OFFLINE", C_TEXT, 1);
    } else if (top >= 0) {
        noise(c, feedY, feedH, app->frame, 0);
        if ((app->frame / 5) % 2) bc_fill(c, W - 12, feedY + 6, 5, 5, C_RED);
        if (s->contaminated[s->room]) text_shadow(c, W - 70, feedY + feedH - 12, "BIOHAZARD", C_RED, 1);
    } else {
        int y = strips ? feedY + feedH - 12 : H - 34;
        if (s->boothAir) text_shadow(c, W - 70, feedY + 6, "BIOHAZARD", C_RED, 1);
        text_shadow(c, 6, y, "L/R LOOK  <VENT  DOOR>", C_MUTED, 1);
    }
    if (app->mode == BC_MODE_PAUSE) {
        text_center(c, W / 2 + 1, feedY + feedH / 2 - 6, "PAUSED", C_SHADOW, 2);
        text_center(c, W / 2, feedY + feedH / 2 - 7, "PAUSED", C_GREEN, 2);
    }
    if (app->mode == BC_MODE_END) {
        const char *t = s->status == BC_WON ? "SHIFT CLEARED" : "SHIFT FAILED";
        text_center(c, W / 2 + 1, feedY + feedH / 2 - 6, t, C_SHADOW, 2);
        text_center(c, W / 2, feedY + feedH / 2 - 7, t, s->status == BC_WON ? C_GREEN : C_RED, 2);
    }
}
