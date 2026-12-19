/* Shared handheld front end: the Site Director console. See bc_app.h. */
#include "bc_app.h"
#include "bc_scene.h"

#include <stdio.h>
#include <string.h>

#include "generated/bc_font_data.h"

#ifdef __GNUC__
typedef uint32_t __attribute__((__may_alias__)) pixel_pair; /* two canvas pixels written at once */
#else
typedef uint32_t pixel_pair;
#endif

/* ------------------------------------------------------------------ colours */
#define C_BG BC_RGB(16, 20, 18)
#define C_PANEL BC_RGB(27, 34, 31)
#define C_BUTTON BC_RGB(30, 40, 36)
#define C_EDGE BC_RGB(74, 90, 82)
#define C_MUTED BC_RGB(150, 164, 152)
#define C_TEXT BC_RGB(237, 240, 228)
#define C_GREEN BC_RGB(170, 220, 160)
#define C_ORANGE BC_RGB(240, 180, 119)
#define C_RED BC_RGB(255, 110, 90)
#define C_FOCUS BC_RGB(255, 214, 90)
#define C_CYAN BC_RGB(120, 210, 220)
#define C_SELECT BC_RGB(52, 70, 60)
#define C_DIM BC_RGB(78, 88, 82)
#define C_SHADOW BC_RGB(8, 10, 8)
#define C_BLACK BC_RGB(4, 6, 5)
#define C_HAZARD BC_RGB(46, 70, 28)

static const uint16_t UNIT_COLOR[BC_UNIT_TYPES] = {
    BC_RGB(240, 130, 50),  /* D-Class */
    BC_RGB(235, 240, 235), /* researcher */
    BC_RGB(90, 150, 255),  /* guard */
    BC_RGB(255, 210, 40),  /* MTF */
    BC_RGB(190, 150, 255), /* containment specialist */
    BC_RGB(255, 60, 160),  /* CI */
    BC_RGB(120, 230, 70),  /* SCP-008 instance */
};
static const char *const ZONE_NAME[BC_ZONES] = {"Light Containment", "Heavy Containment", "Entrance Zone"};
static const char *const TAB_NAME[BC_TABS] = {"SITE", "ALERT", "TESTS", "PLAN", "STAFF", "LOG"};
static const char *const WEEKDAY[7] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
static const char *const ROOM_CODE[BC_ROOMS] = {
    "GtA", "EZH", "OFF", "DIR", "CAF", "EZJ", "MED", "GtB", "MTF", "TSL", "SRV", "079", "ELC", "CHK", "SEC",
    "106", "TUN", "TSL", "HCH", "HCJ", "008", "035", "TST", "049", "PIP", "NUK", "CHK",
    "173", "LCH", "TSL", "LCJ", "ENT", "012", "D-C", "914", "TST", "939", "SUR", "STO", "ARC"};
static const int TICK_MS[4] = {0, 2000, 1000, 400};

const char *const BC_CREDITS[] = {
    "BLACK CIRCUIT: SITE DIRECTOR",
    "",
    "A Foundation site management",
    "game. Rules, UI and most models",
    "are original to this project.",
    "",
    "SITE LAYOUT AND SCP-173 MODEL",
    "SCP - Containment Breach by",
    " Regalis and contributors,",
    " CC BY-SA 3.0. Room layout from",
    " its zone and room list; the",
    " SCP-173 mesh and texture from",
    " its game files (decimated).",
    " scpcbgame.com",
    "",
    "ADAPTED FROM THE SCP WIKI",
    "SCP-173 by Moto42",
    "SCP-049 by Gabriel Jade,",
    " rewritten by djkaktus and",
    " Gabriel Jade",
    "SCP-106 by Dr Gears",
    "SCP-939 by Adam Smascher and",
    " EchoFourDelta",
    "SCP-008 by Unknown Author",
    "SCP-914 by Dr Gears",
    "SCP-079 by Unknown Author",
    "SCP-012, SCP-035: see each",
    " article's licensing box",
    "Mobile Task Forces, Chaos",
    " Insurgency, D-Class: SCP Wiki",
    " community. scpwiki.com",
    "",
    "LICENCE",
    "This game and its SCP content",
    "are licensed CC BY-SA 3.0.",
    "creativecommons.org/licenses/",
    " by-sa/3.0/",
    "The SCP-173 model's design",
    "derives from Untitled 2004 by",
    "Izumi Kato, which is not CC",
    "licensed. Private use only.",
    "",
    "Built with devkitARM, libctru",
    "and Citro3D (3DS), BlocksDS and",
    "libnds (DS), clang (PC).",
    0,
};

static const char *const HELP[] = {
    "YOU ARE THE SITE DIRECTOR",
    "Each day runs 06:00-22:00. Keep",
    "the SCPs contained, run research",
    "and meet the O5 weekly quota.",
    "Reputation at 0 ends your career.",
    "",
    "SITE: pick a room. Send staff,",
    "recall them, lock checkpoints,",
    "arm teslas, decontaminate, run",
    "background checks for CI moles.",
    "TESTS: book tests and upkeep",
    "from the task board. Safe tests",
    " and upkeep sign themselves off;",
    " Euclid: yours. Keter (O5): ASK",
    " O5, they vote at 12:00 and 18:00",
    " (7 of 13). O5 ONLY: forbidden,",
    " 9 of 13, costs reputation.",
    "PLAN: today's schedule.",
    "ALERT: every active threat, worst",
    " first. Tap one for its orders.",
    "STAFF: hire, payroll, SCP status.",
    " MTF: 2 call-ins a day, 30 min out.",
    " Specialists (hazmat) crew the",
    " Keter and 008 upkeep jobs.",
    "",
    "CLASS E: staff exposed in a test",
    " (012, 035, 939 amnestics, 008",
    " trial, 106 probe, 914 organic),",
    " near 035's host, or in 012's cell",
    " when the lights fail, are off duty",
    " until Medical clears them: an",
    " hour, two with a psych eval after",
    " 012 or 035 (some fail and leave).",
    " Medical has 4 beds.",
    "",
    "KEYCARDS: each room's door has a",
    "level (L1-L4 by its name). Offices",
    " 1, labs and cells 2, Keter cells",
    " and armories 3, your office and",
    " the warheads 4. Researchers and",
    " specialists carry 2, guards 3,",
    " MTF 4. You can only post staff",
    " where their card opens; D-Class",
    " go where a guard takes them. A",
    " test crew goes in on its senior",
    " card. CI blow Level 3 doors.",
    "",
    "Each SCP has an upkeep job on a",
    "schedule (173 cleaning, 939 cell",
    "rotation, 049 carcass, 035 case,",
    "079 isolation check...). DUE jobs",
    "top the board; a LATE one costs",
    "integrity every day, Keter most.",
    "Low integrity breaks containment.",
    "SCP-173 cleaning: 3 D-Class go in,",
    " two watch it while one cleans; a",
    " guard covers them from the door.",
    " Down to two in the cell, it moves.",
    "SCP-173: keep 2+ people in sight.",
    "SCP-106: LURE (Recall Protocol):",
    " a D-Class on the PA draws it in.",
    "TASK FORCES (one call a day each):",
    " BETA-7 $150 for SCP-008; NU-7",
    " $500, RED alert only, 8 MTF an",
    " hour out (the O5 take note);",
    " ALPHA-45 $180, from a cell's",
    " orders when its integrity is",
    " under 60%: they rebuild it.",
    "INCIDENT REPORTS: every breach,",
    " riot, raid, exposure and staff",
    " death gets one. Bad: 2+ staff",
    " killed, over 3 hours, still open",
    " at day's end, an escape or a",
    " loss. 3 bad in a week: an O5",
    " review (rep -4). None in a week:",
    " a commendation (rep +3).",
    "SCP-008: BURN contaminated rooms",
    " (incineration kills anyone still",
    " inside: clear them first), or",
    " call BETA-7 (hazmat MTF, $150,",
    " once a day): they clean rooms and",
    " hunt instances. The infected turn",
    " in 6 hours; Medical isolates",
    " infected staff (no cure). The lab",
    " burns itself after a breach, if",
    " the power is on: fix power fast.",
    "SCP-079: researcher to Servers.",
    "Power cut: researcher to Electric.",
    "MTF recontain breached SCPs:",
    " room orders > RECONTAIN. They",
    " hunt it and hold it down.",
    "Guards fight CI near their post",
    " on their own; RESPOND sends",
    " more. Upgrade the armory in",
    " Security. CI can surrender.",
    "",
    "MAP DOTS: D orange, R white,",
    " Guard blue, MTF yellow, CS purple,",
    " CI pink, infected green.",
    "",
    "HOLD a room on the map (or press",
    "SELECT) for its orders: send",
    "staff, book tests and upkeep.",
    "",
    "KEYS: L/R tabs, X map/CCTV,",
    "Y speed, START pause, A select.",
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


/* ------------------------------------------------------------------ layout */

static void add_item(bc_app *app, int x, int y, int w, int h, int id) {
    bc_item *it;
    if (app->itemCount >= BC_MAX_ITEMS) return;
    it = &app->items[app->itemCount++];
    it->x = x;
    it->y = y;
    it->w = w;
    it->h = h;
    it->id = id;
}

static int big(const bc_app *app) { return app->screenH >= 220; }
static int header_h(const bc_app *app) { return big(app) ? 18 : 15; }
static int footer_y(const bc_app *app) { return app->screenH - 10; }

typedef struct {
    int mapX, mapY, tileW, tileH, mapW, mapH; /* site tab minimap */
    int infoX;
    int actY, actH;                          /* action grid */
} site_layout;

static site_layout site_geometry(const bc_app *app) {
    site_layout g;
    g.tileW = big(app) ? 16 : 13;
    g.tileH = big(app) ? 13 : 11;
    g.mapX = 2;
    g.mapY = header_h(app) + 3;
    g.mapW = g.tileW * BC_MAP_W;
    g.mapH = g.tileH * BC_MAP_H;
    g.infoX = g.mapX + g.mapW + 5;
    g.actY = g.mapY + g.mapH + 4;
    g.actH = footer_y(app) - 2 - g.actY;
    return g;
}

/* Actions that apply to a room, in display order. */
static int room_actions(const bc_state *s, int room, int *out) {
    int n = 0;
    out[n++] = BC_ACT_SEND_D;
    out[n++] = BC_ACT_SEND_R;
    out[n++] = BC_ACT_SEND_G;
    out[n++] = BC_ACT_SEND_MTF;
    out[n++] = BC_ACT_RECALL;
    out[n++] = BC_ACT_CHECK;
    if (BC_ROOM[room].kind == BC_K_CHECK) out[n++] = BC_ACT_DOOR;
    if (BC_ROOM[room].kind == BC_K_TESLA) out[n++] = BC_ACT_TESLA;
    if (s->contaminated[room] || room == BC_R_LAB008) out[n++] = BC_ACT_DECON;
    if (s->contaminated[room] || room == BC_R_LAB008) out[n++] = BC_ACT_BETA7;
    if (s->alert == BC_ALERT_RED || bc_force(s, BC_FORCE_NU7)) out[n++] = BC_ACT_NU7;
    if (BC_ROOM[room].kind == BC_K_CELL && BC_ROOM[room].scp != BC_S914 && BC_ROOM[room].scp != BC_S012 &&
        (s->scp[(int)BC_ROOM[room].scp].integrity < BC_ALPHA45_CALL || bc_force(s, BC_FORCE_ALPHA45)))
        out[n++] = BC_ACT_ALPHA45;
    if (room == BC_R_CELL106 || (s->scp[BC_S106].state == BC_BREACHED && s->scp[BC_S106].room == room)) out[n++] = BC_ACT_FEMUR;
    return n;
}

static int board_row_h(const bc_app *app) { return big(app) ? 24 : 20; }

/* ------------------------------------------------------------------ threat list */
typedef struct {
    int severity; /* 2 major (red), 1 minor (yellow) */
    int room;     /* where its orders are */
    char text[64];
} threat;

static void add_threat(threat *t, int *n, int severity, int room, const char *text) {
    if (*n >= BC_MAX_THREATS) return;
    t[*n].severity = severity;
    t[*n].room = room;
    snprintf(t[*n].text, sizeof t[*n].text, "%s", text);
    (*n)++;
}

/* Everything that needs the Director, most urgent first. */
static int threats(const bc_state *s, threat *out) {
    threat t[BC_MAX_THREATS * 2];
    int n = 0, k, r, i, m = 0, sev;
    char buf[64];
    for (k = 0; k < BC_SCPS; k++) {
        const bc_scp *c = &s->scp[k];
        int room = c->room;
        if (c->state != BC_BREACHED) continue;
        if (k == BC_S079) { room = BC_R_SERVERS; snprintf(buf, sizeof buf, "%s controls the doors", BC_SCP[k].name); }
        else if (k == BC_S008) {
            int rooms = 0;
            for (r = 0; r < BC_ROOMS; r++) if (s->contaminated[r]) { if (!rooms) room = r; rooms++; }
            snprintf(buf, sizeof buf, "%s outbreak: %d room%s", BC_SCP[k].name, rooms, rooms == 1 ? "" : "s");
        } else if (k == BC_S035) { snprintf(buf, sizeof buf, "%s has a host", BC_SCP[k].name); }
        else if (bc_scp_down(s, k)) snprintf(buf, sizeof buf, "%s DOWN in %s: carry to cell", BC_SCP[k].name, BC_ROOM[room].name);
        else snprintf(buf, sizeof buf, "%s LOOSE: %s", BC_SCP[k].name, BC_ROOM[room].name);
        if (k == BC_S035)
            for (i = 0; i < BC_MAX_UNITS; i++)
                if (s->unit[i].alive && s->unit[i].type == BC_U_INSTANCE && s->unit[i].goal == 35) room = s->unit[i].room;
        add_threat(t, &n, 2, room, buf);
    }
    for (r = 0; r < BC_ROOMS; r++) {
        int ci = 0, inf = 0, riot = 0, goal = -1;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            if (!u->alive || u->room != r || u->state == BC_ST_ARRIVING) continue;
            if (u->type == BC_U_CI) { ci++; goal = u->goal; }
            else if (u->type == BC_U_INSTANCE && u->goal != 35) inf++;
            else if (u->type == BC_U_DCLASS && u->state == BC_ST_HOSTILE) riot++;
        }
        if (ci) {
            snprintf(buf, sizeof buf, "CI x%d %s %s", ci, s->fight[r] ? "fighting in" : "in", BC_ROOM[r].name);
            if (!s->fight[r] && goal >= 0 && goal != r && BC_ROOM[goal].kind != BC_K_GATE)
                snprintf(buf, sizeof buf, "CI x%d %s > %s", ci, BC_ROOM[r].name, BC_ROOM[goal].name);
            add_threat(t, &n, 2, r, buf);
        }
        if (inf) { snprintf(buf, sizeof buf, "Infected x%d in %s", inf, BC_ROOM[r].name); add_threat(t, &n, 2, r, buf); }
        if (riot) { snprintf(buf, sizeof buf, "Riot: D-Class x%d in %s", riot, BC_ROOM[r].name); add_threat(t, &n, 1, r, buf); }
    }
    if (!s->power) add_threat(t, &n, 1, BC_R_ELEC, "Power failure: researcher to Electrical");
    if (bc_force_ok(s, BC_FORCE_NU7)) { /* the last-chance call, on the worst loose SCP's room */
        int room = BC_R_GATEA;
        for (k = 0; k < BC_SCPS; k++) if (s->scp[k].state == BC_BREACHED) { room = s->scp[k].room; if (BC_SCP[k].objectClass == BC_KETER) break; }
        add_threat(t, &n, 2, room, "RED: call MTF Nu-7 ($500)");
    }
    if (bc_class_e(s, -1) > bc_isolated(s)) {
        snprintf(buf, sizeof buf, "Class E x%d: quarantine at Medical", bc_class_e(s, -1) - bc_isolated(s));
        add_threat(t, &n, 1, BC_R_MEDBAY, buf);
    }
    for (i = 0; i < BC_MAX_UNITS; i++) /* infected D-Class (bitten, or caught in a hot room) turn on the clock */
        if (s->unit[i].alive && s->unit[i].infected && s->unit[i].type == BC_U_DCLASS && !s->unit[i].you) {
            snprintf(buf, sizeof buf, "D-%d infected: turns in %d min", s->unit[i].number, (BC_008_TURN - s->unit[i].infected) * 10);
            add_threat(t, &n, 1, s->unit[i].room, buf);
        }
    for (k = 0; k < BC_SCPS; k++)
        if (s->scp[k].state == BC_CONTAINED && k != BC_S914 && k != BC_S012) {
            if (bc_upkeep_days(s, k) < 0)
                snprintf(buf, sizeof buf, "%s upkeep LATE: %s", BC_SCP[k].name, BC_TEST[bc_upkeep_job(k)].name);
            else if (s->scp[k].integrity < 40)
                snprintf(buf, sizeof buf, "%s at %d%%: upkeep or ALPHA45", BC_SCP[k].name, s->scp[k].integrity);
            else
                continue;
            add_threat(t, &n, 1, BC_SCP[k].cell, buf);
        }
    for (sev = 2; sev >= 1; sev--)
        for (i = 0; i < n && m < BC_MAX_THREATS; i++)
            if (t[i].severity == sev) out[m++] = t[i];
    return m;
}

