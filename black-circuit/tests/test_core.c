/*
 * Native tests for the shared core:
 *   1. the port brief's Night 1 parity trace,
 *   2. no-input behaviour,
 *   3. a heuristic operator that must be able to clear every night,
 *      while an idle operator must fail every night.
 * Build: cc -std=c99 -Wall -O2 tests/test_core.c core/bc_core.c -o test_core
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/bc_core.h"

static int failures = 0;
#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (!(cond)) {                                      \
            failures++;                                     \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);     \
            printf(__VA_ARGS__);                            \
            printf("\n");                                   \
        }                                                   \
    } while (0)

static void run_to(bc_state *s, int tick) {
    while (s->tick < tick && s->status == BC_RUNNING) bc_tick(s);
}

static void test_brief_trace(void) {
    bc_state s;
    bc_init(&s, 1, 0);
    bc_select(&s, BC_JUNCTION);
    run_to(&s, 9);
    bc_command(&s, BC_CMD_GUARD);
    CHECK(s.scp[0].room == BC_WEST_HALL && s.power == 883, "tick 9: room %d power %d", s.scp[0].room, s.power);
    run_to(&s, 24);
    bc_command(&s, BC_CMD_TESLA);
    CHECK(s.scp[0].room == BC_CONTAINMENT && bc_count(&s, BC_RESCUED) == 1 && s.power == 668,
          "tick 24: room %d rescued %d power %d", s.scp[0].room, bc_count(&s, BC_RESCUED), s.power);
    run_to(&s, 33);
    bc_command(&s, BC_CMD_GUARD);
    CHECK(s.scp[0].room == BC_WEST_HALL && s.power == 551, "tick 33: room %d power %d", s.scp[0].room, s.power);
    run_to(&s, 48);
    bc_command(&s, BC_CMD_EXIT);
    CHECK(s.scp[0].room == BC_JUNCTION && s.power == 506, "tick 48: room %d power %d", s.scp[0].room, s.power);
    run_to(&s, 61);
    bc_command(&s, BC_CMD_TESLA);
    bc_command(&s, BC_CMD_EXIT);
    CHECK(s.scp[0].room == BC_CONTAINMENT && bc_count(&s, BC_RESCUED) == 2 && s.power == 141,
          "tick 61: room %d rescued %d power %d", s.scp[0].room, bc_count(&s, BC_RESCUED), s.power);
    run_to(&s, 84);
    CHECK(s.status == BC_WON && bc_count(&s, BC_RESCUED) == 3 && bc_count(&s, BC_GONE) == 0 && s.power == 72,
          "tick 84: status %d rescued %d lost %d power %d", s.status, bc_count(&s, BC_RESCUED),
          bc_count(&s, BC_GONE), s.power);
    printf("brief trace: %s\n", s.status == BC_WON && s.power == 72 ? "ok" : "MISMATCH");
}

static int saw_event(const bc_state *s, const char *text) {
    int i;
    for (i = 0; i < s->eventCount; i++)
        if (strstr(s->events[i].message, text)) return 1;
    return 0;
}

static void operator_turn(bc_state *s);

static void test_idle(void) {
    bc_state s;
    int jam23 = 0, jam46 = 0, jam69 = 0;
    bc_init(&s, 1, 0);
    run_to(&s, 40);
    CHECK(s.status == BC_LOST && s.tick == 31, "idle escape at %d (status %d)", s.tick, s.status);
    CHECK(strstr(s.reason, "escaped") != 0, "idle reason: %s", s.reason);

    /* Play Night 1 with the operator bot (watching CAM 03) and watch the SCP-079 schedule. */
    bc_init(&s, 1, 0);
    bc_select(&s, BC_RELAY);
    while (s.tick < 84 && s.status == BC_RUNNING) {
        operator_turn(&s);
        bc_select(&s, BC_RELAY);
        bc_tick(&s);
        if (s.tick == 23) jam23 = s.jam.room == BC_RELAY && saw_event(&s, "disrupted CAM 03");
        if (s.tick == 46) jam46 = s.jam.room == BC_JUNCTION && saw_event(&s, "disrupted CAM 04");
        if (s.tick == 69) jam69 = s.jam.room == BC_RELAY;
        if (s.tick == 28) CHECK(s.jam.room == -1, "outage should last five ticks");
    }
    CHECK(jam23 && jam46 && jam69, "jam schedule 23:%d 46:%d 69:%d", jam23, jam46, jam69);
    printf("idle and jam schedule: ok\n");
}

/* --- heuristic operator ------------------------------------------------ */

static void press(bc_state *s, int cmd) {
    if (bc_command_enabled(s, cmd)) bc_command(s, cmd);
}

static void set_door(bc_state *s, int door, int cmd, int want) {
    if (s->doors[door] != want) bc_command(s, cmd);
}

