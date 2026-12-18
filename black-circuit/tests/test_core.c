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

/* D-Class never walk alone; patrols walk; knocked-out SCPs are carried home. */
static void site_tests(void) {
    static bc_state s;
    static uint8_t before[BC_MAX_UNITS], hostile[BC_MAX_UNITS];
    int seed, t, i, j, alone = 0, escorted = 0, patrolMoves = 0, carried = 0, woke = 0;
    for (seed = 0; seed < 10; seed++) {
        bc_init(&s, 3000 + seed);
        while (s.day <= 4 && (s.status == BC_RUNNING || s.status == BC_DAY_OVER)) {
            int patrols[2] = {0, 0};
            bot_step(&s);
            for (i = 0; i < BC_MAX_UNITS; i++) {
                before[i] = s.unit[i].alive ? s.unit[i].room : 255;
                hostile[i] = s.unit[i].state == BC_ST_HOSTILE || s.unit[i].state == BC_ST_ARRIVING;
            }
            bc_tick(&s);
            for (i = 0; i < BC_MAX_UNITS; i++) {
                const bc_unit *d = &s.unit[i];
                if (!d->alive || before[i] == 255) continue;
                if (d->patrol) {
                    patrols[d->type == BC_U_RESEARCHER]++;
                    patrolMoves += d->room != before[i];
                }
                if (d->type != BC_U_DCLASS || hostile[i] || d->state == BC_ST_HOSTILE || d->room == before[i]) continue;
                /* moved: an armed escort made the same step */
                for (j = 0; j < BC_MAX_UNITS; j++) {
                    const bc_unit *e = &s.unit[j];
                    if (e->alive && (e->type == BC_U_GUARD || e->type == BC_U_MTF) && e->room == d->room && before[j] == before[i]) break;
                }
                if (j == BC_MAX_UNITS) alone++;
                else escorted++;
            }
            if (s.status == BC_RUNNING && s.tick > 2 && s.tick < BC_DAY_TICKS) {
                assert(patrols[0] <= BC_PATROLS && patrols[1] <= BC_PATROLS);
            }
        }
        /* knock SCP-939 out in the LCZ: guards come and carry it back to storage */
        bc_init(&s, 3100 + seed);
        s.scp[BC_S939].state = BC_BREACHED;
        s.scp[BC_S939].room = BC_R_LCZJUNC;
        s.scp[BC_S939].hp = BC_HP_939;
        assert(!bc_shoot_scp(&s, BC_S173, 50));            /* SCP-173 cannot be shot */
        assert(bc_shoot_scp(&s, BC_S939, BC_HP_939) && bc_scp_down(&s, BC_S939));
        for (t = 0; t < BC_DOWN_TICKS && s.scp[BC_S939].state == BC_BREACHED; t++) bc_tick(&s);
        carried += s.scp[BC_S939].state == BC_CONTAINED;
        /* nobody armed left to carry SCP-049: it comes round */
        bc_init(&s, 3200 + seed);
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s.unit[i].type == BC_U_GUARD || s.unit[i].type == BC_U_MTF) s.unit[i].alive = 0;
        s.scp[BC_S049].state = BC_BREACHED;
        s.scp[BC_S049].room = BC_R_HCZHALL;
        bc_shoot_scp(&s, BC_S049, 100);
        for (t = 0; t < BC_DOWN_TICKS + 1; t++) bc_tick(&s);
        woke += s.scp[BC_S049].state == BC_BREACHED && !s.scp[BC_S049].down && s.scp[BC_S049].hp > 0;
    }
    printf("site: %d escorted D-Class steps, %d alone; %d patrol steps; SCP-939 carried home %d/10; SCP-049 came round %d/10\n",
           escorted, alone, patrolMoves, carried, woke);
    assert(alone == 0 && escorted > 100);
    assert(patrolMoves > 100);
    assert(carried >= 8);
    assert(woke == 10);
}

static int count_events(bc_state *s, int *last, const char *text) {
    int k, n = 0;
    for (k = s->eventCount - 1; k >= 0; k--)
        if (s->events[k].number > *last) {
            n += strstr(s->events[k].message, text) != 0;
            *last = s->events[k].number;
        }
    return n;
}

/* The player's unit is left alone by the simulation; roles change the odds. */
static void player_tests(void) {
    static bc_state s;
    int role, seed, t, p, riots[BC_ROLES] = {0}, raids[BC_ROLES] = {0};
    bc_init(&s, 1);
    assert(bc_join(&s, BC_ROLE_DIRECTOR) == -1 && bc_player(&s) == -1);
    bc_init(&s, 1);
    p = bc_join(&s, BC_ROLE_GUARD);
    assert(p >= 0 && bc_player(&s) == p && s.unit[p].room == BC_R_SECURITY);
    for (t = 0; t < 60; t++) {
        bc_tick(&s);
        assert(s.unit[p].room == BC_R_SECURITY && s.unit[p].task < 0 && s.unit[p].state == BC_ST_IDLE);
    }
    assert(!bc_player_move(&s, BC_R_GATEA));           /* not next door */
    assert(bc_player_move(&s, BC_R_MEDBAY) && s.unit[p].room == BC_R_MEDBAY && s.unit[p].from == BC_R_SECURITY);
    assert(bc_player_move(&s, BC_R_EZJUNC));
    s.locked[BC_R_CHECKEZ] = 1;
    assert(!bc_player_move(&s, BC_R_CHECKEZ));         /* sealed checkpoint */
    /* odds by role: idle sites, ten days */
    for (role = 0; role < BC_ROLES; role++)
        for (seed = 0; seed < 40; seed++) {
            int last = 0, rioted = 0;
            bc_init(&s, 7000 + seed);
            bc_join(&s, role);
            while (s.day <= 10 && (s.status == BC_RUNNING || s.status == BC_DAY_OVER)) {
                if (s.status == BC_DAY_OVER) bc_order(&s, BC_O_NEXTDAY, 0, 0);
                bc_tick(&s);
                if (s.day == 1 && s.tick < 36) rioted |= count_events(&s, &last, "RIOT") > 0; /* rioted by noon on day 1 */
                raids[role] += s.raidAt >= 0 && s.tick == s.raidAt;
            }
            riots[role] += rioted;
        }
    printf("roles: sites rioting by noon, day 1: director %d/40, D-Class %d/40; raids director %d, MTF %d, CI %d\n", riots[BC_ROLE_DIRECTOR],
           riots[BC_ROLE_DCLASS], raids[BC_ROLE_DIRECTOR], raids[BC_ROLE_MTF], raids[BC_ROLE_CI]);
    assert(riots[BC_ROLE_DCLASS] > riots[BC_ROLE_DIRECTOR]);
    assert(raids[BC_ROLE_MTF] > raids[BC_ROLE_DIRECTOR] && raids[BC_ROLE_CI] == 0);
}