static int alert_row_h(const bc_app *app) { return big(app) ? 18 : 15; }

/* ------------------------------------------------------------------ room orders menu */
enum { MENU_CLOSE = 0, MENU_CCTV, MENU_ACT, MENU_BOOK, MENU_CANCEL, MENU_RESPOND, MENU_RECONTAIN, MENU_ARMORY };

/* Breached SCP that this room is about (loose here, or it is its cell), or -1. */
static int room_breach(const bc_state *s, int room) {
    int k;
    for (k = 0; k < BC_SCPS; k++)
        if (s->scp[k].state == BC_BREACHED && (s->scp[k].room == room || BC_SCP[k].cell == room)) return k;
    if (room == BC_R_SERVERS && s->scp[BC_S079].state == BC_BREACHED) return BC_S079;
    return -1;
}

static void build_menu(bc_app *app) {
    const bc_state *s = &app->game;
    int acts[BC_ACTS], n = room_actions(s, app->menuRoom, acts), i;
    int k = room_breach(s, app->menuRoom);
    app->menuCount = 0;
    if (k >= 0 && BC_SCP[k].mobile && k != BC_S106) app->menuOp[app->menuCount++] = MENU_RECONTAIN << 8 | k;
    for (i = 0; i < n && app->menuCount < BC_MENU_MAX; i++) {
        app->menuOp[app->menuCount++] = MENU_ACT << 8 | acts[i];
        if (acts[i] == BC_ACT_SEND_MTF) app->menuOp[app->menuCount++] = MENU_RESPOND << 8;
    }
    if (app->menuRoom == BC_R_SECURITY && app->menuCount < BC_MENU_MAX) app->menuOp[app->menuCount++] = MENU_ARMORY << 8;
    for (i = 0; i < BC_BOARD && app->menuCount < BC_MENU_MAX; i++)
        if (!s->board[i].used && bc_test_room(s->board[i].test) == app->menuRoom) app->menuOp[app->menuCount++] = MENU_BOOK << 8 | i;
    for (i = 0; i < BC_SCHEDULE && app->menuCount < BC_MENU_MAX; i++)
        if ((s->sched[i].state == BC_SCH_PENDING || s->sched[i].state == BC_SCH_GATHER) && s->sched[i].room == app->menuRoom)
            app->menuOp[app->menuCount++] = MENU_CANCEL << 8 | i;
    if (app->menuCount < BC_MENU_MAX) app->menuOp[app->menuCount++] = MENU_CCTV << 8;
    if (app->menuCount < BC_MENU_MAX) app->menuOp[app->menuCount++] = MENU_CLOSE << 8;
}

static int menu_row_h(const bc_app *app) { return big(app) ? 17 : 14; }

/* Panel: title, a 3-column grid of room actions, one row per test, then CAMERA and CLOSE side by side. */
static void layout_menu(bc_app *app) {
    int W = app->screenW, x = 6, w = W - 12, rh = menu_row_h(app), y = 6 + rh + 2, col = 0, i, cw = w / 3;
    build_menu(app);
    if (room_breach(&app->game, app->menuRoom) >= 0) y += 10; /* the recontainment hint */
    for (i = 0; i < app->menuCount; i++) {
        int kind = app->menuOp[i] >> 8;
        if (kind == MENU_ACT || kind == MENU_RESPOND) {
            add_item(app, x + col * cw, y, cw - 2, rh - 2, BC_ITEM_MENU + i);
            if (++col == 3) { col = 0; y += rh; }
            continue;
        }
        if (col) { col = 0; y += rh; }
        if (kind == MENU_BOOK || kind == MENU_CANCEL || kind == MENU_RECONTAIN || kind == MENU_ARMORY) {
            add_item(app, x, y, w - 2, rh - 2, BC_ITEM_MENU + i);
            y += rh;
        } else {
            add_item(app, x + (kind == MENU_CLOSE ? w / 2 : 0), y + 4, w / 2 - 2, rh, BC_ITEM_MENU + i);
        }
    }
}

static void close_menu(bc_app *app) {
    app->menuRoom = -1;
    app->menuCount = 0;
}

static void layout(bc_app *app) {
    int W = app->screenW, H = app->screenH, i;
    app->itemCount = 0;
    if (app->mode == BC_MODE_PLAY && app->menuRoom >= 0) {
        layout_menu(app);
        if (app->focus >= app->itemCount) app->focus = app->itemCount ? app->itemCount - 1 : 0;
        return;
    }
    switch (app->mode) {
    case BC_MODE_PLAY: {
        int hh = header_h(app), tabW = (W - 36) / BC_TABS, top = hh + 3, bottom = footer_y(app) - 2;
        for (i = 0; i < BC_TABS; i++) add_item(app, 1 + i * tabW, 1, tabW - 2, hh - 2, BC_ITEM_TAB + i);
        add_item(app, W - 34, 1, 33, hh - 2, BC_ITEM_SPEED);
        if (app->tab == BC_TAB_SITE) {
            site_layout g = site_geometry(app);
            int acts[BC_ACTS], n = room_actions(&app->game, app->room, acts), cols = 6, rows = 2;
            int bw = (W - 4) / cols, bh = g.actH / rows;
            for (i = 0; i < BC_ROOMS; i++)
                add_item(app, g.mapX + BC_ROOM[i].x * g.tileW, g.mapY + BC_ROOM[i].y * g.tileH, g.tileW - 1, g.tileH - 1,
                         BC_ITEM_ROOM + i);
            for (i = 0; i < n; i++)
                add_item(app, 2 + (i % cols) * bw, g.actY + (i / cols) * bh, bw - 2, bh - 2, BC_ITEM_ACTION + acts[i]);
            add_item(app, 2 + (n % cols) * bw, g.actY + (n / cols) * bh, bw - 2, bh - 2, BC_ITEM_TOP);
            n++;
            add_item(app, 2 + (n % cols) * bw, g.actY + (n / cols) * bh, bw - 2, bh - 2, BC_ITEM_LOCKDOWN);
        } else if (app->tab == BC_TAB_ALERT) {
            threat t[BC_MAX_THREATS];
            int n = threats(&app->game, t), rh = alert_row_h(app), rows = (bottom - top - 12) / rh;
            for (i = 0; i < n && i < rows; i++) add_item(app, 2, top + 12 + i * rh, W - 4, rh - 2, BC_ITEM_THREAT + i);
        } else if (app->tab == BC_TAB_TESTS) {
            int rh = board_row_h(app), y = top + BC_BOARD * rh + 4, bh = big(app) ? 22 : 18;
            for (i = 0; i < BC_BOARD; i++) add_item(app, 2, top + i * rh, W - 4, rh - 2, BC_ITEM_BOARD + i);
            y = bottom - bh;
            add_item(app, 2, y, 40, bh, BC_ITEM_EARLIER);
            add_item(app, 90, y, 40, bh, BC_ITEM_LATER);
            add_item(app, W - 82, y, 80, bh, BC_ITEM_BOOK);
        } else if (app->tab == BC_TAB_PLAN) {
            int rh = (bottom - top) / BC_SCHEDULE;
            for (i = 0; i < BC_SCHEDULE; i++)
                if (app->game.sched[i].state == BC_SCH_PENDING || app->game.sched[i].state == BC_SCH_GATHER)
                    add_item(app, W - 40, top + i * rh + 1, 38, rh - 3, BC_ITEM_SCHED + i);
        } else if (app->tab == BC_TAB_STAFF) {
            int rh = big(app) ? 21 : 16;
            for (i = 0; i < BC_CREW; i++) add_item(app, W - 74, top + 10 + i * rh, 72, rh - 3, BC_ITEM_HIRE + i);
        } else if (app->tab == BC_TAB_LOG) {
            add_item(app, W - 30, top, 28, 24, BC_ITEM_LOG_UP);
            add_item(app, W - 30, bottom - 24, 28, 24, BC_ITEM_LOG_DOWN);
        }
        break;
    }
    case BC_MODE_TITLE: {
        int bw = W - 40, bh = big(app) ? 28 : 22, y = big(app) ? 70 : 52, gap = bh + 6;
        add_item(app, 20, y, bw, bh, BC_ITEM_NEW);
        if (app->haveSave) add_item(app, 20, y + gap, bw, bh, BC_ITEM_CONTINUE);
        add_item(app, 20, y + gap * 2, bw / 2 - 3, bh, BC_ITEM_HELP);
        add_item(app, 20 + bw / 2 + 3, y + gap * 2, bw / 2 - 3, bh, BC_ITEM_CREDITS);
        break;
    }
    case BC_MODE_PAUSE:
        add_item(app, W / 2 - 80, H / 2 - 10, 160, 26, BC_ITEM_RESUME);
        add_item(app, W / 2 - 80, H / 2 + 24, 160, 26, BC_ITEM_HELP);
        add_item(app, W / 2 - 80, H / 2 + 58, 160, 26, BC_ITEM_QUIT);
        break;
    case BC_MODE_REPORT:
        add_item(app, W / 2 - 70, H - 30, 140, 26, BC_ITEM_NEXTDAY);
        break;
    case BC_MODE_END: case BC_MODE_CREDITS: case BC_MODE_HELP:
        add_item(app, W / 2 - 50, H - 30, 100, 26, BC_ITEM_BACK);
        break;
    default:
        break;
    }
    if (app->focus >= app->itemCount) app->focus = app->itemCount ? app->itemCount - 1 : 0;
}

static int find_item(const bc_app *app, int id) {
    int i;
    for (i = 0; i < app->itemCount; i++)
        if (app->items[i].id == id) return i;
    return -1;
}

static void focus_id(bc_app *app, int id) {
    int i = find_item(app, id);
    if (i >= 0) app->focus = i;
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
    if (mode != BC_MODE_PLAY) close_menu(app);
    layout(app);
}

static void snapshot_rooms(bc_app *app) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) app->prevRoom[i] = app->game.unit[i].room;
}

static void write_save(bc_app *app) {
    memcpy(app->saved.magic, "BCD1", 4);
    app->saved.size = (uint32_t)sizeof(bc_state);
    app->saved.game = app->game;
    app->haveSave = app->game.status == BC_RUNNING || app->game.status == BC_DAY_OVER;
    app->saveDay = app->game.day;
    app->saveNeeded = 1;
}

const void *bc_app_save_data(const bc_app *app) { return &app->saved; }
int bc_app_save_size(void) { return (int)sizeof(((bc_app *)0)->saved); }

static uint32_t next_seed(bc_app *app) {
    app->seed = app->seed * 1664525u + 1013904223u;
    return app->seed ? app->seed : 1;
}

void bc_app_init(bc_app *app, int bottomW, int bottomH, const void *save, int saveSize, uint32_t seed) {
    memset(app, 0, sizeof *app);
    app->screenW = bottomW;
    app->screenH = bottomH;
    app->seed = seed ? seed : 1;
    if (save && saveSize == bc_app_save_size()) {
        memcpy(&app->saved, save, (size_t)saveSize);
        if (!memcmp(app->saved.magic, "BCD1", 4) && app->saved.size == sizeof(bc_state) &&
            (app->saved.game.status == BC_RUNNING || app->saved.game.status == BC_DAY_OVER)) {
            app->haveSave = 1;
            app->saveDay = app->saved.game.day;
        }
    }
    bc_init(&app->game, next_seed(app));
    snapshot_rooms(app);
    app->room = BC_R_CELL173;
    app->speed = 1;
    app->boardPick = -1;
    app->hoverRoom = -1;
    app->menuRoom = -1;
    app->pressRoom = -1;
    set_mode(app, BC_MODE_SPLASH);
}

static void start_play(bc_app *app) {
    snapshot_rooms(app);
    app->clockMs = 0;
    app->tab = BC_TAB_SITE;
    app->top = BC_TOP_MAP;
    app->speed = 1;
    app->boardPick = -1;
    app->lastEvent = app->game.eventNumber;
    app->eventMs = 0;
    app->logScroll = 0;
    if (app->game.status == BC_DAY_OVER) {
        set_mode(app, BC_MODE_REPORT);
        return;
    }
    set_mode(app, BC_MODE_PLAY);
    focus_id(app, BC_ITEM_ROOM + app->room);
}

static void note_cues(bc_app *app, int before) {
    int i;
    for (i = 0; i < app->game.eventCount; i++) {
        const bc_event *e = bc_event_at(&app->game, i);
        if (!e || e->number <= before) break;
        if (e->cue) {
            app->cue = e->cue;
            break;
        }
    }
}