static void operator_turn(bc_state *s) {
    int r173 = s->scp[BC_SCP173].room, i;
    int dclassJunction = bc_people_at(s, BC_JUNCTION, 0);
    int keep = s->room;

    /* SCP-049 and SCP-008 at the booth door; SCP-939 at the vent. */
    int doorThreat = (bc_has(s, BC_SCP049) && s->scp[BC_SCP049].room == BC_BOOTH);
    for (i = 0; i < BC_MAX_PEOPLE; i++)
        if (s->instance[i].alive && s->instance[i].room == BC_EAST_HALL) doorThreat = 1;
    if (s->outbreak && s->contaminated[BC_EAST_HALL] && s->nextSpread - s->tick <= 1) doorThreat = 1;
    set_door(s, BC_DOOR_BOOTH, BC_CMD_DOOR, doorThreat);
    {
        int ventThreat = bc_has(s, BC_SCP939) && s->scp[BC_SCP939].room == BC_BOOTH;
        if (s->outbreak && s->contaminated[BC_VENTS] && s->nextSpread - s->tick <= 1) ventThreat = 1;
        set_door(s, BC_DOOR_VENT, BC_CMD_VENT, ventThreat);
    }
    if (s->stage106 == 3) press(s, BC_CMD_RECALL);
    if (s->stage106 && s->stage106 < 3) {
        int r106 = s->scp[BC_SCP106].room, onRoute = r106 == BC_INTAKE || r106 == BC_RELAY || r106 == BC_JUNCTION ||
                                                     r106 == BC_EVAC;
        if (onRoute && s->power > 1200) press(s, BC_CMD_RECALL);
    }

    /* SCP-008: purge rooms near people and the booth. */
    if (s->outbreak && bc_command_enabled(s, BC_CMD_PURGE)) {
        static const int order[] = {BC_EAST_HALL, BC_VENTS, BC_INTAKE, BC_RELAY, BC_MEDICAL, BC_LAB008, BC_JUNCTION};
        for (i = 0; i < (int)(sizeof order / sizeof order[0]); i++) {
            if (s->contaminated[order[i]] || bc_instances_at(s, order[i])) {
                bc_select(s, order[i]);
                press(s, BC_CMD_PURGE);
                break;
            }
        }
    }

    /* SCP-173: the original playbook. */
    if (r173 == BC_JUNCTION && !dclassJunction && bc_command_enabled(s, BC_CMD_TESLA)) {
        press(s, BC_CMD_TESLA);
        r173 = s->scp[BC_SCP173].room;
    }
    if (r173 == BC_JUNCTION) {
        set_door(s, BC_DOOR_EXIT, BC_CMD_EXIT, 1);
    } else {
        set_door(s, BC_DOOR_EXIT, BC_CMD_EXIT, 0);
    }
    if ((r173 == BC_CONTAINMENT || r173 == BC_WEST_HALL || r173 == BC_RELAY) && bc_command_enabled(s, BC_CMD_GUARD) &&
        s->scp[BC_SCP173].next - s->tick >= 3 && s->scp[BC_SCP173].next - s->tick <= 4) {
        bc_select(s, r173);
        press(s, BC_CMD_GUARD);
    }
    if (bc_has(s, BC_SCP049) && s->scp[BC_SCP049].room == BC_RELAY && bc_command_enabled(s, BC_CMD_GUARD) &&
        bc_people_at(s, BC_RELAY, 0)) {
        bc_select(s, BC_RELAY);
        press(s, BC_CMD_GUARD);
    }
    bc_select(s, keep);
}

typedef struct { int wins, idleWins, powerLeft; char lastReason[BC_MESSAGE]; } night_result;

static night_result play_night(int night, int seeds) {
    night_result r = {0, 0, 0, ""};
    int seed;
    for (seed = 1; seed <= seeds; seed++) {
        bc_state s;
        bc_init(&s, night, (uint32_t)seed * 7919u);
        while (s.status == BC_RUNNING) {
            operator_turn(&s);
            bc_tick(&s);
        }
        if (s.status == BC_WON) {
            r.wins++;
            r.powerLeft += s.power;
        } else {
            strcpy(r.lastReason, s.reason);
        }
        bc_init(&s, night, (uint32_t)seed * 7919u);
        while (s.status == BC_RUNNING) bc_tick(&s);
        if (s.status == BC_WON) r.idleWins++;
    }
    return r;
}

int main(int argc, char **argv) {
    int night, seeds = argc > 1 ? atoi(argv[1]) : 200;
    test_brief_trace();
    test_idle();
    for (night = 1; night <= BC_NIGHTS; night++) {
        night_result r = play_night(night, seeds);
        printf("night %d: operator wins %3d/%d (avg charge left %4d)  idle wins %d  last loss: %s\n", night,
               r.wins, seeds, r.wins ? r.powerLeft / r.wins : 0, r.idleWins, r.lastReason);
        CHECK(r.idleWins == 0, "an idle operator cleared night %d", night);
        CHECK(r.wins * 100 >= seeds * 60, "night %d should be clearable with good play (%d/%d)", night, r.wins, seeds);
    }
    printf(failures ? "%d FAILURE(S)\n" : "all core tests passed\n", failures);
    return failures != 0;
}
