/*
 * First-person game tests: the living site and the guard (steps 3 and 4 of
 * docs/3DS_FIRST_PERSON_PLAN.md). People get bodies that keep up with the
 * simulation; the P90 kills a Chaos agent; reloading; SCP-173 holds still while
 * watched and kills when not; death and a new shift. With an output directory
 * it writes first-person shots (PPM).
 * Usage: test_fp [out-dir]
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../shared/fp/bc_fp.h"
#include "../shared/fp/bc_soft.h"
#include "../shared/bc_assets.h"

static bc_vertex pool[BC_FP_POOL];
static bc_draw draws[BC_FP_MAX_DRAWS];
static bc_fp g;
static const char *dir;
static int heard[BC_SFX_COUNT]; /* sounds queued since the last hush() */
static int gunDrawn;            /* the last view had the player's gun in it */

static void hush(void) { memset(heard, 0, sizeof heard); }

static void frame(unsigned down, unsigned held) {
    bc_fp_input in;
    bc_camera cam;
    int i, n;
    memset(&in, 0, sizeof in);
    in.down = down;
    in.held = held | down;
    bc_fp_update(&g, &in, 33);
    assert(g.soundCount <= BC_SFX_QUEUE);
    for (i = 0; i < g.soundCount; i++) {
        assert(g.sounds[i].id < BC_SFX_COUNT && g.sounds[i].volume > 0 && g.sounds[i].volume <= 1);
        assert(BC_SFX[g.sounds[i].id].frames > 0);
        heard[g.sounds[i].id]++;
    }
    n = bc_fp_view(&g, draws, BC_FP_MAX_DRAWS, &cam, 400.f / 240.f);
    for (gunDrawn = 0, i = 0; i < n; i++) gunDrawn |= draws[i].front;
}

static void run(float seconds, unsigned held) {
    int n = (int)(seconds * 30);
    while (n-- > 0) frame(0, held);
}