/* SCP-106's Recall Protocol: a lure is escorted to the chamber, goes on the PA every twenty minutes
   until 106 comes, and the chamber seals with 106 inside. */
static void recall_tests(void) {
    static bc_state s;
    int seed, done = 0, ticksAll = 0, worst = 0, escorted = 0, triesAll = 0;
    for (seed = 0; seed < 30; seed++) {
        int t, sawLure = 0, deaths;
        bc_init(&s, 9100 + seed);
        s.scp[BC_S106].state = BC_BREACHED;
        s.scp[BC_S106].room = BC_R_OFFICES;
        s.scp[BC_S106].next = 0;
        assert(bc_order_ok(&s, BC_O_FEMUR, 0, 0));
        assert(bc_order(&s, BC_O_FEMUR, 0, 0) && s.recall == BC_RECALL_GATHER);
        assert(!bc_order_ok(&s, BC_O_FEMUR, 0, 0)); /* one at a time */
        deaths = s.totalDeaths;
        for (t = 0; t < 72 && s.scp[BC_S106].state == BC_BREACHED; t++) {
            int i;
            bc_tick(&s);
            for (i = 0; i < BC_MAX_UNITS; i++)
                if (s.unit[i].alive && s.unit[i].type == BC_U_DCLASS && s.unit[i].room == BC_R_CELL106) {
                    sawLure = 1;
                    escorted += s.unit[i].led || s.unit[i].escort >= 0 || s.recall != BC_RECALL_GATHER;
                    break;
                }
            if (s.status == BC_DAY_OVER) bc_order(&s, BC_O_NEXTDAY, 0, 0);
        }
        if (s.scp[BC_S106].state == BC_CONTAINED) {
            done++;
            ticksAll += t;
            triesAll += s.recallTries;
            if (t > worst) worst = t;
            assert(s.recall == BC_RECALL_OFF && s.totalDeaths > deaths && sawLure);
            assert(!bc_order_ok(&s, BC_O_FEMUR, 0, 0)); /* nothing to recall */
        }
    }
    printf("recall: SCP-106 recontained by the Recall Protocol %d/30, %.1f ticks on average (worst %d), %.1f PA broadcasts\n", done,
           done ? (double)ticksAll / done : 0., worst, done ? (double)triesAll / done : 0.);
    assert(done >= 27);
    /* no D-Class free and none in the chamber: it cannot start */
    bc_init(&s, 1);
    s.scp[BC_S106].state = BC_BREACHED;
    {
        int i;
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s.unit[i].type == BC_U_DCLASS) s.unit[i].alive = 0;
    }
    assert(!bc_order_ok(&s, BC_O_FEMUR, 0, 0));
}

/* Alert levels: yellow for a Euclid loose, orange for a Keter (the checkpoints round its zone seal, and
   staff cards still open them), green again after half an hour of calm. */
static void alert_tests(void) {
    static bc_state s;
    int i, lcz = -1, hcz = -1, g = -1, t;
    bc_init(&s, 4242);
    bc_tick(&s);
    assert(s.alert == BC_ALERT_GREEN);
    s.scp[BC_S173].state = BC_BREACHED;
    bc_tick(&s);
    assert(s.alert == BC_ALERT_YELLOW && !s.locked[BC_R_CHECKLCZ] && !s.locked[BC_R_CHECKEZ]);
    s.scp[BC_S939].state = BC_BREACHED;
    s.scp[BC_S939].room = BC_R_STORAGE939;
    bc_tick(&s);
    printf("alert: %s (%s)\n", BC_ALERT_NAME[s.alert], s.alertWhy);
    assert(s.alert >= BC_ALERT_ORANGE && s.locked[BC_R_CHECKLCZ] == BC_LOCK_ALERT);
    /* a guard walks through the sealed checkpoint on their card */
    for (i = 0; i < s.linkCount[BC_R_CHECKLCZ]; i++) {
        int r = s.links[BC_R_CHECKLCZ][i];
        if (BC_ROOM[r].zone == BC_LCZ) lcz = r; else hcz = r;
    }
    assert(lcz >= 0 && hcz >= 0);
    for (i = 0; i < BC_MAX_UNITS && g < 0; i++)
        if (s.unit[i].alive && s.unit[i].type == BC_U_GUARD && s.unit[i].state == BC_ST_IDLE) g = i;
    assert(g >= 0);
    s.unit[g].room = (uint8_t)lcz;
    s.unit[g].patrol = 0;
    s.unit[g].dest = (uint8_t)hcz;
    s.unit[g].state = BC_ST_MOVING;
    for (t = 0; t < 3 && s.unit[g].room != hcz; t++) bc_tick(&s);
    assert(s.unit[g].room == hcz || !s.unit[g].alive);
    /* calm: both back in their cells; the level drops after three quiet ticks and the seals lift */
    s.scp[BC_S173].state = s.scp[BC_S939].state = BC_CONTAINED;
    s.scp[BC_S173].room = BC_R_CELL173;
    s.scp[BC_S939].room = BC_R_STORAGE939;
    for (i = 0; i < BC_MAX_UNITS; i++) if (s.unit[i].alive && (s.unit[i].type == BC_U_CI || s.unit[i].state == BC_ST_HOSTILE)) s.unit[i].alive = 0;
    for (t = 0; t < 6 && s.alert; t++) bc_tick(&s);
    printf("alert: all clear after %d calm ticks; checkpoints %s\n", t, s.locked[BC_R_CHECKLCZ] || s.locked[BC_R_CHECKEZ] ? "sealed" : "open");
    assert(s.alert == BC_ALERT_GREEN && t == 3 && !s.locked[BC_R_CHECKLCZ] && !s.locked[BC_R_CHECKEZ]);
}

