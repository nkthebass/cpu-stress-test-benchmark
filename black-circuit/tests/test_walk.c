/*
 * Walkable site tests: build Light Containment, walk it, check walls, doors and
 * the triangle budget, and (with an output directory) write first-person shots.
 * Usage: test_walk [out-dir]
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/bc_core.h"
#include "../shared/fp/bc_walk.h"
#include "../shared/fp/bc_soft.h"
#include "../shared/fp/bc_fp.h"

#define POOL 200000
static bc_vertex pool[POOL];
static bc_state sim;
static bc_site site;

static void shot(const char *dir, const char *name, const bc_walker *w) {
    static uint16_t px[400 * 240];
    static float depth[400 * 240];
    bc_draw items[96];
    bc_camera cam;
    char path[512];
    FILE *f;
    int n, i, tris;
    float tanHalfY = tanf(30.f * 3.14159265f / 180.f);
    n = bc_site_view(&site, w, tanHalfY * 400.f / 240.f, items, 96, 0);
    bc_walker_camera(w, &cam);
    tris = bc_soft_render(px, depth, 400, 240, &cam, tanHalfY, items, n);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n400 240\n255\n");
    for (i = 0; i < 400 * 240; i++) {
        unsigned char rgb[3] = {(unsigned char)((px[i] >> 11) << 3), (unsigned char)(((px[i] >> 5) & 63) << 2), (unsigned char)((px[i] & 31) << 3)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("  shot %s: %d items, %d triangles\n", name, n, tris);
}

static int view_triangles(const bc_walker *w) {
    bc_draw items[96];
    int n = bc_site_view(&site, w, tanf(30.f * 3.14159265f / 180.f) * 400.f / 240.f, items, 96, 0), i, t = 0;
    for (i = 0; i < n; i++) t += items[i].triangles;
    return t;
}

static int door_between(int a, int b) {
    int i;
    for (i = 0; i < site.doorCount; i++)
        if ((site.door[i].a == a && site.door[i].b == b) || (site.door[i].a == b && site.door[i].b == a)) return i;
    return -1;
}

/* Walk straight toward a point; returns 1 if it got within 0.3 m. */
static int walk_to(bc_walker *w, float x, float z, int frames) {
    while (frames-- > 0) {
        float dx = x - w->x, dz = z - w->z, d = sqrtf(dx * dx + dz * dz);
        if (d < .3f) return 1;
        w->yaw = atan2f(dx, -dz);
        bc_walker_move(w, &site, d < .1f ? d : .1f, 0);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : 0;
    bc_walker w;
    int r, built = 0, tris = 0, worst = 0, i, d;
    bc_init(&sim, 1);
    bc_join(&sim, BC_ROLE_GUARD);
    bc_site_build(&site, &sim, 1 << BC_LCZ, pool, POOL);
    assert(!site.full);
    for (r = 0; r < BC_ROOMS; r++)
        if (site.tile[r].built) {
            built++;
            tris += site.tile[r].triangles;
            printf("  %-14s %s %4d tris, %2d walls, %d boxes\n", BC_ROOM[r].name, site.tile[r].corridor ? "hall" : "room",
                   site.tile[r].triangles, site.tile[r].segCount, site.tile[r].boxCount);
        }
    printf("walk: %d Light Containment tiles, %d triangles, %d doors (%d vertices of %d)\n", built, tris, site.doorCount,
           site.poolUsed, POOL);
    assert(built == 13);

    /* the D-Class cells to the LCZ hallway: the door is shut, then opened */
    bc_walker_place(&w, &site, BC_R_DCELLS);
    d = door_between(BC_R_DCELLS, BC_R_LCZHALL);
    assert(d >= 0 && !bc_door_locked(&site, &sim, d));
    assert(!walk_to(&w, site.tile[BC_R_LCZHALL].cx, site.tile[BC_R_LCZHALL].cz, 400));
    assert(w.room == BC_R_DCELLS);                 /* stopped by the shut door */
    assert(bc_walker_door(&w, &site) == d);
    assert(bc_door_toggle(&site, &sim, d));
    for (i = 0; i < 60; i++) bc_site_update(&site, &sim, 1 / 30.f);
    assert(walk_to(&w, site.tile[BC_R_LCZHALL].cx, site.tile[BC_R_LCZHALL].cz, 400));
    assert(w.room == BC_R_LCZHALL);
    /* walls hold: walking north out of the hallway (no link there) stops at the wall */
    w.yaw = 0;
    for (i = 0; i < 200; i++) bc_walker_move(&w, &site, .1f, 0);
    assert(w.room == BC_R_LCZHALL && w.z > site.tile[BC_R_LCZHALL].cz - 1.6f);
    /* the way out to Heavy Containment is sealed */
    d = door_between(BC_R_LCZHALL2, BC_R_CHECKLCZ);
    assert(d >= 0 && site.door[d].sealed && !bc_door_toggle(&site, &sim, d));
    printf("walk: doors stop you until opened, walls hold, the checkpoint to Heavy Containment is sealed\n");

    /* the whole facility: every zone fits the game's vertex pool */
    bc_site_build(&site, &sim, (1 << BC_ZONES) - 1, pool, BC_FP_POOL);
    assert(!site.full);
    for (r = 0, built = 0, tris = 0; r < BC_ROOMS; r++) { built += site.tile[r].built; tris += site.tile[r].triangles; }
    printf("walk: whole site %d tiles, %d triangles, %d doors, %d vertices of %d\n", built, tris, site.doorCount, site.poolUsed, BC_FP_POOL);
    assert(built == BC_ROOMS);
    for (i = 0; i < site.doorCount; i++) assert(!site.door[i].sealed);

    /* every room can be reached on foot with its doors open */
    for (i = 0; i < site.doorCount; i++) { site.door[i].target = 1; site.door[i].open = 1; }
    for (r = 0; r < BC_ROOMS; r++) {
        bc_walker_place(&w, &site, BC_R_LCZJUNC);
        {   /* follow the links room by room */
            int at = BC_R_LCZJUNC, guard = 0;
            while (at != r && guard++ < 30) {
                int next = bc_next_hop(&sim, at, r);
                assert(next >= 0);
                if (!walk_to(&w, site.tile[next].cx, site.tile[next].cz, 600)) { printf("stuck %s -> %s at %.2f %.2f\n", BC_ROOM[at].name, BC_ROOM[next].name, w.x - site.tile[at].cx, w.z - site.tile[at].cz); exit(1); }
                at = next;
            }
            assert(w.room == r);
        }
    }
    printf("walk: every room of the site reached on foot\n");

    /* triangle budget: look round from every room's centre and doorway */
    for (r = 0; r < BC_ROOMS; r++) {
        int a;
        for (a = 0; a < 16; a++) {
            bc_walker_place(&w, &site, r);
            w.yaw = a * 3.14159265f / 8;
            i = view_triangles(&w);
            if (i > worst) worst = i;
        }
    }
    printf("walk: worst view %d triangles with every door open (3DS budget 6000, before people)\n", worst);
    assert(worst <= 6000);

    /* sight lines: a shut door stops a shot, an open one does not */
    {
        int dd = door_between(BC_R_DCELLS, BC_R_LCZHALL);
        float ox = site.tile[BC_R_DCELLS].cx, oz = site.tile[BC_R_DCELLS].cz;
        float dx = site.tile[BC_R_LCZHALL].cx - ox, dz = site.tile[BC_R_LCZHALL].cz - oz, full = sqrtf(dx * dx + dz * dz);
        assert(bc_site_ray(&site, ox, oz, dx, dz, full) >= full - .01f);
        site.door[dd].open = 0;
        assert(bc_site_ray(&site, ox, oz, dx, dz, full) < full * .6f);
        site.door[dd].open = 1;
        printf("walk: shots stop at walls and shut doors\n");
    }

    if (dir) {
        for (i = 0; i < site.doorCount; i++) if (!site.door[i].sealed) site.door[i].open = 1;
        bc_walker_place(&w, &site, BC_R_LCZHALL); w.yaw = 3.14159265f * .5f; shot(dir, "fp_hall_east", &w);
        bc_walker_place(&w, &site, BC_R_LCZHALL); w.yaw = -3.14159265f * .5f; shot(dir, "fp_to_173", &w);
        bc_walker_place(&w, &site, BC_R_CELL173); w.x += 2.5f; w.yaw = -3.14159265f * .5f; shot(dir, "fp_173", &w);
        bc_walker_place(&w, &site, BC_R_CELL914); w.z -= 2.0f; w.yaw = 3.14159265f * .6f; shot(dir, "fp_914", &w);
        bc_walker_place(&w, &site, BC_R_DCELLS); w.yaw = 3.14159265f * .25f; shot(dir, "fp_dcells", &w);
        bc_walker_place(&w, &site, BC_R_LCZTESLA); w.yaw = 3.14159265f * .5f; shot(dir, "fp_tesla", &w);
        bc_walker_place(&w, &site, BC_R_LCZJUNC); w.yaw = 0; shot(dir, "fp_junction", &w);
        bc_walker_place(&w, &site, BC_R_SURVEIL); w.yaw = 3.14159265f * .75f; shot(dir, "fp_surveillance", &w);
        for (i = 0; i < site.doorCount; i++) site.door[i].open = 0;
        bc_walker_place(&w, &site, BC_R_LCZHALL2); w.yaw = 0; shot(dir, "fp_shut", &w);
        /* close up: a standard door and a heavy containment door, from the outside, shut and half open */
        for (i = 0; i < site.doorCount; i++) {
            const bc_door *d = &site.door[i];
            int cell = BC_ROOM[d->a].kind == BC_K_CELL ? d->a : d->b, out = cell == d->a ? d->b : d->a;
            float dx, dz, len;
            static int doneHeavy, doneStandard;
            if (d->sealed || (d->heavy ? doneHeavy : doneStandard)) continue;
            if (!d->heavy) out = d->a, cell = d->b;
            dx = site.tile[cell].cx - site.tile[out].cx; dz = site.tile[cell].cz - site.tile[out].cz;
            len = sqrtf(dx * dx + dz * dz); dx /= len; dz /= len;
            w.room = out; w.x = d->x - dx * 2.6f + dz * .35f; w.z = d->z - dz * 2.6f - dx * .35f;
            w.yaw = atan2f(dx, -dz) + .12f; w.pitch = -.05f;
            site.door[i].open = 0;
            shot(dir, d->heavy ? "fp_door_heavy" : "fp_door", &w);
            site.door[i].open = .45f;
            shot(dir, d->heavy ? "fp_door_heavy_open" : "fp_door_open", &w);
            site.door[i].open = 0;
            if (d->heavy) doneHeavy = 1; else doneStandard = 1;
        }
    }
    printf("all walk tests passed\n");
    return 0;
}
