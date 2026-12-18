/* Black Circuit: Site Director - shared rules. See bc_core.h. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "bc_core.h"

/* ------------------------------------------------------------------ data */
/* visual: 0 containment cell, 1 hallway, 2 equipment room, 3 tesla junction, 4 dormitory,
   5 gate/lift, 6 049 cell, 7 medical, 8 long hall, 9 106 chamber, 10 ducts, 11 biolab */
const bc_room_info BC_ROOM[BC_ROOMS] = {
    {"Gate A", "gatea", BC_EZ, BC_K_GATE, -1, 0, 0, 5},
    {"EZ Hallway", "room2z3", BC_EZ, BC_K_HALL, -1, 1, 0, 8},
    {"Offices", "room2offices", BC_EZ, BC_K_OFFICE, -1, 2, 0, 2},
    {"Director", "room2poffices", BC_EZ, BC_K_DIRECTOR, -1, 4, 1, 2},
    {"Cafeteria", "room2cafeteria", BC_EZ, BC_K_CAFE, -1, 4, 0, 7},
    {"EZ Junction", "room4z3", BC_EZ, BC_K_HALL, -1, 5, 0, 1},
    {"Medical Bay", "medibay", BC_EZ, BC_K_MEDICAL, -1, 6, 0, 7},
    {"Gate B", "exit1", BC_EZ, BC_K_GATE, -1, 7, 0, 5},
    {"MTF Barracks", "room1lifts", BC_EZ, BC_K_BARRACKS, -1, 0, 1, 4},
    {"EZ Tesla", "room2tesla", BC_EZ, BC_K_TESLA, -1, 1, 1, 3},
    {"Server Farm", "room3servers", BC_EZ, BC_K_SERVER, -1, 2, 1, 2},
    {"SCP-079", "room079", BC_EZ, BC_K_CELL, BC_S079, 3, 1, 2},
    {"Electrical", "room2ccont", BC_EZ, BC_K_POWER, -1, 3, 0, 2},
    {"EZ Checkpoint", "checkpoint2", BC_EZ, BC_K_CHECK, -1, 5, 1, 1},
    {"Security", "room2sroom", BC_EZ, BC_K_SECURITY, -1, 6, 1, 2},
    {"SCP-106", "room106", BC_HCZ, BC_K_CELL, BC_S106, 1, 2, 9},
    {"HCZ Tunnel", "tunnel", BC_HCZ, BC_K_HALL, -1, 2, 2, 8},
    {"HCZ Tesla", "room2tesla_hcz", BC_HCZ, BC_K_TESLA, -1, 3, 2, 3},
    {"HCZ Hallway", "room2pipes2", BC_HCZ, BC_K_HALL, -1, 4, 2, 1},
    {"HCZ Junction", "room4tunnels", BC_HCZ, BC_K_HALL, -1, 5, 2, 8},
    {"SCP-008", "008", BC_HCZ, BC_K_CELL, BC_S008, 6, 2, 11},
    {"SCP-035", "room035", BC_HCZ, BC_K_CELL, BC_S035, 2, 3, 0},
    {"HCZ Testing", "testroom", BC_HCZ, BC_K_TEST, -1, 3, 3, 0},
    {"SCP-049", "room049", BC_HCZ, BC_K_CELL, BC_S049, 4, 3, 6},
    {"HCZ Pipes", "room2pipes", BC_HCZ, BC_K_HALL, -1, 5, 3, 10},
    {"Warheads", "room2nuke", BC_HCZ, BC_K_WARHEAD, -1, 6, 3, 2},
    {"LCZ Checkpoint", "checkpoint1", BC_HCZ, BC_K_CHECK, -1, 5, 4, 1},
    {"SCP-173", "173", BC_LCZ, BC_K_CELL, BC_S173, 1, 5, 0},
    {"LCZ Hallway", "room2", BC_LCZ, BC_K_HALL, -1, 2, 5, 1},
    {"LCZ Tesla", "room2tesla_lcz", BC_LCZ, BC_K_TESLA, -1, 3, 5, 3},
    {"LCZ Junction", "room4", BC_LCZ, BC_K_HALL, -1, 4, 5, 8},
    {"LCZ Entry", "room2C", BC_LCZ, BC_K_HALL, -1, 5, 5, 1},
    {"SCP-012", "room012", BC_LCZ, BC_K_CELL, BC_S012, 1, 6, 0},
    {"D-Class Cells", "start", BC_LCZ, BC_K_DCELLS, -1, 2, 6, 4},
    {"SCP-914", "914", BC_LCZ, BC_K_CELL, BC_S914, 3, 6, 2},
    {"LCZ Testing", "room2testroom2", BC_LCZ, BC_K_TEST, -1, 4, 6, 0},
    {"SCP-939", "room3storage", BC_LCZ, BC_K_CELL, BC_S939, 5, 6, 10},
    {"Surveillance", "room2sl", BC_LCZ, BC_K_SECURITY, -1, 2, 7, 2},
    {"SCP Storage", "room2scps", BC_LCZ, BC_K_STORAGE, -1, 3, 7, 2},
    {"Archive", "room1archive", BC_LCZ, BC_K_STORAGE, -1, 4, 7, 2},
};

static const uint8_t LINKS[][2] = {
    /* Entrance Zone */
    {BC_R_GATEA, BC_R_EZHALL}, {BC_R_EZHALL, BC_R_OFFICES}, {BC_R_OFFICES, BC_R_ELEC},
    {BC_R_ELEC, BC_R_CAFE}, {BC_R_CAFE, BC_R_EZJUNC}, {BC_R_EZJUNC, BC_R_MEDBAY}, {BC_R_MEDBAY, BC_R_GATEB},
    {BC_R_GATEA, BC_R_BARRACKS}, {BC_R_EZHALL, BC_R_EZTESLA}, {BC_R_EZTESLA, BC_R_SERVERS},
    {BC_R_SERVERS, BC_R_SCP079}, {BC_R_CAFE, BC_R_DIRECTOR}, {BC_R_EZJUNC, BC_R_CHECKEZ}, {BC_R_MEDBAY, BC_R_SECURITY},
    /* Heavy Containment */
    {BC_R_CHECKEZ, BC_R_HCZJUNC}, {BC_R_CELL106, BC_R_TUNNEL}, {BC_R_TUNNEL, BC_R_HCZTESLA},
    {BC_R_HCZTESLA, BC_R_HCZHALL}, {BC_R_HCZHALL, BC_R_HCZJUNC}, {BC_R_HCZJUNC, BC_R_LAB008},
    {BC_R_TUNNEL, BC_R_CELL035}, {BC_R_HCZTESLA, BC_R_HCZTEST}, {BC_R_HCZHALL, BC_R_CELL049},
    {BC_R_HCZJUNC, BC_R_PIPES}, {BC_R_PIPES, BC_R_WARHEAD}, {BC_R_PIPES, BC_R_CHECKLCZ},
    /* Light Containment */
    {BC_R_CHECKLCZ, BC_R_LCZHALL2}, {BC_R_LCZHALL2, BC_R_LCZJUNC}, {BC_R_LCZJUNC, BC_R_LCZTESLA},
    {BC_R_LCZTESLA, BC_R_LCZHALL}, {BC_R_LCZHALL, BC_R_CELL173}, {BC_R_LCZHALL, BC_R_DCELLS},
    {BC_R_DCELLS, BC_R_CELL012}, {BC_R_LCZTESLA, BC_R_CELL914}, {BC_R_LCZJUNC, BC_R_LCZTEST},
    {BC_R_LCZHALL2, BC_R_STORAGE939}, {BC_R_DCELLS, BC_R_SURVEIL}, {BC_R_CELL914, BC_R_SCPSTORE},
    {BC_R_LCZTEST, BC_R_ARCHIVE},
};

const bc_scp_info BC_SCP[BC_SCPS] = {
    /* name, nick, class, cell, decay per day, mobile, upkeep every N days (the documents' schedules) */
    {"SCP-173", "The Sculpture", BC_EUCLID, BC_R_CELL173, 14, 1, 2},
    {"SCP-049", "Plague Doctor", BC_EUCLID, BC_R_CELL049, 7, 1, 2},
    {"SCP-106", "The Old Man", BC_KETER, BC_R_CELL106, 9, 1, 6},
    {"SCP-939", "With Many Voices", BC_KETER, BC_R_STORAGE939, 11, 1, 2},
    {"SCP-008", "Zombie Plague", BC_EUCLID, BC_R_LAB008, 5, 0, 2},
    {"SCP-914", "The Clockworks", BC_SAFE, BC_R_CELL914, 2, 0, 5},
    {"SCP-079", "Old AI", BC_EUCLID, BC_R_SCP079, 7, 0, 1},
    {"SCP-012", "A Bad Composition", BC_EUCLID, BC_R_CELL012, 3, 0, 0},
    {"SCP-035", "Possessive Mask", BC_KETER, BC_R_CELL035, 6, 0, 2},
};

#define CELL 0
const bc_test_info BC_TEST[] = {
    /* scp, name, {D, R, G, MTF, specialists}, ticks, place, risk, lethal, research, funds, integrity, maintenance,
       forbidden, exposes.
       One upkeep job per object (maintenance 1), with the crew its documents ask for. */
    {BC_S173, "Cell cleaning, 3-person rule", {3, 0, 1, 0, 0}, 4, CELL, 2, 5, 2, 0, 50, 1, 0, 0},
    {BC_S173, "Blink interval study", {2, 1, 2, 0, 0}, 5, CELL, 10, 25, 14, 10, -6, 0, 0, 0},
    {BC_S173, "Movement speed trial", {2, 2, 2, 0, 0}, 6, BC_R_LCZTEST, 18, 35, 22, 15, -10, 0, 0, 0},
    {BC_S049, "Carcass delivery", {0, 0, 2, 0, 1}, 2, CELL, 1, 0, 1, 0, 45, 1, 0, 0},
    {BC_S049, "Interview SCP-049", {0, 1, 2, 0, 0}, 4, CELL, 5, 0, 12, 5, -4, 0, 0, 0},
    {BC_S049, "Cure procedure", {1, 2, 2, 0, 0}, 6, CELL, 14, 80, 24, 20, -8, 0, 1, 0},
    {BC_S106, "Chamber review", {0, 1, 1, 0, 1}, 3, CELL, 2, 0, 2, 0, 45, 1, 0, 0},
    {BC_S106, "Pocket dimension probe", {2, 2, 0, 1, 0}, 6, CELL, 20, 70, 30, 25, -12, 0, 1, 1},
    {BC_S939, "Cell rotation 1163-A/B", {0, 0, 2, 0, 2}, 4, CELL, 3, 0, 2, 0, 50, 1, 0, 0},
    {BC_S939, "Vocal mimicry recording", {0, 2, 2, 0, 1}, 5, CELL, 10, 0, 16, 10, -6, 0, 0, 0},
    {BC_S939, "Amnestic exhalation test", {2, 2, 2, 0, 1}, 6, CELL, 16, 40, 26, 20, -10, 0, 0, 1},
    {BC_S008, "Seal inspection", {0, 1, 1, 0, 1}, 3, CELL, 1, 0, 2, 0, 40, 1, 0, 0},
    {BC_S008, "Sample analysis", {0, 2, 1, 0, 0}, 5, CELL, 7, 0, 18, 12, -5, 0, 0, 0},
    {BC_S008, "Exposure trial", {1, 2, 0, 2, 0}, 6, BC_R_HCZTEST, 18, 100, 32, 30, -12, 0, 0, 1},
    {BC_S914, "Fine: keycard refinement", {0, 1, 1, 0, 0}, 3, CELL, 0, 0, 8, 25, 0, 0, 0, 0},
    {BC_S914, "Very Fine: organic test", {1, 1, 1, 0, 0}, 4, CELL, 0, 50, 20, 15, 0, 0, 1, 1},
    {BC_S914, "Machine upkeep", {0, 1, 0, 0, 0}, 2, CELL, 0, 0, 0, 0, 40, 1, 0, 0},
    {BC_S079, "Isolation check", {0, 1, 0, 0, 0}, 2, CELL, 1, 0, 2, 0, 35, 1, 0, 0},
    {BC_S079, "Interview SCP-079", {0, 1, 0, 0, 0}, 4, CELL, 12, 0, 15, 10, -8, 0, 0, 0},
    {BC_S012, "Exposure observation", {1, 1, 1, 0, 0}, 3, CELL, 0, 60, 14, 8, -4, 0, 0, 1},
    {BC_S012, "Composition analysis", {0, 2, 0, 0, 0}, 4, CELL, 0, 0, 10, 6, 20, 0, 0, 0},
    {BC_S035, "Glass case replacement", {0, 0, 2, 0, 1}, 3, CELL, 2, 0, 2, 0, 50, 1, 0, 0},
    {BC_S035, "Host compatibility test", {1, 2, 2, 0, 0}, 5, BC_R_HCZTEST, 22, 30, 28, 25, -12, 0, 0, 1},
};
const int BC_TEST_COUNT = (int)(sizeof BC_TEST / sizeof BC_TEST[0]);

const bc_role_info BC_ROLE[BC_ROLES] = {
    /* name, unit, start, tests, riots, breaches, raids, keycard */
    {"Site Director", BC_U_RESEARCHER, BC_R_DIRECTOR, 100, 100, 100, 100, 4},
    {"D-Class", BC_U_DCLASS, BC_R_DCELLS, 150, 250, 100, 80, 0},
    {"Researcher", BC_U_RESEARCHER, BC_R_OFFICES, 160, 80, 110, 80, 2},
    {"Security", BC_U_GUARD, BC_R_SECURITY, 120, 180, 140, 100, 3},
    {"MTF Epsilon-11", BC_U_MTF, BC_R_BARRACKS, 80, 60, 220, 200, 4},
    {"Chaos Insurgency", BC_U_CI, BC_R_GATEA, 100, 100, 100, 0, 3}, /* the raid is yours; a stolen card */
};

/* Patrol routes (waypoints; people walk the shortest open path between them). 1-2 guards, 3-4 researchers. */
#define WAYPOINTS 8
static const uint8_t ROUTE[4][WAYPOINTS] = {
    {BC_R_DCELLS, BC_R_LCZHALL, BC_R_LCZTESLA, BC_R_LCZJUNC, BC_R_LCZTEST, BC_R_LCZJUNC, BC_R_LCZHALL2, BC_R_SURVEIL},
    {BC_R_EZJUNC, BC_R_CHECKEZ, BC_R_HCZJUNC, BC_R_HCZHALL, BC_R_HCZTESLA, BC_R_PIPES, BC_R_CHECKLCZ, BC_R_EZHALL},
    {BC_R_OFFICES, BC_R_SERVERS, BC_R_EZHALL, BC_R_ELEC, BC_R_CAFE, BC_R_MEDBAY, BC_R_EZJUNC, BC_R_CAFE},
    {BC_R_LCZJUNC, BC_R_LCZTEST, BC_R_ARCHIVE, BC_R_LCZTEST, BC_R_LCZTESLA, BC_R_CELL914, BC_R_SCPSTORE, BC_R_LCZHALL2},
};

static const uint8_t HP[BC_UNIT_TYPES] = {1, 1, 2, 3, 1, 3, 2};
static const uint8_t HOME[BC_UNIT_TYPES] = {BC_R_DCELLS, BC_R_OFFICES, BC_R_SECURITY, BC_R_BARRACKS, BC_R_OFFICES, BC_R_GATEA, BC_R_LAB008};
static const int PAY[BC_UNIT_TYPES] = {2, 8, 6, 12, 10, 0, 0};
/* Keycards (docs/SITE_OPERATIONS.md, section 1): researchers and containment specialists 2, security 3,
   MTF teams 4 (they come with a commander's card), CI agents a stolen 3. D-Class carry none. */
static const uint8_t CARD[BC_UNIT_TYPES] = {0, 2, 3, 4, 2, 3, 0};
/* Integrity an overdue upkeep job costs each day, by class: Safe small, Euclid steady, Keter heavy. */
static const uint8_t OVERDUE[3] = {5, 10, 18};

/* ------------------------------------------------------------------ helpers */
static int rnd(bc_state *s, int n) {
    s->rng = s->rng * 1664525u + 1013904223u;
    return n > 0 ? (int)((s->rng >> 16) % (uint32_t)n) : 0;
}