static int board_slot(const bc_state *s, int test) {
    int i;
    for (i = 0; i < BC_BOARD; i++)
        if (s->board[i].test == test && !s->board[i].used) return i;
    return -1;
}

/* Upkeep jobs (docs/SITE_OPERATIONS.md, step 3): due days, crews, late costs and the three-person rule. */
static void upkeep_tests(void) {
    static bc_state s;
    int i, slot, t, job, b173, b035, deaths, n, ran = 0;
    bc_init(&s, 777);
    /* the day's board leads with every job due today */
    for (i = 0, n = 0; i < BC_SCPS; i++)
        if (bc_upkeep_days(&s, i) == 0) { assert(board_slot(&s, bc_upkeep_job(i)) >= 0); n++; }
    assert(n >= 2);
    /* a cancelled job goes back on the board, still due */
    job = bc_upkeep_job(BC_S035);
    slot = board_slot(&s, job);
    assert(bc_order(&s, BC_O_SCHEDULE, slot, s.tick + 1) && s.board[slot].used);
    for (i = 0; i < BC_SCHEDULE; i++)
        if (s.sched[i].state == BC_SCH_PENDING) assert(bc_order(&s, BC_O_CANCEL, i, 0));
    assert(!s.board[slot].used);
    /* booked again, its crew (two guards and a specialist) does it, and the next one is due in two days */
    assert(bc_order(&s, BC_O_SCHEDULE, slot, s.tick + 1));
    for (t = 0; t < 40 && s.scp[BC_S035].due == 1; t++) bc_tick(&s);
    printf("upkeep: SCP-035 case replaced after %d ticks, next due day %d\n", t, s.scp[BC_S035].due);
    assert(s.scp[BC_S035].due == s.day + BC_SCP[BC_S035].upkeep || s.scp[BC_S035].state != BC_CONTAINED);
    /* the three-person rule: the cleaning crew (three D-Class, a guard covering them) loses two mid-job: it moves */
    for (n = 0; n < 8 && !ran; n++) {
        bc_init(&s, 900 + n);
        deaths = s.dayDeaths;
        slot = board_slot(&s, bc_upkeep_job(BC_S173));
        assert(slot >= 0 && bc_order(&s, BC_O_SCHEDULE, slot, s.tick + 1));
        for (t = 0; t < 30; t++) {
            int g = -1, d = -1, k;
            bc_tick(&s);
            for (k = 0; k < BC_SCHEDULE; k++)
                if (s.sched[k].state == BC_SCH_RUNNING && s.sched[k].room == BC_R_CELL173) break;
            if (k == BC_SCHEDULE) continue;
            for (i = 0; i < BC_MAX_UNITS; i++)
                if (s.unit[i].alive && s.unit[i].task == k) {
                    if (s.unit[i].type == BC_U_GUARD) g = i;
                    if (s.unit[i].type == BC_U_DCLASS) d = i;
                }
            assert(g >= 0 && d >= 0);
            s.unit[g].alive = s.unit[d].alive = 0; /* two off sick, mid-job: two left in the cell */
            bc_tick(&s);
            for (i = 0; i < 12 && !strstr(bc_event_at(&s, i)->message, "nobody watching"); i++) {}
            assert(i < 12);
            assert(s.dayDeaths > deaths);
            ran = 1;
            break;
        }
    }
    assert(ran);
    printf("upkeep: SCP-173 cleaning down to two: aborted, a death in the cell (%s)\n",
           s.scp[BC_S173].state == BC_BREACHED ? "and it got out" : "still contained");
    /* left undone: the day's decay plus the class's late cost (Euclid 10, Keter 18) */
    bc_init(&s, 4321);
    b173 = s.scp[BC_S173].integrity;
    b035 = s.scp[BC_S035].integrity;
    while (s.status == BC_RUNNING) bc_tick(&s);
    if (s.scp[BC_S173].state == BC_CONTAINED) assert(s.scp[BC_S173].integrity == b173 - BC_SCP[BC_S173].decay - 10);
    if (s.scp[BC_S035].state == BC_CONTAINED) assert(s.scp[BC_S035].integrity == b035 - BC_SCP[BC_S035].decay - 18);
    printf("upkeep: a day with nothing done: SCP-173 %d%% -> %d%%, SCP-035 %d%% -> %d%%\n", b173, s.scp[BC_S173].integrity, b035,
           s.scp[BC_S035].integrity);
    /* SCP-079's seized doors open again once it is rebooted */
    bc_init(&s, 99);
    s.scp[BC_S079].state = BC_BREACHED;
    s.locked[BC_R_CHECKEZ] = BC_LOCK_079;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s.unit[i].alive && s.unit[i].type == BC_U_RESEARCHER) { s.unit[i].room = s.unit[i].dest = BC_R_SERVERS; s.unit[i].patrol = 0; break; }
    for (t = 0; t < 8 && s.scp[BC_S079].state == BC_BREACHED; t++) bc_tick(&s);
    assert(s.scp[BC_S079].state == BC_CONTAINED && s.locked[BC_R_CHECKEZ] != BC_LOCK_079);
    printf("upkeep: SCP-079 rebooted after %d ticks; the checkpoint it held is open\n", t);
}

/* Test sign-off (docs/SITE_OPERATIONS.md, section 4): who approves what, the O5 sittings, and the
   staffing each object's article asks of its tests. */
