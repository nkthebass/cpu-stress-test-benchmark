/* Core tests: map sanity, determinism, and campaign balance with a scripted director. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/bc_core.h"
#include "bot.h"

static int play(uint32_t seed, int idle, bc_state *out) {
    static bc_state s;
    int guard = 0;
    bc_init(&s, seed);
    while (s.status == BC_RUNNING || s.status == BC_DAY_OVER) {
        if (idle) { if (s.status == BC_DAY_OVER) bc_order(&s, BC_O_NEXTDAY, 0, 0); }
        else bot_step(&s);
        bc_tick(&s);
        if (++guard > 200000) { printf("runaway game, seed %u\n", seed); exit(1); }
    }
    if (out) *out = s;
    return s.status == BC_WON;
}

static void map_tests(void) {
    static bc_state s;
    int a, b, i, reach;
    bc_init(&s, 1);
    for (a = 0; a < BC_ROOMS; a++) {
        for (i = 0; i < s.linkCount[a]; i++) {
            b = s.links[a][i];
            assert(bc_is_linked(&s, b, a));
            /* links join grid neighbours, so the map can draw them as corridors */
            assert(abs(BC_ROOM[a].x - BC_ROOM[b].x) + abs(BC_ROOM[a].y - BC_ROOM[b].y) == 1);
        }
        for (b = 0; b < BC_ROOMS; b++)
            if (a != b && BC_ROOM[a].x == BC_ROOM[b].x && BC_ROOM[a].y == BC_ROOM[b].y) { printf("overlap %d %d\n", a, b); exit(1); }
        reach = bc_next_hop(&s, BC_R_GATEB, a);
        assert(reach >= 0);
    }
    for (i = 0; i < 9; i++) assert(BC_ROOM[BC_SCP[i].cell].scp == i);
    for (i = 0; i < BC_TEST_COUNT; i++) assert(bc_test_room(i) < BC_ROOMS);
    /* locking the LCZ checkpoint cuts Light Containment off */
    s.locked[BC_R_CHECKLCZ] = 1;
    assert(bc_next_hop(&s, BC_R_GATEB, BC_R_DCELLS) < 0);
    printf("map: %d rooms, all reachable, links are grid neighbours\n", BC_ROOMS);
}

static void determinism(void) {
    static bc_state a, b;
    play(77, 0, &a);
    play(77, 0, &b);
    assert(memcmp(&a, &b, sizeof a) == 0);
    printf("determinism: identical replays\n");
}

static int ci_alive(const bc_state *s) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) n += s->unit[i].alive && s->unit[i].type == BC_U_CI;
    return n;
}

/* Guards answer a CI raid on their own; RESPOND and RECONTAIN orders work. */
static void security_tests(void) {
    static bc_state s;
    int seed, t, responders = 0, fights = 0, before, raidsBeaten = 0, hunts = 0;
    for (seed = 0; seed < 20; seed++) {
        bc_init(&s, 500 + seed);
        s.raidAt = 2;
        for (t = 0; t < 3; t++) bc_tick(&s);
        before = ci_alive(&s);
        assert(before >= 3);
        for (t = 0; t < 40 && s.status == BC_RUNNING; t++) {
            int i, r;
            bc_tick(&s);
            for (i = 0; i < BC_MAX_UNITS; i++) responders += s.unit[i].alive && s.unit[i].state == BC_ST_RESPOND;
            for (r = 0; r < BC_ROOMS; r++) fights += s.fight[r];
        }
        raidsBeaten += ci_alive(&s) < before;
        /* MTF hunt a loose SCP-049 down */
        bc_init(&s, 900 + seed);
        s.scp[BC_S049].state = BC_BREACHED;
        s.scp[BC_S049].room = BC_R_HCZHALL;
        assert(bc_order(&s, BC_O_RECONTAIN, BC_S049, 0));
        for (t = 0; t < 60 && s.scp[BC_S049].state == BC_BREACHED; t++) bc_tick(&s);
        hunts += s.scp[BC_S049].state == BC_CONTAINED;
    }
    printf("security: guards engaged %d/20 raids unordered (%d fight ticks), MTF recontained SCP-049 %d/20\n", raidsBeaten,
           fights, hunts);
    assert(responders > 0 && fights > 0);
    assert(raidsBeaten >= 15);
    assert(hunts >= 15);
    /* MTF call-ins: BC_MTF_CALLS a day, refilled each morning */
    bc_init(&s, 4242);
    s.funds = 5000;
    for (t = 0; t < BC_MTF_CALLS; t++) assert(bc_order(&s, BC_O_HIRE, BC_U_MTF, 0));
    assert(!bc_order_ok(&s, BC_O_HIRE, BC_U_MTF, 0));
    while (s.status == BC_RUNNING) bc_tick(&s);
    assert(bc_order(&s, BC_O_NEXTDAY, 0, 0));
    assert(s.mtfCalls == BC_MTF_CALLS && bc_order_ok(&s, BC_O_HIRE, BC_U_MTF, 0));
    printf("mtf: %d call-ins a day, refilled at dawn\n", BC_MTF_CALLS);
}

int main(int argc, char **argv) {
    int seeds = argc > 1 ? atoi(argv[1]) : 100, i, wins = 0, idleWins = 0, days = 0, deaths = 0, breaches = 0, tests = 0;
    int lostDay[BC_CAMPAIGN_DAYS + 2] = {0};
    map_tests();
    determinism();
    security_tests();
    for (i = 0; i < seeds; i++) {
        static bc_state s;
        wins += play(1000 + i, 0, &s);
        days += s.day;
        deaths += s.totalDeaths;
        breaches += s.totalBreaches;
        tests += s.totalTests;
        if (s.status == BC_LOST) {
            lostDay[s.day]++;
            if (i < 3) printf("  seed %d lost on day %d: %s (rep %d, funds %d)\n", 1000 + i, s.day, s.reason, s.reputation, s.funds);
        }
        idleWins += play(1000 + i, 1, 0);
    }
    printf("bot director: %d/%d campaigns won, avg day reached %.1f, per game: %.1f deaths, %.1f breaches, %.1f tests\n",
           wins, seeds, (double)days / seeds, (double)deaths / seeds, (double)breaches / seeds, (double)tests / seeds);
    printf("idle director: %d/%d won\nlosses by day:", idleWins, seeds);
    for (i = 1; i <= BC_CAMPAIGN_DAYS; i++) if (lostDay[i]) printf(" d%d:%d", i, lostDay[i]);
    printf("\n");
    if (idleWins) { printf("FAIL: idle play should not win\n"); return 1; }
    printf("all core tests passed\n");
    return 0;
}