static void say(bc_state *s, int tone, int cue, const char *fmt, ...) {
    bc_event *e;
    va_list ap;
    memmove(&s->events[1], &s->events[0], sizeof s->events[0] * (BC_EVENTS - 1));
    e = &s->events[0];
    e->day = (int16_t)s->day;
    e->tick = (int16_t)s->tick;
    e->tone = (uint8_t)tone;
    e->cue = (uint8_t)cue;
    e->number = (int16_t)++s->eventNumber;
    va_start(ap, fmt);
    vsnprintf(e->message, sizeof e->message, fmt, ap);
    va_end(ap);
    if (s->eventCount < BC_EVENTS) s->eventCount++;
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int is_human(const bc_unit *u) { return u->alive && u->state != BC_ST_ARRIVING && u->type != BC_U_INSTANCE; }
static int is_hostile(const bc_unit *u) {
    return u->alive && u->state != BC_ST_ARRIVING && (u->type == BC_U_CI || u->type == BC_U_INSTANCE || u->state == BC_ST_HOSTILE);
}
static int is_staff(int type) { return type == BC_U_RESEARCHER || type == BC_U_GUARD || type == BC_U_MTF || type == BC_U_SPECIALIST; }
/* ------------------------------------------------------------------ keycards */
int bc_room_level(int room) {
    const bc_room_info *r;
    if (room < 0 || room >= BC_ROOMS) return 0;
    r = &BC_ROOM[room];
    switch (r->kind) {
    case BC_K_DIRECTOR: case BC_K_WARHEAD: return 4;
    case BC_K_SECURITY: case BC_K_BARRACKS: return 3; /* the armories */
    case BC_K_CELL: return BC_SCP[(int)r->scp].objectClass == BC_KETER || r->scp == BC_S008 ? 3 : 2;
    case BC_K_TEST: case BC_K_SERVER: case BC_K_POWER: case BC_K_STORAGE: return 2;
    case BC_K_OFFICE: case BC_K_DCELLS: return 1;
    default: return 0; /* halls, tesla gates, checkpoints (they have their own locks), gates, cafeteria, medical */
    }
}

int bc_clearance(int type) { return type >= 0 && type < BC_UNIT_TYPES ? CARD[type] : 0; }

int bc_may_post(int type, int room) {
    if (type < 0 || type >= BC_UNIT_TYPES || room < 0 || room >= BC_ROOMS) return 0;
    if (room == HOME[type]) return 1;
    if (type == BC_U_DCLASS) return bc_room_level(room) <= CARD[BC_U_GUARD]; /* where a guard takes them */
    return CARD[type] >= bc_room_level(room);
}

int bc_test_level(int test) {
    int level = bc_room_level(bc_test_room(test));
    /* SCP-914's article: whoever runs it is Level 3, or supervised by a Level 3 */
    if (BC_TEST[test].scp == BC_S914 && !BC_TEST[test].maintenance && level < 3) level = 3;
    return level;
}

int bc_test_card(int test) {
    int k, card = 0;
    for (k = 0; k < BC_CREW; k++)
        if (BC_TEST[test].need[k] && CARD[k] > card) card = CARD[k];
    return card;
}

static int is_armed(const bc_unit *u) { return is_human(u) && !is_hostile(u) && (u->type == BC_U_GUARD || u->type == BC_U_MTF); }
/* percent of a chance, by the role's odds (BC_ROLE[].riots etc.) */
static int odds(int chance, int weight) { return chance * weight / 100; }

int bc_armed_at(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_armed(&s->unit[i]) && s->unit[i].room == room) n++;
    return n;
}

const char *bc_recontain_hint(int scp) {
    switch (scp) {
    case BC_S173: return "RECONTAIN: MTF keep eyes on it (2+)";
    case BC_S049: return "Shoot it down, carry it back to its cell";
    case BC_S106: return "RECALL: a D-Class lure to its chamber";
    case BC_S939: return "Shoot it down, carry it back to storage";
    case BC_S008: return "Kill instances, BURN rooms (clear them) or BETA-7";
    case BC_S079: return "Researcher to Servers to reboot it";
    case BC_S035: return "Kill the mask's host: RESPOND";
    default: return "";
    }
}

const char *bc_unit_name(int type) {
    static const char *const names[BC_UNIT_TYPES] = {"D-Class", "Researcher", "Guard", "MTF", "Specialist", "CI agent", "SCP-008 instance"};
    return type >= 0 && type < BC_UNIT_TYPES ? names[type] : "?";
}

static void unit_label(const bc_unit *u, char *out, size_t size) {
    switch (u->type) {
    case BC_U_DCLASS: snprintf(out, size, "D-%d", u->number); break;
    case BC_U_RESEARCHER: snprintf(out, size, "Dr. %c%d", 'A' + u->number % 26, u->number); break;
    case BC_U_GUARD: snprintf(out, size, "Guard %d", u->number); break;
    case BC_U_MTF: snprintf(out, size, u->force == BC_FORCE_BETA7 ? "B-7 #%d" : u->force == BC_FORCE_NU7 ? "N-7 #%d" : "E-11 #%d", u->number); break;
    case BC_U_SPECIALIST: snprintf(out, size, u->force == BC_FORCE_ALPHA45 ? "A-45 #%d" : "CS-%d", u->number); break;
    case BC_U_CI: snprintf(out, size, "CI agent"); break;
    default: snprintf(out, size, "Instance"); break;
    }
}

void bc_clock(int tick, char out[6]) {
    int minutes = BC_DAY_START_MINUTES + tick * BC_TICK_MINUTES;
    int h = (minutes / 60) % 24, m = minutes % 60;
    out[0] = (char)('0' + h / 10); out[1] = (char)('0' + h % 10); out[2] = ':';
    out[3] = (char)('0' + m / 10); out[4] = (char)('0' + m % 10); out[5] = 0;
}

int bc_test_room(int test) {
    const bc_test_info *t = &BC_TEST[test];
    return t->place == CELL ? BC_SCP[t->scp].cell : t->place;
}

const bc_event *bc_event_at(const bc_state *s, int index) {
    return index >= 0 && index < s->eventCount ? &s->events[index] : 0;
}

int bc_is_linked(const bc_state *s, int a, int b) {
    int i;
    for (i = 0; i < s->linkCount[a]; i++)
        if (s->links[a][i] == b) return 1;
    return 0;
}

/* ------------------------------------------------------------------ queries */
int bc_count(const bc_state *s, int type, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (!u->alive || u->type != type) continue;
        if (room >= 0 && (u->state == BC_ST_ARRIVING || u->room != room)) continue;
        n++;
    }
    return n;
}

/* Free for orders and tasks. Idle patrols count: they leave the route and pick it up after. */
static int available(const bc_unit *u) {
    return u->alive && u->state == BC_ST_IDLE && !(u->mole == 2) && !u->you && !u->classE && !u->force;
}

int bc_count_free(const bc_state *s, int type) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].type == type && available(&s->unit[i])) n++;
    return n;
}

int bc_humans_at(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_human(&s->unit[i]) && s->unit[i].room == room) n++;
    return n;
}

int bc_hostiles_at(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_hostile(&s->unit[i]) && s->unit[i].room == room) n++;
    return n;
}

int bc_scp_at(const bc_state *s, int room, int scp) {
    return s->scp[scp].state == BC_BREACHED && BC_SCP[scp].mobile && s->scp[scp].room == room;
}

int bc_breaches(const bc_state *s) {
    int i, n = 0;
    for (i = 0; i < BC_SCPS; i++)
        if (s->scp[i].state == BC_BREACHED) n++;
    return n;
}

/* SCP-008 instances left (SCP-035's host is not one) */
static int instances(const bc_state *s) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].type == BC_U_INSTANCE && s->unit[i].goal != 35) n++;
    return n;
}

static int hostile_count(const bc_state *s) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_hostile(&s->unit[i])) n++;
    return n;
}

/* ------------------------------------------------------------------ paths */
static int blocked(const bc_state *s, int room) {
    return s->power && s->locked[room];
}

/* Staff carry cards that open an alert lockdown (not while SCP-079 holds the doors). */
static int card_opens(const bc_state *s, int room) {
    return s->locked[room] == BC_LOCK_ALERT && s->scp[BC_S079].state != BC_BREACHED;
}

/* How a unit gets past locked checkpoints: 0 not at all, 1 alert lockdowns with a card, 2 any (CI blow the doors). */
static int passage(const bc_unit *u) {
    if (u->type == BC_U_CI) return 2;
    if (is_staff(u->type)) return u->state == BC_ST_HOSTILE ? 0 : 1;
    return 0;
}

/* Breadth-first search from `to`; returns the neighbour of `from` on a shortest path.
   ignoreLocks: 0 locked checkpoints block, 1 staff cards open alert lockdowns, 2 none block
   (SCP-106, and CI agents who blow the doors). */
static int hop(const bc_state *s, int from, int to, int ignoreLocks) {
    int dist[BC_ROOMS], queue[BC_ROOMS], head = 0, tail = 0, i, best = -1, bestDist = 1000;
    if (from == to) return to;
    for (i = 0; i < BC_ROOMS; i++) dist[i] = -1;
    dist[to] = 0;
    queue[tail++] = to;
    while (head < tail) {
        int r = queue[head++];
        for (i = 0; i < s->linkCount[r]; i++) {
            int n = s->links[r][i];
            if (dist[n] >= 0) continue;
            if (ignoreLocks < 2 && n != from && blocked(s, n) && !(ignoreLocks == 1 && card_opens(s, n))) continue;
            dist[n] = dist[r] + 1;
            queue[tail++] = n;
        }
    }
    if (dist[from] < 0) return -1;
    for (i = 0; i < s->linkCount[from]; i++) {
        int n = s->links[from][i];
        if (dist[n] >= 0 && dist[n] < bestDist && (ignoreLocks == 2 || !blocked(s, n) || n == to || (ignoreLocks == 1 && card_opens(s, n)))) {
            bestDist = dist[n];
            best = n;
        }
    }
    return best;
}

int bc_next_hop(const bc_state *s, int from, int to) { return hop(s, from, to, 0); }

/* Nearest room (from `from`) that holds humans; -1 if none reachable. */
static int nearest_humans(const bc_state *s, int from, int ignoreLocks) {
    int dist[BC_ROOMS], queue[BC_ROOMS], head = 0, tail = 0, i;
    for (i = 0; i < BC_ROOMS; i++) dist[i] = -1;
    dist[from] = 0;
    queue[tail++] = from;
    while (head < tail) {
        int r = queue[head++];
        if (r != from && bc_humans_at(s, r)) return r;
        for (i = 0; i < s->linkCount[r]; i++) {
            int n = s->links[r][i];
            if (dist[n] >= 0 || (!ignoreLocks && blocked(s, n))) continue;
            dist[n] = dist[r] + 1;
            queue[tail++] = n;
        }
    }
    return -1;
}

/* ------------------------------------------------------------------ units */
static bc_unit *spawn(bc_state *s, int type, int room) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (u->alive) continue;
        memset(u, 0, sizeof *u);
        u->alive = 1;
        u->type = (uint8_t)type;
        u->state = BC_ST_IDLE;
        u->room = u->dest = (uint8_t)room;
        u->home = HOME[type];
        u->hp = HP[type];
        u->task = -1;
        u->hunt = -1;
        u->escort = -1;
        u->number = (uint16_t)(type == BC_U_DCLASS ? 9000 + s->nextNumber % 1000 : 100 + s->nextNumber % 900);
        s->nextNumber++;
        return u;
    }
    return 0;
}

/* ------------------------------------------------------------------ incident reports */
/* Open a report (or return the open one of that kind: a riot that flares up again is the same riot). */
static int file_report(bc_state *s, int kind, int scp, int room) {
    int i;
    bc_report *r;
    for (i = 0; i < s->reportCount; i++)
        if (s->report[i].open && s->report[i].kind == kind && s->report[i].scp == scp) return i;
    if (s->reportCount >= BC_REPORTS) return -1;
    r = &s->report[s->reportCount];
    memset(r, 0, sizeof *r);
    r->kind = (uint8_t)kind;
    r->scp = (int8_t)scp;
    r->room = (uint8_t)room;
    r->start = r->end = (int16_t)s->tick;
    r->open = 1;
    return s->reportCount++;
}

static void close_report(bc_state *s, int i, int flaws) {
    bc_report *r;
    if (i < 0 || i >= s->reportCount || !s->report[i].open) return;
    r = &s->report[i];
    r->open = 0;
    r->end = (int16_t)s->tick;
    r->flaws |= (uint8_t)flaws;
    if (r->staff >= BC_REPORT_STAFF) r->flaws |= BC_FLAW_DEATHS;
    if (r->end - r->start > BC_REPORT_SLOW) r->flaws |= BC_FLAW_SLOW;
}

static int open_report(const bc_state *s, int kind, int scp) {
    int i;
    for (i = s->reportCount - 1; i >= 0; i--)
        if (s->report[i].open && s->report[i].kind == kind && (scp < -1 || s->report[i].scp == scp)) return i;
    return -1;
}

int bc_report_bad(const bc_state *s) {
    int i, n = 0;
    for (i = 0; i < s->reportCount; i++) n += !s->report[i].open && s->report[i].flaws != 0;
    return n;
}

void bc_report_line(const bc_state *s, int index, int narrow, char *out, int size) {
    static const char *const kinds[] = {"breach", "riot", "CI raid", "exposure", "staff death"};
    const bc_report *r;
    char clock[6], what[32], took[16], dead[16];
    const char *verdict;
    int mins;
    if (index < 0 || index >= s->reportCount) { out[0] = 0; return; }
    r = &s->report[index];
    bc_clock(r->start, clock);
    if (r->kind == BC_REP_BREACH || r->kind == BC_REP_EXPOSURE)
        snprintf(what, sizeof what, "%s %s", BC_SCP[(int)r->scp].name + (narrow ? 4 : 0), kinds[r->kind]);
    else if (r->kind == BC_REP_FATALITY) snprintf(what, sizeof what, "staff death, %s", BC_ROOM[r->room].name);
    else snprintf(what, sizeof what, "%s", kinds[r->kind]);
    mins = ((r->open ? s->tick : r->end) - r->start) * 10;
    if (r->kind == BC_REP_EXPOSURE || r->kind == BC_REP_FATALITY) took[0] = 0;
    else if (mins >= 60) snprintf(took, sizeof took, " %dh%02d", mins / 60, mins % 60);
    else snprintf(took, sizeof took, " %dm", mins);
    dead[0] = 0;
    if (r->kind == BC_REP_EXPOSURE) snprintf(dead, sizeof dead, ", %d staff", r->count);
    else if (r->deaths && r->kind != BC_REP_FATALITY) snprintf(dead, sizeof dead, ", %d dead", r->deaths);
    verdict = r->open ? "OPEN" : r->flaws & BC_FLAW_LOST ? "SCP LOST" : r->flaws & BC_FLAW_ESCAPE ? "ESCAPE" : r->flaws & BC_FLAW_DEATHS ? "KILLED"
            : r->flaws & BC_FLAW_OPEN ? "UNRESOLVED" : r->flaws & BC_FLAW_SLOW ? "TOO SLOW" : "OK";
    snprintf(out, (size_t)size, "%s %s%s%s: %s", clock, what, took, dead, verdict);
}

static void kill_unit(bc_state *s, bc_unit *u, const char *how) {
    char name[24];
    if (!u->alive) return;
    unit_label(u, name, sizeof name);
    u->alive = 0;
    if (u->type == BC_U_CI || u->type == BC_U_INSTANCE) {
        if (how) say(s, BC_TONE_OK, BC_CUE_NONE, "%s %s in %s.", name, how, BC_ROOM[u->room].name);
        return;
    }
    s->dayDeaths++;
    s->totalDeaths++;
    {   /* the death goes on the newest open incident; staff dying outside one get their own report */
        int i, k = -1;
        for (i = s->reportCount - 1; i >= 0 && k < 0; i--)
            if (s->report[i].open) k = i;
        if (k >= 0) {
            if (s->report[k].deaths < 255) s->report[k].deaths++;
            if (is_staff(u->type) && s->report[k].staff < 255) s->report[k].staff++;
        } else if (is_staff(u->type) && (k = file_report(s, BC_REP_FATALITY, -1, u->room)) >= 0) {
            s->report[k].deaths = s->report[k].staff = 1;
            s->report[k].open = 0; /* closed at once: a staff death is a bad report */
            s->report[k].flaws = BC_FLAW_DEATHS;
        }
    }
    if (is_staff(u->type)) {
        s->reputation -= 1;
        s->dayStaffDeaths++;
    }
    if (how) say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s %s in %s.", name, how, BC_ROOM[u->room].name);
}

static void infect(bc_state *s, bc_unit *u);

/* Pick a victim among the humans in a room; D-Class and researchers first. */
/* The player is never picked: the first-person game hurts them where they stand (shared/fp). */
static bc_unit *victim(bc_state *s, int room, int skipMtf) {
    static const int order[] = {BC_U_DCLASS, BC_U_RESEARCHER, BC_U_SPECIALIST, BC_U_GUARD, BC_U_CI, BC_U_MTF};
    int k, i, n, pick;
    for (k = 0; k < 6; k++) {
        if (skipMtf && order[k] == BC_U_MTF) continue;
        n = 0;
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (is_human(&s->unit[i]) && !s->unit[i].you && s->unit[i].room == room && s->unit[i].type == order[k]) n++;
        if (!n) continue;
        pick = rnd(s, n);
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (is_human(&s->unit[i]) && !s->unit[i].you && s->unit[i].room == room && s->unit[i].type == order[k] && pick-- == 0)
                return &s->unit[i];
    }
    return 0;
}

