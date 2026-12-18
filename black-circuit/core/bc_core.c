/*
 * Black Circuit: Lockdown -- shared game core (C99). See bc_core.h.
 * Keep this file in step with the GAME CORE section of the HTML build.
 */
#include "bc_core.h"

#include <stdio.h>
#include <string.h>

const bc_room_info BC_ROOM[BC_ROOMS + 1] = {
    {"Containment", "Cell 173", 12, 14},
    {"West Hall", "West Hall", 37, 14},
    {"Relay", "Relay", 37, 44},
    {"Tesla Junction", "Tesla Jct", 62, 14},
    {"D-Class Intake", "Intake", 12, 44},
    {"Evac Lift", "Evac Lift", 87, 14},
    {"Cell 049", "Cell 049", 87, 44},
    {"Medical Bay", "Medical", 62, 44},
    {"East Hall", "East Hall", 62, 74},
    {"Chamber 106", "Chmbr 106", 87, 74},
    {"Vent Junction", "Vents", 37, 74},
    {"Lab 008", "Lab 008", 12, 74},
    {"Security Booth", "Booth", 50, 95},
};

/* The first six entries are the original facility's links. */
const bc_link BC_LINK[BC_LINKS] = {
    {BC_CONTAINMENT, BC_WEST_HALL, BC_DOOR_NONE, 0},
    {BC_WEST_HALL, BC_JUNCTION, BC_DOOR_WEST, 0},
    {BC_WEST_HALL, BC_RELAY, BC_DOOR_NONE, 0},
    {BC_INTAKE, BC_RELAY, BC_DOOR_NONE, 0},
    {BC_RELAY, BC_JUNCTION, BC_DOOR_NONE, 0},
    {BC_JUNCTION, BC_EVAC, BC_DOOR_EXIT, 0},
    {BC_CELL049, BC_MEDICAL, BC_DOOR_NONE, 0},
    {BC_MEDICAL, BC_RELAY, BC_DOOR_NONE, 0},
    {BC_MEDICAL, BC_EAST_HALL, BC_DOOR_NONE, 0},
    {BC_EAST_HALL, BC_BOOTH, BC_DOOR_BOOTH, 0},
    {BC_CHAMBER106, BC_EAST_HALL, BC_DOOR_NONE, 0},
    {BC_INTAKE, BC_LAB008, BC_DOOR_NONE, 0},
    {BC_VENTS, BC_LAB008, BC_DOOR_NONE, 1},
    {BC_VENTS, BC_INTAKE, BC_DOOR_NONE, 1},
    {BC_VENTS, BC_MEDICAL, BC_DOOR_NONE, 1},
    {BC_VENTS, BC_BOOTH, BC_DOOR_VENT, 1},
};

#define T173 BC_THREAT_BIT(BC_SCP173)
#define T049 BC_THREAT_BIT(BC_SCP049)
#define T939 BC_THREAT_BIT(BC_SCP939)
#define T106 BC_THREAT_BIT(BC_SCP106)
#define T008 BC_THREAT_BIT(BC_SCP008)