static void order(bc_app *app, int o, int a, int b) {
    int before = app->game.eventNumber;
    if (bc_order(&app->game, o, a, b)) note_cues(app, before);
}

static int act_order(int act, int *type) {
    *type = 0;
    switch (act) {
    case BC_ACT_SEND_D: *type = BC_U_DCLASS; return BC_O_SEND;
    case BC_ACT_SEND_R: *type = BC_U_RESEARCHER; return BC_O_SEND;
    case BC_ACT_SEND_G: *type = BC_U_GUARD; return BC_O_SEND;
    case BC_ACT_SEND_MTF: *type = BC_U_MTF; return BC_O_SEND;
    case BC_ACT_RECALL: return BC_O_RECALL;
    case BC_ACT_DOOR: return BC_O_DOOR;
    case BC_ACT_TESLA: return BC_O_TESLA;
    case BC_ACT_DECON: return BC_O_DECON;
    case BC_ACT_CHECK: return BC_O_CHECK;
    case BC_ACT_BETA7: return BC_O_BETA7;
    case BC_ACT_NU7: return BC_O_NU7;
    case BC_ACT_ALPHA45: return BC_O_ALPHA45;
    default: return BC_O_FEMUR;
    }
}

static int act_ok(const bc_app *app, int act) {
    int type, o = act_order(act, &type);
    if (o == BC_O_SEND) return bc_order_ok(&app->game, o, type, app->room);
    return bc_order_ok(&app->game, o, app->room, 0);
}

static void run_act(bc_app *app, int act) {
    int type, o = act_order(act, &type);
    if (o == BC_O_SEND) order(app, o, type, app->room);
    else order(app, o, app->room, 0);
}

static int clamp_start(const bc_app *app, int t) {
    const bc_state *s = &app->game;
    if (t < s->tick) t = s->tick;
    if (t > s->dayLength - 1) t = s->dayLength - 1;
    return t;
}

/* What booking a board slot does now: files it with the O5 Council when that is still needed, else books it. */
static int board_order(const bc_state *s, int slot) {
    return bc_order_ok(s, BC_O_REQUEST, slot, 0) ? BC_O_REQUEST : BC_O_SCHEDULE;
}

static int board_ok(const bc_state *s, int slot, int start) {
    return slot >= 0 && (bc_order_ok(s, BC_O_REQUEST, slot, 0) || bc_order_ok(s, BC_O_SCHEDULE, slot, start));
}

/* The sign-off a board test still waits for (empty once it can be booked). */
static const char *approval_tag(const bc_state *s, int slot, char *out, int size, uint16_t *col) {
    const bc_board_item *b = &s->board[slot];
    int level = bc_test_approval(b->test);
    out[0] = 0;
    *col = C_MUTED;
    if (level < BC_APPROVE_O5 || b->used) return out;
    switch (b->o5) {
    case BC_O5_NONE: snprintf(out, size, level == BC_APPROVE_O5_ONLY ? "O5 ONLY" : "O5"); *col = level == BC_APPROVE_O5_ONLY ? C_RED : C_ORANGE; break;
    case BC_O5_PENDING: snprintf(out, size, "O5 %s", s->tick <= BC_O5_NOON ? "12:00" : "18:00"); *col = C_FOCUS; break;
    case BC_O5_GRANTED: snprintf(out, size, "OK %d-%d", b->votes, BC_O5_SEATS - b->votes); *col = C_GREEN; break;
    default: snprintf(out, size, "NO %d-%d", b->votes, BC_O5_SEATS - b->votes); *col = C_RED; break;
    }
    return out;
}

static void pick_board(bc_app *app, int slot) {
    if (app->boardPick != slot) app->startTick = app->game.tick + 1;
    app->boardPick = slot;
    app->startTick = clamp_start(app, app->startTick);
}

static void select_room(bc_app *app, int room) {
    if (room == app->room) return;
    app->room = room;
    app->cue = BC_CUE_CLICK;
}

static void go_title(bc_app *app) {
    bc_init(&app->game, next_seed(app));
    snapshot_rooms(app);
    set_mode(app, BC_MODE_TITLE);
}

static void activate(bc_app *app, int id);

void bc_app_open_menu(bc_app *app, int room) {
    if (app->mode != BC_MODE_PLAY || room < 0 || room >= BC_ROOMS) return;
    select_room(app, room);
    app->menuRoom = room;
    app->focus = 0;
    app->cue = BC_CUE_CLICK;
    layout(app);
    app->revision++;
}

static void menu_pick(bc_app *app, int entry) {
    int op = app->menuOp[entry], arg = op & 255;
    app->room = app->menuRoom;
    switch (op >> 8) {
    case MENU_ACT: run_act(app, arg); break;
    case MENU_BOOK:
        if (board_order(&app->game, arg) == BC_O_REQUEST) {
            order(app, BC_O_REQUEST, arg, 0);
        } else if (bc_order_ok(&app->game, BC_O_SCHEDULE, arg, clamp_start(app, app->game.tick + 1))) {
            order(app, BC_O_SCHEDULE, arg, clamp_start(app, app->game.tick + 1));
            if (app->boardPick == arg) app->boardPick = -1;
        }
        break;
    case MENU_CANCEL: order(app, BC_O_CANCEL, arg, 0); break;
    case MENU_RESPOND: order(app, BC_O_RESPOND, app->menuRoom, 0); break;
    case MENU_RECONTAIN: order(app, BC_O_RECONTAIN, arg, 0); break;
    case MENU_ARMORY: order(app, BC_O_ARMORY, 0, 0); break;
    case MENU_CCTV: app->top = BC_TOP_CCTV; app->cue = BC_CUE_CLICK; close_menu(app); break;
    default: app->cue = BC_CUE_CLICK; close_menu(app); break;
    }
    if (app->menuRoom < 0) {
        layout(app);
        focus_id(app, BC_ITEM_ROOM + app->room);
    }
}

static void activate(bc_app *app, int id) {
    bc_state *s = &app->game;
    if (id >= BC_ITEM_THREAT && id < BC_ITEM_THREAT + BC_MAX_THREATS) {
        threat t[BC_MAX_THREATS];
        int n = threats(s, t);
        if (id - BC_ITEM_THREAT < n) bc_app_open_menu(app, t[id - BC_ITEM_THREAT].room);
        return;
    }
    if (id >= BC_ITEM_MENU && id < BC_ITEM_MENU + BC_MENU_MAX) {
        if (app->menuRoom >= 0 && id - BC_ITEM_MENU < app->menuCount) menu_pick(app, id - BC_ITEM_MENU);
        return;
    }
    if (id >= BC_ITEM_ROOM && id < BC_ITEM_ROOM + BC_ROOMS) {
        if (app->room == id - BC_ITEM_ROOM) app->top = app->top == BC_TOP_MAP ? BC_TOP_CCTV : BC_TOP_MAP;
        select_room(app, id - BC_ITEM_ROOM);
    } else if (id >= BC_ITEM_TAB && id < BC_ITEM_TAB + BC_TABS) {
        app->tab = id - BC_ITEM_TAB;
        app->cue = BC_CUE_CLICK;
        layout(app);
        focus_id(app, id);
    } else if (id >= BC_ITEM_ACTION && id < BC_ITEM_ACTION + BC_ACTS) {
        run_act(app, id - BC_ITEM_ACTION);
    } else if (id >= BC_ITEM_BOARD && id < BC_ITEM_BOARD + BC_BOARD) {
        pick_board(app, id - BC_ITEM_BOARD);
    } else if (id >= BC_ITEM_SCHED && id < BC_ITEM_SCHED + BC_SCHEDULE) {
        order(app, BC_O_CANCEL, id - BC_ITEM_SCHED, 0);
    } else if (id >= BC_ITEM_HIRE && id < BC_ITEM_HIRE + BC_CREW) {
        order(app, BC_O_HIRE, id - BC_ITEM_HIRE, 0);
    } else {
        switch (id) {
        case BC_ITEM_SPEED: app->speed = (app->speed + 1) % 4; app->cue = BC_CUE_CLICK; break;
        case BC_ITEM_TOP: app->top = app->top == BC_TOP_MAP ? BC_TOP_CCTV : BC_TOP_MAP; app->cue = BC_CUE_CLICK; break;
        case BC_ITEM_LOCKDOWN: order(app, BC_O_LOCKDOWN, 0, 0); break;
        case BC_ITEM_EARLIER: app->startTick = clamp_start(app, app->startTick - 3); break;
        case BC_ITEM_LATER: app->startTick = clamp_start(app, app->startTick + 3); break;
        case BC_ITEM_BOOK:
            if (app->boardPick >= 0 && board_order(s, app->boardPick) == BC_O_REQUEST) {
                order(app, BC_O_REQUEST, app->boardPick, 0);
            } else if (app->boardPick >= 0) {
                order(app, BC_O_SCHEDULE, app->boardPick, clamp_start(app, app->startTick));
                if (s->board[app->boardPick].used) app->boardPick = -1;
            }
            break;
        case BC_ITEM_LOG_UP: if (app->logScroll > 0) app->logScroll--; break;
        case BC_ITEM_LOG_DOWN: app->logScroll++; break;
        case BC_ITEM_NEW:
            bc_init(&app->game, next_seed(app));
            app->room = BC_R_CELL173;
            write_save(app);
            start_play(app);
            break;
        case BC_ITEM_CONTINUE:
            app->game = app->saved.game;
            start_play(app);
            break;
        case BC_ITEM_HELP: app->backMode = app->mode; set_mode(app, BC_MODE_HELP); app->creditsScroll = 0; break;
        case BC_ITEM_CREDITS: app->backMode = app->mode; set_mode(app, BC_MODE_CREDITS); app->creditsScroll = 0; break;
        case BC_ITEM_RESUME: set_mode(app, BC_MODE_PLAY); break;
        case BC_ITEM_QUIT:
            write_save(app);
            go_title(app);
            break;
        case BC_ITEM_NEXTDAY:
            order(app, BC_O_NEXTDAY, 0, 0);
            write_save(app);
            start_play(app);
            break;
        case BC_ITEM_BACK:
            if ((app->mode == BC_MODE_HELP || app->mode == BC_MODE_CREDITS) && app->backMode == BC_MODE_PAUSE)
                set_mode(app, BC_MODE_PAUSE);
            else
                go_title(app);
            break;
        }
    }
}

static void conclude(bc_app *app) {
    bc_state *s = &app->game;
    if (s->status == BC_DAY_OVER) {
        write_save(app);
        set_mode(app, BC_MODE_REPORT);
    } else if (s->status == BC_WON || s->status == BC_LOST) {
        write_save(app); /* a finished campaign cannot be continued */
        set_mode(app, BC_MODE_END);
    }
}

static void advance_clock(bc_app *app, int elapsedMs) {
    bc_state *s = &app->game;
    int tickMs = TICK_MS[app->speed];
    app->frameMs += elapsedMs;
    while (app->frameMs >= 100) {
        app->frameMs -= 100;
        app->frame++;
    }
    if (!tickMs) return;
    app->clockMs += elapsedMs;
    while (app->clockMs >= tickMs && s->status == BC_RUNNING) {
        int before = s->eventNumber;
        app->clockMs -= tickMs;
        snapshot_rooms(app);
        bc_tick(s);
        note_cues(app, before);
    }
    if (app->clockMs >= tickMs) app->clockMs = 0;
}

/* Everything the 2D screens are drawn from, hashed: adapters redraw when it changes. */
static int screen_hash(const bc_app *app) {
    const int key[] = {app->mode, app->tab, app->top, app->speed, app->room, app->boardPick, app->startTick, app->focus,
                       app->frame, app->modeMs / 1000, app->game.tick, app->game.eventNumber, app->game.status,
                       app->creditsScroll, app->logScroll, app->itemCount, app->haveSave, app->game.day,
                       app->menuRoom, app->menuCount};
    uint32_t h = 2166136261u;
    unsigned i;
    for (i = 0; i < sizeof key / sizeof key[0]; i++) h = (h ^ (uint32_t)key[i]) * 16777619u;
    return (int)h;
}