static int find_test(const char *name) {
    int t;
    for (t = 0; t < BC_TEST_COUNT; t++)
        if (!strcmp(BC_TEST[t].name, name)) return t;
    assert(0);
    return -1;
}

static void approval_tests(void) {
    static bc_state s;
    int t, k, rep, granted[2][2] = {{0, 0}, {0, 0}}, runs = 200;
    for (t = 0; t < BC_TEST_COUNT; t++) {
        const bc_test_info *x = &BC_TEST[t];
        int crew = 0;
        for (k = 0; k < BC_CREW; k++) crew += x->need[k];
        if (x->maintenance) continue;
        if (x->scp == BC_S173) assert(crew >= 3 && x->need[BC_U_GUARD] >= 1);     /* no fewer than three, an armed guard */
        if (x->scp == BC_S914) assert(x->need[BC_U_GUARD] >= 1);                   /* a guard at every 914 test */
        if (x->scp == BC_S049 || x->scp == BC_S939) assert(x->need[BC_U_GUARD] >= 2); /* two armed guards */
        if (x->scp == BC_S939) assert(x->need[BC_U_SPECIALIST] >= 1);              /* heavy sedation first */
    }
    assert(bc_test_approval(find_test("Fine: keycard refinement")) == BC_APPROVE_AUTO);
    assert(bc_test_approval(find_test("Cell cleaning, 3-person rule")) == BC_APPROVE_AUTO);
    assert(bc_test_approval(find_test("Glass case replacement")) == BC_APPROVE_AUTO);
    assert(bc_test_approval(find_test("Blink interval study")) == BC_APPROVE_DIRECTOR);
    assert(bc_test_approval(find_test("Vocal mimicry recording")) == BC_APPROVE_O5);
    assert(bc_test_approval(find_test("Host compatibility test")) == BC_APPROVE_O5);
    assert(bc_test_approval(find_test("Cure procedure")) == BC_APPROVE_O5_ONLY);
    assert(bc_test_approval(find_test("Very Fine: organic test")) == BC_APPROVE_O5_ONLY);
    assert(bc_test_approval(find_test("Pocket dimension probe")) == BC_APPROVE_O5_ONLY);
    /* a Keter test waits for the Council: no booking before it votes; filed in the morning, answered at noon */
    for (rep = 0; rep < 2; rep++)
        for (k = 0; k < runs; k++) {
            int only;
            for (only = 0; only < 2; only++) {
                bc_init(&s, 7000 + k * 2 + only);
                s.reputation = rep ? 80 : 30;
                s.board[0].test = (uint8_t)find_test(only ? "Cure procedure" : "Vocal mimicry recording");
                s.board[0].used = 0;
                s.board[0].o5 = BC_O5_NONE;
                assert(!bc_order_ok(&s, BC_O_SCHEDULE, 0, s.tick + 1) && bc_order(&s, BC_O_REQUEST, 0, 0));
                assert(s.board[0].o5 == BC_O5_PENDING && !bc_order_ok(&s, BC_O_REQUEST, 0, 0));
                while (s.tick <= BC_O5_NOON && s.status == BC_RUNNING) {
                    assert(s.board[0].o5 == BC_O5_PENDING || s.tick > BC_O5_NOON - 1);
                    bc_tick(&s);
                }
                assert(s.board[0].o5 == BC_O5_GRANTED || s.board[0].o5 == BC_O5_DENIED);
                if (s.board[0].o5 == BC_O5_GRANTED) {
                    granted[only][rep]++;
                    if (s.scp[BC_TEST[s.board[0].test].scp].state == BC_CONTAINED) assert(bc_order_ok(&s, BC_O_SCHEDULE, 0, s.tick + 1));
                } else {
                    assert(!bc_order_ok(&s, BC_O_SCHEDULE, 0, s.tick + 1));
                }
            }
        }
    printf("approval: O5 grants Keter tests %d%% at reputation 30, %d%% at 80; forbidden ones %d%% and %d%%\n",
           granted[0][0] * 100 / runs, granted[0][1] * 100 / runs, granted[1][0] * 100 / runs, granted[1][1] * 100 / runs);
    assert(granted[0][1] > granted[0][0] && granted[1][1] > granted[1][0] && granted[0][1] > granted[1][1]);
    assert(granted[0][1] * 100 / runs >= 70 && granted[1][0] * 100 / runs <= 25);
}