const bc_night BC_NIGHT[BC_NIGHTS] = {
    {"Night 1: Black Circuit",
     "Containment has a lock fault. Keep SCP-173 off the extraction route.",
     84, 1000, 3, 3, {7, 32, 54}, 2, T173, 8,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {"Night 2: House Call",
     "SCP-049 is out of its cell. It knocks before it enters. Seal the booth door.",
     120, 1700, 2, 4, {6, 30, 56, 86}, 2, T173 | T049, 8,
     14, 8, 3, 0, 0, 0, 0, 0, 0, 0, 0},
    {"Night 3: Voices",
     "SCP-939 is in the ducts. It can copy any voice on the radio. Trust the cameras.",
     150, 2300, 2, 4, {6, 34, 64, 98}, 2, T173 | T049 | T939, 8,
     16, 8, 3, 20, 7, 3, 0, 0, 0, 0, 0},
    {"Night 4: Corrosion",
     "SCP-106 walks through walls. Doors will not stop it. Broadcast the recall.",
     180, 3500, 2, 5, {6, 32, 60, 92, 124}, 2, T173 | T049 | T939 | T106, 8,
     16, 8, 3, 22, 7, 3, 30, 11, 5, 0, 0},
    {"Night 5: Outbreak",
     "Lab 008 reports a seal failure. If the air turns, purge it before it reaches you.",
     210, 4200, 2, 5, {6, 30, 58, 96, 140}, 2, T173 | T049 | T939 | T106 | T008, 8,
     16, 8, 3, 24, 7, 3, 36, 11, 5, 60, 9},
    {"Night 6: Endurance",
     "Total lockdown. Every anomaly is loose. Hold the site until the relief crew arrives.",
     300, 6400, 2, 6, {6, 30, 60, 100, 150, 200}, 2, T173 | T049 | T939 | T106 | T008, 7,
     12, 7, 3, 18, 6, 3, 28, 10, 5, 80, 8},
};

const int BC_COST[BC_COMMANDS] = {0, 0, 170, 90, 70, 0, 0, 60, 150, 110};
const char *const BC_THREAT_NAME[BC_THREATS] = {"SCP-173", "SCP-049", "SCP-939", "SCP-106", "SCP-008"};

static const int D_ROUTE[4] = {BC_INTAKE, BC_RELAY, BC_JUNCTION, BC_EVAC};
static const int JAM_AT[3] = {23, 46, 69};
static const int JAM_ROOM[3] = {-1, BC_JUNCTION, -1};

/* ---------------------------------------------------------------- helpers */

static int next_random(bc_state *s, int range) {
    s->rng = s->rng * 1664525u + 1013904223u;
    return (int)((s->rng >> 16) % (uint32_t)range);
}

static void note(bc_state *s, const char *message, int tone, int cue) {
    int i;
    for (i = BC_MAX_EVENTS - 1; i > 0; i--) s->events[i] = s->events[i - 1];
    s->events[0].tick = s->tick;
    s->events[0].tone = tone;
    s->events[0].cue = cue;
    s->events[0].number = ++s->eventNumber;
    strncpy(s->events[0].message, message, BC_MESSAGE - 1);
    s->events[0].message[BC_MESSAGE - 1] = 0;
    if (s->eventCount < BC_MAX_EVENTS) s->eventCount++;
}

static void notef(bc_state *s, int tone, int cue, const char *format, int a) {
    char text[BC_MESSAGE];
    snprintf(text, sizeof text, format, a);
    note(s, text, tone, cue);
}

int bc_has(const bc_state *s, int threat) {
    return (s->cfg->threats & BC_THREAT_BIT(threat)) != 0;
}

int bc_offline(const bc_state *s, int room) {
    return room == s->jam.room && s->tick < s->jam.until;
}

int bc_guard_at(const bc_state *s, int room) {
    return s->guard.room == room && s->tick >= s->guard.arrive && s->tick < s->guard.leave;
}

static int person_room(const bc_person *p) {
    return p->status == BC_ACTIVE ? D_ROUTE[p->stage] : -1;
}

int bc_people_at(const bc_state *s, int room, int *out) {
    int i, n = 0;
    for (i = 0; i < s->peopleCount; i++)
        if (person_room(&s->people[i]) == room) {
            if (out) out[n] = i;
            n++;
        }
    return n;
}

int bc_instances_at(const bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_PEOPLE; i++)
        if (s->instance[i].alive && s->instance[i].room == room) n++;
    return n;
}

int bc_load(const bc_state *s) {
    return s->cfg->base + BC_DOOR_COST * (s->doors[BC_DOOR_WEST] + s->doors[BC_DOOR_EXIT] + s->doors[BC_DOOR_BOOTH]) +
           BC_VENT_COST * s->doors[BC_DOOR_VENT];
}

int bc_count(const bc_state *s, int status) {
    int i, n = 0;
    for (i = 0; i < s->peopleCount; i++)
        if (s->people[i].status == status) n++;
    return n;
}

int bc_threat_room(const bc_state *s, int threat) {
    if (threat < 0 || threat >= BC_SCP008 || !bc_has(s, threat)) return -1;
    if (threat == BC_SCP106 && s->stage106 == 0) return BC_CHAMBER106;
    return s->scp[threat].room;
}

void bc_display_time(const bc_state *s, int tick, char out[6]) {
    int minutes = tick * 360 / s->cfg->seconds;
    if (minutes > 360) minutes = 360;
    if (minutes < 0) minutes = 0;
    out[0] = (char)('0' + minutes / 600);
    out[1] = (char)('0' + minutes / 60 % 10);
    out[2] = ':';
    out[3] = (char)('0' + minutes % 60 / 10);
    out[4] = (char)('0' + minutes % 10);
    out[5] = 0;
}

const bc_event *bc_event_at(const bc_state *s, int index) {
    return index >= 0 && index < s->eventCount ? &s->events[index] : 0;
}

static void observe(bc_state *s) {
    int t;
    if (!s->monitor || bc_offline(s, s->room)) return;
    for (t = 0; t < BC_SCP008; t++) {
        if (bc_threat_room(s, t) == s->room) {
            s->scp[t].seenRoom = s->room;
            s->scp[t].seenAt = s->tick;
        }
    }
}