void bc_app_update(bc_app *app, const bc_input *in, int elapsedMs) {
    unsigned down = in->down;
    int prevFocus = app->focus;
    if (elapsedMs > 250) elapsedMs = 250;
    if (elapsedMs < 0) elapsedMs = 0;
    app->modeMs += elapsedMs;
    app->eventMs += elapsedMs;
    layout(app);

    if (app->mode == BC_MODE_SPLASH) {
        app->frameMs += elapsedMs;
        while (app->frameMs >= 100) { app->frameMs -= 100; app->frame++; }
        if (app->modeMs > 2600 || down || in->touchDown) set_mode(app, BC_MODE_TITLE);
        app->revision = screen_hash(app);
        return;
    }
    if (app->mode == BC_MODE_PLAY && in->suspend) {
        set_mode(app, BC_MODE_PAUSE);
        app->revision = screen_hash(app);
        return;
    }

    /* Touch: activate once on the first frame of a press. A press held on a
       minimap room opens its orders menu instead (and undoes the tap's camera toggle). */
    if (in->touchDown) {
        int i, room = bc_app_bottom_room(app, in->tx, in->ty), top = app->top;
        for (i = 0; i < app->itemCount; i++) {
            const bc_item *it = &app->items[i];
            if (in->tx >= it->x && in->tx < it->x + it->w && in->ty >= it->y && in->ty < it->y + it->h) {
                app->focus = i;
                activate(app, it->id);
                layout(app);
                break;
            }
        }
        app->pressRoom = room;
        app->pressTop = top;
        app->pressMs = 0;
    } else if (app->pressRoom >= 0) {
        if (in->touching && bc_app_bottom_room(app, in->tx, in->ty) == app->pressRoom) {
            app->pressMs += elapsedMs;
            if (app->pressMs >= 450) {
                app->top = app->pressTop;
                bc_app_open_menu(app, app->pressRoom);
                app->pressRoom = -1;
            }
        } else {
            app->pressRoom = -1;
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
    /* Moving the cursor onto a room or a board entry selects it. */
    if (app->focus != prevFocus && app->mode == BC_MODE_PLAY && app->focus < app->itemCount) {
        int id = app->items[app->focus].id;
        if (id >= BC_ITEM_ROOM && id < BC_ITEM_ROOM + BC_ROOMS) select_room(app, id - BC_ITEM_ROOM);
        if (id >= BC_ITEM_BOARD && id < BC_ITEM_BOARD + BC_BOARD) pick_board(app, id - BC_ITEM_BOARD);
        layout(app);
    }

    switch (app->mode) {
    case BC_MODE_TITLE: {
        static const int attract[] = {BC_R_CELL173, BC_R_DCELLS, BC_R_HCZTESLA, BC_R_CELL049, BC_R_BARRACKS, BC_R_LAB008,
                                      BC_R_CELL106, BC_R_SECURITY};
        app->room = attract[(app->modeMs / 4000) % (int)(sizeof attract / sizeof attract[0])];
        app->frameMs += elapsedMs;
        while (app->frameMs >= 100) { app->frameMs -= 100; app->frame++; }
        if (down & BC_KEY_START) activate(app, app->haveSave ? BC_ITEM_CONTINUE : BC_ITEM_NEW);
        break;
    }
    case BC_MODE_PAUSE:
        if (down & (BC_KEY_START | BC_KEY_B)) set_mode(app, BC_MODE_PLAY);
        break;
    case BC_MODE_REPORT:
        app->frameMs += elapsedMs;
        while (app->frameMs >= 100) { app->frameMs -= 100; app->frame++; }
        if (down & BC_KEY_START) activate(app, BC_ITEM_NEXTDAY);
        break;
    case BC_MODE_END:
        if (down & (BC_KEY_START | BC_KEY_B)) activate(app, BC_ITEM_BACK);
        break;
    case BC_MODE_CREDITS: case BC_MODE_HELP:
        if (down & BC_KEY_B) activate(app, BC_ITEM_BACK);
        if (in->held & BC_KEY_DOWN) app->creditsScroll++;
        if ((in->held & BC_KEY_UP) && app->creditsScroll > 0) app->creditsScroll--;
        break;
    case BC_MODE_PLAY:
        if (down & BC_KEY_START) {
            set_mode(app, BC_MODE_PAUSE);
            break;
        }
        if (app->menuRoom >= 0) {
            if (down & (BC_KEY_B | BC_KEY_SELECT)) {
                close_menu(app);
                app->cue = BC_CUE_CLICK;
                layout(app);
                focus_id(app, BC_ITEM_ROOM + app->room);
            } else {
                layout(app); /* entries follow the game (staff counts, tests booked) */
            }
            advance_clock(app, elapsedMs);
            if (app->game.status != BC_RUNNING) conclude(app);
            break;
        }
        if (down & BC_KEY_SELECT) bc_app_open_menu(app, app->room);
        if (down & (BC_KEY_L | BC_KEY_R)) {
            app->tab = (app->tab + ((down & BC_KEY_R) ? 1 : BC_TABS - 1)) % BC_TABS;
            layout(app);
            focus_id(app, app->tab == BC_TAB_SITE ? BC_ITEM_ROOM + app->room : BC_ITEM_TAB + app->tab);
            app->cue = BC_CUE_CLICK;
        }
        if (down & BC_KEY_X) activate(app, BC_ITEM_TOP);
        if (down & BC_KEY_Y) activate(app, BC_ITEM_SPEED);
        if ((down & BC_KEY_B) && app->tab == BC_TAB_TESTS) app->boardPick = -1;
        advance_clock(app, elapsedMs);
        if (app->game.status != BC_RUNNING) conclude(app);
        break;
    }
    if (app->mode == BC_MODE_PLAY && app->game.eventNumber != app->lastEvent) {
        app->lastEvent = app->game.eventNumber;
        app->eventMs = 0;
    }
    app->revision = screen_hash(app);
}

int bc_app_take_cue(bc_app *app) {
    int cue = app->cue;
    app->cue = 0;
    return cue;
}

float bc_app_fraction(const bc_app *app) {
    int tickMs = TICK_MS[app->speed];
    if (app->mode != BC_MODE_PLAY || !tickMs) return app->mode == BC_MODE_PLAY ? .999f : 0;
    return app->clockMs / (float)tickMs;
}

int bc_app_top_view(const bc_app *app) {
    if (app->mode == BC_MODE_TITLE || app->mode == BC_MODE_SPLASH || app->mode == BC_MODE_CREDITS) return app->room;
    if ((app->mode == BC_MODE_PLAY || app->mode == BC_MODE_PAUSE || app->mode == BC_MODE_HELP) && app->top == BC_TOP_CCTV)
        return app->room;
    return -1;
}

void bc_app_hover(bc_app *app, int x, int y) {
    int i;
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        if (x >= it->x && x < it->x + it->w && y >= it->y && y < it->y + it->h) {
            if (app->focus != i) {
                app->focus = i;
                app->revision++;
            }
            return;
        }
    }
}

static void map_geometry(int W, int H, int *mapX, int *mapY, int *tileW, int *tileH);

void bc_app_top_touch(bc_app *app, int x, int y, int W, int H) {
    int mapX, mapY, tileW, tileH, i;
    switch (app->mode) {
    case BC_MODE_SPLASH: set_mode(app, BC_MODE_TITLE); break;
    case BC_MODE_TITLE: activate(app, app->haveSave ? BC_ITEM_CONTINUE : BC_ITEM_NEW); break;
    case BC_MODE_PAUSE: set_mode(app, BC_MODE_PLAY); break;
    case BC_MODE_REPORT: activate(app, BC_ITEM_NEXTDAY); break;
    case BC_MODE_PLAY:
        if (app->menuRoom >= 0) close_menu(app);
        if (app->top == BC_TOP_CCTV) {
            app->top = BC_TOP_MAP;
            app->cue = BC_CUE_CLICK;
            break;
        }
        map_geometry(W, H, &mapX, &mapY, &tileW, &tileH);
        for (i = 0; i < BC_ROOMS; i++) {
            int tx = mapX + BC_ROOM[i].x * tileW, ty = mapY + BC_ROOM[i].y * tileH;
            if (x >= tx && x < tx + tileW && y >= ty && y < ty + tileH) {
                if (app->room == i) app->top = BC_TOP_CCTV;
                select_room(app, i);
                app->cue = BC_CUE_CLICK;
                app->tab = BC_TAB_SITE;
                layout(app);
                focus_id(app, BC_ITEM_ROOM + i);
                break;
            }
        }
        break;
    default: break;
    }
    app->revision++;
}

int bc_app_bottom_room(const bc_app *app, int x, int y) {
    int i;
    if (app->mode != BC_MODE_PLAY || app->menuRoom >= 0) return -1;
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        if (it->id >= BC_ITEM_ROOM && it->id < BC_ITEM_ROOM + BC_ROOMS && x >= it->x && x < it->x + it->w && y >= it->y &&
            y < it->y + it->h)
            return it->id - BC_ITEM_ROOM;
    }
    return -1;
}

int bc_app_top_room(const bc_app *app, int x, int y, int W, int H) {
    int mapX, mapY, tileW, tileH, i;
    if (app->mode != BC_MODE_PLAY || app->top != BC_TOP_MAP) return -1;
    map_geometry(W, H, &mapX, &mapY, &tileW, &tileH);
    for (i = 0; i < BC_ROOMS; i++) {
        int tx = mapX + BC_ROOM[i].x * tileW, ty = mapY + BC_ROOM[i].y * tileH;
        if (x >= tx && x < tx + tileW && y >= ty && y < ty + tileH) return i;
    }
    return -1;
}

/* ------------------------------------------------------------------ drawing helpers */

static int text_shadow(bc_canvas *c, int x, int y, const char *text, uint16_t color, int scale) {
    bc_text(c, x + 1, y + 1, text, C_SHADOW, scale);
    return bc_text(c, x, y, text, color, scale);
}

static void text_center(bc_canvas *c, int cx, int y, const char *text, uint16_t color, int scale) {
    bc_text(c, cx - bc_text_width(text, scale) / 2, y, text, color, scale);
}

static void text_center_shadow(bc_canvas *c, int cx, int y, const char *text, uint16_t color, int scale) {
    text_shadow(c, cx - bc_text_width(text, scale) / 2, y, text, color, scale);
}

/* Draws text cut to a pixel width. */
static int text_fit(bc_canvas *c, int x, int y, int width, const char *text, uint16_t color) {
    char buf[96];
    int n = width / 6;
    if (n <= 0) return 0;
    if (n > 95) n = 95;
    strncpy(buf, text, (size_t)n);
    buf[n] = 0;
    return bc_text(c, x, y, buf, color, 1);
}

/* Clips text to a pixel width; the slice starts at a pixel offset (for tickers). */
static void text_clip(bc_canvas *c, int x, int y, int width, const char *text, uint16_t color, int offset) {
    bc_canvas sub = *c;
    int skip = offset / 6;
    if (skip > (int)strlen(text)) return;
    if (y < 0 || y + 7 > c->h || x < 0 || x + width > c->w) return;
    sub.px = c->px + y * c->stride + x;
    sub.w = width;
    sub.h = 7;
    bc_text(&sub, -(offset % 6), 0, text + skip, color, 1);
}

/* Word wrap into lines of at most cols characters. Returns the number of lines drawn. */
static int text_wrap(bc_canvas *c, int x, int y, int cols, int maxLines, const char *text, uint16_t color) {
    char line[64];
    int lines = 0;
    if (cols > 63) cols = 63;
    while (*text && lines < maxLines) {
        int len = (int)strlen(text), cut = len;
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

static void button(bc_canvas *c, const bc_item *it, uint16_t fill, uint16_t edge, int focused) {
    bc_fill(c, it->x, it->y, it->w, it->h, fill);
    bc_frame(c, it->x, it->y, it->w, it->h, edge, 1);
    if (focused) bc_frame(c, it->x - 1, it->y - 1, it->w + 2, it->h + 2, C_FOCUS, 1);
}

static void bar(bc_canvas *c, int x, int y, int w, int h, int pct, uint16_t color) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    bc_fill(c, x, y, w, h, BC_RGB(40, 48, 44));
    bc_fill(c, x, y, w * pct / 100, h, color);
}

static uint16_t integrity_color(int v) { return v < 30 ? C_RED : v < 55 ? C_ORANGE : C_GREEN; }

static void day_line(const bc_state *s, char *out, size_t size) {
    char clock[6];
    bc_clock(s->tick, clock);
    snprintf(out, size, "DAY %d/%d %s %s", s->day, BC_CAMPAIGN_DAYS, WEEKDAY[(s->day - 1) % 7], clock);
}

static void event_text(const bc_event *e, char *out, size_t size, int withDay) {
    char clock[6];
    bc_clock(e->tick, clock);
    if (withDay) snprintf(out, size, "D%d %s %s", e->day, clock, e->message);
    else snprintf(out, size, "%s %s", clock, e->message);
}

static uint16_t tone_color(int tone) {
    return tone == BC_TONE_ALERT ? C_ORANGE : tone == BC_TONE_OK ? C_GREEN : tone == BC_TONE_CI ? BC_RGB(255, 120, 190) : C_TEXT;
}

static void draw_ticker(bc_app *app, bc_canvas *c, int x, int y, int width) {
    const bc_event *e = bc_event_at(&app->game, 0);
    char text[96];
    int pixels, offset = 0, overflow;
    if (!e) return;
    event_text(e, text, sizeof text, 0);
    pixels = bc_text_width(text, 1);
    overflow = pixels - width;
    if (overflow > 0) {
        int t = app->eventMs - 1500;
        if (t > 0) offset = t * 30 / 1000;
        if (offset > overflow) offset = overflow;
    }
    text_clip(c, x, y, width, text, tone_color(e->tone), offset);
}

/* Units of a type in a room, split into counts. */
static void room_counts(const bc_state *s, int room, int counts[BC_UNIT_TYPES], int *rioters) {
    int i;
    memset(counts, 0, sizeof(int) * BC_UNIT_TYPES);
    *rioters = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (!u->alive || u->room != room || u->state == BC_ST_ARRIVING) continue;
        counts[u->type]++;
        if (u->type == BC_U_DCLASS && u->state == BC_ST_HOSTILE) (*rioters)++;
    }
}

static int sched_at(const bc_state *s, int room) {
    int i;
    for (i = 0; i < BC_SCHEDULE; i++)
        if ((s->sched[i].state == BC_SCH_GATHER || s->sched[i].state == BC_SCH_RUNNING) && s->sched[i].room == room) return i;
    return -1;
}

static int breach_here(const bc_state *s, int room) {
    int k;
    for (k = 0; k < BC_SCPS; k++)
        if (s->scp[k].state == BC_BREACHED && s->scp[k].room == room) return 1;
    return 0;
}

static const char *speed_label(int speed) {
    static const char *const label[4] = {"II", ">", ">>", ">>>"};
    return label[speed & 3];
}

/* ------------------------------------------------------------------ top screen: site map */

static uint16_t zone_color(int zone, int kind) {
    uint16_t base[BC_ZONES] = {BC_RGB(46, 60, 52), BC_RGB(66, 50, 42), BC_RGB(42, 52, 68)};
    uint16_t cell[BC_ZONES] = {BC_RGB(34, 44, 38), BC_RGB(50, 36, 30), BC_RGB(30, 38, 52)};
    return kind == BC_K_CELL ? cell[zone] : base[zone];
}

/* Where the site map's tiles are on a top screen of W x H pixels. */
static void map_geometry(int W, int H, int *mapX, int *mapY, int *tileW, int *tileH) {
    int large = W >= 320, hh = large ? 24 : 20, fh = large ? 26 : 22;
    *mapY = hh + 2;
    *tileW = (W - 4) / BC_MAP_W;
    *tileH = (H - hh - fh - 4) / BC_MAP_H;
    *mapX = (W - *tileW * BC_MAP_W) / 2;
}