static void send_home(bc_unit *u) {
    u->state = BC_ST_MOVING;
    u->dest = u->home;
    u->task = -1;
}

static void respond(bc_unit *u, int room, int scp) {
    if (u->state != BC_ST_RESPOND) u->post = u->room;
    u->state = BC_ST_RESPOND;
    u->dest = (uint8_t)room;
    u->hunt = (int8_t)scp;
}

static void stand_down(bc_unit *u) {
    u->state = BC_ST_MOVING;
    u->dest = u->post;
    u->hunt = -1;
}

/* ------------------------------------------------------------------ breaches */
static void breach(bc_state *s, int scp, const char *cause) {
    bc_scp *c = &s->scp[scp];
    if (c->state != BC_CONTAINED) return;
    c->state = BC_BREACHED;
    c->room = BC_SCP[scp].cell;
    c->hold = 0;
    c->next = (int16_t)(s->tick + 1);
    c->hp = scp == BC_S939 ? BC_HP_939 : scp == BC_S049 ? BC_HP_049 : 0;
    c->down = 0;
    s->dayBreaches++;
    s->totalBreaches++;
    s->reputation -= 4;
    say(s, BC_TONE_ALERT, BC_CUE_ALARM, "BREACH: %s %s.", BC_SCP[scp].name, cause);
    file_report(s, BC_REP_BREACH, scp, c->room);
    if (scp != BC_S035) say(s, BC_TONE_INFO, BC_CUE_NONE, "%s %s", BC_SCP[scp].name + 4, bc_recontain_hint(scp));
    if (scp == BC_S008) {
        /* a breach is the agent getting out of the lab: the next room is hit too, and the lab's incinerators arm */
        int k, n = 0, next[BC_MAX_LINKS];
        s->contaminated[BC_R_LAB008] = 1;
        for (k = 0; k < s->linkCount[BC_R_LAB008]; k++) next[n++] = s->links[BC_R_LAB008][k];
        if (n) s->contaminated[next[rnd(s, n)]] = 1;
        s->nextSpread = (int16_t)(s->tick + 6);
        s->burnAt = (int16_t)(s->tick + BC_008_BURN);
    }
    if (scp == BC_S035) {
        /* the mask takes a host near its chamber */
        bc_unit *host = victim(s, BC_SCP[scp].cell, 1);
        if (!host) host = victim(s, BC_R_HCZTEST, 1);
        if (host) {
            host->type = BC_U_INSTANCE;
            host->state = BC_ST_HOSTILE;
            host->hp = 6;
            host->goal = 35;
            host->task = -1;
            s->dayDeaths++;
            s->totalDeaths++;
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "SCP-035 has taken a host in %s.", BC_ROOM[host->room].name);
        } else {
            c->state = BC_CONTAINED;
        }
    }
}

static void recontain(bc_state *s, int scp, const char *how) {
    bc_scp *c = &s->scp[scp];
    c->state = BC_CONTAINED;
    c->room = BC_SCP[scp].cell;
    c->integrity = 55;
    c->hold = 0;
    c->down = 0;
    if (scp == BC_S106 && c->due > s->day) c->due = (int16_t)s->day; /* the documents: a review after any breach */
    if (scp == BC_S079) { /* the doors it seized come back */
        int r;
        for (r = 0; r < BC_ROOMS; r++)
            if (s->locked[r] == BC_LOCK_079) s->locked[r] = BC_LOCK_OPEN;
    }
    s->reputation += 2;
    close_report(s, open_report(s, BC_REP_BREACH, scp), 0);
    say(s, BC_TONE_OK, BC_CUE_SUCCESS, "%s recontained%s.", BC_SCP[scp].name, how);
}

static void escape_surface(bc_state *s, int scp) {
    s->scp[scp].state = BC_MISSING;
    close_report(s, open_report(s, BC_REP_BREACH, scp), BC_FLAW_LOST);
    s->reputation -= 30;
    say(s, BC_TONE_ALERT, BC_CUE_ALARM, "%s escaped to the surface!", BC_SCP[scp].name);
}

static void step_toward(bc_state *s, bc_scp *c, int target, int ignoreLocks) {
    int n = target >= 0 ? hop(s, c->room, target, ignoreLocks) : -1;
    if (n >= 0) c->room = (uint8_t)n;
}

static void mtf_pressure(bc_state *s, int scp) {
    bc_scp *c = &s->scp[scp];
    if (bc_count(s, BC_U_MTF, c->room) >= 2) {
        if (++c->hold >= 3) recontain(s, scp, " by MTF Epsilon-11");
    } else {
        c->hold = 0;
    }
}

/* A knocked-out SCP is carried home by two or more armed staff in its room; left alone, it comes round. */
static void carry(bc_state *s, int scp) {
    bc_scp *c = &s->scp[scp];
    int cell = BC_SCP[scp].cell, i, next, carriers = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (is_armed(u) && !u->you && u->room == c->room && (u->state == BC_ST_RESPOND || u->state == BC_ST_IDLE)) carriers++;
    }
    if (carriers >= 2 && (next = hop(s, c->room, cell, 1)) >= 0) {
        int moved = 0;
        for (i = 0; i < BC_MAX_UNITS && moved < 4; i++) {
            bc_unit *u = &s->unit[i];
            if (!is_armed(u) || u->you || u->room != c->room || (u->state != BC_ST_RESPOND && u->state != BC_ST_IDLE)) continue;
            respond(u, next, scp);
            u->room = (uint8_t)next;
            moved++;
        }
        c->room = (uint8_t)next;
        if (c->room == cell) {
            recontain(s, scp, ": carried back to its cell");
            return;
        }
    }
    if (--c->down == 0) {
        c->hp = (uint8_t)((scp == BC_S049 ? BC_HP_049 : BC_HP_939) / 2);
        say(s, BC_TONE_ALERT, BC_CUE_ALARM, "%s came round in %s!", BC_SCP[scp].name, BC_ROOM[c->room].name);
    }
}

static void knock_out(bc_state *s, int scp) {
    bc_scp *c = &s->scp[scp];
    c->hp = 0;
    c->down = BC_DOWN_TICKS;
    say(s, BC_TONE_OK, BC_CUE_SUCCESS, "%s is down in %s. Carry it to its cell!", BC_SCP[scp].name, BC_ROOM[c->room].name);
}

int bc_scp_down(const bc_state *s, int scp) {
    return scp >= 0 && scp < BC_SCPS && s->scp[scp].state == BC_BREACHED && s->scp[scp].down > 0;
}

static int shootable(const bc_state *s, int scp, int room) {
    return (scp == BC_S049 || scp == BC_S939) && bc_scp_at(s, room, scp) && !s->scp[scp].down;
}

int bc_shoot_scp(bc_state *s, int scp, int damage) {
    bc_scp *c;
    if (scp != BC_S049 && scp != BC_S939) return 0;
    c = &s->scp[scp];
    if (c->state != BC_BREACHED || c->down || damage <= 0) return 0;
    c->hp = (uint8_t)(c->hp > damage ? c->hp - damage : 0);
    if (c->hp) return 0;
    knock_out(s, scp);
    return 1;
}

static void scp_act(bc_state *s, int scp) {
    bc_scp *c = &s->scp[scp];
    bc_unit *v;
    if (c->state != BC_BREACHED) return;
    if (c->down) { carry(s, scp); return; }
    switch (scp) {
    case BC_S173:
        mtf_pressure(s, scp);
        if (c->state != BC_BREACHED) return;
        /* Two or more watchers keep it still; a lone watcher dies when they blink. */
        if (bc_humans_at(s, c->room) >= 2) return;
        if (bc_humans_at(s, c->room) == 1) {
            if (rnd(s, 2) == 0 && (v = victim(s, c->room, 0)) != 0) kill_unit(s, v, "was killed by SCP-173");
            return;
        }
        step_toward(s, c, nearest_humans(s, c->room, 0), 0);
        break;
    case BC_S049:
        if (s->tick < c->next) return;
        c->next = (int16_t)(s->tick + 2);
        if ((v = victim(s, c->room, 1)) != 0) kill_unit(s, v, "was 'cured' by SCP-049");
        else step_toward(s, c, nearest_humans(s, c->room, 0), 0);
        break;
    case BC_S106:
        if (s->tick < c->next) return;
        c->next = (int16_t)(s->tick + 2);
        if ((v = victim(s, c->room, 0)) != 0) {
            kill_unit(s, v, "was taken by SCP-106");
            c->next = (int16_t)(s->tick + 6); /* back into the pocket dimension for a while */
        } else {
            int tries, r;
            for (tries = 0; tries < 12; tries++) {
                r = rnd(s, BC_ROOMS);
                if (BC_ROOM[r].kind != BC_K_GATE && bc_humans_at(s, r)) {
                    c->room = (uint8_t)r;
                    say(s, BC_TONE_ALERT, BC_CUE_NONE, "Corrosion spreading in %s.", BC_ROOM[r].name);
                    break;
                }
            }
        }
        break;
    case BC_S939:
        if (bc_humans_at(s, c->room)) {
            if (rnd(s, 2) == 0 && (v = victim(s, c->room, 0)) != 0) kill_unit(s, v, "was mauled by SCP-939");
        } else {
            step_toward(s, c, nearest_humans(s, c->room, 0), 0);
            if (rnd(s, 5) == 0) say(s, BC_TONE_CI, BC_CUE_NONE, "RADIO: \"Help! I'm hurt near %s!\"", BC_ROOM[c->room].name);
        }
        break;
    case BC_S079:
        if (bc_count(s, BC_U_RESEARCHER, BC_R_SERVERS)) {
            if (++c->hold >= 3) recontain(s, scp, ": servers rebooted");
            return;
        }
        if (rnd(s, 6) == 0) {
            int r = rnd(s, 2) == 0 ? BC_R_CHECKEZ : BC_R_CHECKLCZ;
            s->locked[r] = s->locked[r] ? BC_LOCK_OPEN : BC_LOCK_079;
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "SCP-079 %s %s.", s->locked[r] ? "locked" : "opened", BC_ROOM[r].name);
        }
        break;
    case BC_S008:
        if (!s->contaminated[BC_R_LAB008] && !instances(s)) {
            int r, any = 0;
            for (r = 0; r < BC_ROOMS; r++) any |= s->contaminated[r];
            if (!any) recontain(s, scp, ": site decontaminated");
        }
        break;
    case BC_S035: {
        int i, host = 0;
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s->unit[i].alive && s->unit[i].type == BC_U_INSTANCE && s->unit[i].goal == 35) host = 1;
        if (!host) recontain(s, scp, ": the mask was recovered");
        break;
    }
    default:
        break;
    }
    if (c->state == BC_BREACHED && BC_SCP[scp].mobile && scp != BC_S106 && BC_ROOM[c->room].kind == BC_K_GATE)
        escape_surface(s, scp);
}

/* ------------------------------------------------------------------ movement */
static int tesla_live(const bc_state *s, int room) {
    return s->power && s->tesla[room] && BC_ROOM[room].kind == BC_K_TESLA && s->scp[BC_S079].state != BC_BREACHED;
}

/* the first CI agent in a room speaks for the team */
static int first_ci(const bc_state *s, const bc_unit *u) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].type == BC_U_CI && s->unit[i].room == u->room) return &s->unit[i] == u;
    return 0;
}

static void move_unit(bc_state *s, bc_unit *u) {
    int ci = u->type == BC_U_CI, next;
    if (u->room == u->dest) return;
    if (ci && bc_armed_at(s, u->room)) return; /* pinned down in a firefight */
    next = hop(s, u->room, u->dest, passage(u));
    if (next < 0) return;
    if (ci && (blocked(s, next) || blocked(s, u->room))) {
        int door = blocked(s, next) ? next : u->room;
        if (++u->wait < 2) return;
        s->locked[door] = 0;
        u->wait = 0;
        say(s, BC_TONE_ALERT, BC_CUE_NONE, "Chaos Insurgency breached %s.", BC_ROOM[door].name);
    } else if (ci && next == u->dest && bc_room_level(next) >= 3 && BC_ROOM[next].scp >= 0) {
        /* a Level 3 chamber door: their stolen card is flagged, so they set charges (one tick to hold them) */
        if (++u->wait < 2) {
            if (first_ci(s, u)) say(s, BC_TONE_ALERT, BC_CUE_NONE, "CI setting charges on the %s door!", BC_ROOM[next].name);
            return;
        }
        u->wait = 0;
    }
    u->room = (uint8_t)next;
    if (is_hostile(u) && tesla_live(s, next)) {
        kill_unit(s, u, "was killed by the tesla gate");
        say(s, BC_TONE_OK, BC_CUE_TESLA, "Tesla gate fired in %s.", BC_ROOM[next].name);
    }
}

/* D-Class do not walk anywhere alone: they wait for an escort, then follow them. */
static int needs_escort(const bc_unit *u) {
    return u->alive && u->type == BC_U_DCLASS && !u->you && (u->state == BC_ST_MOVING || u->state == BC_ST_TASK) &&
           u->room != u->dest;
}

static void move_units(bc_state *s) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!u->alive || u->you) continue;
        if (needs_escort(u)) continue; /* moved with their escort, below */
        if (u->state == BC_ST_ARRIVING) {
            if (s->tick >= u->arrive) {
                u->state = BC_ST_MOVING;
                u->dest = u->home;
            }
            continue;
        }
        if (u->state == BC_ST_IDLE) continue;
        /* armed staff on their way somewhere stop for a fight they walk into, then carry on (their post: where they were going) */
        if (is_armed(u) && u->state == BC_ST_MOVING && !u->mole &&
            (bc_hostiles_at(s, u->room) || shootable(s, BC_S049, u->room) || shootable(s, BC_S939, u->room))) {
            uint8_t to = u->dest;
            respond(u, u->room, -1);
            u->post = to;
            continue;
        }
        /* rioters and the infected are held where armed staff stand over them (CI are pinned in move_unit) */
        if (u->state == BC_ST_HOSTILE && u->type != BC_U_CI && bc_armed_at(s, u->room)) continue;
        move_unit(s, u);
        if (u->state == BC_ST_MOVING && u->room == u->dest) u->state = BC_ST_IDLE;
    }
    /* a hostile and armed staff walking at each other meet in the doorway instead of swapping rooms */
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *h = &s->unit[i];
        int j;
        if (!is_hostile(h) || h->you || h->room == h->from) continue;
        for (j = 0; j < BC_MAX_UNITS; j++) {
            const bc_unit *e = &s->unit[j];
            if (is_armed(e) && e->from == h->room && e->room == h->from) {
                h->room = h->from;
                break;
            }
        }
    }
    /* escorted D-Class keep step with their guard; they are handed over at the door */
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *d = &s->unit[i];
        if (!needs_escort(d) || !d->led || d->escort < 0) continue;
        d->room = s->unit[(int)d->escort].room;
        if (d->room == d->dest) {
            d->led = 0;
            d->escort = -1;
            if (d->state == BC_ST_MOVING) d->state = BC_ST_IDLE;
        }
    }
}

/* ------------------------------------------------------------------ escorts */
static int escort_valid(const bc_state *s, const bc_unit *d) {
    const bc_unit *e;
    if (d->escort < 0) return 0;
    e = &s->unit[(int)d->escort];
    if (!is_armed(e) || e->you || e->mole == 2) return 0;
    if (e->state == BC_ST_ESCORT) return e->goal == d->dest;
    return e->state == BC_ST_TASK && d->state == BC_ST_TASK && e->task == d->task;
}

/* Hops from every room to `room` through open doors (-1: cut off). */
static void distances(const bc_state *s, int room, int dist[BC_ROOMS]);

/* The nearest of: a guard (or MTF) on the same test, a free guard (free MTF if no guard is
   near), or a guard escorting others to the same place (if still collecting, or passing by).
   A free one becomes an escort
   and goes back to post after. */
static int find_escort(bc_state *s, const bc_unit *d, const uint8_t *leading) {
    int i, best = -1, bestDist = 1000, dist[BC_ROOMS];
    distances(s, d->room, dist);
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *e = &s->unit[i];
        int dd = dist[e->room], ok;
        if (!is_armed(e) || e->you || dd < 0) continue;
        if (leading[i] && e->room != d->room) continue; /* already walking people: no turning back */
        ok = (d->state == BC_ST_TASK && e->state == BC_ST_TASK && e->task == d->task) ||
             (available(e) && !e->mole) || (e->state == BC_ST_ESCORT && e->goal == d->dest);
        if (e->type == BC_U_MTF && e->state != BC_ST_TASK) dd += 6; /* guards' job first; free MTF if none are near */
        if (ok && dd < bestDist) { bestDist = dd; best = i; }
    }
    if (best >= 0 && s->unit[best].state == BC_ST_IDLE) {
        bc_unit *e = &s->unit[best];
        e->post = e->room;
        e->state = BC_ST_ESCORT;
        e->goal = d->dest;
        e->hunt = -1;
    }
    return best;
}