static void stop(bc_state *s, int status, const char *reason) {
    s->status = status;
    strncpy(s->reason, reason, BC_MESSAGE - 1);
    s->reason[BC_MESSAGE - 1] = 0;
    note(s, reason, status == BC_WON ? BC_TONE_OK : BC_TONE_ALERT, status == BC_WON ? BC_CUE_SUCCESS : BC_CUE_ALARM);
}

static int spend(bc_state *s, int cost) {
    if (s->power <= cost) {
        note(s, "Insufficient grid charge.", BC_TONE_ALERT, BC_CUE_NONE);
        return 0;
    }
    s->power -= cost;
    return 1;
}

static void lose_person(bc_state *s, bc_person *p, const char *reason) {
    char text[BC_MESSAGE];
    p->status = BC_GONE;
    snprintf(text, sizeof text, "D-%d lost %s.", p->id, reason);
    note(s, text, BC_TONE_ALERT, BC_CUE_ALARM);
}

static void lose_people_at(bc_state *s, int room, const char *reason) {
    int i;
    for (i = 0; i < s->peopleCount; i++)
        if (person_room(&s->people[i]) == room) lose_person(s, &s->people[i], reason);
}

static int vent_room(int room) {
    return room == BC_VENTS || room == BC_INTAKE || room == BC_MEDICAL || room == BC_LAB008;
}

static void guard_fall_back(bc_state *s, const char *why) {
    s->guard.leave = s->tick;
    s->guard.ready = s->tick + 8;
    note(s, why, BC_TONE_ALERT, BC_CUE_NONE);
}

static int kill_instances_at(bc_state *s, int room) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_PEOPLE; i++)
        if (s->instance[i].alive && s->instance[i].room == room) {
            s->instance[i].alive = 0;
            n++;
        }
    return n;
}

/* -------------------------------------------------------------- commands */

int bc_command_used(const bc_state *s, int command) {
    switch (command) {
    case BC_CMD_DOOR: return bc_has(s, BC_SCP049) || bc_has(s, BC_SCP008);
    case BC_CMD_VENT: return bc_has(s, BC_SCP939) || bc_has(s, BC_SCP008);
    case BC_CMD_LURE: return bc_has(s, BC_SCP939);
    case BC_CMD_RECALL: return bc_has(s, BC_SCP106);
    case BC_CMD_PURGE: return bc_has(s, BC_SCP008);
    default: return 1;
    }
}

int bc_command_enabled(const bc_state *s, int command) {
    if (s->status != BC_RUNNING || !bc_command_used(s, command)) return 0;
    switch (command) {
    case BC_CMD_TESLA: return s->tick >= s->gateReady && s->power > BC_COST[command];
    case BC_CMD_GUARD: return s->tick >= s->guard.ready && s->power > BC_COST[command];
    case BC_CMD_RESTORE: return bc_offline(s, s->room) && s->power > BC_COST[command];
    case BC_CMD_LURE: return s->tick >= s->lureReady && vent_room(s->room) && s->power > BC_COST[command];
    case BC_CMD_RECALL: return s->tick >= s->recallReady && s->stage106 > 0 && s->power > BC_COST[command];
    case BC_CMD_PURGE: return s->tick >= s->purgeReady && s->outbreak && s->power > BC_COST[command];
    default: return 1;
    }
}

void bc_set_monitor(bc_state *s, int on) {
    s->monitor = on ? 1 : 0;
    observe(s);
}

void bc_select(bc_state *s, int room) {
    if (room < 0 || room >= BC_ROOMS) return;
    s->room = room;
    observe(s);
}

static void toggle(bc_state *s, int door, const char *label) {
    char text[BC_MESSAGE];
    s->doors[door] = !s->doors[door];
    snprintf(text, sizeof text, "%s%s", label, s->doors[door] ? " sealed." : " opened.");
    note(s, text, BC_TONE_INFO, BC_CUE_CLICK);
}