static void draw_map(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = c->w, H = c->h, large = W >= 320, i, k;
    int hh = large ? 24 : 20, fh = large ? 26 : 22, mapX, mapY, tileW, tileH;
    int pitch = large ? 4 : 3, dot = large ? 3 : 2, cols, slots[BC_ROOMS];
    float t = bc_app_fraction(app);
    map_geometry(W, H, &mapX, &mapY, &tileW, &tileH);
    cols = (tileW - 4) / pitch;
    char buf[96];
    int blink = (app->frame / 4) % 2;

    bc_fill(c, 0, 0, W, H, C_BLACK);
    /* header */
    bc_fill(c, 0, 0, W, hh, C_PANEL);
    day_line(s, buf, sizeof buf);
    bc_text(c, 4, 2, buf, C_TEXT, 1);
    snprintf(buf, sizeof buf, "SPEED %s", app->mode == BC_MODE_PLAY ? speed_label(app->speed) : "II");
    bc_text(c, W - bc_text_width(buf, 1) - 4, 2, buf, app->speed ? C_GREEN : C_ORANGE, 1);
    snprintf(buf, sizeof buf, "$%dK  RP %d/%d  REP %d", s->funds, s->weekResearch, s->quota, s->reputation);
    bc_text(c, 4, hh - 9, buf, C_MUTED, 1);
    if (s->alert) { /* the site's alert level (it reacts by itself: lockdowns, held tests, MTF) */
        uint16_t col = s->alert == BC_ALERT_YELLOW ? BC_RGB(240, 220, 90) : s->alert == BC_ALERT_ORANGE ? C_ORANGE : blink ? C_RED : C_ORANGE;
        snprintf(buf, sizeof buf, "ALERT %s", BC_ALERT_NAME[s->alert]);
        bc_text(c, W - bc_text_width(buf, 1) - 4, hh - 9, buf, col, 1);
    } else if (!s->power) {
        bc_text(c, W - bc_text_width("POWER OUT", 1) - 4, hh - 9, "POWER OUT", C_RED, 1);
    }

    /* corridors */
    for (i = 0; i < BC_ROOMS; i++)
        for (k = 0; k < s->linkCount[i]; k++) {
            int j = s->links[i][k], ax, ay, bx, by;
            uint16_t col = BC_RGB(70, 82, 76);
            if (j < i) continue;
            ax = mapX + BC_ROOM[i].x * tileW + tileW / 2;
            ay = mapY + BC_ROOM[i].y * tileH + tileH / 2;
            bx = mapX + BC_ROOM[j].x * tileW + tileW / 2;
            by = mapY + BC_ROOM[j].y * tileH + tileH / 2;
            if ((BC_ROOM[i].kind == BC_K_CHECK && s->locked[i]) || (BC_ROOM[j].kind == BC_K_CHECK && s->locked[j])) col = C_ORANGE;
            if (BC_ROOM[i].zone != BC_ROOM[j].zone) col = (col == C_ORANGE) ? col : BC_RGB(110, 110, 80);
            if (ax == bx) bc_fill(c, ax - 1, ay < by ? ay : by, 3, (by > ay ? by - ay : ay - by), col);
            else bc_fill(c, ax < bx ? ax : bx, ay - 1, (bx > ax ? bx - ax : ax - bx), 3, col);
        }

    /* rooms */
    for (i = 0; i < BC_ROOMS; i++) {
        const bc_room_info *r = &BC_ROOM[i];
        int x = mapX + r->x * tileW + 1, y = mapY + r->y * tileH + 1, w = tileW - 3, h = tileH - 3, sc = r->scp;
        uint16_t fill = s->contaminated[i] ? C_HAZARD : zone_color(r->zone, r->kind), edge = BC_RGB(90, 104, 96);
        uint16_t codeColor = C_MUTED;
        int test = sched_at(s, i);
        if (!s->power) fill = BC_RGB(24, 26, 26);
        if (bc_hostiles_at(s, i) || breach_here(s, i)) {
            edge = blink ? C_RED : BC_RGB(150, 50, 40);
            if (breach_here(s, i)) fill = blink ? BC_RGB(90, 30, 26) : fill;
        } else if (test >= 0) {
            edge = s->sched[test].state == BC_SCH_RUNNING ? C_CYAN : BC_RGB(70, 130, 140);
        } else if (r->kind == BC_K_CHECK && s->locked[i]) {
            edge = C_ORANGE;
        }
        bc_fill(c, x, y, w, h, fill);
        bc_frame(c, x, y, w, h, edge, 1);
        if (sc >= 0) {
            const bc_scp *p = &s->scp[sc];
            codeColor = p->state == BC_CONTAINED ? integrity_color(p->integrity) : p->state == BC_TESTING ? C_CYAN : C_RED;
            if (p->state != BC_CONTAINED && p->state != BC_TESTING) codeColor = blink ? C_RED : C_DIM;
        }
        if (r->kind == BC_K_TESLA) codeColor = s->tesla[i] && s->power ? C_FOCUS : C_DIM;
        bc_text(c, x + 2, y + 2, ROOM_CODE[i], codeColor, 1);
        if (r->kind == BC_K_CHECK && s->locked[i]) bc_fill(c, x + w - 5, y + 2, 3, 4, C_ORANGE);
        if (s->fight[i]) { /* muzzle flashes */
            uint16_t f = (app->frame % 2) ? C_ORANGE : C_FOCUS;
            bc_fill(c, x + w - 6, y + h - 6, 2, 2, f);
            bc_fill(c, x + w - 3, y + h - 8, 2, 2, (app->frame % 2) ? C_FOCUS : C_ORANGE);
            bc_fill(c, x + w - 9, y + h - 9, 2, 2, f);
        }
        if (i == app->hoverRoom && i != app->room) bc_frame(c, x - 1, y - 1, w + 2, h + 2, C_TEXT, 1);
        if (i == app->room) {
            bc_frame(c, x - 1, y - 1, w + 2, h + 2, C_FOCUS, 1);
            if (blink) bc_frame(c, x - 2, y - 2, w + 4, h + 4, C_FOCUS, 1);
        }
        slots[i] = 0;
    }
    /* breached SCPs as labels where they are */
    for (k = 0; k < BC_SCPS; k++) {
        const bc_scp *p = &s->scp[k];
        int x, y;
        if (p->state != BC_BREACHED) continue;
        x = mapX + BC_ROOM[p->room].x * tileW + tileW - 21;
        y = mapY + BC_ROOM[p->room].y * tileH + tileH - 11;
        bc_fill(c, x, y, 19, 9, blink ? C_RED : BC_RGB(150, 40, 30));
        bc_text(c, x + 1, y + 1, BC_SCP[k].name + 4, C_BLACK, 1);
    }
    /* people: friendly first, hostiles on top */
    for (k = 0; k < 2; k++)
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            int hostile, room, from, slot, sx, sy, fx, fy, px, py;
            if (!u->alive || u->state == BC_ST_ARRIVING) continue;
            hostile = u->state == BC_ST_HOSTILE || u->type >= BC_U_CI;
            if (hostile != k) continue;
            room = u->room;
            from = app->prevRoom[i] < BC_ROOMS ? app->prevRoom[i] : room;
            slot = slots[room]++;
            if (slot >= cols * 2) continue;
            sx = mapX + BC_ROOM[room].x * tileW + 3 + (slot % cols) * pitch;
            sy = mapY + BC_ROOM[room].y * tileH + 11 + (slot / cols) * pitch;
            fx = mapX + BC_ROOM[from].x * tileW + 3 + (slot % cols) * pitch;
            fy = mapY + BC_ROOM[from].y * tileH + 11 + (slot / cols) * pitch;
            px = fx + (int)((sx - fx) * t);
            py = fy + (int)((sy - fy) * t);
            if (sy + dot > mapY + (BC_ROOM[room].y + 1) * tileH - 2) continue;
            bc_fill(c, px, py, dot, dot, UNIT_COLOR[u->type == BC_U_DCLASS && u->state == BC_ST_HOSTILE ? BC_U_CI : u->type]);
        }
    if (!s->power) text_center_shadow(c, W / 2, mapY + tileH * BC_MAP_H / 2 - 4, "POWER FAILURE", blink ? C_RED : C_ORANGE, large ? 2 : 1);

    /* footer: selected room and the newest event */
    {
        int counts[BC_UNIT_TYPES], rioters, y = H - fh + 2;
        const bc_room_info *r = &BC_ROOM[app->room];
        bc_fill(c, 0, H - fh, W, fh, C_PANEL);
        room_counts(s, app->room, counts, &rioters);
        snprintf(buf, sizeof buf, "%s  D%d R%d G%d M%d S%d%s", r->name, counts[0], counts[1], counts[2], counts[3], counts[4],
                 counts[BC_U_CI] + counts[BC_U_INSTANCE] + rioters ? "  HOSTILE" : "");
        bc_text(c, 4, y, buf, counts[BC_U_CI] + counts[BC_U_INSTANCE] + rioters ? C_ORANGE : C_GREEN, 1);
        draw_ticker(app, c, 4, y + 10, W - 8);
    }
}

/* ------------------------------------------------------------------ top screen: CCTV overlay */

static void noise(bc_canvas *c, int y0, int h, int frame, int heavy) {
    uint32_t r = 227u + (uint32_t)frame * 137u;
    int i, count = heavy ? c->w * h / 24 : c->w * h / 260;
    for (i = 0; i < count; i++) {
        int x, y, w;
        r = r * 1664525u + 1013904223u;
        x = (int)((r >> 8) % (uint32_t)c->w);
        r = r * 1664525u + 1013904223u;
        y = y0 + (int)((r >> 8) % (uint32_t)h);
        w = 1 + (int)((r >> 4) % 3u);
        bc_fill(c, x, y, w, 1, (r >> 20) & 1 ? BC_RGB(200, 210, 196) : BC_RGB(10, 14, 16));
    }
}

static void draw_cctv(bc_app *app, bc_canvas *c, int strips, int feedY, int feedH) {
    const bc_state *s = &app->game;
    int W = c->w, H = c->h, room = app->room, counts[BC_UNIT_TYPES], rioters, k;
    int (*put)(bc_canvas *, int, int, const char *, uint16_t, int) = strips ? bc_text : text_shadow;
    char buf[96], clock[6];
    bc_fill(c, 0, 0, W, H, 0);
    if (strips) {
        bc_fill(c, 0, 0, W, feedY, C_BLACK);
        bc_fill(c, 0, feedY + feedH, W, H - feedY - feedH, C_BLACK);
    }
    snprintf(buf, sizeof buf, "CAM %02d %s", room + 1, BC_ROOM[room].name);
    put(c, strips ? 4 : 8, strips ? 3 : 8, buf, C_TEXT, 1);
    bc_clock(s->tick, clock);
    put(c, W - bc_text_width(clock, 2) - (strips ? 4 : 8), strips ? 5 : 8, clock, C_TEXT, 2);
    snprintf(buf, sizeof buf, "DAY %d  %s ZONE", s->day, BC_ROOM[room].zone == BC_LCZ ? "LIGHT" : BC_ROOM[room].zone == BC_HCZ ? "HEAVY" : "ENTRANCE");
    put(c, strips ? 4 : 8, strips ? 13 : 18, buf, C_MUTED, 1);

    room_counts(s, room, counts, &rioters);
    {
        int y = strips ? feedY + feedH + 3 : H - 30, x = strips ? 4 : 8;
        snprintf(buf, sizeof buf, counts[BC_U_SPECIALIST] ? "D%d R%d G%d MTF%d CS%d" : "D%d R%d G%d MTF%d", counts[0], counts[1], counts[2],
                 counts[3], counts[BC_U_SPECIALIST]);
        put(c, x, y, buf, C_GREEN, 1);
        buf[0] = 0;
        if (counts[BC_U_CI]) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), " CI %d", counts[BC_U_CI]);
        if (counts[BC_U_INSTANCE]) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), " INFECTED %d", counts[BC_U_INSTANCE]);
        if (rioters) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), " RIOT %d", rioters);
        for (k = 0; k < BC_SCPS; k++)
            if (s->scp[k].room == room && s->scp[k].state == BC_BREACHED)
                snprintf(buf + strlen(buf), sizeof buf - strlen(buf), " %s!", BC_SCP[k].name);
        if (buf[0]) put(c, W - bc_text_width(buf, 1) - x, y, buf, C_RED, 1);
        if (strips) draw_ticker(app, c, x, y + 10, W - 8);
        else draw_ticker(app, c, x, H - 18, W - 16);
    }
    if (!s->power) {
        noise(c, feedY, feedH, app->frame, 1);
        text_center_shadow(c, W / 2, feedY + feedH / 2 - 4, "NO SIGNAL - POWER FAILURE", C_TEXT, 1);
        return;
    }
    noise(c, feedY, feedH, app->frame, 0);
    if ((app->frame / 5) % 2) {
        int ry = strips ? feedY + 6 : 30;
        bc_fill(c, W - (strips ? 30 : 34), ry, 5, 5, C_RED);
        bc_text(c, W - (strips ? 22 : 26), ry - 1, "REC", C_RED, 1);
    }
    k = strips ? feedY + 5 : 30;
    if (s->contaminated[room]) text_shadow(c, 8, k, "BIOHAZARD", C_RED, 1);
    if (BC_ROOM[room].kind == BC_K_CHECK && s->locked[room]) text_shadow(c, 8, k + 10, "CHECKPOINT SEALED", C_ORANGE, 1);
    if (BC_ROOM[room].kind == BC_K_TESLA) text_shadow(c, 8, k + 10, s->tesla[room] ? "TESLA ARMED" : "TESLA OFF", s->tesla[room] ? C_FOCUS : C_MUTED, 1);
    {   /* test readout */
        float progress;
        int phase, slot = bc_test_in_room(s, room, bc_app_fraction(app), &progress, &phase), x = 8, y = k + 22;
        if (strips) y = k + 12;
        if (slot >= 0) {
            const bc_sched *t = &s->sched[slot];
            const bc_test_info *info = &BC_TEST[t->test];
            int left = t->timer * BC_TICK_MINUTES;
            snprintf(buf, sizeof buf, "%s %s", info->maintenance ? "PROCEDURE" : "TEST", BC_SCP[info->scp].name);
            text_shadow(c, x, y, buf, C_CYAN, 1);
            text_shadow(c, x, y + 10, info->name, C_TEXT, 1);
            snprintf(buf, sizeof buf, "PHASE %d/4 %s", phase + 1, bc_test_phase_name(s, slot, phase));
            text_shadow(c, x, y + 20, buf, C_MUTED, 1);
            snprintf(buf, sizeof buf, "T-%02d:%02d", left / 60, left % 60);
            text_shadow(c, x, y + 30, buf, C_FOCUS, 1);
            if (info->scp == BC_S173 && phase == 2 && (app->frame / 3) % 2)
                text_shadow(c, x + 48, y + 30, "EYES ON SCP-173", C_RED, 1);
        } else {
            int i;
            for (i = 0; i < BC_SCHEDULE; i++)
                if (s->sched[i].state == BC_SCH_GATHER && s->sched[i].room == room) {
                    text_shadow(c, x, y, "PREPARING TEST", C_CYAN, 1);
                    text_shadow(c, x, y + 10, BC_TEST[s->sched[i].test].name, C_TEXT, 1);
                    text_shadow(c, x, y + 20, "Waiting for staff", C_MUTED, 1);
                    break;
                }
        }
    }
}