/* step 5: keycards and clearance */
static void keycard_tests(void) {
    static bc_state s;
    int t, r, i, seen[BC_ROOMS] = {0}, queue[BC_ROOMS], head = 0, tail = 0, moles = 0, charged = 0;
    bc_unit *ci = 0;
    assert(bc_room_level(BC_R_DIRECTOR) == 4 && bc_room_level(BC_R_WARHEAD) == 4);
    assert(bc_room_level(BC_R_CELL106) == 3 && bc_room_level(BC_R_STORAGE939) == 3 && bc_room_level(BC_R_LAB008) == 3);
    assert(bc_room_level(BC_R_SECURITY) == 3 && bc_room_level(BC_R_BARRACKS) == 3);
    assert(bc_room_level(BC_R_CELL173) == 2 && bc_room_level(BC_R_SCP079) == 2 && bc_room_level(BC_R_LCZTEST) == 2);
    assert(bc_room_level(BC_R_OFFICES) == 1 && bc_room_level(BC_R_EZHALL) == 0 && bc_room_level(BC_R_CHECKEZ) == 0);
    /* every test's crew can open its door (a guard goes along where researchers' Level 2 won't do) */
    for (t = 0; t < BC_TEST_COUNT; t++) {
        if (bc_test_card(t) < bc_test_level(t)) { printf("%s: card %d, door %d\n", BC_TEST[t].name, bc_test_card(t), bc_test_level(t)); exit(1); }
        if (BC_TEST[t].scp == BC_S914 && !BC_TEST[t].maintenance) assert(bc_test_level(t) == 3);
    }
    /* a Level 3 card (the first-person guard) reaches every room up to Level 3 without a Level 4 door on the way */
    bc_init(&s, 1);
    seen[BC_R_SECURITY] = 1;
    queue[tail++] = BC_R_SECURITY;
    while (head < tail) {
        r = queue[head++];
        for (i = 0; i < s.linkCount[r]; i++) {
            int n = s.links[r][i];
            if (seen[n] || bc_room_level(n) > 3) continue;
            seen[n] = 1;
            queue[tail++] = n;
        }
    }
    for (r = 0; r < BC_ROOMS; r++) {
        assert(seen[r] == (bc_room_level(r) <= 3));
        if (bc_room_level(r) == 4) assert(s.linkCount[r] == 1); /* dead ends */
    }
    /* who can be sent where */
    assert(!bc_may_post(BC_U_RESEARCHER, BC_R_CELL106) && bc_may_post(BC_U_GUARD, BC_R_CELL106));
    assert(!bc_may_post(BC_U_GUARD, BC_R_WARHEAD) && bc_may_post(BC_U_MTF, BC_R_WARHEAD));
    assert(bc_may_post(BC_U_DCLASS, BC_R_CELL173) && !bc_may_post(BC_U_DCLASS, BC_R_DIRECTOR));
    assert(bc_may_post(BC_U_SPECIALIST, BC_R_OFFICES) && !bc_may_post(BC_U_SPECIALIST, BC_R_SECURITY));
    assert(!bc_order_ok(&s, BC_O_SEND, BC_U_RESEARCHER, BC_R_CELL106) && bc_order_ok(&s, BC_O_SEND, BC_U_GUARD, BC_R_CELL106));
    assert(!bc_order(&s, BC_O_SEND, BC_U_GUARD, BC_R_DIRECTOR));
    assert(BC_ROLE[BC_ROLE_GUARD].card == 3 && BC_ROLE[BC_ROLE_DCLASS].card == 0 && BC_ROLE[BC_ROLE_DIRECTOR].card == 4);
    /* a researcher mole goes for a cell its Level 2 card opens */
    for (t = 0; t < 40 && moles < 10; t++) {
        bc_unit *m = 0;
        bc_init(&s, 500 + (uint32_t)t);
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s.unit[i].alive && s.unit[i].type == BC_U_RESEARCHER) { m = &s.unit[i]; break; }
        m->mole = 1;
        for (i = 0; i < 300 && m->alive && m->mole == 1; i++) bc_tick(&s);
        if (m->alive && m->mole == 2) {
            assert(bc_room_level(m->goal) <= 2);
            moles++;
        }
    }
    assert(moles >= 3);
    /* CI agents stop at a Level 3 chamber door to set charges */
    bc_init(&s, 7);
    assert(bc_incident(&s, BC_INC_RAID, BC_R_GATEA, 1));
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s.unit[i].alive && s.unit[i].type == BC_U_CI) ci = &s.unit[i];
    ci->room = ci->from = BC_R_TUNNEL;
    ci->goal = ci->dest = BC_R_CELL035;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s.unit[i].alive && s.unit[i].type != BC_U_CI && (s.unit[i].room == BC_R_TUNNEL || s.unit[i].room == BC_R_CELL035)) s.unit[i].room = BC_R_GATEB;
    bc_tick(&s);
    assert(ci->alive && ci->room == BC_R_TUNNEL);
    for (i = 0; i < 6; i++) charged |= strstr(bc_event_at(&s, i) ? bc_event_at(&s, i)->message : "", "setting charges") != 0;
    assert(charged);
    bc_tick(&s);
    assert(!ci->alive || ci->room == BC_R_CELL035);
    printf("keycards: every crew opens its door; a Level 3 card reaches all but the two Level 4 dead ends; %d researcher moles went for Level 2 cells; CI stop to blow a Level 3 door\n", moles);
}