int bc_command(bc_state *s, int command) {
    int before = s->eventNumber, done = 0;
    if (s->status != BC_RUNNING || command < 0 || command >= BC_COMMANDS || !bc_command_used(s, command)) return 0;
    switch (command) {
    case BC_CMD_WEST: toggle(s, BC_DOOR_WEST, "West door"); done = 1; break;
    case BC_CMD_EXIT: toggle(s, BC_DOOR_EXIT, "Exit door"); done = 1; break;
    case BC_CMD_DOOR: toggle(s, BC_DOOR_BOOTH, "Booth door"); done = 1; break;
    case BC_CMD_VENT: toggle(s, BC_DOOR_VENT, "Booth vent"); done = 1; break;
    case BC_CMD_TESLA:
        if (s->tick < s->gateReady || !spend(s, BC_COST[command])) break;
        done = 1;
        s->gateReady = s->tick + 12;
        s->flashUntil = s->tick + 1;
        note(s, "Tesla discharged in Junction.", BC_TONE_ALERT, BC_CUE_TESLA);
        lose_people_at(s, BC_JUNCTION, "in Tesla discharge");
        if (kill_instances_at(s, BC_JUNCTION)) note(s, "Tesla destroyed an SCP-008 instance.", BC_TONE_OK, BC_CUE_NONE);
        if (bc_guard_at(s, BC_JUNCTION)) guard_fall_back(s, "Security team fell back after the discharge.");
        if (s->scp[BC_SCP173].room == BC_JUNCTION) {
            s->scp[BC_SCP173].room = BC_CONTAINMENT;
            s->scp[BC_SCP173].next = s->tick + 9;
            note(s, "Containment sensor confirms SCP-173 returned.", BC_TONE_OK, BC_CUE_NONE);
            s->scp[BC_SCP173].seenRoom = BC_CONTAINMENT;
            s->scp[BC_SCP173].seenAt = s->tick;
        }
        break;
    case BC_CMD_GUARD:
        if (s->tick < s->guard.ready || !spend(s, BC_COST[command])) break;
        done = 1;
        s->guard.room = s->room;
        s->guard.arrive = s->tick + 3;
        s->guard.leave = s->tick + 15;
        s->guard.ready = s->tick + 23;
        notef(s, BC_TONE_INFO, BC_CUE_CLICK, "Security en route to CAM %02d.", s->room + 1);
        break;
    case BC_CMD_RESTORE:
        if (!bc_offline(s, s->room) || !spend(s, BC_COST[command])) break;
        done = 1;
        s->jam.room = -1;
        s->jam.until = s->tick;
        notef(s, BC_TONE_OK, BC_CUE_CLICK, "Signal restored on CAM %02d.", s->room + 1);
        break;
    case BC_CMD_LURE:
        if (s->tick < s->lureReady || !vent_room(s->room) || !spend(s, BC_COST[command])) break;
        done = 1;
        s->lure = s->room;
        s->lureReady = s->tick + 10;
        notef(s, BC_TONE_INFO, BC_CUE_CLICK, "Audio lure playing on CAM %02d.", s->room + 1);
        break;
    case BC_CMD_RECALL:
        if (s->tick < s->recallReady || s->stage106 == 0 || !spend(s, BC_COST[command])) break;
        done = 1;
        s->stage106 = 0;
        s->scp[BC_SCP106].room = BC_CHAMBER106;
        s->scp[BC_SCP106].next = s->tick + s->cfg->scp106Step + 8;
        s->recallReady = s->tick + 20;
        note(s, "Recall broadcast. SCP-106 sank back into Chamber 106.", BC_TONE_OK, BC_CUE_SUCCESS);
        break;
    case BC_CMD_PURGE:
        if (s->tick < s->purgeReady || !s->outbreak || !spend(s, BC_COST[command])) break;
        done = 1;
        s->purgeReady = s->tick + 6;
        s->contaminated[s->room] = 0;
        if (kill_instances_at(s, s->room))
            notef(s, BC_TONE_OK, BC_CUE_CLICK, "Purge destroyed SCP-008 instances on CAM %02d.", s->room + 1);
        else
            notef(s, BC_TONE_OK, BC_CUE_CLICK, "Decontamination purge on CAM %02d.", s->room + 1);
        break;
    }
    (void)before;
    observe(s);
    return done;
}

/* ------------------------------------------------------------------ init */