static void escorts(bc_state *s) {
    int8_t pickup[BC_MAX_UNITS];
    uint8_t wards[BC_MAX_UNITS], leading[BC_MAX_UNITS];
    int i;
    memset(pickup, -1, sizeof pickup);
    memset(wards, 0, sizeof wards);
    memset(leading, 0, sizeof leading);
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *d = &s->unit[i];
        if (needs_escort(d) && d->led && escort_valid(s, d)) leading[(int)d->escort] = 1;
    }
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *d = &s->unit[i];
        if (!needs_escort(d)) {
            if (d->escort >= 0 || d->led) { d->escort = -1; d->led = 0; }
            continue;
        }
        if (!escort_valid(s, d)) { d->escort = -1; d->led = 0; }
        if (d->escort < 0) d->escort = (int8_t)find_escort(s, d, leading);
        if (d->escort < 0) continue;
        if (s->unit[(int)d->escort].room == d->room) d->led = 1;
        wards[(int)d->escort]++;
        if (!d->led && pickup[(int)d->escort] < 0) pickup[(int)d->escort] = (int8_t)d->room;
    }
    /* escorts collect their wards first, then walk them to the destination */
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *e = &s->unit[i];
        if (!e->alive) continue;
        if (e->state == BC_ST_ESCORT) {
            if (!wards[i]) stand_down(e);
            else e->dest = pickup[i] >= 0 ? (uint8_t)pickup[i] : e->goal;
        } else if (e->state == BC_ST_TASK && is_armed(e) && e->task >= 0) {
            e->dest = pickup[i] >= 0 ? (uint8_t)pickup[i] : s->sched[(int)e->task].room;
        }
    }
}

/* ------------------------------------------------------------------ patrols */
static void patrols(bc_state *s) {
    int i, k, have[2] = {0, 0}, used = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (u->alive && u->patrol) { have[u->type == BC_U_RESEARCHER]++; used |= 1 << (u->patrol - 1); }
    }
    /* keep BC_PATROLS of each walking: new ones start from home */
    for (k = 0; k < 2; k++)
        for (i = 0; i < BC_MAX_UNITS && have[k] < BC_PATROLS; i++) {
            bc_unit *u = &s->unit[i];
            int route = k * 2 + (used & (1 << (k * 2)) ? 1 : 0);
            if (u->type != (k ? BC_U_RESEARCHER : BC_U_GUARD) || u->patrol || u->mole || !available(u) || u->room != u->home) continue;
            if (used & (1 << route)) continue;
            u->patrol = (uint8_t)(route + 1);
            u->way = 0;
            u->wait = 0;
            used |= 1 << route;
            have[k]++;
        }
    /* idle patrols walk one room a tick and stop a little at each waypoint */
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        int target, next;
        if (!u->patrol || !available(u)) continue;
        target = ROUTE[u->patrol - 1][u->way % WAYPOINTS];
        if (u->room == target) {
            if (++u->wait >= 2) { u->wait = 0; u->way = (uint8_t)((u->way + 1) % WAYPOINTS); }
            continue;
        }
        next = hop(s, u->room, target, passage(u));
        if (next < 0) u->way = (uint8_t)((u->way + 1) % WAYPOINTS); /* door locked: skip it */
        else u->room = (uint8_t)next;
    }
}

/* ------------------------------------------------------------------ hostiles */
static void hostile_ai(bc_state *s) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!is_hostile(u) || u->you) continue;
        if (u->type == BC_U_CI) {
            if (u->room != u->goal) continue;
            if (BC_ROOM[u->goal].kind == BC_K_GATE) {
                u->alive = 0; /* exfiltrated */
                say(s, BC_TONE_CI, BC_CUE_NONE, "CI team withdrew through %s.", BC_ROOM[u->goal].name);
                continue;
            }
            if (bc_armed_at(s, u->room)) continue; /* held off at the target */
            if (++u->wait >= 3) {
                int scp = BC_ROOM[u->goal].scp, gate = rnd(s, 2) ? BC_R_GATEA : BC_R_GATEB;
                if (scp >= 0 && s->scp[scp].state == BC_CONTAINED) {
                    if (BC_SCP[scp].mobile || scp == BC_S008 || scp == BC_S079) breach(s, scp, "was released by the Chaos Insurgency");
                    else {
                        s->scp[scp].state = BC_MISSING;
                        s->reputation -= 15;
                        if (open_report(s, BC_REP_RAID, -1) >= 0) s->report[open_report(s, BC_REP_RAID, -1)].flaws |= BC_FLAW_LOST;
                        say(s, BC_TONE_ALERT, BC_CUE_ALARM, "The Chaos Insurgency stole %s!", BC_SCP[scp].name);
                    }
                } else if (u->goal == BC_R_SERVERS) {
                    s->funds -= 60;
                    say(s, BC_TONE_ALERT, BC_CUE_NONE, "CI copied the site database. Losses: 60k.");
                }
                {
                    int j;
                    for (j = 0; j < BC_MAX_UNITS; j++)
                        if (s->unit[j].alive && s->unit[j].type == BC_U_CI && s->unit[j].goal == u->goal) {
                            s->unit[j].goal = (uint8_t)gate;
                            s->unit[j].dest = (uint8_t)gate;
                            s->unit[j].wait = 0;
                        }
                }
            }
        } else if (u->type == BC_U_INSTANCE) {
            if (!bc_humans_at(s, u->room)) {
                int t = nearest_humans(s, u->room, 0);
                if (t >= 0) u->dest = (uint8_t)t;
            }
        } else if (u->state == BC_ST_HOSTILE && u->type == BC_U_DCLASS) {
            if (u->room == u->goal) {
                u->alive = 0;
                s->reputation -= 6;
                say(s, BC_TONE_ALERT, BC_CUE_ALARM, "D-%d escaped through %s.", u->number, BC_ROOM[u->room].name);
                if (open_report(s, BC_REP_RIOT, -1) >= 0) s->report[open_report(s, BC_REP_RIOT, -1)].flaws |= BC_FLAW_ESCAPE;
            }
        }
    }
}

/* ------------------------------------------------------------------ security response */
/* Hops from every room to `room` (-1: unreachable through open doors; with `cards`, alert locks open). */
static void reach(const bc_state *s, int room, int dist[BC_ROOMS], int cards) {
    int queue[BC_ROOMS], head = 0, tail = 0, i;
    for (i = 0; i < BC_ROOMS; i++) dist[i] = -1;
    dist[room] = 0;
    queue[tail++] = room;
    while (head < tail) {
        int r = queue[head++];
        for (i = 0; i < s->linkCount[r]; i++) {
            int n = s->links[r][i];
            if (dist[n] >= 0 || (blocked(s, n) && !(cards && card_opens(s, n)))) continue;
            dist[n] = dist[r] + 1;
            queue[tail++] = n;
        }
    }
}

static void distances(const bc_state *s, int room, int dist[BC_ROOMS]) { reach(s, room, dist, 0); }

/* Send up to `want` free units of a type (nearest first, within maxHops) to fight in a room. */
static int dispatch(bc_state *s, int type, int room, int want, int maxHops, int scp) {
    int dist[BC_ROOMS], sent = 0;
    distances(s, room, dist);
    while (sent < want) {
        int i, best = -1, bestDist = 1000;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            int d = dist[u->room];
            if (u->type != type || !available(u) || u->mole || d < 0 || d > maxHops) continue;
            if (d < bestDist) { bestDist = d; best = i; }
        }
        if (best < 0) break;
        respond(&s->unit[best], room, scp);
        sent++;
    }
    return sent;
}

/* Guards answer threats near their posts on their own; responders follow their target and go back when it is over. */
static void security(bc_state *s) {
    int room, i, k;
    for (room = 0; room < BC_ROOMS; room++) {
        /* a loose SCP-049 or SCP-939 counts as three */
        int hostiles = bc_hostiles_at(s, room) + 3 * (shootable(s, BC_S049, room) + shootable(s, BC_S939, room)), coming = 0, sent;
        if (!hostiles) continue;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            if (is_armed(u) && (u->room == room || (u->state == BC_ST_RESPOND && u->dest == room))) coming++;
        }
        if (coming > hostiles) continue;
        sent = dispatch(s, BC_U_GUARD, room, hostiles + 1 - coming, 2, -1);
        if (sent) say(s, BC_TONE_INFO, BC_CUE_NONE, "%d guard%s responding to %s.", sent, sent > 1 ? "s" : "", BC_ROOM[room].name);
    }
    for (k = 0; k < BC_SCPS; k++) { /* a knocked-out SCP needs two to carry it */
        int have = 0;
        if (!bc_scp_down(s, k)) continue;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            if (is_armed(u) && !u->you && (u->room == s->scp[k].room || (u->state == BC_ST_RESPOND && u->hunt == k))) have++;
        }
        if (have < 2 && dispatch(s, BC_U_GUARD, s->scp[k].room, 2 - have, BC_ROOMS, k) + have < 2)
            dispatch(s, BC_U_MTF, s->scp[k].room, 1, BC_ROOMS, k);
    }
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!u->alive || u->state != BC_ST_RESPOND || u->force) continue; /* task forces run themselves (forces) */
        if (u->hunt >= 0) {
            const bc_scp *c = &s->scp[(int)u->hunt];
            if (c->state != BC_BREACHED) stand_down(u);
            else u->dest = c->room;
            continue;
        }
        if (u->room != u->dest || bc_hostiles_at(s, u->room)) continue;
        {   /* this room is clear: take the next threat within two rooms, else go back to post */
            int dist[BC_ROOMS], r, best = -1;
            distances(s, u->room, dist);
            for (r = 0; r < BC_ROOMS; r++)
                if (dist[r] > 0 && dist[r] <= 2 && bc_hostiles_at(s, r) && (best < 0 || dist[r] < dist[best])) best = r;
            if (best >= 0) u->dest = (uint8_t)best;
            else stand_down(u);
        }
    }
}

/* Hostiles shoot armed staff first. */
static bc_unit *target_for(bc_state *s, int room) {
    int i, n = 0, pick;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_armed(&s->unit[i]) && !s->unit[i].you && s->unit[i].room == room) n++;
    if (!n) return victim(s, room, 0);
    pick = rnd(s, n);
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_armed(&s->unit[i]) && !s->unit[i].you && s->unit[i].room == room && pick-- == 0) return &s->unit[i];
    return 0;
}

/* Armed staff fire on hostiles and SCP-939; hostiles strike back. */
static void combat(bc_state *s) {
    int room, i, j, shots = 0, loud = -1;
    for (room = 0; room < BC_ROOMS; room++) {
        int hostiles = bc_hostiles_at(s, room), armed = bc_armed_at(s, room);
        int beast = shootable(s, BC_S939, room) ? BC_S939 : shootable(s, BC_S049, room) ? BC_S049 : -1;
        s->fight[room] = 0;
        if (!hostiles && beast < 0) continue;
        if (armed) {
            s->fight[room] = 1;
            if (loud < 0 || bc_hostiles_at(s, loud) < hostiles) loud = room;
        }
        for (i = 0; i < BC_MAX_UNITS; i++) {
            bc_unit *a = &s->unit[i];
            int chance, dmg;
            if (!is_human(a) || a->room != room || is_hostile(a) || a->you) continue; /* the player aims for themselves */
            if (a->type != BC_U_GUARD && a->type != BC_U_MTF) continue;
            chance = a->type == BC_U_MTF ? 75 : 50 + 12 * s->armory;
            dmg = a->type == BC_U_MTF ? 2 : 1;
            shots++;
            if (rnd(s, 100) >= chance) continue;
            for (j = 0; j < BC_MAX_UNITS; j++) {
                bc_unit *t = &s->unit[j];
                if (!is_hostile(t) || t->room != room) continue;
                if (t->type == BC_U_DCLASS) { /* rioters are subdued, not shot */
                    t->state = BC_ST_MOVING;
                    t->dest = t->home;
                    say(s, BC_TONE_OK, BC_CUE_NONE, "D-%d subdued in %s.", t->number, BC_ROOM[room].name);
                } else if (t->hp <= dmg && t->type == BC_U_CI && bc_armed_at(s, room) >= 2 && rnd(s, 100) < 40) {
                    t->alive = 0; /* surrenders */
                    s->captured++;
                    s->research += 4;
                    s->weekResearch += 4;
                    s->dayResearch += 4;
                    say(s, BC_TONE_OK, BC_CUE_SUCCESS, "CI agent captured in %s. Intel: +4 RP.", BC_ROOM[room].name);
                } else if (t->hp <= dmg) {
                    kill_unit(s, t, t->type == BC_U_CI ? "was neutralised" : "was put down");
                } else {
                    t->hp = (uint8_t)(t->hp - dmg);
                }
                dmg = 0;
                break;
            }
            if (dmg && beast >= 0 && bc_shoot_scp(s, beast, dmg)) beast = -1;
        }
        /* hostiles attack */
        for (i = 0; i < BC_MAX_UNITS; i++) {
            bc_unit *h = &s->unit[i], *v;
            if (!is_hostile(h) || h->room != room) continue;
            if (h->type == BC_U_DCLASS) continue;
            if (rnd(s, 100) >= (h->type == BC_U_CI ? 30 : 35)) continue;
            v = h->type == BC_U_CI ? target_for(s, room) : victim(s, room, 0);
            while (v && is_hostile(v)) v = 0;
            if (!v) continue;
            if (v->type == BC_U_GUARD && s->armory >= 2 && rnd(s, 3) == 0) continue; /* body armour */
            if (v->hp > 1) { v->hp--; continue; }
            if (h->type == BC_U_INSTANCE && v->type != BC_U_MTF && v->type != BC_U_SPECIALIST && v->type != BC_U_CI &&
                !v->you && !v->infected && rnd(s, 2)) {
                char name[24];
                unit_label(v, name, sizeof name);
                say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s was bitten in %s.", name, BC_ROOM[room].name);
                infect(s, v);
            } else {
                kill_unit(s, v, h->type == BC_U_CI ? "was shot by CI" : "was killed by an instance");
            }
        }
    }
    if (loud >= 0 && s->tick % 2 == 0)
        say(s, BC_TONE_ALERT, BC_CUE_GUNFIRE, "FIREFIGHT in %s: %d staff vs %d.", BC_ROOM[loud].name, bc_armed_at(s, loud),
            bc_hostiles_at(s, loud) + shootable(s, BC_S939, loud) + shootable(s, BC_S049, loud));
    (void)shots;
}

/* ------------------------------------------------------------------ SCP-008 */
static int immune(const bc_unit *u) { return u->type == BC_U_MTF || u->type == BC_U_SPECIALIST || u->type == BC_U_CI; }

/* Infected: the clock starts. Staff are Class E (Medical will find it); D-Class are not screened. */
static void infect(bc_state *s, bc_unit *u) {
    if (!is_human(u) || immune(u) || u->infected) return;
    u->infected = 1;
    if (is_staff(u->type) && !u->you && !u->classE) {
        u->classE = (uint8_t)(BC_S008 + 1);
        u->screen = 0;
        u->patrol = 0;
        s->dayExposed++;
    }
}

int bc_burn_toll(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (is_human(&s->unit[i]) && !is_hostile(&s->unit[i]) && s->unit[i].room == room) n++;
    return n;
}

int bc_isolated(const bc_state *s) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].classE && s->unit[i].screen == BC_ISOLATED) n++;
    return n;
}

int bc_force(const bc_state *s, int force) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].force == force) n++;
    return n;
}

/* Incineration: the room is clean, and everything in it that breathes is dead (SCP-035's host walks out). */
static void incinerate(bc_state *s, int room, const char *what) {
    int i, dead = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!u->alive || u->state == BC_ST_ARRIVING || u->room != room) continue;
        if (u->type == BC_U_INSTANCE && u->goal == 35) continue;
        if (u->type != BC_U_INSTANCE) dead++;
        kill_unit(s, u, u->type == BC_U_INSTANCE ? "was burned" : u->you ? "was incinerated" : 0);
    }
    s->contaminated[room] = 0;
    if (dead) say(s, BC_TONE_ALERT, BC_CUE_ALARM, "%s in %s: %d killed.", what, BC_ROOM[room].name, dead);
    else say(s, BC_TONE_OK, BC_CUE_CLICK, "%s in %s.", what, BC_ROOM[room].name);
}