/* step 6: Class E, quarantine at the Medical Bay, psych evaluations */
static void class_e_tests(void) {
    static bc_state s;
    int seed, i, t, exposed = 0, cleared = 0, reassigned = 0, maxScreened = 0, test = find_test("Exposure observation");
    assert(BC_TEST[test].exposes && !BC_TEST[find_test("Composition analysis")].exposes);
    assert(bc_screen_ticks(BC_S012) == 12 && bc_screen_ticks(BC_S939) == 6 && bc_psych_fail(BC_S939) == 0 && bc_psych_fail(BC_S035) > 0);
    for (seed = 0; seed < 12; seed++) {
        int slot, k, crew[BC_MAX_UNITS], nc = 0;
        bc_init(&s, 3000 + (uint32_t)seed);
        s.board[0].test = (uint8_t)test;
        s.board[0].used = 0;
        assert(bc_order(&s, BC_O_SCHEDULE, 0, s.tick + 1));
        for (t = 0; t < 40; t++) {
            for (k = 0; k < BC_SCHEDULE; k++) if (s.sched[k].state != BC_SCH_EMPTY && s.sched[k].test == test) break;
            if (k == BC_SCHEDULE) break; /* done (or dropped) */
            slot = k;
            nc = 0;
            for (i = 0; i < BC_MAX_UNITS; i++)
                if (s.unit[i].alive && s.unit[i].task == slot && s.unit[i].type != BC_U_DCLASS) crew[nc++] = i;
            bc_tick(&s);
        }
        if (s.scp[BC_S012].state != BC_CONTAINED || !bc_class_e(&s, -1)) continue;
        for (i = 0; i < nc; i++) {
            bc_unit *u = &s.unit[crew[i]];
            if (!u->alive) continue;
            assert(u->classE == BC_S012 + 1);
            exposed++;
        }
        /* they walk to Medical, are evaluated two hours, then cleared or reassigned */
        for (t = 0; t < 60 && bc_class_e(&s, -1); t++) {
            int screened = 0;
            bc_tick(&s);
            for (i = 0; i < BC_MAX_UNITS; i++) screened += s.unit[i].alive && s.unit[i].classE && s.unit[i].screen > 0;
            if (screened > maxScreened) maxScreened = screened;
        }
        assert(!bc_class_e(&s, -1));
        for (i = 0; i < nc; i++) {
            if (s.unit[crew[i]].alive) cleared++;
        }
        reassigned += s.dayReassigned;
    }
    assert(exposed >= 10 && cleared > 0 && maxScreened <= BC_MEDBAY_BEDS);
    /* beds: six Class E at once, four screened */
    bc_init(&s, 41);
    for (i = 0, t = 0; i < BC_MAX_UNITS && t < 6; i++)
        if (s.unit[i].alive && s.unit[i].type == BC_U_GUARD) {
            s.unit[i].classE = BC_S939 + 1;
            s.unit[i].room = s.unit[i].dest = BC_R_MEDBAY;
            s.unit[i].state = BC_ST_IDLE;
            s.unit[i].patrol = 0;
            t++;
        }
    assert(t == 6 && bc_count_free(&s, BC_U_GUARD) == 0 && !bc_order_ok(&s, BC_O_SEND, BC_U_GUARD, BC_R_CELL173));
    bc_tick(&s);
    for (i = 0, t = 0; i < BC_MAX_UNITS; i++) t += s.unit[i].alive && s.unit[i].classE && s.unit[i].screen > 0;
    assert(t == BC_MEDBAY_BEDS);
    for (i = 0; i < 20; i++) bc_tick(&s);
    assert(bc_class_e(&s, -1) == 0 && s.dayReassigned == 0); /* 939: screening only, nobody fails */
    /* SCP-035's host: contact means an evaluation */
    bc_init(&s, 42);
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s.unit[i].alive && s.unit[i].type == BC_U_DCLASS) { s.unit[i].room = BC_R_CELL035; break; }
    assert(bc_incident(&s, BC_INC_BREACH, BC_S035, 0));
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s.unit[i].alive && s.unit[i].type == BC_U_INSTANCE && s.unit[i].goal == 35) break;
    assert(i < BC_MAX_UNITS);
    {
        int host = i, g = -1;
        for (i = 0; i < BC_MAX_UNITS && g < 0; i++)
            if (s.unit[i].alive && s.unit[i].type == BC_U_GUARD && !s.unit[i].classE) g = i;
        for (t = 0; t < 10 && s.unit[g].alive && !s.unit[g].classE && s.unit[host].alive; t++) {
            s.unit[g].room = s.unit[host].room; /* in contact with the host */
            bc_tick(&s);
        }
        assert(!s.unit[g].alive || !s.unit[host].alive || s.unit[g].classE == BC_S035 + 1);
        assert(s.dayExposed >= 1);
    }
    printf("class E: %d staff exposed in 012 tests, %d cleared, %d reassigned after the psych evaluation; at most %d screened at once\n",
           exposed, cleared, reassigned, maxScreened);
}

/* Staff on the move don't walk past a fight: a guard sent through the LCZ meets a rioter coming the other way. */
static void passing_tests(void) {
    static bc_state s;
    int i, t, g = -1, d = -1, met = -1, arrived = 0;
    bc_init(&s, 77);
    for (i = 0; i < BC_MAX_UNITS; i++) { /* a quiet zone: everyone else to the Entrance Zone */
        bc_unit *u = &s.unit[i];
        if (!u->alive) continue;
        if (g < 0 && u->type == BC_U_GUARD) { g = i; continue; }
        if (d < 0 && u->type == BC_U_DCLASS) { d = i; continue; }
        u->room = u->dest = u->home = u->post = BC_R_CAFE;
        u->state = BC_ST_IDLE;
        u->patrol = 0;
    }
    s.raidAt = -1;
    for (i = 0; i < BC_ROOMS; i++) s.tesla[i] = 0; /* no tesla gate doing the guard's job */
    s.unit[g].room = BC_R_LCZJUNC; s.unit[g].state = BC_ST_MOVING; s.unit[g].dest = BC_R_CHECKLCZ; s.unit[g].patrol = 0;
    s.unit[d].room = BC_R_LCZHALL2; s.unit[d].state = BC_ST_HOSTILE; s.unit[d].dest = s.unit[d].goal = BC_R_DCELLS; s.unit[d].escort = -1;
    for (t = 0; t < 30 && s.unit[d].alive && s.unit[d].state == BC_ST_HOSTILE; t++) {
        bc_tick(&s);
        if (met < 0 && s.unit[g].room == s.unit[d].room) met = t;
    }
    assert(met >= 0 && met <= 3);                                   /* they met, not passed */
    assert(!s.unit[d].alive || s.unit[d].state != BC_ST_HOSTILE);   /* subdued (or shot) */
    for (t = 0; t < 20 && s.unit[g].alive && !arrived; t++) {
        bc_tick(&s);
        arrived = s.unit[g].room == BC_R_CHECKLCZ;
    }
    assert(!s.unit[g].alive || arrived);                            /* and the guard went on where it was sent */
    printf("passing: a guard on its way met a rioter coming the other way after %d tick%s, stopped it, and carried on\n", met + 1, met ? "s" : "");
}

/* SCP-008 by its article: a clock, isolation at Medical, incineration, the lab's own measures, Beta-7 */
static int quiet_site(bc_state *s, uint32_t seed) {
    int i;
    bc_init(s, seed);
    s->raidAt = -1;
    for (i = 0; i < BC_MAX_UNITS; i++) s->unit[i].patrol = 0;
    for (i = 0; i < BC_ROOMS; i++) s->tesla[i] = 0;
    return 0;
}

static int first_unit(bc_state *s, int type) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].type == type && s->unit[i].state == BC_ST_IDLE) return i;
    return -1;
}