void bc_init(bc_state *s, int night, uint32_t seed) {
    int i;
    if (night < 1) night = 1;
    if (night > BC_NIGHTS) night = BC_NIGHTS;
    memset(s, 0, sizeof *s);
    s->night = night;
    s->cfg = &BC_NIGHT[night - 1];
    s->rng = seed ? seed : 0x5C9173u + (uint32_t)night;
    s->room = BC_JUNCTION;
    s->power = s->capacity = s->cfg->power;
    s->status = BC_RUNNING;
    s->monitor = 1;
    s->guard.room = -1;
    s->jam.room = -1;
    s->lure = -1;
    for (i = 0; i < BC_THREATS - 1; i++) s->scp[i].room = -1;
    s->scp[BC_SCP173].room = BC_CONTAINMENT;
    s->scp[BC_SCP173].next = 9;
    s->scp[BC_SCP173].seenRoom = BC_CONTAINMENT;
    s->scp[BC_SCP049].room = BC_CELL049;
    s->scp[BC_SCP049].next = s->cfg->scp049Start;
    s->scp[BC_SCP049].seenRoom = BC_CELL049;
    s->scp[BC_SCP939].room = BC_VENTS;
    s->scp[BC_SCP939].next = s->cfg->scp939Start;
    s->scp[BC_SCP939].seenRoom = BC_VENTS;
    s->scp[BC_SCP106].room = BC_CHAMBER106;
    s->scp[BC_SCP106].next = s->cfg->scp106Start;
    s->scp[BC_SCP106].seenRoom = BC_CHAMBER106;
    s->peopleCount = s->cfg->people;
    for (i = 0; i < s->peopleCount; i++) {
        s->people[i].id = 401 + i;
        s->people[i].start = s->cfg->starts[i];
        s->people[i].stage = -1;
        s->people[i].next = s->cfg->starts[i];
        s->people[i].status = BC_PENDING;
    }
}

/* ------------------------------------------------------------- SCP-173 */

static void move173(bc_state *s) {
    int *room = &s->scp[BC_SCP173].room;
    if (s->tick < s->scp[BC_SCP173].next) return;
    if (bc_guard_at(s, *room)) {
        s->scp[BC_SCP173].next = s->tick + 1;
        return;
    }
    switch (*room) {
    case BC_CONTAINMENT: *room = BC_WEST_HALL; break;
    case BC_WEST_HALL: *room = s->doors[BC_DOOR_WEST] ? BC_RELAY : BC_JUNCTION; break;
    case BC_RELAY: *room = BC_JUNCTION; break;
    case BC_JUNCTION:
        if (s->doors[BC_DOOR_EXIT]) {
            s->scp[BC_SCP173].next = s->tick + 1;
            return;
        }
        *room = BC_EVAC;
        note(s, "Evac Lift motion alarm. Check CAM 06.", BC_TONE_ALERT, BC_CUE_ALARM);
        break;
    case BC_EVAC: stop(s, BC_LOST, "SCP-173 escaped through Evac Lift."); return;
    }
    s->scp[BC_SCP173].next = s->tick + (*room == BC_EVAC ? 6 : s->cfg->scp173Step);
}

/* ---------------------------------------------------------- D-Class */

static void move_people(bc_state *s) {
    int i;
    for (i = 0; i < s->peopleCount; i++) {
        bc_person *p = &s->people[i];
        if (s->tick < p->next) continue;
        if (p->status == BC_PENDING) {
            p->status = BC_ACTIVE;
            p->stage = 0;
            p->next = s->tick + 4;
            notef(s, BC_TONE_INFO, BC_CUE_CLICK, "D-%d tagged at Intake. Track CAM 05.", p->id);
            continue;
        }
        if (p->status != BC_ACTIVE) continue;
        if (p->stage == 2 && s->doors[BC_DOOR_EXIT]) continue;
        if (p->stage == 3) continue;
        p->stage++;
        p->next = s->tick + (p->stage == 2 ? 5 : 4);
    }
}

/* ------------------------------------------------------------- SCP-049 */

static void move049(bc_state *s) {
    int *room = &s->scp[BC_SCP049].room;
    const bc_night *n = s->cfg;
    if (!bc_has(s, BC_SCP049) || s->tick < s->scp[BC_SCP049].next) return;
    if (*room < BC_ROOMS && bc_guard_at(s, *room)) {
        s->scp[BC_SCP049].next = s->tick + 1;
        return;
    }
    switch (*room) {
    case BC_CELL049:
        *room = BC_MEDICAL;
        note(s, "Cell 049 door forced. Medical Bay motion.", BC_TONE_ALERT, BC_CUE_ALARM);
        break;
    case BC_MEDICAL: *room = bc_people_at(s, BC_RELAY, 0) ? BC_RELAY : BC_EAST_HALL; break;
    case BC_RELAY: *room = BC_MEDICAL; break;
    case BC_EAST_HALL:
        *room = BC_BOOTH;
        note(s, "Three slow knocks at the booth door.", BC_TONE_ALERT, BC_CUE_KNOCK);
        s->scp[BC_SCP049].next = s->tick + n->scp049Knock;
        return;
    case BC_BOOTH:
        if (!s->doors[BC_DOOR_BOOTH]) {
            stop(s, BC_LOST, "SCP-049 entered the booth. \"You are not well.\"");
            return;
        }
        *room = BC_MEDICAL;
        note(s, "Footsteps fade from the booth door.", BC_TONE_OK, BC_CUE_NONE);
        break;
    }
    s->scp[BC_SCP049].next = s->tick + n->scp049Step;
}