static int any_contamination(const bc_state *s) {
    int r;
    for (r = 0; r < BC_ROOMS; r++)
        if (s->contaminated[r]) return 1;
    return 0;
}

static void outbreak(bc_state *s) {
    int r, i;
    /* the lab's own measures: after a breach, and when the power has been out eight hours */
    if (s->power) s->powerOut = 0;
    else if (s->powerOut < 1000) s->powerOut++;
    if (s->burnAt && s->tick >= s->burnAt) {
        s->burnAt = 0;
        if (!s->contaminated[BC_R_LAB008]) ; /* already burned out (DECON) */
        else if (s->power) incinerate(s, BC_R_LAB008, "Incinerators fired");
        else say(s, BC_TONE_ALERT, BC_CUE_ALARM, "SCP-008 lab incinerators failed: no power.");
    }
    if (s->powerOut == BC_008_BLACKOUT && s->scp[BC_S008].state != BC_MISSING)
        incinerate(s, BC_R_LAB008, "8 hours without power: incinerators fired");
    /* the clock runs for everyone infected */
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        char name[24];
        if (!u->alive || !u->infected || u->type == BC_U_INSTANCE) continue;
        if (u->infected < 255) u->infected++;
        if (u->you && u->infected == BC_008_SYMPTOMS) say(s, BC_TONE_ALERT, BC_CUE_NONE, "You are feverish: SCP-008 symptoms.");
        if (u->infected < BC_008_TURN) continue;
        if (u->you) {
            kill_unit(s, u, "succumbed to SCP-008");
            continue;
        }
        if (u->classE && u->screen == BC_ISOLATED) {
            kill_unit(s, u, "died in SCP-008 isolation");
            continue;
        }
        unit_label(u, name, sizeof name);
        say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s turned in %s.", name, BC_ROOM[u->room].name);
        u->type = BC_U_INSTANCE;
        u->state = BC_ST_HOSTILE;
        u->hp = HP[BC_U_INSTANCE];
        u->task = -1;
        u->goal = 8;
        u->classE = u->screen = 0;
        u->escort = -1;
        u->led = 0;
        s->dayDeaths++;
        s->totalDeaths++;
    }
    /* with no Director (the first-person roles), the site calls Beta-7 itself for contamination the lab didn't burn */
    if (s->role != BC_ROLE_DIRECTOR && any_contamination(s) && !s->burnAt) bc_order(s, BC_O_BETA7, 0, 0);
    if (s->role != BC_ROLE_DIRECTOR && s->alert == BC_ALERT_RED) bc_order(s, BC_O_NU7, 0, 0);
    if (s->scp[BC_S008].state != BC_BREACHED) return;
    if (s->tick >= s->nextSpread) {
        int frontier[BC_ROOMS * BC_MAX_LINKS], n = 0;
        s->nextSpread = (int16_t)(s->tick + 6);
        for (r = 0; r < BC_ROOMS; r++) {
            if (!s->contaminated[r]) continue;
            for (i = 0; i < s->linkCount[r]; i++) {
                int t = s->links[r][i];
                if (!s->contaminated[t] && !blocked(s, t) && !blocked(s, r)) frontier[n++] = t;
            }
        }
        if (n) {
            int t = frontier[rnd(s, n)];
            s->contaminated[t] = 1;
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "SCP-008 contamination reached %s.", BC_ROOM[t].name);
        }
    }
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        char name[24];
        if (!is_human(u) || !s->contaminated[u->room] || immune(u) || u->infected) continue;
        if (rnd(s, 100) >= 20) continue;
        infect(s, u);
        if (u->you) say(s, BC_TONE_ALERT, BC_CUE_ALARM, "You breathed SCP-008. You are infected.");
        else if (is_staff(u->type)) {
            unit_label(u, name, sizeof name);
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s infected in %s: Class E.", name, BC_ROOM[u->room].name);
        }
    }
}

/* ------------------------------------------------------------------ task forces */
/* A contained cell Alpha-45 should work on: the weakest below BC_ALPHA45_FIX, or -1. */
static int weakest_cell(const bc_state *s, int below) {
    int scp, best = -1;
    for (scp = 0; scp < BC_SCPS; scp++) {
        const bc_scp *c = &s->scp[scp];
        if (c->state != BC_CONTAINED || scp == BC_S914 || scp == BC_S012 || c->integrity >= below) continue;
        if (best < 0 || c->integrity < s->scp[best].integrity) best = scp;
    }
    return best;
}

/* Is there anything for a task force to do in this room? */
static int force_target(const bc_state *s, int force, int room) {
    int i, k;
    switch (force) {
    case BC_FORCE_BETA7:
        if (s->contaminated[room]) return 1;
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s->unit[i].alive && s->unit[i].type == BC_U_INSTANCE && s->unit[i].goal != 35 && s->unit[i].room == room) return 1;
        return 0;
    case BC_FORCE_NU7:
        if (bc_hostiles_at(s, room)) return 1;
        for (k = 0; k < BC_SCPS; k++)
            if (s->scp[k].state == BC_BREACHED && BC_SCP[k].mobile && k != BC_S106 && s->scp[k].room == room) return 1;
        return 0;
    default: {
        int scp = weakest_cell(s, BC_ALPHA45_FIX);
        return scp >= 0 && BC_SCP[scp].cell == room;
    }
    }
}

static int force_work(const bc_state *s, int force) {
    int r;
    for (r = 0; r < BC_ROOMS; r++)
        if (force_target(s, force, r)) return 1;
    return 0;
}

int bc_force_ok(const bc_state *s, int force) {
    static const int cost[BC_FORCES] = {0, BC_COST_BETA7, BC_COST_NU7, BC_COST_ALPHA45};
    if (force <= BC_FORCE_NONE || force >= BC_FORCES || !s->forceCalls[force] || bc_force(s, force) || s->funds < cost[force]) return 0;
    switch (force) {
    case BC_FORCE_BETA7: return s->scp[BC_S008].state == BC_BREACHED || any_contamination(s) || instances(s);
    case BC_FORCE_NU7: return s->alert == BC_ALERT_RED;
    default: return weakest_cell(s, BC_ALPHA45_CALL) >= 0 && s->alert < BC_ALERT_ORANGE;
    }
}

static void call_force(bc_state *s, int force) {
    static const struct { uint8_t type, gate, squad, eta; uint16_t cost; const char *line; } F[BC_FORCES] = {
        {0, 0, 0, 0, 0, ""},
        {BC_U_MTF, BC_R_GATEB, BC_BETA7_SQUAD, 3, BC_COST_BETA7, "MTF Beta-7 (biohazard) inbound to Gate B in 30 min."},
        {BC_U_MTF, BC_R_GATEA, BC_NU7_SQUAD, BC_NU7_ETA, BC_COST_NU7, "MTF Nu-7 \"Hammer Down\" inbound to Gate A in 1 hour."},
        {BC_U_SPECIALIST, BC_R_GATEA, BC_ALPHA45_SQUAD, 2, BC_COST_ALPHA45, "MTF Alpha-45 (repair) inbound to Gate A in 20 min."},
    };
    int i;
    s->funds -= F[force].cost;
    s->forceCalls[force]--;
    for (i = 0; i < F[force].squad; i++) {
        bc_unit *u = spawn(s, F[force].type, F[force].gate);
        if (!u) break;
        u->force = (uint8_t)force;
        u->home = F[force].gate;
        u->state = BC_ST_ARRIVING;
        u->arrive = (int16_t)(s->tick + F[force].eta);
    }
    if (force == BC_FORCE_NU7) s->reputation -= 2; /* the O5 note that the site needed them */
    say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "%s", F[force].line);
}

/* Task forces run themselves: each member goes for the nearest job of its force, works it, and leaves through
   its gate when there is none left. Beta-7 clean a contaminated room in a few ticks (contaminated[] counts
   their work); Alpha-45 add integrity to the cell they stand in; Nu-7 just fight (combat and MTF holds). */
static void forces(bc_state *s) {
    static const char *const name[BC_FORCES] = {"", "Beta-7", "Nu-7", "Alpha-45"};
    int i, r, f, left[BC_FORCES] = {0}, work[BC_FORCES] = {0};
    for (r = 0; r < BC_ROOMS; r++) {
        int beta = 0, alpha = 0;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            if (!u->alive || u->state == BC_ST_ARRIVING || u->room != r) continue;
            beta += u->force == BC_FORCE_BETA7;
            alpha += u->force == BC_FORCE_ALPHA45;
        }
        if (beta && s->contaminated[r] && !bc_hostiles_at(s, r) && ++s->contaminated[r] > BC_BETA7_WORK) {
            s->contaminated[r] = 0;
            say(s, BC_TONE_OK, BC_CUE_SUCCESS, "Beta-7 decontaminated %s.", BC_ROOM[r].name);
        }
        if (alpha && BC_ROOM[r].scp >= 0) {
            bc_scp *c = &s->scp[(int)BC_ROOM[r].scp];
            if (c->state == BC_CONTAINED && c->integrity < 100) {
                c->integrity = (uint8_t)clamp(c->integrity + 2 * alpha, 0, 100);
                if (c->integrity >= BC_ALPHA45_FIX && c->integrity - 2 * alpha < BC_ALPHA45_FIX)
                    say(s, BC_TONE_OK, BC_CUE_SUCCESS, "Alpha-45 restored %s containment (%d%%).", BC_SCP[(int)BC_ROOM[r].scp].name, c->integrity);
            }
        }
    }
    for (f = 1; f < BC_FORCES; f++) work[f] = force_work(s, f);
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        int dist[BC_ROOMS], best = -1;
        f = u->force;
        if (!u->alive || !f || u->state == BC_ST_ARRIVING || u->you) continue;
        if (!work[f]) { /* done: out through their gate */
            if (u->room == u->home) { u->alive = 0; left[f]++; continue; }
            u->state = BC_ST_MOVING;
            u->dest = u->home;
            u->hunt = -1;
            continue;
        }
        if (f != BC_FORCE_ALPHA45 && bc_hostiles_at(s, u->room)) best = u->room; /* fight where they stand */
        else if (force_target(s, f, u->room)) best = u->room;
        else {
            reach(s, u->room, dist, 1);
            for (r = 0; r < BC_ROOMS; r++)
                if (dist[r] >= 0 && force_target(s, f, r) && (best < 0 || dist[r] < dist[best])) best = r;
        }
        u->state = f == BC_FORCE_ALPHA45 ? BC_ST_MOVING : BC_ST_RESPOND;
        u->dest = (uint8_t)(best >= 0 ? best : u->room);
        u->post = u->home;
        u->hunt = -1;
        if (f == BC_FORCE_ALPHA45 && u->room == u->dest) u->state = BC_ST_IDLE;
    }
    for (f = 1; f < BC_FORCES; f++)
        if (left[f]) say(s, BC_TONE_OK, BC_CUE_NONE, "MTF %s has left the site.", name[f]);
}

/* ------------------------------------------------------------------ tests */
/* Everyone goes home; one of the test's guards walks the D-Class back to the cells. */
static void release_test(bc_state *s, int slot) {
    int i, escort = -1;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (escort < 0 && is_armed(u) && !u->you && u->task == slot && u->state == BC_ST_TASK) escort = i;
    }
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!u->alive || u->task != slot || u->state != BC_ST_TASK || i == escort) continue;
        send_home(u);
        if (u->type == BC_U_DCLASS && u->room != u->home && escort >= 0) {
            bc_unit *e = &s->unit[escort];
            u->escort = (int8_t)escort;
            u->led = e->room == u->room;
            e->state = BC_ST_ESCORT;
            e->task = -1;
            e->goal = u->home;
            e->post = e->home;
        }
    }
    if (escort >= 0 && s->unit[escort].state == BC_ST_TASK) send_home(&s->unit[escort]);
    s->sched[slot].state = BC_SCH_EMPTY;
}

/* A test that never ran goes back on the board: an upkeep job still due, an O5 approval still good. */
static void drop_test(bc_state *s, int slot) {
    int i;
    for (i = 0; i < BC_BOARD; i++)
        if (s->board[i].used && s->board[i].test == s->sched[slot].test) { s->board[i].used = 0; break; }
    release_test(s, slot);
}

static int claimed(const bc_state *s, int slot, int type, int present) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (u->alive && u->task == slot && u->state == BC_ST_TASK && u->type == type && (!present || u->room == s->sched[slot].room)) n++;
    }
    return n;
}

static void claim(bc_state *s, int slot, int type, int want) {
    int i, have = claimed(s, slot, type, 0), pass;
    /* prefer units at home, then posted units */
    for (pass = 0; pass < 2 && have < want; pass++)
        for (i = 0; i < BC_MAX_UNITS && have < want; i++) {
            bc_unit *u = &s->unit[i];
            if (u->type != type || !available(u) || (pass == 0 && u->room != u->home)) continue;
            u->state = BC_ST_TASK;
            u->task = (int8_t)slot;
            u->dest = s->sched[slot].room;
            have++;
        }
}

/* ------------------------------------------------------------------ Class E */
int bc_screen_ticks(int scp) { return scp == BC_S012 || scp == BC_S035 ? 12 : 6; }
int bc_psych_fail(int scp) { return scp == BC_S035 ? 25 : scp == BC_S012 ? 15 : 0; }

int bc_class_e(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].classE && (room < 0 || s->unit[i].room == room)) n++;
    return n;
}

/* Staff (and the player) in a room come out Class E. Returns how many were newly exposed. */
static int expose_room(bc_state *s, int room, int scp) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!u->alive || u->room != room || u->classE || !is_staff(u->type) || u->state == BC_ST_HOSTILE || u->state == BC_ST_ARRIVING) continue;
        u->classE = (uint8_t)(scp + 1);
        u->screen = 0;
        u->patrol = 0;
        n++;
    }
    if (n) {
        int k = file_report(s, BC_REP_EXPOSURE, scp, room);
        if (k >= 0) {
            s->report[k].count = (uint8_t)n;
            close_report(s, k, 0);
        }
        s->dayExposed += n;
        say(s, BC_TONE_ALERT, BC_CUE_NONE, "%d staff exposed to %s: Class E, to Medical.", n, BC_SCP[scp].name);
    }
    return n;
}

/* Class E staff walk to the Medical Bay when free, and are screened there a few at a time. */
static void quarantine(bc_state *s) {
    int i, beds = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        int scp;
        char name[24];
        if (!u->alive || !u->classE || u->screen == BC_ISOLATED) continue; /* isolation is not a bed */
        scp = u->classE - 1;
        if (u->room != BC_R_MEDBAY) {
            if (u->you) continue;
            if (u->state == BC_ST_IDLE || (u->state == BC_ST_MOVING && u->dest != BC_R_MEDBAY && !u->mole)) {
                u->state = BC_ST_MOVING;
                u->dest = BC_R_MEDBAY;
                u->task = -1;
                u->patrol = 0;
            }
            continue;
        }
        if (!u->you && u->state != BC_ST_IDLE) continue; /* still on a call (a fight, an escort) */
        if (beds >= BC_MEDBAY_BEDS) continue;            /* waiting for a bed */
        beds++;
        if (++u->screen < bc_screen_ticks(scp)) continue;
        unit_label(u, name, sizeof name);
        if (u->infected && !u->you) { /* SCP-008: no cure on site */
            u->screen = BC_ISOLATED;
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s tested positive for SCP-008: isolation.", name);
            continue;
        }
        u->classE = 0;
        u->screen = 0;
        if (!u->you && rnd(s, 100) < bc_psych_fail(scp)) {
            u->alive = 0;
            s->dayReassigned++;
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s failed psych eval (%s): reassigned.", name, BC_SCP[scp].name);
            continue;
        }
        if (u->you) say(s, BC_TONE_OK, BC_CUE_NONE, "Medical cleared you: back on duty.");
        else {
            say(s, BC_TONE_OK, BC_CUE_NONE, "%s cleared by Medical.", name);
            send_home(u);
        }
    }
}