static void scp008_tests(void) {
    static bc_state s;
    int t, r, d, g, inf = -1, iso = -1, died = -1, turned = -1, toll, cleanAt = -1, gone = -1, deaths;
    /* a researcher caught in a contaminated hall: infected, Class E, isolated at Medical, dies at the turn */
    quiet_site(&s, 501);
    r = first_unit(&s, BC_U_RESEARCHER);
    s.scp[BC_S008].state = BC_BREACHED;
    s.scp[BC_S008].room = BC_R_LAB008;
    s.nextSpread = 1000;
    s.contaminated[BC_R_HCZJUNC] = 1;
    s.unit[r].room = s.unit[r].dest = BC_R_HCZJUNC;
    for (t = 0; t < 60 && !s.unit[r].infected; t++) { /* (the alert sends researchers to the offices: keep them there) */
        s.unit[r].room = s.unit[r].dest = BC_R_HCZJUNC;
        s.unit[r].state = BC_ST_IDLE;
        bc_tick(&s);
    }
    assert(s.unit[r].infected && s.unit[r].classE == BC_S008 + 1 && s.unit[r].type == BC_U_RESEARCHER);
    inf = t;
    s.contaminated[BC_R_HCZJUNC] = 0;
    for (t = 0; t < 80 && s.unit[r].alive; t++) {
        bc_tick(&s);
        if (iso < 0 && s.unit[r].screen == BC_ISOLATED) { iso = t; assert(s.unit[r].room == BC_R_MEDBAY && bc_isolated(&s) >= 1); }
    }
    died = t;
    assert(iso >= 0 && !s.unit[r].alive && s.unit[r].type == BC_U_RESEARCHER); /* died in isolation, never turned */
    assert(died + 1 >= BC_008_TURN - 3 && died <= BC_008_TURN + 1);
    /* an infected D-Class turns on the clock, not before */
    quiet_site(&s, 502);
    d = first_unit(&s, BC_U_DCLASS);
    s.unit[d].infected = 1;
    for (t = 0; t < BC_008_TURN + 2 && s.unit[d].type == BC_U_DCLASS; t++) bc_tick(&s);
    turned = t;
    assert(s.unit[d].type == BC_U_INSTANCE && turned >= BC_008_TURN - 2 && turned <= BC_008_TURN);
    /* incineration kills everyone in the room, instances and staff alike */
    quiet_site(&s, 503);
    g = first_unit(&s, BC_U_GUARD);
    d = first_unit(&s, BC_U_DCLASS);
    s.unit[g].room = s.unit[g].dest = BC_R_PIPES;
    s.unit[d].room = BC_R_PIPES; s.unit[d].type = BC_U_INSTANCE; s.unit[d].state = BC_ST_HOSTILE; s.unit[d].goal = 8;
    s.contaminated[BC_R_PIPES] = 1;
    toll = bc_burn_toll(&s, BC_R_PIPES);
    deaths = s.totalDeaths;
    assert(toll == 1 && bc_order(&s, BC_O_DECON, BC_R_PIPES, 0));
    assert(!s.unit[g].alive && !s.unit[d].alive && !s.contaminated[BC_R_PIPES] && s.totalDeaths == deaths + 1);
    /* the lab burns itself after a breach with the power on; not without power; and after eight hours dark */
    quiet_site(&s, 504);
    d = first_unit(&s, BC_U_DCLASS);
    s.unit[d].room = BC_R_LAB008;
    s.contaminated[BC_R_LAB008] = 1;
    s.burnAt = (int16_t)(s.tick + 1);
    bc_tick(&s); bc_tick(&s);
    assert(!s.contaminated[BC_R_LAB008] && !s.unit[d].alive && !s.burnAt);
    quiet_site(&s, 505);
    s.power = 0;
    s.contaminated[BC_R_LAB008] = 1;
    s.burnAt = (int16_t)(s.tick + 1);
    bc_tick(&s); bc_tick(&s);
    assert(s.contaminated[BC_R_LAB008] && !s.burnAt);
    for (t = 0; t < BC_008_BLACKOUT + 2 && s.contaminated[BC_R_LAB008]; t++) {
        s.power = 0; /* nobody gets to Electrical */
        s.powerFix = 0;
        bc_tick(&s);
    }
    assert(!s.contaminated[BC_R_LAB008] && s.powerOut >= BC_008_BLACKOUT - 2);
    /* Beta-7: called once a day for an outbreak, clean a room in a few ticks, and leave without a death */
    quiet_site(&s, 506);
    assert(!bc_order_ok(&s, BC_O_BETA7, 0, 0)); /* nothing to call them for */
    s.scp[BC_S008].state = BC_BREACHED;
    s.scp[BC_S008].room = BC_R_LAB008;
    s.nextSpread = 1000;
    s.contaminated[BC_R_PIPES] = 1;
    s.funds = 1000;
    assert(bc_order(&s, BC_O_BETA7, 0, 0) && bc_force(&s, BC_FORCE_BETA7) == BC_BETA7_SQUAD && !bc_order_ok(&s, BC_O_BETA7, 0, 0));
    deaths = s.totalDeaths;
    for (t = 0; t < 60 && (cleanAt < 0 || gone < 0); t++) {
        bc_tick(&s);
        if (cleanAt < 0 && !s.contaminated[BC_R_PIPES]) cleanAt = t;
        if (gone < 0 && !bc_force(&s, BC_FORCE_BETA7)) gone = t;
        s.nextSpread = 1000;
    }
    assert(cleanAt > 0 && gone > cleanAt && s.totalDeaths == deaths && s.scp[BC_S008].state == BC_CONTAINED);
    printf("scp-008: infected after %d ticks in a hot room, isolated at Medical, died at the turn (%d ticks); D-Class turned at %d; "
           "burn killed %d; Beta-7 cleaned a room by tick %d and left by %d\n", inf + 1, died + 1, turned, toll, cleanAt + 1, gone + 1);
}