/* ------------------------------------------------------------- SCP-939 */

static void mimic(bc_state *s, int atVent) {
    static const char *const vent[3] = {
        "VENT: \"It's D-%d! I'm stuck in the duct, open up!\"",
        "VENT: \"Operator? D-%d. Please, the vent, I can't breathe.\"",
        "VENT: \"D-%d here. They're gone. You can open it now.\"",
    };
    static const char *const radio[3] = {
        "RADIO: \"D-%d at Relay. All clear down here.\"",
        "RADIO: \"Security to booth: D-%d is with us, stand by.\"",
        "RADIO: \"D-%d... is anyone there? Hello?\"",
    };
    int who = 401 + next_random(s, s->peopleCount);
    int line = next_random(s, 3);
    notef(s, BC_TONE_MIMIC, BC_CUE_MIMIC, atVent ? vent[line] : radio[line], who);
}

static void move939(bc_state *s) {
    int *room = &s->scp[BC_SCP939].room;
    const bc_night *n = s->cfg;
    if (!bc_has(s, BC_SCP939) || s->tick < s->scp[BC_SCP939].next) return;
    if (*room == BC_BOOTH) {
        if (s->doors[BC_DOOR_VENT]) {
            *room = BC_VENTS;
            note(s, "Vent seal held. Scraping moves away.", BC_TONE_OK, BC_CUE_NONE);
        } else if (s->lure >= 0) {
            *room = s->lure;
            s->lure = -1;
        } else {
            stop(s, BC_LOST, "SCP-939 came through the booth vent.");
            return;
        }
    } else if (s->lure >= 0 && s->lure != *room) {
        *room = s->lure;
        s->lure = -1;
    } else if (*room != BC_VENTS) {
        s->lure = -1;
        *room = BC_VENTS;
    } else {
        s->lure = -1;
        if (bc_people_at(s, BC_INTAKE, 0)) {
            *room = BC_INTAKE;
        } else {
            int roll = next_random(s, 4);
            if (roll == 0 || roll == 3) {
                *room = BC_BOOTH;
                mimic(s, 1);
                s->scp[BC_SCP939].next = s->tick + n->scp939Window;
                return;
            }
            *room = roll == 1 ? BC_MEDICAL : BC_LAB008;
            if (next_random(s, 3) == 0) mimic(s, 0);
        }
    }
    s->scp[BC_SCP939].next = s->tick + n->scp939Step;
}

/* ------------------------------------------------------------- SCP-106 */

static void move106(bc_state *s) {
    int *room = &s->scp[BC_SCP106].room;
    const bc_night *n = s->cfg;
    if (!bc_has(s, BC_SCP106) || s->tick < s->scp[BC_SCP106].next) return;
    if (s->stage106 >= 2) {
        if (s->stage106 == 3) {
            stop(s, BC_LOST, "SCP-106 pulled the operator through the floor.");
            return;
        }
        s->stage106 = 3;
        *room = BC_BOOTH;
        note(s, "Black corrosion is spreading across the booth floor!", BC_TONE_ALERT, BC_CUE_ALARM);
        s->scp[BC_SCP106].next = s->tick + n->scp106Window;
        return;
    }
    {
        int pick = next_random(s, BC_ROOMS - 1);
        if (pick >= BC_CHAMBER106) pick++;
        if (pick == *room) pick = pick == BC_CONTAINMENT ? BC_WEST_HALL : BC_CONTAINMENT;
        *room = pick;
    }
    s->stage106++;
    notef(s, BC_TONE_ALERT, BC_CUE_ALARM, "Corrosion through the wall on CAM %02d.", *room + 1);
    if (bc_guard_at(s, *room)) guard_fall_back(s, "Security team fled the corrosion.");
    s->scp[BC_SCP106].next = s->tick + n->scp106Step;
}

/* ------------------------------------------------------------- SCP-008 */

static int link_open(const bc_state *s, const bc_link *l) {
    return l->door == BC_DOOR_NONE || !s->doors[l->door];
}