static void finish_test(bc_state *s, int slot) {
    bc_sched *t = &s->sched[slot];
    const bc_test_info *info = &BC_TEST[t->test];
    bc_scp *c = &s->scp[info->scp];
    int i, risk = info->risk, lost = 0, room = t->room;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (u->alive && u->task == slot && u->type == BC_U_DCLASS && rnd(s, 100) < info->lethal) {
            kill_unit(s, u, 0);
            lost++;
        }
    }
    s->research += info->research;
    s->weekResearch += info->research;
    s->dayResearch += info->research;
    s->funds += info->funds;
    s->dayFunds += info->funds;
    s->dayTests++;
    s->totalTests++;
    if (!info->maintenance) s->reputation += 1;
    c->integrity = (uint8_t)clamp(c->integrity + info->integrity, 0, 100);
    if (info->maintenance) {
        c->due = (int16_t)(s->day + BC_SCP[info->scp].upkeep);
        say(s, BC_TONE_OK, BC_CUE_SUCCESS, "%s done: %s secured. Next due day %d.", info->name, BC_SCP[info->scp].name, c->due);
    } else if (lost) {
        say(s, BC_TONE_INFO, BC_CUE_NONE, "%s done. %d D-Class terminated. +%d RP.", info->name, lost, info->research);
    } else {
        say(s, BC_TONE_OK, BC_CUE_SUCCESS, "%s complete. +%d RP.", info->name, info->research);
    }
    if (c->integrity < 50) risk += (50 - c->integrity) / 2;
    risk -= claimed(s, slot, BC_U_MTF, 1) * 4;
    risk = odds(risk, BC_ROLE[s->role].breaches);
    if (info->scp == BC_S914 || info->scp == BC_S012) risk = 0; /* nothing to break out */
    if (risk > 0 && rnd(s, 100) < risk) {
        if (info->scp == BC_S939) { /* a botched move: the specialists' pulse monitors go flat and the breach declares itself */
            for (i = 0; i < BC_MAX_UNITS; i++) {
                bc_unit *u = &s->unit[i];
                if (u->alive && u->task == slot && u->type == BC_U_SPECIALIST && u->room == t->room) {
                    kill_unit(s, u, "was taken by SCP-939: pulse monitors flat");
                    break;
                }
            }
        }
        release_test(s, slot);
        if (info->exposes) expose_room(s, room, info->scp);
        breach(s, info->scp, info->scp == BC_S939 && info->maintenance ? "got loose in the cell rotation: breach declared automatically"
                             : info->maintenance ? "broke out during upkeep" : "broke out during testing");
    } else {
        release_test(s, slot);
        if (info->exposes) expose_room(s, room, info->scp);
    }
}

static void run_schedule(bc_state *s) {
    int slot, k;
    for (slot = 0; slot < BC_SCHEDULE; slot++) {
        bc_sched *t = &s->sched[slot];
        const bc_test_info *info = &BC_TEST[t->test];
        if (t->state == BC_SCH_EMPTY) continue;
        if (s->scp[info->scp].state != BC_CONTAINED) {
            say(s, BC_TONE_INFO, BC_CUE_NONE, "%s called off: %s is not contained.", info->name, BC_SCP[info->scp].name);
            drop_test(s, slot);
            continue;
        }
        if (t->state == BC_SCH_PENDING && s->tick >= t->start) {
            /* held while an orange or red alert covers its zone */
            if (s->alert == BC_ALERT_RED || (s->alert == BC_ALERT_ORANGE && BC_ROOM[t->room].zone == s->alertZone)) {
                if (s->tick == t->start) say(s, BC_TONE_INFO, BC_CUE_NONE, "%s held: alert %s.", info->name, BC_ALERT_NAME[s->alert]);
                continue;
            }
            t->start = (int16_t)s->tick; /* a held test starts late */
            t->state = BC_SCH_GATHER;
            say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "Personnel to %s for %s.", BC_ROOM[t->room].name, info->name);
        }
        if (t->state == BC_SCH_GATHER) {
            int ready = 1;
            for (k = 0; k < BC_CREW; k++) {
                claim(s, slot, k, info->need[k]);
                if (claimed(s, slot, k, 1) < info->need[k]) ready = 0;
            }
            if (ready) {
                t->state = BC_SCH_RUNNING;
                t->timer = info->ticks;
            } else if (s->tick > t->start + 24) {
                s->reputation -= 2;
                say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s cancelled: staff never arrived.", info->name);
                drop_test(s, slot);
            }
        } else if (t->state == BC_SCH_RUNNING) {
            int ok = 1;
            for (k = 0; k < BC_CREW; k++)
                if (claimed(s, slot, k, 1) < info->need[k]) ok = 0;
            if (!ok) {
                /* SCP-173's three-person rule: three in the cell, one working while two watch it. Down to two
                   (nobody left to watch while one moves or blinks), it moves. */
                int present = 0, watchless;
                for (k = 0; k < BC_CREW; k++) present += claimed(s, slot, k, 1);
                watchless = t->room == BC_R_CELL173 && present < 3;
                s->reputation -= 1;
                say(s, BC_TONE_ALERT, BC_CUE_NONE, "%s aborted%s.", info->name, watchless ? ": nobody watching SCP-173" : "");
                if (watchless) {
                    bc_unit *v = victim(s, t->room, 0);
                    if (v) kill_unit(s, v, "was killed by SCP-173");
                }
                drop_test(s, slot);
                if (watchless && rnd(s, 100) < 50) breach(s, BC_S173, "got out while nobody watched");
            } else if (--t->timer <= 0) {
                finish_test(s, slot);
            }
        }
    }
}

/* ------------------------------------------------------------------ site events */
static void plan_raid(bc_state *s) {
    s->raidAt = -1;
    if (s->day >= 3 && rnd(s, 100) < odds(30 + s->day * 2, BC_ROLE[s->role].raids)) s->raidAt = (int16_t)(18 + rnd(s, 60));
}

/* Chaos agents come in at a gate (-1: either) and head for an SCP to steal. n 0: the usual size. */
static int raid_at(bc_state *s, int gate, int n) {
    static const uint8_t targets[] = {BC_R_CELL173, BC_R_LAB008, BC_R_SCP079, BC_R_CELL914, BC_R_CELL035,
                                      BC_R_CELL012, BC_R_SERVERS, BC_R_CELL049, BC_R_STORAGE939};
    int goal, i, tries = 0, made = 0;
    if (gate < 0) gate = rnd(s, 2) ? BC_R_GATEA : BC_R_GATEB;
    do {
        goal = targets[rnd(s, (int)sizeof targets)];
    } while (BC_ROOM[goal].scp >= 0 && s->scp[(int)BC_ROOM[goal].scp].state != BC_CONTAINED && ++tries < 10);
    if (n <= 0) n = 3 + s->day / 10 + rnd(s, 2);
    for (i = 0; i < n; i++) {
        bc_unit *u = spawn(s, BC_U_CI, gate);
        if (!u) break;
        u->state = BC_ST_HOSTILE;
        u->goal = u->dest = (uint8_t)goal;
        made++;
    }
    if (made) {
        int k = file_report(s, BC_REP_RAID, -1, gate);
        if (k >= 0) s->report[k].count = (uint8_t)(s->report[k].count + made);
        say(s, BC_TONE_CI, BC_CUE_ALARM, "CHAOS INSURGENCY: %d agents at %s, heading for %s!", made, BC_ROOM[gate].name, BC_ROOM[goal].name);
    }
    return made;
}

static void raid(bc_state *s) { raid_at(s, -1, 0); }

/* Riots and raids are over when the last rioter or agent is gone. */
static void reports(bc_state *s) {
    int i, riot = 0, ci = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (!u->alive) continue;
        riot += u->type == BC_U_DCLASS && u->state == BC_ST_HOSTILE;
        ci += u->type == BC_U_CI;
    }
    if (!riot) close_report(s, open_report(s, BC_REP_RIOT, -1), 0);
    if (!ci) close_report(s, open_report(s, BC_REP_RAID, -1), 0);
}

static void moles(bc_state *s) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (!u->alive || !u->mole) continue;
        if (u->mole == 1 && u->state == BC_ST_IDLE && rnd(s, 100) < 3) {
            /* a mole goes for a cell its card opens: a researcher's Level 2 won't open the Keter chambers */
            static const uint8_t cells[] = {BC_R_CELL173, BC_R_CELL049, BC_R_STORAGE939, BC_R_LAB008, BC_R_CELL106, BC_R_CELL035};
            uint8_t open[sizeof cells];
            int k, n = 0;
            for (k = 0; k < (int)sizeof cells; k++)
                if (bc_room_level(cells[k]) <= CARD[u->type]) open[n++] = cells[k];
            if (!n) continue;
            u->mole = 2;
            u->goal = open[rnd(s, n)];
            u->dest = u->goal;
            u->state = BC_ST_MOVING;
        } else if (u->mole == 2 && u->room == u->goal) {
            int scp = BC_ROOM[u->goal].scp;
            say(s, BC_TONE_CI, BC_CUE_NONE, "A CI mole sabotaged %s's containment!", BC_SCP[scp].name);
            u->type = BC_U_CI;
            u->state = BC_ST_HOSTILE;
            u->goal = u->dest = BC_R_GATEB;
            u->hp = HP[BC_U_CI];
            u->mole = 0;
            breach(s, scp, "was released from the inside");
        }
    }
}

/* Half the D-Class in their cells break out for Gate B; escorted D-Class may break away. Returns how many. */
static int riot(bc_state *s) {
    int d = bc_count(s, BC_U_DCLASS, BC_R_DCELLS), i, n = 0, away = 0;
    for (i = 0; i < BC_MAX_UNITS && n < (d / 2 > 0 ? d / 2 : 1); i++) {
        bc_unit *u = &s->unit[i];
        if (u->alive && u->type == BC_U_DCLASS && u->room == BC_R_DCELLS && u->state == BC_ST_IDLE && !u->you) {
            u->state = BC_ST_HOSTILE;
            u->goal = u->dest = BC_R_GATEB;
            n++;
        }
    }
    for (i = 0; i < BC_MAX_UNITS; i++) { /* escorts can fail: D-Class on the move break away */
        bc_unit *u = &s->unit[i];
        if (needs_escort(u) && u->led && rnd(s, 4) == 0) {
            u->state = BC_ST_HOSTILE;
            u->goal = u->dest = BC_R_GATEB;
            u->task = -1;
            u->escort = -1;
            u->led = 0;
            away++;
        }
    }
    if (away) say(s, BC_TONE_ALERT, BC_CUE_NONE, "%d escorted D-Class broke away.", away);
    if (n) say(s, BC_TONE_ALERT, BC_CUE_ALARM, "RIOT: %d D-Class broke out of their cells!", n);
    if (n + away) {
        int k = file_report(s, BC_REP_RIOT, -1, BC_R_DCELLS);
        if (k >= 0) s->report[k].count = (uint8_t)(s->report[k].count + n + away);
    }
    return n + away;
}

static void hourly(bc_state *s) {
    int scp, i;
    for (i = 0; i < BC_MAX_UNITS; i++) { /* the Medical Bay patches up the wounded */
        bc_unit *u = &s->unit[i];
        if (is_human(u) && !is_hostile(u) && u->room == BC_R_MEDBAY && u->type <= BC_U_SPECIALIST && u->hp < HP[u->type]) u->hp++;
    }
    /* containment integrity */
    for (scp = 0; scp < BC_SCPS; scp++) {
        bc_scp *c = &s->scp[scp];
        if (c->state != BC_CONTAINED || c->integrity >= 35) continue;
        if (scp == BC_S914 || scp == BC_S012) continue;
        if (rnd(s, 100) < odds((35 - c->integrity) / 2 + 1, BC_ROLE[s->role].breaches)) breach(s, scp, "broke containment");
    }
    /* power */
    if (s->power && rnd(s, 100) < (s->day >= 2 ? 3 : 0)) {
        s->power = 0;
        s->powerFix = 0;
        say(s, BC_TONE_ALERT, BC_CUE_ALARM, "POWER FAILURE. Teslas and door locks are down. Send a researcher to Electrical.");
        /* SCP-012's cell must stay dark: the emergency lights come on, and whoever is in there sees the score */
        expose_room(s, BC_R_CELL012, BC_S012);
    }
    /* D-Class riots */
    {
        int d = bc_count(s, BC_U_DCLASS, BC_R_DCELLS);
        int guards = bc_count(s, BC_U_GUARD, BC_R_DCELLS) + bc_count(s, BC_U_GUARD, BC_R_SURVEIL) + bc_count(s, BC_U_GUARD, BC_R_LCZHALL);
        if (d >= 6 && guards * 4 < d && rnd(s, 100) < odds(6, BC_ROLE[s->role].riots)) riot(s);
    }
}

static void power_repair(bc_state *s) {
    if (s->power) return;
    if (bc_count(s, BC_U_RESEARCHER, BC_R_ELEC)) {
        if (++s->powerFix >= 2) {
            s->power = 1;
            say(s, BC_TONE_OK, BC_CUE_SUCCESS, "Power restored.");
        }
    }
}

/* ------------------------------------------------------------------ days */
int bc_upkeep_job(int scp) {
    int t;
    if (scp < 0 || scp >= BC_SCPS || !BC_SCP[scp].upkeep) return -1;
    for (t = 0; t < BC_TEST_COUNT; t++)
        if (BC_TEST[t].scp == scp && BC_TEST[t].maintenance) return t;
    return -1;
}

int bc_upkeep_days(const bc_state *s, int scp) {
    if (bc_upkeep_job(scp) < 0 || s->scp[scp].state != BC_CONTAINED) return 99;
    return s->scp[scp].due - s->day;
}

int bc_test_approval(int test) {
    const bc_test_info *t;
    if (test < 0 || test >= BC_TEST_COUNT) return BC_APPROVE_AUTO;
    t = &BC_TEST[test];
    if (t->forbidden) return BC_APPROVE_O5_ONLY;
    if (t->maintenance || BC_SCP[t->scp].objectClass == BC_SAFE) return BC_APPROVE_AUTO;
    return BC_SCP[t->scp].objectClass == BC_KETER ? BC_APPROVE_O5 : BC_APPROVE_DIRECTOR;
}

/* The O5 Council sits: every pending request on the board is voted on. A Keter test needs a majority,
   a forbidden one two-thirds; the members lean on the site's reputation. */
static void o5_sitting(bc_state *s) {
    int i, k;
    for (i = 0; i < BC_BOARD; i++) {
        bc_board_item *b = &s->board[i];
        const bc_test_info *t = &BC_TEST[b->test];
        int only = t->forbidden, need = only ? 9 : 7, lean = only ? 30 + s->reputation / 3 : 30 + s->reputation / 2, yes = 0;
        if (b->o5 != BC_O5_PENDING) continue;
        lean = clamp(lean, 15, 90);
        for (k = 0; k < BC_O5_SEATS; k++) yes += rnd(s, 100) < lean;
        b->votes = (uint8_t)yes;
        b->o5 = yes >= need ? BC_O5_GRANTED : BC_O5_DENIED;
        if (b->o5 == BC_O5_GRANTED && only) s->reputation -= 5; /* the Council remembers what it signed */
        say(s, b->o5 == BC_O5_GRANTED ? BC_TONE_OK : BC_TONE_ALERT, BC_CUE_ANNOUNCE, "O5 COUNCIL: %s %s, %d-%d.", t->name,
            b->o5 == BC_O5_GRANTED ? "approved" : "denied", yes, BC_O5_SEATS - yes);
    }
}

/* With no Director at the controls (the first-person roles), Containment books the jobs due today itself. */
static void site_books(bc_state *s) {
    int i, n = 0;
    if (s->role == BC_ROLE_DIRECTOR || s->status != BC_RUNNING) return;
    for (i = 0; i < BC_BOARD; i++) {
        const bc_test_info *t = &BC_TEST[s->board[i].test];
        if (s->board[i].used || !t->maintenance || bc_upkeep_days(s, t->scp) > 0) continue;
        if (bc_order(s, BC_O_SCHEDULE, i, s->tick + 12 + n * 9)) n++;
    }
}

static void refresh_board(bc_state *s) {
    int slot = 0, i, scp, tries;
    uint8_t used[64];
    memset(used, 0, sizeof used);
    /* upkeep jobs: every one due today or overdue (up to five), then tomorrow's and weak cells (up to four in all) */
    for (i = 0; i < 5; i++) {
        int worst = -1, test = -1, worstKey = 0;
        for (scp = 0; scp < BC_SCPS; scp++) {
            int t = bc_upkeep_job(scp), days = bc_upkeep_days(s, scp), key;
            if (t < 0 || used[t] || s->scp[scp].state == BC_MISSING) continue;
            if (days > 1 && s->scp[scp].integrity >= 60) continue;
            if (days > 0 && i >= 4) continue;
            key = (days > 1 ? 2 : days) * 100 + s->scp[scp].integrity;
            if (worst < 0 || key < worstKey) { worst = scp; test = t; worstKey = key; }
        }
        if (test < 0) break;
        used[test] = 1;
        s->board[slot].test = (uint8_t)test;
        s->board[slot].used = 0;
        s->board[slot].o5 = s->board[slot].votes = 0;
        slot++;
    }
    for (tries = 0; slot < BC_BOARD && tries < 200; tries++) {
        int t = rnd(s, BC_TEST_COUNT);
        if (used[t] || BC_TEST[t].maintenance || s->scp[BC_TEST[t].scp].state == BC_MISSING) continue;
        used[t] = 1;
        s->board[slot].test = (uint8_t)t;
        s->board[slot].used = 0;
        s->board[slot].o5 = s->board[slot].votes = 0;
        slot++;
    }
    for (; slot < BC_BOARD; slot++) s->board[slot].used = 1;
}