/* Step 8: incident reports and the O5 review; Nu-7 and Alpha-45 */
static void report_tests(void) {
    static bc_state s;
    int i, t, k, g, rep, raid, nuAt = -1, nuGone = -1, alphaAt = -1, alphaGone = -1;
    char line[64];
    /* a breach is reported when it starts and closed clean when it is recontained quickly */
    quiet_site(&s, 801);
    assert(bc_incident(&s, BC_INC_BREACH, BC_S079, 0) && s.reportCount == 1 && s.report[0].open && s.report[0].kind == BC_REP_BREACH);
    k = first_unit(&s, BC_U_RESEARCHER);
    for (t = 0; t < 10 && s.scp[BC_S079].state == BC_BREACHED; t++) {
        s.unit[k].room = s.unit[k].dest = BC_R_SERVERS;
        s.unit[k].state = BC_ST_IDLE;
        bc_tick(&s);
    }
    assert(s.scp[BC_S079].state == BC_CONTAINED && !s.report[0].open && s.report[0].flaws == 0);
    bc_report_line(&s, 0, 0, line, sizeof line);
    assert(strstr(line, "SCP-079 breach") && strstr(line, ": OK"));
    /* a raid stays open until the last agent is gone */
    raid = bc_incident(&s, BC_INC_RAID, BC_R_GATEA, 2);
    assert(raid && s.reportCount == 2 && s.report[1].kind == BC_REP_RAID && s.report[1].count == 2 && s.report[1].open);
    for (i = 0; i < BC_MAX_UNITS; i++) if (s.unit[i].type == BC_U_CI) s.unit[i].alive = 0;
    bc_tick(&s);
    assert(!s.report[1].open);
    /* a staff death outside any incident is a bad report of its own */
    g = first_unit(&s, BC_U_GUARD);
    s.unit[g].room = s.unit[g].dest = BC_R_PIPES;
    s.contaminated[BC_R_PIPES] = 1;
    assert(bc_order(&s, BC_O_DECON, BC_R_PIPES, 0));
    k = s.reportCount - 1;
    assert(s.report[k].kind == BC_REP_FATALITY && s.report[k].flaws == BC_FLAW_DEATHS && bc_report_bad(&s) == 1);
    /* the end of the day: the third bad report of the week brings an O5 review */
    s.weekBad = BC_REVIEW_BAD - 1;
    s.tick = s.dayLength - 1;
    rep = s.reputation;
    bc_tick(&s);
    assert(s.status == BC_DAY_OVER && s.reviews == 1 && s.weekBad == 0 && s.reputation == rep - BC_REVIEW_COST);
    bc_order(&s, BC_O_NEXTDAY, 0, 0);
    assert(s.reportCount == 0);
    /* Nu-7: only at RED; eight MTF an hour out, who fight and then leave through Gate A */
    quiet_site(&s, 802);
    s.funds = 2000;
    assert(!bc_order_ok(&s, BC_O_NU7, 0, 0));
    bc_incident(&s, BC_INC_BREACH, BC_S939, 0);
    bc_incident(&s, BC_INC_BREACH, BC_S049, 0);
    bc_incident(&s, BC_INC_BREACH, BC_S106, 0);
    bc_tick(&s);
    assert(s.alert == BC_ALERT_RED);
    rep = s.reputation;
    assert(bc_order(&s, BC_O_NU7, 0, 0) && bc_force(&s, BC_FORCE_NU7) == BC_NU7_SQUAD && !bc_order_ok(&s, BC_O_NU7, 0, 0));
    assert(s.reputation == rep - 2);
    for (t = 0; t < 40 && nuAt < 0; t++) {
        bc_tick(&s);
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (s.unit[i].alive && s.unit[i].force == BC_FORCE_NU7 && s.unit[i].state == BC_ST_RESPOND &&
                (s.unit[i].dest == s.scp[BC_S939].room || s.unit[i].dest == s.scp[BC_S049].room)) nuAt = t;
    }
    assert(nuAt >= BC_NU7_ETA - 2); /* not before they arrive */
    for (k = 0; k < BC_SCPS; k++) { s.scp[k].state = BC_CONTAINED; s.scp[k].room = BC_SCP[k].cell; s.scp[k].down = 0; }
    for (t = 0; t < 40 && nuGone < 0; t++) {
        bc_tick(&s);
        if (!bc_force(&s, BC_FORCE_NU7)) nuGone = t;
    }
    assert(nuGone >= 0);
    /* Alpha-45: called for a failing cell, they restore it and leave */
    quiet_site(&s, 803);
    s.funds = 2000;
    for (k = 0; k < BC_SCPS; k++) s.scp[k].integrity = 95;
    assert(!bc_order_ok(&s, BC_O_ALPHA45, 0, 0));
    s.scp[BC_S049].integrity = 30;
    assert(bc_order(&s, BC_O_ALPHA45, 0, 0) && bc_force(&s, BC_FORCE_ALPHA45) == BC_ALPHA45_SQUAD);
    for (t = 0; t < 60 && alphaGone < 0; t++) {
        bc_tick(&s);
        if (alphaAt < 0 && s.scp[BC_S049].integrity >= BC_ALPHA45_FIX) alphaAt = t;
        if (!bc_force(&s, BC_FORCE_ALPHA45)) alphaGone = t;
    }
    assert(alphaAt > 0 && alphaGone > alphaAt && s.scp[BC_S049].state == BC_CONTAINED);
    printf("reports: breach closed clean, raid closed with its last agent, a lone staff death filed bad, review at %d bad; "
           "Nu-7 engaged at tick %d and left by %d; Alpha-45 fixed SCP-049 30%% -> %d%% by tick %d, gone by %d\n",
           BC_REVIEW_BAD, nuAt + 1, nuGone + 1, BC_ALPHA45_FIX, alphaAt + 1, alphaGone + 1);
}

int main(int argc, char **argv) {
    int seeds = argc > 1 ? atoi(argv[1]) : 100, i, wins = 0, idleWins = 0, days = 0, deaths = 0, breaches = 0, tests = 0;
    int lostDay[BC_CAMPAIGN_DAYS + 2] = {0};
    map_tests();
    determinism();
    security_tests();
    site_tests();
    player_tests();
    recall_tests();
    alert_tests();
    upkeep_tests();
    approval_tests();
    keycard_tests();
    class_e_tests();
    passing_tests();
    scp008_tests();
    report_tests();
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