void bc_draw_top(bc_app *app, bc_canvas *c, int strips, int feedY, int feedH) {
    int W = c->w, H = c->h;
    if (bc_app_top_view(app) >= 0) {
        if (app->mode == BC_MODE_TITLE || app->mode == BC_MODE_SPLASH || app->mode == BC_MODE_CREDITS) {
            bc_fill(c, 0, 0, W, H, 0);
            if (strips) {
                bc_fill(c, 0, 0, W, feedY, C_BLACK);
                bc_fill(c, 0, feedY + feedH, W, H - feedY - feedH, C_BLACK);
            }
            noise(c, feedY, feedH, app->frame, 0);
            text_center_shadow(c, W / 2, feedY + feedH / 2 - 24, "BLACK CIRCUIT", C_TEXT, 3);
            text_center_shadow(c, W / 2, feedY + feedH / 2 + 2, "SITE DIRECTOR", C_ORANGE, 2);
            text_center_shadow(c, W / 2, strips ? H - 14 : H - 18,
                               app->mode == BC_MODE_SPLASH ? "SCP FOUNDATION / SITE-19 ANNEX" : "SECURE. CONTAIN. PROTECT.", C_GREEN, 1);
            text_center_shadow(c, W / 2, strips ? 8 : 10, BC_ROOM[app->room].name, C_MUTED, 1);
            return;
        }
        draw_cctv(app, c, strips, feedY, feedH);
    } else {
        draw_map(app, c);
    }
    if (app->mode == BC_MODE_PAUSE) text_center_shadow(c, W / 2, H / 2 - 7, "PAUSED", C_GREEN, 2);
    if (app->mode == BC_MODE_REPORT) { /* the day's incident reports, as the O5 will read them */
        const bc_state *s = &app->game;
        char buf[64];
        int i, y, rows = s->reportCount ? s->reportCount : 1, max = (H - 40) / 10, h;
        if (rows > max) rows = max;
        h = 32 + rows * 10;
        y = (H - h) / 2;
        bc_fill(c, 4, y, W - 8, h, C_BLACK);
        bc_frame(c, 4, y, W - 8, h, bc_report_bad(s) ? C_ORANGE : C_GREEN, 1);
        snprintf(buf, sizeof buf, "DAY %d: INCIDENT REPORTS", s->day);
        text_center(c, W / 2, y + 6, buf, C_GREEN, 1);
        y += 20;
        if (!s->reportCount) text_center(c, W / 2, y, "None filed. A quiet day.", C_MUTED, 1);
        for (i = 0; s->reportCount && i < rows; i++, y += 10) {
            int k = s->reportCount - rows + i; /* the latest, if they don't all fit */
            bc_report_line(s, k, W < 300, buf, sizeof buf);
            text_fit(c, 10, y, W - 20, buf, s->report[k].flaws ? C_ORANGE : C_TEXT);
        }
    }
    if (app->mode == BC_MODE_END) {
        const char *t = app->game.status == BC_WON ? "APPOINTMENT CONFIRMED" : "RELIEVED OF COMMAND";
        int w = bc_text_width(t, 1) + 20;
        bc_fill(c, W / 2 - w / 2, H / 2 - 12, w, 24, C_BLACK);
        bc_frame(c, W / 2 - w / 2, H / 2 - 12, w, 24, app->game.status == BC_WON ? C_GREEN : C_RED, 1);
        text_center(c, W / 2, H / 2 - 3, t, app->game.status == BC_WON ? C_GREEN : C_RED, 1);
    }
}

/* ------------------------------------------------------------------ bottom screen */

/* A send button's second line: how many are free, or the card the room's door needs. */
static void send_sub(const bc_state *s, int type, int room, char *sub, size_t size) {
    if (!bc_may_post(type, room)) snprintf(sub, size, "need L%d", bc_room_level(room));
    else snprintf(sub, size, "%d free", bc_count_free(s, type));
}

static void act_label(const bc_app *app, int act, const char **title, char *sub, size_t size) {
    const bc_state *s = &app->game;
    int room = app->room;
    sub[0] = 0;
    switch (act) {
    case BC_ACT_SEND_D: *title = "+D-CLS"; send_sub(s, BC_U_DCLASS, room, sub, size); break;
    case BC_ACT_SEND_R: *title = "+RSRCH"; send_sub(s, BC_U_RESEARCHER, room, sub, size); break;
    case BC_ACT_SEND_G: *title = "+GUARD"; send_sub(s, BC_U_GUARD, room, sub, size); break;
    case BC_ACT_SEND_MTF: *title = "+MTF"; send_sub(s, BC_U_MTF, room, sub, size); break;
    case BC_ACT_RECALL: *title = "RECALL"; snprintf(sub, size, "staff"); break;
    case BC_ACT_CHECK: *title = "CHECK"; snprintf(sub, size, "$%d", BC_COST_CHECK); break;
    case BC_ACT_DOOR: *title = s->locked[room] ? "UNLOCK" : "LOCK"; snprintf(sub, size, "%s", s->locked[room] ? "sealed" : "open"); break;
    case BC_ACT_TESLA: *title = "TESLA"; snprintf(sub, size, "%s", s->tesla[room] ? "armed" : "off"); break;
    case BC_ACT_DECON: /* incineration: it kills whoever is still in the room */
        *title = "BURN";
        if (bc_burn_toll(s, room)) snprintf(sub, size, "kills %d", bc_burn_toll(s, room));
        else snprintf(sub, size, "$%d", BC_COST_DECON);
        break;
    case BC_ACT_BETA7:
    case BC_ACT_NU7:
    case BC_ACT_ALPHA45: { /* task forces: one call a day each */
        int f = act == BC_ACT_BETA7 ? BC_FORCE_BETA7 : act == BC_ACT_NU7 ? BC_FORCE_NU7 : BC_FORCE_ALPHA45;
        *title = act == BC_ACT_BETA7 ? "BETA-7" : act == BC_ACT_NU7 ? "NU-7" : "ALPHA45";
        snprintf(sub, size, "%s", bc_force(s, f) ? "on site" : !s->forceCalls[f] ? "used" : act == BC_ACT_BETA7 ? "$150"
                                  : act == BC_ACT_NU7 ? "$500" : "$180");
        break;
    }
    default: /* SCP-106 Recall Protocol */
        *title = "LURE";
        snprintf(sub, size, "%s", s->recall == BC_RECALL_GATHER ? "on way" : s->recall == BC_RECALL_LURE ? "on PA"
                                  : s->recall == BC_RECALL_SEAL ? "sealing" : s->tick < s->femurReady ? "wait" : "106");
        break;
    }
}

static void upkeep_text(int days, char *out, size_t size) {
    if (days < 0) snprintf(out, size, "UPKEEP LATE %d day%s", -days, days == -1 ? "" : "s");
    else if (days == 0) snprintf(out, size, "UPKEEP DUE TODAY");
    else snprintf(out, size, "Upkeep due in %d day%s", days, days == 1 ? "" : "s");
}

static void draw_site(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    site_layout g = site_geometry(app);
    const bc_room_info *r = &BC_ROOM[app->room];
    int i, x = g.infoX, y = g.mapY, cols = (app->screenW - x - 2) / 6, counts[BC_UNIT_TYPES], rioters, k;
    int blink = (app->frame / 4) % 2;
    char buf[64];

    /* minimap */
    bc_fill(c, g.mapX - 1, g.mapY - 1, g.mapW + 1, g.mapH + 1, C_BLACK);
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        int room;
        uint16_t fill;
        if (it->id < BC_ITEM_ROOM || it->id >= BC_ITEM_ROOM + BC_ROOMS) continue;
        room = it->id - BC_ITEM_ROOM;
        fill = s->contaminated[room] ? C_HAZARD : zone_color(BC_ROOM[room].zone, BC_ROOM[room].kind);
        if ((bc_hostiles_at(s, room) || breach_here(s, room)) && blink) fill = BC_RGB(150, 40, 30);
        bc_fill(c, it->x, it->y, it->w, it->h, fill);
        if (BC_ROOM[room].scp >= 0) bc_fill(c, it->x + 1, it->y + 1, 2, 2, integrity_color(s->scp[BC_ROOM[room].scp].integrity));
        if (bc_humans_at(s, room)) bc_fill(c, it->x + it->w - 3, it->y + it->h - 3, 2, 2, C_TEXT);
        if (s->fight[room]) bc_fill(c, it->x + it->w / 2 - 1, it->y + it->h / 2 - 1, 3, 3, blink ? C_ORANGE : C_FOCUS);
        if (room == app->room) bc_frame(c, it->x - 1, it->y - 1, it->w + 2, it->h + 2, C_FOCUS, 1);
        else if (i == app->focus) bc_frame(c, it->x, it->y, it->w, it->h, C_FOCUS, 1);
    }

    /* room details */
    text_fit(c, x, y, cols * 6 - 15, r->name, C_GREEN);
    if (bc_room_level(app->room)) { /* the door's keycard level */
        snprintf(buf, sizeof buf, "L%d", bc_room_level(app->room));
        bc_text(c, x + cols * 6 - 13, y, buf, bc_room_level(app->room) >= 3 ? C_ORANGE : C_MUTED, 1);
    }
    y += 9;
    text_fit(c, x, y, cols * 6, ZONE_NAME[r->zone], C_MUTED);
    y += 10;
    room_counts(s, app->room, counts, &rioters);
    snprintf(buf, sizeof buf, "D%d R%d G%d M%d S%d", counts[0], counts[1], counts[2], counts[3], counts[4]);
    text_fit(c, x, y, cols * 6, buf, C_TEXT);
    y += 9;
    if (counts[BC_U_CI] + counts[BC_U_INSTANCE] + rioters) {
        snprintf(buf, sizeof buf, "HOSTILE CI%d INF%d RIOT%d", counts[BC_U_CI], counts[BC_U_INSTANCE], rioters);
        text_fit(c, x, y, cols * 6, buf, C_RED);
        y += 9;
    }
    for (k = 0; k < BC_SCPS; k++)
        if (s->scp[k].state == BC_BREACHED && s->scp[k].room == app->room) {
            snprintf(buf, sizeof buf, bc_scp_down(s, k) ? "%s DOWN: CARRY IT" : "%s LOOSE HERE", BC_SCP[k].name);
            text_fit(c, x, y, cols * 6, buf, blink ? C_RED : C_ORANGE);
            y += 9;
        }
    if ((k = room_breach(s, app->room)) >= 0) {
        y += 9 * text_wrap(c, x, y, cols, 2, bc_recontain_hint(k), C_ORANGE);
        if (y < g.mapY + g.mapH - 8) { text_fit(c, x, y, cols * 6, "Hold room / SELECT: orders", C_MUTED); y += 9; }
    }
    if (r->scp >= 0) {
        const bc_scp *p = &s->scp[r->scp];
        static const char *const state[4] = {"CONTAINED", "BREACHED", "TESTING", "MISSING"};
        snprintf(buf, sizeof buf, "%s %s", BC_SCP[r->scp].name, state[p->state & 3]);
        text_fit(c, x, y, cols * 6, buf, p->state == BC_CONTAINED ? C_TEXT : C_RED);
        y += 9;
        snprintf(buf, sizeof buf, "INTEGRITY %d%%", p->integrity);
        text_fit(c, x, y, cols * 6, buf, integrity_color(p->integrity));
        y += 8;
        bar(c, x, y, cols * 6 - 4, 3, p->integrity, integrity_color(p->integrity));
        y += 5;
        if (bc_upkeep_job(r->scp) >= 0 && p->state == BC_CONTAINED) {
            int days = bc_upkeep_days(s, r->scp);
            upkeep_text(days, buf, sizeof buf);
            text_fit(c, x, y, cols * 6, buf, days < 0 ? C_RED : days == 0 ? C_ORANGE : C_MUTED);
            y += 9;
        }
    }
    if (s->contaminated[app->room]) { text_fit(c, x, y, cols * 6, "CONTAMINATED: SCP-008", C_RED); y += 9; }
    if (app->room == BC_R_MEDBAY && bc_class_e(s, -1)) {
        int iso = bc_isolated(s), here = bc_class_e(s, BC_R_MEDBAY) - iso, beds = here < BC_MEDBAY_BEDS ? here : BC_MEDBAY_BEDS;
        if (bc_class_e(s, -1) > iso) {
            snprintf(buf, sizeof buf, "QUARANTINE %d/%d beds", beds, BC_MEDBAY_BEDS);
            text_fit(c, x, y, cols * 6, buf, C_ORANGE);
            y += 9;
        }
        if (bc_class_e(s, -1) - iso > beds) {
            snprintf(buf, sizeof buf, "+%d Class E waiting", bc_class_e(s, -1) - iso - beds);
            text_fit(c, x, y, cols * 6, buf, C_MUTED);
            y += 9;
        }
        if (iso) {
            snprintf(buf, sizeof buf, "ISOLATION %d: SCP-008", iso);
            text_fit(c, x, y, cols * 6, buf, C_RED);
            y += 9;
        }
    } else if (app->room != BC_R_MEDBAY && bc_class_e(s, app->room)) {
        snprintf(buf, sizeof buf, "CLASS E %d: to Medical", bc_class_e(s, app->room));
        text_fit(c, x, y, cols * 6, buf, C_ORANGE);
        y += 9;
    }
    if (r->kind == BC_K_CHECK) {
        text_fit(c, x, y, cols * 6, s->locked[app->room] == BC_LOCK_ALERT ? "Checkpoint LOCKDOWN (cards)" : s->locked[app->room] == BC_LOCK_079 ? "Checkpoint held by SCP-079"
                 : s->locked[app->room] ? "Checkpoint SEALED" : "Checkpoint open",
                 s->locked[app->room] ? C_ORANGE : C_MUTED);
        y += 9;
    }
    if (r->kind == BC_K_TESLA) { text_fit(c, x, y, cols * 6, s->tesla[app->room] ? "Tesla gate ARMED" : "Tesla gate off", s->tesla[app->room] ? C_FOCUS : C_MUTED); y += 9; }
    k = sched_at(s, app->room);
    if (k >= 0 && y < g.mapY + g.mapH - 8) {
        snprintf(buf, sizeof buf, "%s %s", s->sched[k].state == BC_SCH_RUNNING ? "TEST:" : "GATHER:", BC_TEST[s->sched[k].test].name);
        text_fit(c, x, y, cols * 6, buf, C_CYAN);
        y += 9;
    }
    if (y < g.mapY + g.mapH - 8 && r->kind == BC_K_POWER && !s->power) text_fit(c, x, y, cols * 6, "Send a researcher!", C_ORANGE);
    else if (y < g.mapY + g.mapH - 8 && app->room == BC_R_SERVERS && s->scp[BC_S079].state == BC_BREACHED)
        text_fit(c, x, y, cols * 6, "Send a researcher!", C_ORANGE);

    /* actions */
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        const char *title = "";
        char sub[24];
        int enabled = 1;
        uint16_t edge = C_EDGE;
        if (it->id >= BC_ITEM_ACTION && it->id < BC_ITEM_ACTION + BC_ACTS) {
            act_label(app, it->id - BC_ITEM_ACTION, &title, sub, sizeof sub);
            enabled = act_ok(app, it->id - BC_ITEM_ACTION);
        } else if (it->id == BC_ITEM_TOP) {
            title = app->top == BC_TOP_MAP ? "CCTV" : "MAP";
            snprintf(sub, sizeof sub, "X");
        } else if (it->id == BC_ITEM_LOCKDOWN) {
            int on = s->locked[BC_R_CHECKEZ] || s->locked[BC_R_CHECKLCZ];
            title = on ? "LIFT" : "LOCKDN";
            snprintf(sub, sizeof sub, "site");
            edge = on ? C_ORANGE : C_EDGE;
        } else {
            continue;
        }
        button(c, it, C_BUTTON, enabled ? edge : C_DIM, i == app->focus);
        text_center(c, it->x + it->w / 2, it->y + it->h / 2 - 8, title, enabled ? C_TEXT : C_DIM, 1);
        text_center(c, it->x + it->w / 2, it->y + it->h / 2 + 2, sub, enabled ? C_MUTED : C_DIM, 1);
    }
}