static void start_day(bc_state *s) {
    int i;
    s->tick = 0;
    s->dayLength = BC_DAY_TICKS;
    s->dayResearch = s->dayFunds = s->dayDeaths = s->dayStaffDeaths = s->dayBreaches = s->dayTests = s->dayPayroll = s->dayGrant = 0;
    s->dayExposed = s->dayReassigned = 0;
    s->status = BC_RUNNING;
    for (i = 0; i < BC_SCHEDULE; i++) s->sched[i].state = BC_SCH_EMPTY;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (u->alive && u->state == BC_ST_ARRIVING) u->arrive = 1;
        if (u->alive && u->state == BC_ST_TASK) send_home(u);
        if (u->alive && u->state == BC_ST_RESPOND) stand_down(u);
        if (u->alive && u->type <= BC_U_SPECIALIST && u->state != BC_ST_HOSTILE) u->hp = HP[u->type]; /* wounds heal overnight */
    }
    s->deconReady = s->femurReady = s->recallNext = 0;
    s->mtfCalls = BC_MTF_CALLS;
    for (i = 1; i < BC_FORCES; i++) s->forceCalls[i] = 1;
    s->reportCount = 0;
    refresh_board(s);
    plan_raid(s);
    say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "Day %d. Good morning, Director.", s->day);
    site_books(s);
}

static void end_day(bc_state *s) {
    int i, scp, payroll = 0, grant;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && !s->unit[i].force) payroll += PAY[s->unit[i].type]; /* task forces are the O5's */
    grant = 140 + s->reputation * 2;
    s->dayPayroll = payroll;
    s->dayGrant = grant;
    s->funds += grant - payroll;
    for (scp = 0; scp < BC_SCPS; scp++) {
        bc_scp *c = &s->scp[scp];
        int loss = BC_SCP[scp].decay;
        if (c->state != BC_CONTAINED) continue;
        if (bc_upkeep_days(s, scp) <= 0) { /* the job was due today and nobody did it */
            loss += OVERDUE[BC_SCP[scp].objectClass];
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "UPKEEP OVERDUE: %s %s.", BC_SCP[scp].name, BC_TEST[bc_upkeep_job(scp)].name);
        }
        c->integrity = (uint8_t)clamp(c->integrity - loss, 0, 100);
    }
    {   /* incident reports: whatever is still open is filed unresolved, and the O5 read them */
        int bad;
        for (i = 0; i < s->reportCount; i++) close_report(s, i, BC_FLAW_OPEN);
        bad = bc_report_bad(s);
        s->weekBad += bad;
        s->weekFlawed += bad;
        if (s->reportCount)
            say(s, bad ? BC_TONE_ALERT : BC_TONE_OK, BC_CUE_NONE, "%d incident report%s filed, %d bad.", s->reportCount, s->reportCount == 1 ? "" : "s", bad);
        while (s->weekBad >= BC_REVIEW_BAD) {
            s->weekBad -= BC_REVIEW_BAD;
            s->reviews++;
            s->reputation -= BC_REVIEW_COST;
            say(s, BC_TONE_ALERT, BC_CUE_ALARM, "O5 REVIEW: %d bad incident reports this week. Rep -%d.", BC_REVIEW_BAD, BC_REVIEW_COST);
        }
    }
    if (s->day % 7 == 0) {
        if (!s->weekFlawed) {
            s->reputation += BC_COMMENDATION;
            say(s, BC_TONE_OK, BC_CUE_SUCCESS, "O5 commendation: a week of clean incident reports.");
        }
        s->weekBad = s->weekFlawed = 0;
        if (s->weekResearch >= s->quota) {
            s->reputation += 8;
            s->funds += 150;
            say(s, BC_TONE_OK, BC_CUE_SUCCESS, "O5 review: research quota met. Bonus 150k.");
        } else {
            s->reputation -= 15;
            say(s, BC_TONE_ALERT, BC_CUE_ALARM, "O5 review: quota missed (%d/%d RP).", s->weekResearch, s->quota);
        }
        s->weekResearch = 0;
        s->quota += 40;
    }
    if (!s->dayBreaches && !s->dayStaffDeaths) {
        s->reputation += 3;
        say(s, BC_TONE_OK, BC_CUE_NONE, "A quiet day. The O5 Council approves.");
    }
    s->reputation = clamp(s->reputation, -50, 100);
    if (s->reputation <= 0) {
        s->status = BC_LOST;
        snprintf(s->reason, sizeof s->reason, "The O5 Council has relieved you of command.");
    } else if (s->day >= BC_CAMPAIGN_DAYS) {
        s->status = BC_WON;
        snprintf(s->reason, sizeof s->reason, "Thirty days held. The O5 Council confirms your appointment.");
    } else {
        s->status = BC_DAY_OVER;
    }
}

static int busy(const bc_state *s) {
    int i;
    if (bc_breaches(s) || hostile_count(s)) return 1;
    for (i = 0; i < BC_SCHEDULE; i++)
        if (s->sched[i].state == BC_SCH_GATHER || s->sched[i].state == BC_SCH_RUNNING) return 1;
    return 0;
}

static void recall_protocol(bc_state *s);
static void alert_levels(bc_state *s);
static void forces(bc_state *s);

void bc_tick(bc_state *s) {
    int scp, i;
    if (s->status != BC_RUNNING) return;
    for (i = 0; i < BC_MAX_UNITS; i++) s->unit[i].from = s->unit[i].room;
    for (i = 0; i < BC_MAX_UNITS; i++) /* SCP-035's article: anyone in contact with it while it has a host is evaluated */
        if (s->unit[i].alive && s->unit[i].type == BC_U_INSTANCE && s->unit[i].goal == 35) expose_room(s, s->unit[i].room, BC_S035);
    if (s->tick == BC_O5_NOON || s->tick == BC_O5_EVENING) o5_sitting(s);
    run_schedule(s);
    escorts(s);
    move_units(s);
    patrols(s);
    hostile_ai(s);
    security(s);
    forces(s);
    recall_protocol(s);
    for (scp = 0; scp < BC_SCPS; scp++) scp_act(s, scp);
    combat(s);
    quarantine(s);
    alert_levels(s);
    outbreak(s);
    power_repair(s);
    moles(s);
    if (s->tick == s->raidAt) raid(s);
    reports(s);
    if (s->tick % 6 == 5) hourly(s);
    s->reputation = clamp(s->reputation, -50, 100);
    if (bc_count(s, BC_U_RESEARCHER, -1) + bc_count(s, BC_U_GUARD, -1) + bc_count(s, BC_U_MTF, -1) + bc_count(s, BC_U_SPECIALIST, -1) == 0) {
        s->status = BC_LOST;
        snprintf(s->reason, sizeof s->reason, "No staff survived. The site has been overrun.");
        return;
    }
    if (s->reputation <= 0) {
        s->status = BC_LOST;
        snprintf(s->reason, sizeof s->reason, "The O5 Council has relieved you of command.");
        return;
    }
    s->tick++;
    if (s->tick >= s->dayLength) {
        if (busy(s) && s->dayLength < BC_DAY_TICKS + 48) {
            if (s->dayLength == BC_DAY_TICKS) say(s, BC_TONE_ALERT, BC_CUE_NONE, "Overtime: the site is not secure.");
            s->dayLength++;
        } else {
            end_day(s);
        }
    }
}

/* ------------------------------------------------------------------ orders */
static bc_unit *nearest_available(bc_state *s, int type, int room) {
    int i, best = -1, bestDist = 1000;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        int d = 0, r = u->room;
        if (u->type != type || !available(u) || u->room == room) continue;
        while (r != room && d < BC_ROOMS) {
            int n = hop(s, r, room, 1);
            if (n < 0) { d = 1000; break; }
            r = n;
            d++;
        }
        if (d < bestDist) { bestDist = d; best = i; }
    }
    return best >= 0 && bestDist < 1000 ? &s->unit[best] : 0;
}

/* ------------------------------------------------------------------ alert levels */
const char *const BC_ALERT_NAME[4] = {"GREEN", "YELLOW", "ORANGE", "RED"};

/* What the site faces right now: the level it calls for, the zone and the reason. */
static int alert_assess(const bc_state *s, int *zone, char *why, int size) {
    int level = BC_ALERT_GREEN, keter = 0, loose = 0, i, r;
    why[0] = 0;
    *zone = 0;
#define RAISE(lv, room, ...) do { if ((lv) > level) { level = (lv); *zone = BC_ROOM[room].zone; snprintf(why, size, __VA_ARGS__); } } while (0)
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (!is_hostile(u)) continue;
        RAISE(BC_ALERT_YELLOW, u->room, "%s in %s", u->type == BC_U_CI ? "Chaos Insurgency" : u->type == BC_U_INSTANCE ? "infected" : "D-Class riot",
              BC_ROOM[u->room].name);
    }
    for (i = 0; i < BC_SCPS; i++) {
        const bc_scp *c = &s->scp[i];
        if (c->state != BC_BREACHED) continue;
        loose++;
        keter += BC_SCP[i].objectClass == BC_KETER;
        RAISE(BC_SCP[i].objectClass == BC_KETER || i == BC_S008 ? BC_ALERT_ORANGE : BC_ALERT_YELLOW, c->room, "%s loose in %s", BC_SCP[i].name,
              BC_ROOM[c->room].name);
    }
    for (r = 0; r < BC_ROOMS; r++)
        if (s->contaminated[r]) { RAISE(BC_ALERT_ORANGE, r, "SCP-008 contamination in %s", BC_ROOM[r].name); break; }
    if (!s->power) RAISE(BC_ALERT_ORANGE, BC_R_ELEC, "power failure");
    if (keter >= 2 || loose >= 3) RAISE(BC_ALERT_RED, s->scp[BC_S106].room, "%d SCPs loose", loose);
#undef RAISE
    return level;
}

/* Seal checkpoints for an alert (only open ones: a sealed one stays as the Director left it). */
static void alert_seal(bc_state *s, int room) {
    if (!s->locked[room]) s->locked[room] = BC_LOCK_ALERT;
}

static void alert_levels(bc_state *s) {
    char why[48];
    int zone, level = alert_assess(s, &zone, why, sizeof why), i;
    if (level > s->alert) {
        s->alert = (uint8_t)level;
        s->alertZone = (uint8_t)zone;
        s->alertCalm = 0;
        snprintf(s->alertWhy, sizeof s->alertWhy, "%s", why);
        say(s, level >= BC_ALERT_ORANGE ? BC_TONE_ALERT : BC_TONE_INFO, level >= BC_ALERT_ORANGE ? BC_CUE_ALARM : BC_CUE_ANNOUNCE,
            "ALERT %s: %s.", BC_ALERT_NAME[level], why);
        if (level == BC_ALERT_RED) {
            alert_seal(s, BC_R_CHECKLCZ);
            alert_seal(s, BC_R_CHECKEZ);
        } else if (level == BC_ALERT_ORANGE) {
            if (zone != BC_EZ) alert_seal(s, BC_R_CHECKLCZ);
            if (zone != BC_LCZ) alert_seal(s, BC_R_CHECKEZ);
        }
        if (level >= BC_ALERT_ORANGE) {
            int sheltered = 0;
            for (i = 0; i < BC_MAX_UNITS; i++) { /* non-essential staff to their quarters */
                bc_unit *u = &s->unit[i];
                if (u->alive && u->type == BC_U_RESEARCHER && available(u) && !u->patrol && u->room != u->home) {
                    u->dest = u->home;
                    u->state = BC_ST_MOVING;
                    sheltered++;
                }
            }
            say(s, BC_TONE_INFO, BC_CUE_NONE, "Lockdown: checkpoints sealed (staff cards open them)%s.", sheltered ? ", researchers to quarters" : "");
        }
    } else if (level < s->alert) {
        if (++s->alertCalm >= 3) { /* half an hour of calm */
            s->alert = (uint8_t)level;
            s->alertCalm = 0;
            snprintf(s->alertWhy, sizeof s->alertWhy, "%s", why);
            if (level < BC_ALERT_ORANGE) {
                if (s->locked[BC_R_CHECKLCZ] == BC_LOCK_ALERT) s->locked[BC_R_CHECKLCZ] = BC_LOCK_OPEN;
                if (s->locked[BC_R_CHECKEZ] == BC_LOCK_ALERT) s->locked[BC_R_CHECKEZ] = BC_LOCK_OPEN;
            }
            if (level == BC_ALERT_GREEN) say(s, BC_TONE_OK, BC_CUE_ANNOUNCE, "ALL CLEAR: alert level green.");
            else say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "Alert lowered to %s: %s.", BC_ALERT_NAME[level], why);
        }
    } else {
        s->alertCalm = 0;
        if (level) snprintf(s->alertWhy, sizeof s->alertWhy, "%s", why);
    }
    /* orange and red: free MTF go after the loose SCPs by themselves */
    if (s->alert >= BC_ALERT_ORANGE)
        for (i = 0; i < BC_SCPS; i++)
            if (bc_order_ok(s, BC_O_RECONTAIN, i, 0)) bc_order(s, BC_O_RECONTAIN, i, 0);
}

/* ------------------------------------------------------------------ SCP-106 Recall Protocol */
/* A lure on its way: a D-Class bound for the chamber (escorted there by the guards). */
static int lure_coming(const bc_state *s) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (u->alive && u->type == BC_U_DCLASS && u->state != BC_ST_HOSTILE && u->dest == BC_R_CELL106 && u->room != BC_R_CELL106)
            return 1;
    }
    return 0;
}

/* The D-Class left in the chamber go back to their cells. */
static void lures_home(bc_state *s) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &s->unit[i];
        if (u->alive && u->type == BC_U_DCLASS && u->state != BC_ST_HOSTILE && (u->room == BC_R_CELL106 || u->dest == BC_R_CELL106)) {
            u->dest = u->home;
            u->state = u->room == u->home ? BC_ST_IDLE : BC_ST_MOVING;
        }
    }
}

static void recall_protocol(bc_state *s) {
    bc_scp *c = &s->scp[BC_S106];
    if (!s->recall) return;
    if (c->state != BC_BREACHED) { s->recall = BC_RECALL_OFF; lures_home(s); return; }
    switch (s->recall) {
    case BC_RECALL_GATHER:
        if (bc_count(s, BC_U_DCLASS, BC_R_CELL106) > 0) {
            s->recall = BC_RECALL_LURE;
            s->recallNext = (int16_t)s->tick;
            break;
        }
        if (!lure_coming(s)) {
            bc_unit *u = nearest_available(s, BC_U_DCLASS, BC_R_CELL106);
            if (!u) {
                say(s, BC_TONE_ALERT, BC_CUE_NONE, "Recall Protocol 106 stopped: no D-Class free to act as the lure.");
                s->recall = BC_RECALL_OFF;
                return;
            }
            u->dest = BC_R_CELL106;
            u->state = BC_ST_MOVING;
            u->patrol = 0;
        }
        break;
    case BC_RECALL_LURE:
        if (!bc_count(s, BC_U_DCLASS, BC_R_CELL106)) { s->recall = BC_RECALL_GATHER; break; } /* the lure was lost */
        if (c->room == BC_R_CELL106) { /* it came by itself */
            s->recall = BC_RECALL_SEAL;
            s->recallNext = (int16_t)s->tick;
            c->next = (int16_t)(s->tick + 3);
            break;
        }
        if (s->tick < s->recallNext) break;
        s->recallTries++;
        say(s, BC_TONE_ALERT, BC_CUE_ALARM, "RECALL PROTOCOL 106: the lure is on the PA (attempt %d).", s->recallTries);
        if (rnd(s, 100) < (s->recallTries == 1 ? 55 : s->recallTries == 2 ? 80 : 100)) {
            c->room = BC_R_CELL106; /* through the walls */
            c->next = (int16_t)(s->tick + 3);
            s->recall = BC_RECALL_SEAL;
            s->recallNext = (int16_t)(s->tick + 1);
            say(s, BC_TONE_ALERT, BC_CUE_NONE, "SCP-106 is coming through the walls of its chamber.");
        } else {
            s->recallNext = (int16_t)(s->tick + 2); /* again in twenty minutes */
        }
        break;
    case BC_RECALL_SEAL:
        if (s->tick < s->recallNext) break;
        {
            int i;
            for (i = 0; i < BC_MAX_UNITS; i++) {
                bc_unit *u = &s->unit[i];
                if (u->alive && u->type == BC_U_DCLASS && u->room == BC_R_CELL106) { kill_unit(s, u, "was the lure for Recall Protocol 106"); break; }
            }
        }
        recontain(s, BC_S106, ": Recall Protocol");
        s->recall = BC_RECALL_OFF;
        s->femurReady = (int16_t)(s->tick + 6);
        lures_home(s);
        break;
    default:
        s->recall = BC_RECALL_OFF;
        break;
    }
}