static void spread008(bc_state *s) {
    const bc_night *n = s->cfg;
    int frontier[BC_ROOMS], count = 0, i, r;
    if (!bc_has(s, BC_SCP008)) return;
    if (s->tick == n->outbreakAt) {
        s->outbreak = 1;
        s->contaminated[BC_LAB008] = 1;
        s->nextSpread = s->tick + n->outbreakStep;
        note(s, "Lab 008 seal failure! Contamination alarm.", BC_TONE_ALERT, BC_CUE_ALARM);
        return;
    }
    if (!s->outbreak || s->tick < s->nextSpread) return;
    s->nextSpread = s->tick + n->outbreakStep;
    /* The booth is exposed through any open link to a contaminated room. */
    for (i = 0; i < BC_LINKS; i++) {
        const bc_link *l = &BC_LINK[i];
        if (l->b == BC_BOOTH && s->contaminated[l->a] && link_open(s, l)) {
            s->boothAir++;
            if (s->boothAir >= 2) {
                stop(s, BC_LOST, "SCP-008 reached the booth air supply.");
                return;
            }
            note(s, "Booth air sensor: SCP-008 trace! Seal the booth.", BC_TONE_ALERT, BC_CUE_ALARM);
            break;
        }
    }
    for (r = 0; r < BC_ROOMS; r++) {
        if (s->contaminated[r]) continue;
        for (i = 0; i < BC_LINKS; i++) {
            const bc_link *l = &BC_LINK[i];
            int other = l->a == r ? l->b : l->b == r ? l->a : -1;
            if (other < 0 || other >= BC_ROOMS || !s->contaminated[other] || !link_open(s, l)) continue;
            frontier[count++] = r;
            break;
        }
    }
    if (!count) return;
    r = frontier[next_random(s, count)];
    s->contaminated[r] = 1;
    notef(s, BC_TONE_ALERT, BC_CUE_NONE, "Contamination spread to CAM %02d.", r + 1);
}

/* Next room on the walking route from a room to the booth (no ducts). */
static const int TO_BOOTH[BC_ROOMS] = {
    BC_WEST_HALL, BC_RELAY, BC_MEDICAL, BC_RELAY, BC_RELAY, BC_JUNCTION,
    BC_MEDICAL, BC_EAST_HALL, BC_BOOTH, BC_EAST_HALL, BC_INTAKE, BC_INTAKE,
};

static const bc_link *find_link(int a, int b) {
    int i;
    for (i = 0; i < BC_LINKS; i++)
        if ((BC_LINK[i].a == a && BC_LINK[i].b == b) || (BC_LINK[i].a == b && BC_LINK[i].b == a)) return &BC_LINK[i];
    return 0;
}

static void infect(bc_state *s) {
    int i, j;
    for (i = 0; i < s->peopleCount; i++) {
        bc_person *p = &s->people[i];
        int room = person_room(p);
        if (room < 0 || (!s->contaminated[room] && !bc_instances_at(s, room))) continue;
        lose_person(s, p, "to SCP-008 infection");
        for (j = 0; j < BC_MAX_PEOPLE; j++)
            if (!s->instance[j].alive) {
                s->instance[j].alive = 1;
                s->instance[j].room = room;
                s->instance[j].next = s->tick + 4;
                s->instance[j].banging = 0;
                break;
            }
    }
}

static void move_instances(bc_state *s) {
    int i;
    for (i = 0; i < BC_MAX_PEOPLE; i++) {
        int hop;
        const bc_link *l;
        if (!s->instance[i].alive) continue;
        if (bc_guard_at(s, s->instance[i].room)) {
            s->instance[i].alive = 0;
            note(s, "Security put down an SCP-008 instance.", BC_TONE_OK, BC_CUE_NONE);
            continue;
        }
        if (s->tick < s->instance[i].next) continue;
        hop = TO_BOOTH[s->instance[i].room];
        l = find_link(s->instance[i].room, hop);
        if (l && !link_open(s, l)) {
            s->instance[i].next = s->tick + 1;
            if (hop == BC_BOOTH && !s->instance[i].banging) {
                s->instance[i].banging = 1;
                note(s, "Something is pounding on the booth door.", BC_TONE_ALERT, BC_CUE_KNOCK);
            }
            continue;
        }
        if (hop == BC_BOOTH) {
            stop(s, BC_LOST, "An SCP-008 instance broke into the booth.");
            return;
        }
        s->instance[i].room = hop;
        s->instance[i].banging = 0;
        s->instance[i].next = s->tick + 5;
    }
}

/* ----------------------------------------------------------------- tick */