static void need_text(const bc_test_info *t, char *out, size_t size) {
    static const char *const tag[BC_CREW] = {"D", "R", "G", "M", "S"};
    int k;
    out[0] = 0;
    for (k = 0; k < BC_CREW; k++)
        if (t->need[k]) snprintf(out + strlen(out), size - strlen(out), "%s%d ", tag[k], t->need[k]);
}

static void draw_tests(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = app->screenW, i, k;
    char buf[96], need[24];
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        if (it->id >= BC_ITEM_BOARD && it->id < BC_ITEM_BOARD + BC_BOARD) {
            int slot = it->id - BC_ITEM_BOARD;
            const bc_board_item *b = &s->board[slot];
            const bc_test_info *t = &BC_TEST[b->test];
            int picked = slot == app->boardPick, blocked = s->scp[t->scp].state != BC_CONTAINED;
            int days = t->maintenance ? bc_upkeep_days(s, t->scp) : 99;
            uint16_t col = b->used ? C_DIM : !t->maintenance ? C_TEXT : days < 0 ? C_RED : days == 0 ? C_ORANGE : C_CYAN;
            button(c, it, picked ? C_SELECT : C_BUTTON, picked ? C_GREEN : C_EDGE, i == app->focus);
            if (t->maintenance)
                snprintf(buf, sizeof buf, "%s %s: %s", BC_SCP[t->scp].name + 4, days < 0 ? "LATE" : days == 0 ? "DUE" : "UPKEEP", t->name);
            else
                snprintf(buf, sizeof buf, "%s %s", BC_SCP[t->scp].name + 4, t->name);
            {
                char tag[16];
                uint16_t tagCol;
                int tw = bc_text_width(approval_tag(s, slot, tag, sizeof tag, &tagCol), 1);
                if (tw) bc_text(c, it->x + it->w - tw - 3, it->y + 2, tag, tagCol, 1);
                text_fit(c, it->x + 3, it->y + 2, it->w - 6 - (tw ? tw + 4 : 0), buf, col);
            }
            if (b->used) snprintf(buf, sizeof buf, "booked");
            else if (blocked) snprintf(buf, sizeof buf, "%s not contained", BC_SCP[t->scp].name);
            else {
                need_text(t, need, sizeof need);
                if (t->maintenance)
                    snprintf(buf, sizeof buf, "%s%dm risk %d%% +%d integrity", need, t->ticks * 10, t->risk, t->integrity);
                else
                    snprintf(buf, sizeof buf, "%s%dm risk %d%% +%dRP $%dK", need, t->ticks * 10, t->risk, t->research, t->funds);
            }
            text_fit(c, it->x + 3, it->y + (big(app) ? 12 : 10), it->w - 6, buf, b->used ? C_DIM : blocked ? C_RED : C_MUTED);
        } else if (it->id == BC_ITEM_EARLIER || it->id == BC_ITEM_LATER || it->id == BC_ITEM_BOOK) {
            int ok = board_ok(s, app->boardPick, clamp_start(app, app->startTick)), o5 = app->boardPick >= 0 ? s->board[app->boardPick].o5 : 0;
            int ask = app->boardPick >= 0 && bc_test_approval(s->board[app->boardPick].test) >= BC_APPROVE_O5;
            const char *label = it->id == BC_ITEM_EARLIER ? "<" : it->id == BC_ITEM_LATER ? ">"
                              : !ask || o5 == BC_O5_GRANTED ? "BOOK" : o5 == BC_O5_NONE ? "ASK O5" : o5 == BC_O5_PENDING ? "AT O5" : "DENIED";
            button(c, it, it->id == BC_ITEM_BOOK && ok ? BC_RGB(46, 74, 52) : C_BUTTON, it->id == BC_ITEM_BOOK && !ok ? C_DIM : C_EDGE,
                   i == app->focus);
            text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, label, it->id == BC_ITEM_BOOK && !ok ? C_DIM : C_TEXT, 1);
            if (it->id == BC_ITEM_EARLIER) {
                char clock[6];
                bc_clock(clamp_start(app, app->startTick), clock);
                text_center(c, it->x + it->w + 24, it->y + (it->h - 7) / 2, clock, app->boardPick >= 0 ? C_FOCUS : C_DIM, 1);
            }
        }
    }
    {
        int y = app->items[find_item(app, BC_ITEM_EARLIER)].y - 10;
        const bc_test_info *t = app->boardPick >= 0 ? &BC_TEST[s->board[app->boardPick].test] : 0;
        static const char *const tag[BC_CREW] = {"D", "R", "G", "M", "S"};
        int x = 3;
        x += bc_text(c, x, y, t ? "FREE " : "Pick a task, set a start time. ", C_MUTED, 1);
        if (t) {
            for (k = 0; k < BC_CREW; k++) {
                int f = bc_count_free(s, k);
                snprintf(buf, sizeof buf, "%s%d ", tag[k], f);
                x += bc_text(c, x, y, buf, f < t->need[k] ? C_RED : C_GREEN, 1);
            }
            snprintf(buf, sizeof buf, "in %s", BC_ROOM[bc_test_room(s->board[app->boardPick].test)].name);
            text_fit(c, x, y, W - x - 2, buf, C_MUTED);
        }
    }
}

static void draw_plan(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = app->screenW, top = header_h(app) + 3, rh = (footer_y(app) - 2 - top) / BC_SCHEDULE, i, k, any = 0;
    char buf[96], clock[6];
    for (i = 0; i < BC_SCHEDULE; i++) {
        const bc_sched *t = &s->sched[i];
        const bc_test_info *info = &BC_TEST[t->test];
        int y = top + i * rh, j;
        if (t->state == BC_SCH_EMPTY) continue;
        any = 1;
        bc_fill(c, 2, y, W - 4, rh - 2, C_PANEL);
        bc_clock(t->start, clock);
        snprintf(buf, sizeof buf, "%s %s %s", clock, BC_SCP[info->scp].name + 4, info->name);
        text_fit(c, 5, y + 1, W - 50, buf, info->maintenance ? C_CYAN : C_TEXT);
        if (t->state == BC_SCH_PENDING) snprintf(buf, sizeof buf, "pending  %s", BC_ROOM[t->room].name);
        else if (t->state == BC_SCH_RUNNING) snprintf(buf, sizeof buf, "RUNNING  %d min left  %s", t->timer * 10, BC_ROOM[t->room].name);
        else {
            int here = 0, need = 0;
            for (k = 0; k < BC_CREW; k++) need += info->need[k];
            for (j = 0; j < BC_MAX_UNITS; j++) {
                const bc_unit *u = &s->unit[j];
                if (u->alive && u->task == i && u->state == BC_ST_TASK && u->room == t->room) here++;
            }
            snprintf(buf, sizeof buf, "GATHERING %d/%d  %s", here, need, BC_ROOM[t->room].name);
        }
        if (rh >= 18) text_fit(c, 5, y + 10, W - 50, buf, t->state == BC_SCH_RUNNING ? C_GREEN : t->state == BC_SCH_GATHER ? C_ORANGE : C_MUTED);
    }
    if (!any) {
        text_center(c, W / 2, top + 30, "No tests scheduled today.", C_MUTED, 1);
        text_center(c, W / 2, top + 42, "Book them on the TESTS tab.", C_MUTED, 1);
    }
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        if (it->id < BC_ITEM_SCHED || it->id >= BC_ITEM_SCHED + BC_SCHEDULE) continue;
        button(c, it, BC_RGB(60, 34, 30), C_RED, i == app->focus);
        text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, "STOP", C_TEXT, 1);
    }
}

static void draw_staff(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = app->screenW, top = header_h(app) + 3, rh = big(app) ? 21 : 16, i, k, y, payroll = 0;
    static const char *const names[BC_CREW] = {"D-Class", "Researchers", "Guards", "MTF E-11", "Specialists"};
    static const int pay[BC_CREW] = {2, 8, 6, 12, 10};
    char buf[64];
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].type < BC_CREW) payroll += pay[s->unit[i].type];
    snprintf(buf, sizeof buf, "FUNDS $%dK   PAYROLL $%dK/day", s->funds, payroll);
    bc_text(c, 3, top, buf, C_TEXT, 1);
    for (k = 0; k < BC_CREW; k++) {
        const bc_item *it = &app->items[find_item(app, BC_ITEM_HIRE + k)];
        int ok = bc_order_ok(s, BC_O_HIRE, k, 0);
        y = it->y;
        bc_fill(c, 2, y, W - 78, rh - 3, C_PANEL);
        bc_fill(c, 4, y + 3, 4, 4, UNIT_COLOR[k]);
        bc_text(c, 11, y + 1, names[k], C_TEXT, 1);
        /* L: the keycard each carries (D-Class none) */
        if (k == 3 && rh >= 20) snprintf(buf, sizeof buf, "L%d %d (%d) %d/%d calls", bc_clearance(k), bc_count(s, k, -1), bc_count_free(s, k), s->mtfCalls, BC_MTF_CALLS);
        else if (k == 3) snprintf(buf, sizeof buf, "L%d %d (%d) %d call%s", bc_clearance(k), bc_count(s, k, -1), bc_count_free(s, k), s->mtfCalls, s->mtfCalls == 1 ? "" : "s");
        else snprintf(buf, sizeof buf, "L%d %d (%d free)", bc_clearance(k), bc_count(s, k, -1), bc_count_free(s, k));
        if (rh >= 20) bc_text(c, 11, y + 9, buf, C_MUTED, 1);
        else text_fit(c, 80, y + 1, W - 80 - 78, buf, C_MUTED);
        button(c, it, ok ? C_BUTTON : C_BG, ok ? C_EDGE : C_DIM, app->items[app->focus].id == BC_ITEM_HIRE + k);
        if (k == 3 && !s->mtfCalls) snprintf(buf, sizeof buf, "NONE TODAY");
        else snprintf(buf, sizeof buf, "%s $%d", k == 0 ? "HIRE 4" : k == 3 ? "CALL 4" : "HIRE", bc_order_cost(s, BC_O_HIRE, k));
        text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, buf, ok ? C_TEXT : C_DIM, 1);
    }
    y = top + 12 + BC_CREW * rh;
    bc_text(c, 3, y, "CONTAINMENT  (! upkeep due, !! late)", C_GREEN, 1);
    y += 9;
    for (k = 0; k < BC_SCPS; k++) {
        const bc_scp *p = &s->scp[k];
        int x = 3 + (k % 3) * (W / 3), yy = y + (k / 3) * 10, days = bc_upkeep_days(s, k);
        uint16_t col = p->state == BC_CONTAINED ? integrity_color(p->integrity) : p->state == BC_TESTING ? C_CYAN : C_RED;
        if (p->state == BC_CONTAINED) snprintf(buf, sizeof buf, "%s %d%%%s", BC_SCP[k].name + 4, p->integrity, days < 0 ? "!!" : days == 0 ? "!" : "");
        else snprintf(buf, sizeof buf, "%s %s", BC_SCP[k].name + 4, p->state == BC_BREACHED ? "LOOSE" : p->state == BC_TESTING ? "TEST" : "GONE");
        bc_text(c, x, yy, buf, col, 1);
    }
    y += 32;
    snprintf(buf, sizeof buf, "RESEARCH %d/%d  O5 review day %d", s->weekResearch, s->quota, ((s->day - 1) / 7 + 1) * 7);
    if (y + 7 < footer_y(app)) text_fit(c, 3, y, W - 6, buf, s->weekResearch >= s->quota ? C_GREEN : C_ORANGE);
    y += 9;
    if (bc_class_e(s, -1)) snprintf(buf, sizeof buf, "REP %d  DEATHS %d  BREACHES %d  CLASS E %d", s->reputation, s->totalDeaths, s->totalBreaches, bc_class_e(s, -1));
    else snprintf(buf, sizeof buf, "REPUTATION %d  DEATHS %d  BREACHES %d", s->reputation, s->totalDeaths, s->totalBreaches);
    if (y + 7 < footer_y(app)) text_fit(c, 3, y, W - 6, buf, s->reputation < 25 ? C_RED : C_MUTED);
}

static void draw_alert(bc_app *app, bc_canvas *c) {
    threat t[BC_MAX_THREATS];
    int n = threats(&app->game, t), i, top = header_h(app) + 3, shown = 0;
    const bc_state *s = &app->game;
    char buf[48];
    if (s->alert)
        snprintf(buf, sizeof buf, n ? "ALERT %s: %d active - tap for orders" : "ALERT %s: standing down",
                 BC_ALERT_NAME[s->alert], n);
    else
        snprintf(buf, sizeof buf, n ? "%d ACTIVE - tap one for its orders" : "ALL CLEAR", n);
    bc_text(c, 4, top, buf, s->alert >= BC_ALERT_RED ? C_RED : n || s->alert ? C_ORANGE : C_GREEN, 1);
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        int k = it->id - BC_ITEM_THREAT;
        uint16_t col;
        if (k < 0 || k >= n) continue;
        col = t[k].severity == 2 ? C_RED : C_ORANGE;
        button(c, it, C_BUTTON, i == app->focus ? C_FOCUS : C_EDGE, i == app->focus);
        bc_fill(c, it->x + 1, it->y + 1, 4, it->h - 2, t[k].severity == 2 && (app->frame / 4) % 2 ? C_TEXT : col);
        text_fit(c, it->x + 9, it->y + (it->h - 7) / 2, it->w - 14, t[k].text, t[k].severity == 2 ? C_TEXT : C_MUTED);
        shown++;
    }
    if (shown < n) {
        snprintf(buf, sizeof buf, "+%d more", n - shown);
        bc_text(c, 4, footer_y(app) - 10, buf, C_MUTED, 1);
    }
    if (!n) {
        if (s->alert) text_fit(c, 4, top + 34, app->screenW - 8, s->alertWhy, C_MUTED);
        bc_text(c, 4, top + 14, "No breaches, raids, riots or", C_MUTED, 1);
        bc_text(c, 4, top + 24, "failing containment.", C_MUTED, 1);
    }
}

static void draw_log(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = app->screenW, top = header_h(app) + 3, bottom = footer_y(app) - 2, y = top, i;
    char buf[96];
    if (app->logScroll > s->eventCount - 1) app->logScroll = s->eventCount > 0 ? s->eventCount - 1 : 0;
    for (i = app->logScroll; y + 8 < bottom; i++) {
        const bc_event *e = bc_event_at(s, i);
        if (!e) break;
        event_text(e, buf, sizeof buf, 1);
        y += 9 * text_wrap(c, 3, y, (W - 38) / 6, (bottom - y) / 9, buf, tone_color(e->tone)) + 2;
    }
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        if (it->id != BC_ITEM_LOG_UP && it->id != BC_ITEM_LOG_DOWN) continue;
        button(c, it, C_BUTTON, C_EDGE, i == app->focus);
        text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, it->id == BC_ITEM_LOG_UP ? "UP" : "DN", C_TEXT, 1);
    }
}