int bc_order_cost(const bc_state *s, int order, int a) {
    switch (order) {
    case BC_O_HIRE:
        return a == BC_U_DCLASS ? BC_COST_D : a == BC_U_RESEARCHER ? BC_COST_RESEARCHER : a == BC_U_GUARD ? BC_COST_GUARD
             : a == BC_U_SPECIALIST ? BC_COST_SPECIALIST : BC_COST_MTF;
    case BC_O_DECON: return BC_COST_DECON;
    case BC_O_ARMORY: return BC_COST_ARMORY * (s->armory + 1);
    case BC_O_CHECK: return BC_COST_CHECK;
    case BC_O_BETA7: return BC_COST_BETA7;
    case BC_O_NU7: return BC_COST_NU7;
    case BC_O_ALPHA45: return BC_COST_ALPHA45;
    default: return 0;
    }
}

static int staff_in(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].state != BC_ST_ARRIVING && s->unit[i].room == room &&
            (is_staff(s->unit[i].type) || s->unit[i].mole))
            n++;
    return n;
}

int bc_order_ok(const bc_state *s, int order, int a, int b) {
    int i;
    if (order == BC_O_NEXTDAY) return s->status == BC_DAY_OVER;
    if (s->status != BC_RUNNING) return 0;
    switch (order) {
    case BC_O_SEND:
        if (a < 0 || a > BC_U_SPECIALIST || b < 0 || b >= BC_ROOMS || !bc_may_post(a, b)) return 0;
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s->unit[i].type == a && available(&s->unit[i]) && s->unit[i].room != b) return 1;
        return 0;
    case BC_O_RECALL:
        if (a < 0 || a >= BC_ROOMS) return 0;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            if (u->alive && u->type <= BC_U_SPECIALIST && u->room == a && u->room != u->home && u->state == BC_ST_IDLE && !u->patrol && !u->you && !u->classE && !u->force)
                return 1;
        }
        return 0;
    case BC_O_HIRE: {
        int free = 0;
        if (a < 0 || a > BC_U_SPECIALIST) return 0;
        for (i = 0; i < BC_MAX_UNITS; i++) free += !s->unit[i].alive;
        if (a == BC_U_MTF && s->mtfCalls <= 0) return 0;
        return s->funds >= bc_order_cost(s, order, a) && free >= 8;
    }
    case BC_O_SCHEDULE:
        if (a < 0 || a >= BC_BOARD || s->board[a].used) return 0;
        if (s->scp[BC_TEST[s->board[a].test].scp].state != BC_CONTAINED) return 0;
        if (bc_test_approval(s->board[a].test) >= BC_APPROVE_O5 && s->board[a].o5 != BC_O5_GRANTED) return 0;
        for (i = 0; i < BC_SCHEDULE; i++)
            if (s->sched[i].state == BC_SCH_EMPTY) return b >= s->tick && b < s->dayLength;
        return 0;
    case BC_O_CANCEL:
        return a >= 0 && a < BC_SCHEDULE && (s->sched[a].state == BC_SCH_PENDING || s->sched[a].state == BC_SCH_GATHER);
    case BC_O_DOOR: return a >= 0 && a < BC_ROOMS && BC_ROOM[a].kind == BC_K_CHECK;
    case BC_O_TESLA: return a >= 0 && a < BC_ROOMS && BC_ROOM[a].kind == BC_K_TESLA;
    case BC_O_LOCKDOWN: return 1;
    case BC_O_FEMUR:
        if (s->scp[BC_S106].state != BC_BREACHED || s->recall || s->tick < s->femurReady) return 0;
        return bc_count(s, BC_U_DCLASS, BC_R_CELL106) > 0 || bc_count_free(s, BC_U_DCLASS) > 0;
    case BC_O_DECON:
        return a >= 0 && a < BC_ROOMS && s->contaminated[a] && s->tick >= s->deconReady && s->funds >= BC_COST_DECON;
    case BC_O_CHECK:
        return a >= 0 && a < BC_ROOMS && s->funds >= BC_COST_CHECK && staff_in(s, a) > 0;
    case BC_O_RESPOND:
        return a >= 0 && a < BC_ROOMS && bc_count_free(s, BC_U_GUARD) > 0;
    case BC_O_RECONTAIN:
        return a >= 0 && a < BC_SCPS && s->scp[a].state == BC_BREACHED && BC_SCP[a].mobile && a != BC_S106 &&
               bc_count_free(s, BC_U_MTF) > 0;
    case BC_O_ARMORY:
        return s->armory < BC_ARMORY_MAX && s->funds >= bc_order_cost(s, order, 0);
    case BC_O_BETA7: return bc_force_ok(s, BC_FORCE_BETA7);
    case BC_O_NU7: return bc_force_ok(s, BC_FORCE_NU7);
    case BC_O_ALPHA45: return bc_force_ok(s, BC_FORCE_ALPHA45);
    case BC_O_REQUEST:
        return a >= 0 && a < BC_BOARD && !s->board[a].used && s->board[a].o5 == BC_O5_NONE &&
               bc_test_approval(s->board[a].test) >= BC_APPROVE_O5 && s->tick <= BC_O5_EVENING &&
               s->scp[BC_TEST[s->board[a].test].scp].state == BC_CONTAINED;
    default: return 0;
    }
}

int bc_order(bc_state *s, int order, int a, int b) {
    int i;
    if (!bc_order_ok(s, order, a, b)) return 0;
    switch (order) {
    case BC_O_SEND: {
        bc_unit *u = nearest_available(s, a, b);
        char name[24];
        if (!u) return 0;
        u->dest = (uint8_t)b;
        u->state = BC_ST_MOVING;
        u->patrol = 0; /* posted: off the patrol route */
        unit_label(u, name, sizeof name);
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "%s ordered to %s.", name, BC_ROOM[b].name);
        break;
    }
    case BC_O_RECALL:
        for (i = 0; i < BC_MAX_UNITS; i++) {
            bc_unit *u = &s->unit[i];
            if (u->alive && u->type <= BC_U_SPECIALIST && u->room == a && u->room != u->home && u->state == BC_ST_IDLE && !u->patrol && !u->you && !u->classE && !u->force)
                send_home(u);
        }
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "Staff in %s recalled.", BC_ROOM[a].name);
        break;
    case BC_O_HIRE: {
        int n = a == BC_U_DCLASS || a == BC_U_MTF ? 4 : 1, gate = a == BC_U_DCLASS ? BC_R_GATEB : BC_R_GATEA;
        s->funds -= bc_order_cost(s, order, a);
        for (i = 0; i < n; i++) {
            bc_unit *u = spawn(s, a, gate);
            if (!u) break;
            u->state = BC_ST_ARRIVING;
            u->arrive = (int16_t)(s->tick + (a == BC_U_MTF ? 3 : a == BC_U_DCLASS ? 3 : 2));
            if ((a == BC_U_RESEARCHER || a == BC_U_GUARD) && s->day >= 3 && rnd(s, 100) < 12) u->mole = 1;
        }
        if (a == BC_U_MTF) {
            s->mtfCalls--;
            say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "MTF squad inbound to Gate A in 30 min. Call-ins left: %d.", s->mtfCalls);
        } else {
            say(s, BC_TONE_INFO, BC_CUE_CLICK, a == BC_U_DCLASS ? "D-Class transfer (4) inbound to Gate B." : "New %s inbound to Gate A.",
                a == BC_U_SPECIALIST ? "containment specialist" : bc_unit_name(a));
        }
        break;
    }
    case BC_O_SCHEDULE:
        for (i = 0; i < BC_SCHEDULE; i++) {
            bc_sched *t = &s->sched[i];
            char clock[6];
            if (t->state != BC_SCH_EMPTY) continue;
            t->state = BC_SCH_PENDING;
            t->test = s->board[a].test;
            t->room = (uint8_t)bc_test_room(t->test);
            t->start = (int16_t)b;
            s->board[a].used = 1;
            bc_clock(b, clock);
            say(s, BC_TONE_INFO, BC_CUE_CLICK, "Scheduled %s at %s.", BC_TEST[t->test].name, clock);
            break;
        }
        break;
    case BC_O_REQUEST:
        s->board[a].o5 = BC_O5_PENDING;
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "To the O5: %s (sitting %s).", BC_TEST[s->board[a].test].name,
            s->tick <= BC_O5_NOON ? "12:00" : "18:00");
        break;
    case BC_O_CANCEL:
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "%s cancelled.", BC_TEST[s->sched[a].test].name);
        drop_test(s, a);
        break;
    case BC_O_DOOR:
        s->locked[a] = s->locked[a] ? BC_LOCK_OPEN : BC_LOCK_SEALED;
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "%s %s.", BC_ROOM[a].name, s->locked[a] ? "locked" : "opened");
        break;
    case BC_O_TESLA:
        s->tesla[a] ^= 1;
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "%s %s.", BC_ROOM[a].name, s->tesla[a] ? "armed" : "disarmed");
        break;
    case BC_O_LOCKDOWN: {
        int any = s->locked[BC_R_CHECKEZ] || s->locked[BC_R_CHECKLCZ];
        s->locked[BC_R_CHECKEZ] = s->locked[BC_R_CHECKLCZ] = (uint8_t)!any;
        say(s, any ? BC_TONE_INFO : BC_TONE_ALERT, BC_CUE_ANNOUNCE, any ? "Lockdown lifted." : "SITE LOCKDOWN: all checkpoints sealed.");
        break;
    }
    case BC_O_FEMUR:
        s->recall = BC_RECALL_GATHER;
        s->recallTries = 0;
        say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "Recall Protocol 106 authorised: a D-Class lure is going to the chamber.");
        recall_protocol(s);
        break;
    case BC_O_RESPOND: {
        int n = dispatch(s, BC_U_GUARD, a, 6, BC_ROOMS, -1);
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "%d guard%s responding to %s.", n, n > 1 ? "s" : "", BC_ROOM[a].name);
        break;
    }
    case BC_O_RECONTAIN: {
        int n = dispatch(s, BC_U_MTF, s->scp[a].room, BC_MAX_UNITS, BC_ROOMS, a);
        if (!n) { /* behind locked doors: path anyway when they reach them */
            for (i = 0; i < BC_MAX_UNITS; i++)
                if (s->unit[i].type == BC_U_MTF && available(&s->unit[i])) { respond(&s->unit[i], s->scp[a].room, a); n++; }
        }
        say(s, BC_TONE_INFO, BC_CUE_CLICK, "MTF Epsilon-11 (%d) hunting %s.", n, BC_SCP[a].name);
        break;
    }
    case BC_O_ARMORY:
        s->funds -= bc_order_cost(s, order, 0);
        s->armory++;
        say(s, BC_TONE_OK, BC_CUE_CLICK, "Armory upgraded: guards now carry %s.", s->armory == 1 ? "rifles" : "rifles and armour");
        break;
    case BC_O_DECON:
        s->funds -= BC_COST_DECON;
        s->deconReady = (int16_t)(s->tick + 3);
        incinerate(s, a, "Incineration");
        break;
    case BC_O_BETA7: call_force(s, BC_FORCE_BETA7); break;
    case BC_O_NU7: call_force(s, BC_FORCE_NU7); break;
    case BC_O_ALPHA45: call_force(s, BC_FORCE_ALPHA45); break;
    case BC_O_CHECK: {
        int found = 0;
        s->funds -= BC_COST_CHECK;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            bc_unit *u = &s->unit[i];
            if (u->alive && u->mole && u->room == a && u->state != BC_ST_ARRIVING) {
                u->alive = 0;
                found++;
            }
        }
        if (found) {
            s->reputation += 3 * found;
            say(s, BC_TONE_OK, BC_CUE_SUCCESS, "Background check: %d CI mole%s arrested in %s!", found, found > 1 ? "s" : "", BC_ROOM[a].name);
        } else {
            say(s, BC_TONE_INFO, BC_CUE_CLICK, "Background check in %s: all clear.", BC_ROOM[a].name);
        }
        break;
    }
    case BC_O_NEXTDAY:
        s->day++;
        start_day(s);
        break;
    }
    return 1;
}

/* ------------------------------------------------------------------ init */
void bc_init(bc_state *s, uint32_t seed) {
    int i, k;
    memset(s, 0, sizeof *s);
    s->rng = seed ? seed : 1;
    for (i = 0; i < (int)(sizeof LINKS / sizeof LINKS[0]); i++) {
        int a = LINKS[i][0], b = LINKS[i][1];
        if (s->linkCount[a] < BC_MAX_LINKS) s->links[a][s->linkCount[a]++] = (uint8_t)b;
        if (s->linkCount[b] < BC_MAX_LINKS) s->links[b][s->linkCount[b]++] = (uint8_t)a;
    }
    s->day = 1;
    s->funds = 500;
    s->reputation = 60;
    s->quota = 60;
    s->power = 1;
    s->raidAt = -1;
    s->player = -1;
    s->tesla[BC_R_EZTESLA] = s->tesla[BC_R_HCZTESLA] = s->tesla[BC_R_LCZTESLA] = 1;
    for (i = 0; i < BC_SCPS; i++) {
        s->scp[i].state = BC_CONTAINED;
        s->scp[i].room = BC_SCP[i].cell;
        s->scp[i].integrity = (uint8_t)(70 + (i * 7) % 20);
    }
    {
        /* upkeep staggered over the first days: day 1 brings 173's cleaning, 079's check and 035's case */
        static const int16_t firstDue[BC_SCPS] = {1, 2, 4, 2, 2, 3, 1, 99, 1};
        for (i = 0; i < BC_SCPS; i++) s->scp[i].due = firstDue[i];
    }
    {
        static const int start[BC_CREW] = {8, 4, 6, 4, 3};
        for (k = 0; k < BC_CREW; k++)
            for (i = 0; i < start[k]; i++) spawn(s, k, HOME[k]);
    }
    start_day(s);
    s->eventCount = 0;
    say(s, BC_TONE_INFO, BC_CUE_ANNOUNCE, "Welcome to Site-19, Director. Check the task board.");
}

/* ------------------------------------------------------------------ first person */
int bc_join(bc_state *s, int role) {
    const bc_role_info *r;
    bc_unit *u;
    if (role < 0 || role >= BC_ROLES) return -1;
    s->role = role;
    s->player = -1;
    if (role == BC_ROLE_DIRECTOR) return -1;
    r = &BC_ROLE[role];
    u = spawn(s, r->unit, r->start);
    if (!u) return -1;
    u->you = 1;
    u->from = u->room;
    if (r->unit == BC_U_CI) u->state = BC_ST_HOSTILE, u->goal = u->dest = r->start;
    s->player = (int)(u - s->unit);
    if (role == BC_ROLE_CI) s->raidAt = -1; /* no background raids: the raid is yours */
    site_books(s);
    return s->player;
}

int bc_player(const bc_state *s) {
    return s->player >= 0 && s->unit[s->player].alive && s->unit[s->player].you ? s->player : -1;
}

int bc_shoot_unit(bc_state *s, int unit, int damage) {
    bc_unit *u;
    if (unit < 0 || unit >= BC_MAX_UNITS || damage <= 0) return 0;
    u = &s->unit[unit];
    if (!is_hostile(u) || u->you) return 0;
    if (u->hp > damage) { u->hp = (uint8_t)(u->hp - damage); return 0; }
    kill_unit(s, u, u->type == BC_U_CI ? "was shot down" : u->type == BC_U_INSTANCE ? "was put down" : "was shot");
    return 1;
}

int bc_incident(bc_state *s, int kind, int a, int b) {
    if (s->status != BC_RUNNING) return 0;
    switch (kind) {
    case BC_INC_RIOT: return riot(s) > 0;
    case BC_INC_RAID: return raid_at(s, a == BC_R_GATEA || a == BC_R_GATEB ? a : -1, b) > 0;
    case BC_INC_BREACH:
        if (a < 0 || a >= BC_SCPS || s->scp[a].state != BC_CONTAINED) return 0;
        breach(s, a, "broke containment");
        return s->scp[a].state == BC_BREACHED;
    default: return 0;
    }
}

void bc_player_die(bc_state *s, const char *how) {
    int p = bc_player(s);
    if (p >= 0) kill_unit(s, &s->unit[p], how);
}

int bc_player_move(bc_state *s, int room) {
    int p = bc_player(s);
    bc_unit *u;
    if (p < 0 || room < 0 || room >= BC_ROOMS || s->status != BC_RUNNING) return 0;
    u = &s->unit[p];
    if (!bc_is_linked(s, u->room, room) || (blocked(s, room) && passage(u) == 0) || (blocked(s, room) && passage(u) == 1 && !card_opens(s, room)))
        return 0;
    u->from = u->room;
    u->room = u->dest = (uint8_t)room;
    if (u->type != BC_U_CI && tesla_live(s, room) && u->state == BC_ST_HOSTILE) kill_unit(s, u, "was killed by the tesla gate");
    return 1;
}