void bc_tick(bc_state *s) {
    const bc_night *n = s->cfg;
    int i, lost, room;
    if (s->status != BC_RUNNING) return;
    s->tick++;
    s->power -= bc_load(s);
    if (s->power < 0) s->power = 0;
    if (!s->power) {
        stop(s, BC_LOST, "Grid exhausted. The facility went dark.");
        return;
    }
    if (s->tick == s->guard.arrive) {
        notef(s, BC_TONE_OK, BC_CUE_CLICK, "Security on station at CAM %02d.", s->guard.room + 1);
        if (bc_has(s, BC_SCP939) && s->scp[BC_SCP939].room == s->guard.room) {
            s->scp[BC_SCP939].room = BC_VENTS;
            s->scp[BC_SCP939].next = s->tick + n->scp939Step;
            note(s, "Security drove SCP-939 back into the ducts.", BC_TONE_OK, BC_CUE_NONE);
        }
        if (bc_has(s, BC_SCP106) && s->stage106 && s->scp[BC_SCP106].room == s->guard.room)
            guard_fall_back(s, "Security team fled the corrosion.");
    }
    if (s->tick == s->guard.leave) note(s, "Security returning to staging.", BC_TONE_INFO, BC_CUE_NONE);
    if (s->night == 1) {
        for (i = 0; i < 3; i++) {
            if (s->tick != JAM_AT[i]) continue;
            room = JAM_ROOM[i] < 0 ? s->room : JAM_ROOM[i];
            s->jam.room = room;
            s->jam.until = s->tick + 5;
            notef(s, BC_TONE_ALERT, BC_CUE_ALARM, "SCP-079 disrupted CAM %02d.", room + 1);
        }
    } else if (s->tick % 23 == 0) {
        room = (s->tick / 23) % 2 ? s->room : next_random(s, BC_ROOMS);
        s->jam.room = room;
        s->jam.until = s->tick + 5;
        notef(s, BC_TONE_ALERT, BC_CUE_ALARM, "SCP-079 disrupted CAM %02d.", room + 1);
    }
    if (s->tick == s->jam.until && s->jam.room >= 0) {
        s->jam.room = -1;
        note(s, "Camera relay backup is online.", BC_TONE_OK, BC_CUE_NONE);
    }
    move173(s);
    if (s->status != BC_RUNNING) return;
    move_people(s);
    if (!bc_guard_at(s, s->scp[BC_SCP173].room)) lose_people_at(s, s->scp[BC_SCP173].room, "near SCP-173");

    move049(s);
    if (s->status != BC_RUNNING) return;
    move939(s);
    if (s->status != BC_RUNNING) return;
    move106(s);
    if (s->status != BC_RUNNING) return;
    spread008(s);
    if (s->status != BC_RUNNING) return;
    move_instances(s);
    if (s->status != BC_RUNNING) return;
    if (bc_has(s, BC_SCP049)) {
        room = s->scp[BC_SCP049].room;
        if (room < BC_ROOMS && !bc_guard_at(s, room)) lose_people_at(s, room, "to SCP-049's \"cure\"");
    }
    if (bc_has(s, BC_SCP939)) {
        room = s->scp[BC_SCP939].room;
        if (room < BC_ROOMS && !bc_guard_at(s, room)) lose_people_at(s, room, "to SCP-939");
    }
    if (bc_has(s, BC_SCP106) && (s->stage106 == 1 || s->stage106 == 2))
        lose_people_at(s, s->scp[BC_SCP106].room, "into SCP-106's pocket dimension");
    if (bc_has(s, BC_SCP008)) infect(s);

    for (i = 0; i < s->peopleCount; i++) {
        bc_person *p = &s->people[i];
        if (person_room(p) == BC_EVAC && s->tick >= p->next) {
            p->status = BC_RESCUED;
            notef(s, BC_TONE_OK, BC_CUE_SUCCESS, "D-%d cleared the lift.", p->id);
        }
    }
    observe(s);
    lost = bc_count(s, BC_GONE);
    if (lost >= s->peopleCount - n->required + 1) {
        char text[BC_MESSAGE];
        snprintf(text, sizeof text, "%d D-Class were lost. Extraction objective failed.", lost);
        if (lost == 2) strcpy(text, "Two D-Class were lost. Extraction objective failed.");
        stop(s, BC_LOST, text);
    } else if (s->tick >= n->seconds) {
        int found = bc_count(s, BC_RESCUED);
        if (found >= n->required) {
            char text[BC_MESSAGE];
            snprintf(text, sizeof text, "%d D-Class extracted. Relief crew has the console.", found);
            stop(s, BC_WON, text);
        } else {
            char text[BC_MESSAGE];
            snprintf(text, sizeof text, "Relief crew arrived before %d D-Class were extracted.", n->required);
            if (n->required == 2) strcpy(text, "Relief crew arrived before two D-Class were extracted.");
            stop(s, BC_LOST, text);
        }
    }
}