static void draw_menu(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = app->screenW, rh = menu_row_h(app), i, books = 0, bottom = 6;
    char buf[64];
    bc_fill(c, 2, 2, W - 4, footer_y(app) - 4, C_PANEL);
    bc_frame(c, 2, 2, W - 4, footer_y(app) - 4, C_GREEN, 1);
    snprintf(buf, sizeof buf, "ORDERS: %s", BC_ROOM[app->menuRoom].name);
    text_fit(c, 7, 6 + (rh - 8) / 2, W - 14, buf, C_GREEN);
    if ((i = room_breach(s, app->menuRoom)) >= 0) {
        snprintf(buf, sizeof buf, "%s %s", BC_SCP[i].name + 4, bc_recontain_hint(i));
        text_fit(c, 7, 6 + rh + 1, W - 14, buf, C_ORANGE);
    }
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        int entry = it->id - BC_ITEM_MENU, op, arg, ok = 1;
        const char *title = "";
        char sub[24], need[24];
        uint16_t edge = C_EDGE, color = C_TEXT;
        if (entry < 0 || entry >= app->menuCount) continue;
        op = app->menuOp[entry] >> 8;
        arg = app->menuOp[entry] & 255;
        if (it->y + it->h > bottom) bottom = it->y + it->h;
        switch (op) {
        case MENU_ACT:
            act_label(app, arg, &title, sub, sizeof sub);
            ok = act_ok(app, arg);
            if (arg <= BC_ACT_SEND_MTF) {
                static const int type[4] = {BC_U_DCLASS, BC_U_RESEARCHER, BC_U_GUARD, BC_U_MTF};
                snprintf(buf, sizeof buf, "%s x%d", title, bc_count_free(s, type[arg]));
            } else {
                snprintf(buf, sizeof buf, "%s %s", title, sub);
            }
            break;
        case MENU_BOOK: {
            const bc_test_info *t = &BC_TEST[s->board[arg].test];
            int ask = board_order(s, arg) == BC_O_REQUEST;
            ok = board_ok(s, arg, clamp_start(app, s->tick + 1));
            snprintf(buf, sizeof buf, "%s %s", t->maintenance ? "MAINTAIN:" : ask ? "ASK O5:" : "TEST:", t->name);
            need_text(t, need, sizeof need);
            edge = t->maintenance ? C_GREEN : C_CYAN;
            books++;
            break;
        }
        case MENU_CANCEL:
            snprintf(buf, sizeof buf, "CANCEL: %s", BC_TEST[s->sched[arg].test].name);
            edge = C_RED;
            books++;
            break;
        case MENU_RESPOND:
            ok = bc_order_ok(s, BC_O_RESPOND, app->menuRoom, 0);
            snprintf(buf, sizeof buf, "RESPOND x%d", bc_count_free(s, BC_U_GUARD));
            edge = C_ORANGE;
            break;
        case MENU_RECONTAIN:
            ok = bc_order_ok(s, BC_O_RECONTAIN, arg, 0);
            snprintf(buf, sizeof buf, "RECONTAIN %s: send %d MTF", BC_SCP[arg].name, bc_count_free(s, BC_U_MTF));
            edge = C_RED;
            break;
        case MENU_ARMORY:
            ok = bc_order_ok(s, BC_O_ARMORY, 0, 0);
            if (s->armory >= BC_ARMORY_MAX) snprintf(buf, sizeof buf, "ARMORY: fully upgraded");
            else snprintf(buf, sizeof buf, "UPGRADE ARMORY: %s $%dK", s->armory ? "armour" : "rifles", bc_order_cost(s, BC_O_ARMORY, 0));
            edge = C_FOCUS;
            break;
        case MENU_CCTV: snprintf(buf, sizeof buf, "VIEW CAMERA"); break;
        default: snprintf(buf, sizeof buf, "CLOSE (B)"); break;
        }
        if (!ok) edge = C_DIM, color = C_DIM;
        button(c, it, C_BUTTON, edge, i == app->focus);
        if (op == MENU_BOOK) {
            int nw = bc_text_width(need, 1);
            text_fit(c, it->x + 3, it->y + (it->h - 7) / 2, it->w - nw - 10, buf, color);
            bc_text(c, it->x + it->w - nw - 3, it->y + (it->h - 7) / 2, need, ok ? C_MUTED : C_DIM, 1);
        } else if (op == MENU_CCTV || op == MENU_CLOSE || op == MENU_RESPOND) {
            text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, buf, color, 1);
        } else {
            text_fit(c, it->x + 3, it->y + (it->h - 7) / 2, it->w - 6, buf, color);
        }
    }
    if (!books && BC_ROOM[app->menuRoom].scp >= 0 && bottom + 10 < footer_y(app) - 4)
        text_fit(c, 7, bottom + 6, W - 14, "No tests for this room on today's board.", C_MUTED);
}

static void draw_play(bc_app *app, bc_canvas *c) {
    int W = app->screenW, hh = header_h(app), i;
    if (app->menuRoom >= 0) {
        char buf[48];
        draw_menu(app, c);
        bc_fill(c, 0, footer_y(app) - 1, W, app->screenH - footer_y(app) + 1, C_BLACK);
        day_line(&app->game, buf, sizeof buf);
        bc_text(c, W - bc_text_width(buf + 9, 1) - 3, footer_y(app) + 1, buf + 9, C_MUTED, 1);
        draw_ticker(app, c, 3, footer_y(app) + 1, W - bc_text_width(buf + 9, 1) - 10);
        return;
    }
    bc_fill(c, 0, 0, W, hh, C_PANEL);
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        if (it->id >= BC_ITEM_TAB && it->id < BC_ITEM_TAB + BC_TABS) {
            int tab = it->id - BC_ITEM_TAB, on = tab == app->tab;
            button(c, it, on ? C_SELECT : C_BUTTON, on ? C_GREEN : C_EDGE, i == app->focus);
            text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, TAB_NAME[tab], on ? C_GREEN : C_MUTED, 1);
            if (tab == BC_TAB_ALERT) {
                threat t[BC_MAX_THREATS];
                int n = threats(&app->game, t);
                if (n && (t[0].severity == 1 || (app->frame / 4) % 2)) bc_fill(c, it->x + 2, it->y + 2, 3, 3, t[0].severity == 2 ? C_RED : C_ORANGE);
            }
        } else if (it->id == BC_ITEM_SPEED) {
            button(c, it, app->speed ? C_BUTTON : BC_RGB(70, 50, 24), app->speed ? C_EDGE : C_ORANGE, i == app->focus);
            text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, speed_label(app->speed), app->speed ? C_TEXT : C_ORANGE, 1);
        }
    }
    switch (app->tab) {
    case BC_TAB_SITE: draw_site(app, c); break;
    case BC_TAB_ALERT: draw_alert(app, c); break;
    case BC_TAB_TESTS: draw_tests(app, c); break;
    case BC_TAB_PLAN: draw_plan(app, c); break;
    case BC_TAB_STAFF: draw_staff(app, c); break;
    default: draw_log(app, c); break;
    }
    bc_fill(c, 0, footer_y(app) - 1, W, app->screenH - footer_y(app) + 1, C_BLACK);
    {
        char buf[48];
        day_line(&app->game, buf, sizeof buf);
        bc_text(c, W - bc_text_width(buf + 9, 1) - 3, footer_y(app) + 1, buf + 9, C_MUTED, 1); /* "WED 14:20" */
        draw_ticker(app, c, 3, footer_y(app) + 1, W - bc_text_width(buf + 9, 1) - 10);
    }
}

static void draw_buttons(bc_app *app, bc_canvas *c) {
    int i;
    for (i = 0; i < app->itemCount; i++) {
        const bc_item *it = &app->items[i];
        const char *label = "";
        char buf[32];
        uint16_t fill = C_BUTTON;
        switch (it->id) {
        case BC_ITEM_NEW: label = "NEW CAMPAIGN"; fill = BC_RGB(46, 74, 52); break;
        case BC_ITEM_CONTINUE: snprintf(buf, sizeof buf, "CONTINUE: DAY %d", app->saveDay); label = buf; break;
        case BC_ITEM_HELP: label = "HOW TO PLAY"; break;
        case BC_ITEM_CREDITS: label = "CREDITS"; break;
        case BC_ITEM_RESUME: label = "RESUME"; break;
        case BC_ITEM_QUIT: label = "SAVE AND QUIT"; break;
        case BC_ITEM_NEXTDAY: label = "BEGIN NEXT DAY"; fill = BC_RGB(46, 74, 52); break;
        case BC_ITEM_BACK: label = "BACK"; break;
        }
        button(c, it, fill, C_EDGE, i == app->focus);
        text_center(c, it->x + it->w / 2, it->y + (it->h - 7) / 2, label, C_TEXT, 1);
    }
}

static void draw_report(bc_app *app, bc_canvas *c) {
    const bc_state *s = &app->game;
    int W = app->screenW, y = 6;
    char buf[64];
    snprintf(buf, sizeof buf, "DAY %d REPORT", s->day);
    text_center(c, W / 2, y, buf, C_GREEN, 2);
    y += 22;
#define LINE(color, ...)                         \
    do {                                         \
        snprintf(buf, sizeof buf, __VA_ARGS__); \
        bc_text(c, 8, y, buf, color, 1);         \
        y += 10;                                 \
    } while (0)
    LINE(C_TEXT, "Tests completed     %d", s->dayTests);
    LINE(C_TEXT, "Research earned     +%d RP", s->dayResearch);
    LINE(s->weekResearch >= s->quota ? C_GREEN : C_ORANGE, "Weekly quota        %d / %d RP", s->weekResearch, s->quota);
    LINE(C_TEXT, "Test income         +$%dK", s->dayFunds);
    LINE(C_TEXT, "O5 grant            +$%dK", s->dayGrant);
    LINE(C_TEXT, "Payroll             -$%dK", s->dayPayroll);
    LINE(C_GREEN, "Funds               $%dK", s->funds);
    LINE(s->dayDeaths ? C_ORANGE : C_TEXT, "Deaths              %d (%d staff)", s->dayDeaths, s->dayStaffDeaths);
    LINE(s->dayBreaches ? C_RED : C_TEXT, "Breaches            %d", s->dayBreaches);
    if (s->dayExposed) LINE(C_ORANGE, "Class E             %d (%d reassigned)", s->dayExposed, s->dayReassigned);
    if (s->reportCount) LINE(bc_report_bad(s) ? C_ORANGE : C_TEXT, "Incident reports    %d (%d bad)", s->reportCount, bc_report_bad(s));
    LINE(s->reputation < 25 ? C_RED : C_TEXT, "Reputation          %d", s->reputation);
    if (y + 8 < app->screenH - 34 && s->weekBad)
        LINE(C_ORANGE, "Bad reports this week: %d (review at %d)", s->weekBad, BC_REVIEW_BAD);
    if (y + 8 < app->screenH - 34) LINE(C_MUTED, "O5 review on day %d.", ((s->day) / 7 + 1) * 7);
#undef LINE
    draw_buttons(app, c);
}

static void draw_scroll(bc_app *app, bc_canvas *c, const char *const *lines) {
    int i, n = 0, H = app->screenH, y;
    while (lines[n]) n++;
    if (app->creditsScroll > n * 9) app->creditsScroll = n * 9;
    y = 4 - app->creditsScroll;
    for (i = 0; i < n; i++, y += 9)
        if (y >= 0 && y + 8 < H - 34) {
            const char *t = lines[i];
            int heading = t[0] && t[0] != ' ' && t[1] && t[1] >= 'A' && t[1] <= 'Z' && t[2] >= 'A' && t[2] <= 'Z' && t[3] != 'a';
            bc_text(c, 6, y, t, heading ? C_GREEN : C_TEXT, 1);
        }
    bc_text(c, 6, H - 33, "Up/down scrolls. B returns.", C_MUTED, 1);
    draw_buttons(app, c);
}

void bc_draw_bottom(bc_app *app, bc_canvas *c) {
    int W = app->screenW, H = app->screenH;
    layout(app);
    bc_fill(c, 0, 0, W, H, C_BG);
    switch (app->mode) {
    case BC_MODE_SPLASH:
        text_center(c, W / 2, H / 2 - 20, "SCP FOUNDATION", C_MUTED, 1);
        text_center(c, W / 2, H / 2 - 6, "SITE-19 ANNEX", C_GREEN, 2);
        text_center(c, W / 2, H / 2 + 16, "SECURE. CONTAIN. PROTECT.", C_MUTED, 1);
        break;
    case BC_MODE_TITLE:
        text_center(c, W / 2, 8, "BLACK CIRCUIT", C_TEXT, 2);
        text_center(c, W / 2, 26, "SITE DIRECTOR", C_ORANGE, 1);
        text_center(c, W / 2, 38, "Run the site for 30 days.", C_MUTED, 1);
        draw_buttons(app, c);
        text_center(c, W / 2, H - 20, "Layout after SCP - Containment Breach", C_DIM, 1);
        text_center(c, W / 2, H - 10, "CC BY-SA 3.0. See CREDITS.", C_DIM, 1);
        break;
    case BC_MODE_PLAY: draw_play(app, c); break;
    case BC_MODE_PAUSE:
        text_center(c, W / 2, 20, "PAUSED", C_GREEN, 2);
        text_center(c, W / 2, 44, "The site clock is stopped.", C_MUTED, 1);
        draw_buttons(app, c);
        break;
    case BC_MODE_REPORT: draw_report(app, c); break;
    case BC_MODE_END: {
        const bc_state *s = &app->game;
        char buf[96];
        int y = 10;
        text_center(c, W / 2, y, s->status == BC_WON ? "CAMPAIGN WON" : "CAMPAIGN OVER", s->status == BC_WON ? C_GREEN : C_RED, 2);
        y += 24;
        y += 9 * text_wrap(c, 8, y, (W - 16) / 6, 4, s->reason, C_TEXT) + 6;
        snprintf(buf, sizeof buf, "Days served: %d", s->day);
        bc_text(c, 8, y, buf, C_MUTED, 1);
        y += 10;
        snprintf(buf, sizeof buf, "Tests run: %d   Research: %d RP", s->totalTests, s->research);
        bc_text(c, 8, y, buf, C_MUTED, 1);
        y += 10;
        snprintf(buf, sizeof buf, "Deaths: %d   Breaches: %d", s->totalDeaths, s->totalBreaches);
        bc_text(c, 8, y, buf, C_MUTED, 1);
        draw_buttons(app, c);
        break;
    }
    case BC_MODE_CREDITS: draw_scroll(app, c, BC_CREDITS); break;
    case BC_MODE_HELP: draw_scroll(app, c, HELP); break;
    }
}