static void shot(const char *name) {
    static uint16_t px[400 * 240], over[400 * 240];
    static float depth[400 * 240];
    bc_canvas top = {over, 400, 240, 400};
    bc_camera cam;
    char path[512];
    FILE *f;
    int n, i;
    if (!dir) return;
    n = bc_fp_view(&g, draws, BC_FP_MAX_DRAWS, &cam, 400.f / 240.f);
    bc_soft_render(px, depth, 400, 240, &cam, bc_fp_tan_half_y(&g), draws, n);
    bc_fp_draw_overlay(&g, &top);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n400 240\n255\n");
    for (i = 0; i < 400 * 240; i++) {
        uint16_t c = over[i] ? over[i] : px[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("  shot %s: %d items, %d triangles\n", name, n, g.drawn);
}

static void face(float x, float z) {
    g.walker.yaw = atan2f(x - g.walker.x, -(z - g.walker.z));
    g.walker.pitch = -.08f;
}

/* A unit that is not the player, moved into a room as `type`. */
static int recruit(int type, int room, int hostile) {
    static uint8_t taken[BC_MAX_UNITS];
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        bc_unit *u = &g.sim.unit[i];
        if (!u->alive || u->you || u->state == BC_ST_ARRIVING || taken[i]) continue;
        taken[i] = 1;
        u->type = (uint8_t)type;
        u->room = u->dest = u->home = (uint8_t)room;
        u->state = hostile ? BC_ST_HOSTILE : BC_ST_IDLE;
        u->hp = 3;
        u->patrol = 0;
        u->task = -1;
        u->escort = -1;
        g.life.unit[i].on = 0;
        return i;
    }
    return -1;
}

int main(int argc, char **argv) {
    int i, on = 0, behind = 0, ci, kills;
    dir = argc > 1 ? argv[1] : 0;
    setvbuf(stdout, 0, _IONBF, 0);
    /* every handheld build keeps one texture per surface in a BC_MAX_SURFACES table */
    assert(BC_SURFACE_COUNT <= BC_MAX_SURFACES);
    bc_fp_init(&g, pool, BC_FP_POOL, 7);
    assert(!g.site.full);
    assert(g.walker.room == BC_R_SECURITY);
    frame(BC_KEY_START, 0);
    assert(g.mode == BC_FP_PLAY);
    g.incidentIn = 1e9f; /* no incidents in the scripted part; pacing is tested at the end */

    /* security wear the white suit (the MTF model), MTF the dark gear: as in the director game */
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &g.sim.unit[i];
        if (!u->alive || u->you || !g.life.unit[i].on) continue;
        if (u->type == BC_U_GUARD) assert(g.life.unit[i].model == BC_MODEL_MTF);
        if (u->type == BC_U_MTF) assert(g.life.unit[i].model == BC_MODEL_GUARD);
        if (u->type == BC_U_SPECIALIST) assert(g.life.unit[i].model == BC_MODEL_SPECIALIST);
    }

    /* the living site: everyone on site gets a body, and keeps up with the simulation */
    run(60, 0); /* ten ticks */
    /* with no Director, Containment books the day's upkeep itself */
    {
        int jobs = 0, specialists = 0;
        for (i = 0; i < BC_SCHEDULE; i++)
            if (g.sim.sched[i].state != BC_SCH_EMPTY && BC_TEST[g.sim.sched[i].test].maintenance) jobs++;
        for (i = 0; i < BC_MAX_UNITS; i++)
            if (g.sim.unit[i].alive && g.sim.unit[i].type == BC_U_SPECIALIST && g.life.unit[i].on) {
                assert(g.life.unit[i].model == BC_MODEL_SPECIALIST);
                specialists++;
            }
        assert(jobs >= 2 && specialists >= 3);
        printf("fp: the site booked %d upkeep jobs for the shift; %d containment specialists on site\n", jobs, specialists);
    }
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &g.sim.unit[i];
        const bc_body *b = &g.life.unit[i];
        if (!u->alive || u->you || u->state == BC_ST_ARRIVING) continue;
        assert(b->on && b->at >= 0);
        on++;
        if (b->at != u->room && !bc_is_linked(&g.sim, b->at, u->room)) behind++;
    }
    printf("fp: %d people walking, %d more than a room behind the simulation\n", on, behind);
    assert(on > 10 && behind <= on / 5);
    shot("fp_people");
    /* every SCP in its cell (contained): what the guard sees from the middle, facing away from the door */
    {
        bc_walker keepW = g.walker;
        bc_scp keepS[BC_SCPS];
        int k, drawn = 0;
        memcpy(keepS, g.sim.scp, sizeof keepS);
        for (k = 0; k < BC_SCPS; k++) {
            char name[32];
            g.sim.scp[k].state = BC_CONTAINED;
            g.sim.scp[k].room = BC_SCP[k].cell;
            bc_walker_place(&g.walker, &g.site, BC_SCP[k].cell);
            g.walker.yaw += 3.14159265f;
            g.walker.pitch = -.12f;
            if (g.site.tile[BC_SCP[k].cell].spot) drawn++;
            snprintf(name, sizeof name, "fp_cell_%s", BC_SCP[k].name + 4);
            shot(name);
        }
        assert(drawn == 4); /* 173, 049, 939 and 035's mask stand at a spot; the rest are built in */
        memcpy(g.sim.scp, keepS, sizeof keepS);
        g.walker = keepW;
    }

    /* the pause map: tapping a room picks that room (drawn and tapped on the same grid) */
    {
        int r;
        frame(BC_KEY_START, 0);
        assert(g.mode == BC_FP_MAP);
        for (r = 0; r < BC_ROOMS; r++) {
            bc_fp_input in;
            memset(&in, 0, sizeof in);
            in.touchDown = in.touching = 1;
            in.tx = 25 + BC_ROOM[r].x * 30 + 15;
            in.ty = 20 + BC_ROOM[r].y * 24 + 12;
            bc_fp_update(&g, &in, 33);
            assert(g.mapPick == r && g.mode == BC_FP_MAP);
        }
        frame(BC_KEY_START, 0);
        assert(g.mode == BC_FP_PLAY);
        printf("fp: every room on the pause map can be tapped\n");
    }

    /* the P90: a Chaos agent in the room goes down; we take fire meanwhile */
    g.hp = 100;
    {   /* somewhere no guard will get there first */
        int r, quiet = -1;
        for (r = 0; r < BC_ROOMS && quiet < 0; r++)
            if (!bc_armed_at(&g.sim, r) && !bc_hostiles_at(&g.sim, r) && !g.site.tile[r].corridor && r != BC_R_CELL173 &&
                BC_ROOM[r].kind != BC_K_GATE) quiet = r;
        assert(quiet >= 0);
        bc_walker_place(&g.walker, &g.site, quiet);
        g.sim.unit[bc_player(&g.sim)].room = (uint8_t)quiet;
        printf("fp: firefight in %s\n", BC_ROOM[quiet].name);
    }
    ci = recruit(BC_U_CI, g.walker.room, 1);
    assert(ci >= 0);
    run(.2f, 0);
    assert(g.life.unit[ci].on);
    face(g.life.unit[ci].x, g.life.unit[ci].z);
    shot("fp_ci");
    kills = g.kills;
    hush();
    for (i = 0; i < 120 && g.sim.unit[ci].alive; i++) {
        face(g.life.unit[ci].x, g.life.unit[ci].z);
        frame(0, BC_KEY_R | BC_KEY_L);
    }
    printf("fp: the Chaos agent went down after %.1f s, %d rounds left, HP %d (%s)\n", i / 30.f, g.mag, (int)g.hp, bc_event_at(&g.sim, 0)->message);
    assert(!g.sim.unit[ci].alive && g.kills == kills + 1 && g.mag < BC_FP_MAG);
    assert(heard[BC_SFX_GUN] >= BC_FP_MAG - g.mag && heard[BC_SFX_HIT] > 0);
    assert(gunDrawn);
    shot("fp_aim");
    /* the dead stay where they fell */
    {
        int k, found = 0;
        frame(0, 0);
        for (k = 0; k < BC_LIFE_CORPSES; k++)
            if (g.life.corpse[k].on && hypotf(g.life.corpse[k].x - g.life.unit[ci].x, g.life.corpse[k].z - g.life.unit[ci].z) < .5f) found = 1;
        assert(found && heard[BC_SFX_FALL] > 0);
        printf("fp: sounds: %d shots, %d hits, the body fell and stays\n", heard[BC_SFX_GUN], heard[BC_SFX_HIT]);
    }

    /* reloading */
    {
        int mag = g.mag, reserve = g.reserve;
        hush();
        frame(BC_KEY_Y, 0);
        assert(g.reloadLeft > 0 && heard[BC_SFX_MAG_OUT] == 1);
        run(2.3f, 0);
        assert(g.mag == BC_FP_MAG && g.reserve == reserve - (BC_FP_MAG - mag) && heard[BC_SFX_MAG_IN] == 1);
        printf("fp: reload %d -> %d, %d spare\n", mag, g.mag, g.reserve);
    }

    /* X: backup on the radio */
    frame(BC_KEY_X, 0);
    printf("fp: radio: %s\n", g.message);

    /* a firefight in front of the player: a guard and a Chaos agent face off and fire bursts */
    {
        int guard, foe, fought = 0, flashed = 0;
        g.hp = 100;
        foe = recruit(BC_U_CI, g.walker.room, 1);
        guard = recruit(BC_U_GUARD, g.walker.room, 0);
        assert(foe >= 0 && guard >= 0);
        g.sim.unit[guard].hp = 9;
        hush();
        for (i = 0; i < 60 && g.sim.unit[foe].alive && !g.dead; i++) {
            frame(0, 0);
            fought |= g.life.unit[guard].fighting;
            flashed |= g.life.unit[guard].flash > 0;
            g.hp = 100;
        }
        printf("fp: guard vs Chaos: fighting %d, muzzle flashes %d, %d distant shots heard\n", fought, flashed, heard[BC_SFX_GUN_FAR]);
        assert(fought && flashed && heard[BC_SFX_GUN_FAR] > 0);
        if (g.sim.unit[foe].alive) bc_shoot_unit(&g.sim, foe, 99);
        run(.5f, 0);
    }

    /* SCP-173 loose next door: X calls the MTF, they hold it and it goes back in its cell */
    {
        bc_body *b = &g.life.scp[BC_S173];
        int next = g.sim.links[g.walker.room][0], secs = 0;
        char msg[64];
        g.sim.scp[BC_S173].state = BC_BREACHED;
        g.sim.scp[BC_S173].room = (uint8_t)next;
        g.sim.scp[BC_S173].hold = 0;
        g.scpWas[BC_S173] = BC_BREACHED;
        run(.1f, 0);
        hush();
        frame(BC_KEY_X, 0);
        snprintf(msg, sizeof msg, "%s", g.message);
        printf("fp: X with SCP-173 next door: %s\n", msg);
        assert(g.huntScp == BC_S173 && heard[BC_SFX_MTF_SEARCHING] == 1);
        for (i = 0; i < 30 * 60 * 12 && g.sim.scp[BC_S173].state == BC_BREACHED && !g.dead; i++) {
            if (b->on) face(b->x, b->z);
            g.blink = 1;
            g.hp = 100;
            frame(0, 0);
        }
        secs = i / 30;
        printf("fp: the MTF recontained SCP-173 after %d s (%s)\n", secs, g.message);
        assert(g.sim.scp[BC_S173].state == BC_CONTAINED && heard[BC_SFX_MTF_CONTAINED] == 1 && g.huntScp < 0);
        assert(strstr(g.message, "RECONTAINED") || strstr(bc_event_at(&g.sim, 0)->message, "recontained"));
    }

    /* SCP-106 loose: X asks for the Recall Protocol; a lure goes to its chamber and on the PA until it comes */
    {
        int next = g.sim.links[g.walker.room][0], k, stages = 0;
        g.sim.scp[BC_S106].state = BC_BREACHED;
        g.sim.scp[BC_S106].room = (uint8_t)next;
        g.scpWas[BC_S106] = BC_BREACHED;
        run(.1f, 0);
        hush();
        frame(BC_KEY_X, 0);
        printf("fp: X with SCP-106 next door: %s\n", g.message);
        assert(g.sim.recall == BC_RECALL_GATHER);
        for (k = 0; k < 30 * 60 * 8 && g.sim.scp[BC_S106].state == BC_BREACHED && !g.dead; k++) {
            stages |= 1 << g.sim.recall;
            g.hp = 100;
            frame(0, 0);
        }
        printf("fp: Recall Protocol: SCP-106 back in its chamber after %d s, %d PA broadcast%s (%s)\n", k / 30, g.sim.recallTries,
               g.sim.recallTries == 1 ? "" : "s", g.message);
        assert(g.sim.scp[BC_S106].state == BC_CONTAINED && g.sim.recall == BC_RECALL_OFF);
        assert((stages & (1 << BC_RECALL_LURE)) && heard[BC_SFX_RECALL] >= 1 && heard[BC_SFX_MAGNET] == 1);
    }

    /* alert levels: quiet first, then SCP-939 out: orange, the PA, the checkpoints sealed but open to a card */
    {
        int k, d, door = -1;
        for (k = 0; k < 30 * 60 && g.sim.alert; k++) { g.hp = 100; frame(0, 0); }
        printf("fp: site back to %s after %d s\n", BC_ALERT_NAME[g.sim.alert], k / 30);
        assert(g.sim.alert == BC_ALERT_GREEN);
        hush();
        g.sim.scp[BC_S939].state = BC_BREACHED;
        g.sim.scp[BC_S939].room = BC_R_STORAGE939;
        for (k = 0; k < 30 * 8 && g.sim.alert < BC_ALERT_ORANGE; k++) { g.hp = 100; frame(0, 0); }
        frame(0, 0);
        printf("fp: %s; top screen says \"%s\"\n", BC_ALERT_NAME[g.sim.alert], g.message);
        assert(g.sim.alert >= BC_ALERT_ORANGE && heard[BC_SFX_PA] == 1 && heard[BC_SFX_ALARM] >= 1 && strstr(g.message, "ALERT"));
        for (d = 0; d < g.site.doorCount && door < 0; d++)
            if (!g.site.door[d].sealed && (g.site.door[d].a == BC_R_CHECKEZ || g.site.door[d].b == BC_R_CHECKEZ ||
                                           g.site.door[d].a == BC_R_CHECKLCZ || g.site.door[d].b == BC_R_CHECKLCZ) && bc_door_card(&g.site, &g.sim, d))
                door = d;
        assert(door >= 0 && !bc_door_locked(&g.site, &g.sim, door) && !g.site.door[door].target);
        assert(bc_door_toggle(&g.site, &g.sim, door) && g.site.door[door].target); /* the guard's card opens it */
        frame(0, 0);
        assert(g.site.door[door].target); /* and it stays open: the lockdown slammed it only once */
        g.sim.scp[BC_S939].state = BC_CONTAINED;
        g.sim.scp[BC_S939].room = BC_R_STORAGE939;
        g.sim.scp[BC_S939].down = 0;
        for (k = 0; k < 30 * 60 && g.sim.alert; k++) { g.hp = 100; frame(0, 0); }
        printf("fp: all clear %d s after 939 went back (%s)\n", k / 30, g.message);
        assert(g.sim.alert == BC_ALERT_GREEN && !g.sim.locked[BC_R_CHECKLCZ] && !g.sim.locked[BC_R_CHECKEZ]);
    }

    /* keycards: the guard's Level 3 card opens SCP-106's chamber but not the warheads (Level 4) */
    {
        static const uint8_t at[2][2] = {{BC_R_PIPES, BC_R_WARHEAD}, {BC_R_TUNNEL, BC_R_CELL106}};
        int k, d, i;
        assert(BC_ROLE[g.sim.role].card == 3);
        for (k = 0; k < 2; k++) {
            const bc_tile *t = &g.site.tile[at[k][0]];
            for (d = 0; d < g.site.doorCount; d++)
                if ((g.site.door[d].a == at[k][0] && g.site.door[d].b == at[k][1]) || (g.site.door[d].b == at[k][0] && g.site.door[d].a == at[k][1])) break;
            assert(d < g.site.doorCount && !g.site.door[d].sealed);
            for (i = 0; i < BC_MAX_UNITS; i++) /* nobody about to badge the guard through */
                if (g.sim.unit[i].alive && !g.sim.unit[i].you && g.sim.unit[i].room == at[k][0]) g.sim.unit[i].room = BC_R_GATEB;
            g.site.door[d].target = 0;
            g.site.door[d].open = 0;
            g.walker.room = at[k][0];
            g.walker.x = t->cx + (g.site.door[d].x - t->cx) * .6f;
            g.walker.z = t->cz + (g.site.door[d].z - t->cz) * .6f;
            g.walker.yaw = atan2f(g.site.door[d].x - g.walker.x, -(g.site.door[d].z - g.walker.z));
            g.messageMs = 0;
            frame(0, 0);
            assert(g.door == d);
            frame(BC_KEY_A, 0);
            printf("fp: A at the %s door: %s\n", BC_ROOM[at[k][1]].name, g.site.door[d].target ? "opens" : g.message);
            assert(k ? g.site.door[d].target == 1 : (!g.site.door[d].target && strstr(g.message, "LEVEL 4")));
        }
    }

    /* Class E: an exposed guard is screened only once at the Medical Bay */
    {
        int me = bc_player(&g.sim), k, t0;
        assert(me >= 0);
        g.sim.unit[me].classE = BC_S939 + 1;
        g.sim.unit[me].screen = 0;
        t0 = g.sim.tick;
        for (k = 0; k < 30 * 30 && g.sim.tick < t0 + 8; k++) { g.hp = 100; frame(0, 0); }
        assert(g.sim.unit[me].classE && g.walker.room != BC_R_MEDBAY); /* not cleared away from Medical */
        bc_walker_place(&g.walker, &g.site, BC_R_MEDBAY);
        g.sim.unit[me].room = BC_R_MEDBAY; /* placed, not walked: move the sim's unit too */
        for (k = 0; k < 30 * 240 && g.sim.unit[me].classE; k++) { g.hp = 100; frame(0, 0); }
        printf("fp: Class E guard cleared %d s after reaching the Medical Bay\n", k / 30);
        assert(!g.sim.unit[me].classE && g.sim.unit[me].alive);
    }

    /* SCP-173: held while watched, deadly when not */
    {
        bc_body *b = &g.life.scp[BC_S173];
        float d0, d1;
        g.sim.scp[BC_S173].state = BC_BREACHED;
        g.sim.scp[BC_S173].room = (uint8_t)g.walker.room;
        run(.1f, 0);
        assert(b->on);
        b->x = g.walker.x + 3.5f;
        b->z = g.walker.z;
        face(b->x, b->z);
        g.blink = 1;
        run(.1f, 0);
        shot("fp_173");
        d0 = hypotf(b->x - g.walker.x, b->z - g.walker.z);
        for (i = 0; i < 60; i++) { face(b->x, b->z); frame(0, 0); if (g.eyesShut > 0) break; }
        d1 = hypotf(b->x - g.walker.x, b->z - g.walker.z);
        printf("fp: SCP-173 watched for %.1f s: %.2f m -> %.2f m\n", i / 30.f, d0, d1);
        assert(fabsf(d1 - d0) < .05f && !g.dead);
        g.walker.yaw += 3.14159265f; /* look away */
        for (i = 0; i < 45 && !g.dead; i++) frame(0, 0);
        printf("fp: looked away: %s (%s)\n", g.dead ? "dead" : "alive", g.cause);
        assert(g.dead);
        shot("fp_dead");
    }

    /* a new shift */
    frame(BC_KEY_A, 0); /* too soon */
    assert(g.dead);
    run(1.3f, 0);
    frame(BC_KEY_A, 0);
    assert(!g.dead && g.hp == 100 && g.mode == BC_FP_PLAY && bc_player(&g.sim) >= 0);
    printf("fp: A after death starts a new shift on a fresh site\n");
    /* SCP-008: an infected guard keeps working until the clock runs out, then dies (no cure on site) */
    {
        int me = bc_player(&g.sim), k, t0 = g.sim.tick;
        g.sim.unit[me].infected = BC_008_TURN - 3;
        for (k = 0; k < 30 * 60 && g.sim.tick < t0 + 2; k++) { g.hp = 100; frame(0, 0); }
        assert(!g.dead && g.sim.unit[me].infected >= BC_008_TURN - 2);
        for (k = 0; k < 30 * 60 && !g.dead; k++) { g.hp = 100; frame(0, 0); }
        printf("fp: infected guard died at the turn (%s)\n", g.cause);
        assert(g.dead && strstr(g.cause, "SCP-008"));
        run(1.3f, 0);
        frame(BC_KEY_A, 0);
        assert(!g.dead);
    }
    /* pacing: a shift opens with Chaos scouts at the nearest gate within about a minute, then more
       incidents every few minutes; checked over several fresh shifts with nobody touching anything */
    {
        int seed, firstWorst = 0, count = 0, died = 0;
        for (seed = 1; seed <= 6; seed++) {
            int t, first = -1, start;
            bc_fp_init(&g, pool, BC_FP_POOL, (uint32_t)seed * 77);
            frame(BC_KEY_START, 0);
            start = g.incidents;
            for (t = 0; t < 30 * 600 && !g.dead; t++) {
                frame(0, 0);
                if (first < 0 && g.incidents > start) {
                    first = t;
                    assert(strstr(bc_event_at(&g.sim, 0)->message, "CHAOS") != 0);
                }
            }
            assert(first >= 0);
            if (first > firstWorst) firstWorst = first;
            count += g.incidents;
            died += g.dead;
        }
        printf("fp: first incident within %.0f s every shift; %d incidents in six shifts of up to ten minutes (%d idle guards killed)\n",
               firstWorst / 30.f, count, died);
        /* 45-65 s by the pacer, up to 80 when a background riot is already loose (pacing slows for it) */
        assert(firstWorst <= 30 * 80 && count >= 6 * 2);
    }
    printf("all first-person tests passed\n");
    return 0;
}
