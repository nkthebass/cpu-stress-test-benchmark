/* Black Circuit 3D - the walkable site. See bc_walk.h. */
#include <math.h>
#include <string.h>
#include "bc_walk.h"

#define HALF 4.0f        /* half a tile */
#define INSET 3.95f      /* walls on a tile edge sit this far from the centre: two tiles' walls make a 10 cm wall */
#define HALL 1.5f        /* corridor half width */
#define HOLE 1.3f        /* doorway half width (the frame posts fill 1.07-1.41) */
#define HOLE_TOP 2.9f
#define ROOM_HEIGHT 3.6f
#define HALL_HEIGHT 3.0f
#define INNER_TOP 1.1f   /* lower wall band */
#define MAX_TRIS 3600
#define PI_F 3.14159265f

/* ------------------------------------------------------------------ helpers */
static int is_corridor(int room) {
    int k = BC_ROOM[room].kind;
    return k == BC_K_HALL || k == BC_K_TESLA || k == BC_K_CHECK;
}

static int side_of(int a, int b) {
    int dx = BC_ROOM[b].x - BC_ROOM[a].x, dy = BC_ROOM[b].y - BC_ROOM[a].y;
    return dy < 0 ? BC_SIDE_N : dx > 0 ? BC_SIDE_E : dy > 0 ? BC_SIDE_S : BC_SIDE_W;
}

/* Turn a point given for the north side to side s (quarter turns clockwise seen from above). */
static void turn(int s, float x, float z, float *ox, float *oz) {
    switch (s & 3) {
    case 0: *ox = x; *oz = z; break;
    case 1: *ox = -z; *oz = x; break;
    case 2: *ox = -x; *oz = -z; break;
    default: *ox = z; *oz = -x; break;
    }
}

/* Same light as walkLight() in tools/export_assets.mjs: one fixture over the middle of the tile. */
static int walk_light(const float p[3], const float n[3], float emissive, float lightY) {
    float d[3] = {-p[0], lightY - p[1], -p[2]};
    float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), diffuse, v;
    if (dist < 1e-3f) dist = 1e-3f;
    diffuse = (n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) / dist;
    if (diffuse < 0) diffuse = 0;
    v = 22 + (34 + 58 * diffuse) / (1 + 0.045f * dist * dist) + emissive * 45;
    return v < 9 ? 9 : v > 127 ? 127 : (int)(v + .5f);
}

static int16_t fix16(float v) {
    float r = v * BC_POS_ONE;
    return (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : (r < 0 ? r - .5f : r + .5f));
}

/* ------------------------------------------------------------------ tile mesh builder */
typedef struct {
    float p[3][3];
    float uv[3][2];   /* metres of texture */
    uint8_t light[3];
    uint8_t surface;
} tri_t;

typedef struct {
    tri_t tri[MAX_TRIS];
    int count;
    float lightY;
} builder;

static builder B; /* one tile at a time */

static void add_tri(builder *b, int surface, const float p[3][3], const float uv[3][2], const float n[3], const int *light) {
    tri_t *t;
    int i;
    if (b->count >= MAX_TRIS) return;
    t = &b->tri[b->count++];
    memcpy(t->p, p, sizeof t->p);
    memcpy(t->uv, uv, sizeof t->uv);
    t->surface = (uint8_t)surface;
    for (i = 0; i < 3; i++)
        t->light[i] = (uint8_t)(light ? light[i] : walk_light(p[i], n, BC_SURFACE[surface].emissive, b->lightY));
}

/* Quad a b c d (in order round the edge) with texture coordinates in metres. */
static void add_quad(builder *b, int surface, const float q[4][3], const float uv[4][2], const float n[3]) {
    float p[3][3], t[3][2];
    memcpy(p[0], q[0], 12); memcpy(p[1], q[1], 12); memcpy(p[2], q[2], 12);
    memcpy(t[0], uv[0], 8); memcpy(t[1], uv[1], 8); memcpy(t[2], uv[2], 8);
    add_tri(b, surface, p, t, n, 0);
    memcpy(p[1], q[2], 12); memcpy(p[2], q[3], 12);
    memcpy(t[1], uv[2], 8); memcpy(t[2], uv[3], 8);
    add_tri(b, surface, p, t, n, 0);
}

/* A vertical wall from (x0,z0) to (x1,z1), y0..y1, lit from the tile centre. Split into 2 m pieces for the light. */
static void add_wall(builder *b, int surface, float x0, float z0, float x1, float z1, float y0, float y1) {
    float dx = x1 - x0, dz = z1 - z0, len = sqrtf(dx * dx + dz * dz), n[3];
    int pieces, i;
    if (len < 1e-3f || y1 <= y0) return;
    n[0] = -dz / len; n[1] = 0; n[2] = dx / len;
    if (n[0] * -(x0 + x1) + n[2] * -(z0 + z1) < 0) { n[0] = -n[0]; n[2] = -n[2]; } /* face the light */
    pieces = (int)ceilf(len / 2.0f);
    for (i = 0; i < pieces; i++) {
        float t0 = (float)i / pieces, t1 = (float)(i + 1) / pieces;
        float q[4][3] = {{x0 + dx * t0, y1, z0 + dz * t0}, {x0 + dx * t0, y0, z0 + dz * t0},
                         {x0 + dx * t1, y0, z0 + dz * t1}, {x0 + dx * t1, y1, z0 + dz * t1}};
        float uv[4][2] = {{len * t0, 0}, {len * t0, y1 - y0}, {len * t1, y1 - y0}, {len * t1, 0}};
        add_quad(b, surface, q, uv, n);
    }
}

/* Two bands: the darker inner panel below, the wall above. */
static void add_room_wall(builder *b, int style, float x0, float z0, float x1, float z1, float y0, float y1) {
    const bc_walk_style *st = &BC_WALK_STYLE[style];
    if (y0 < INNER_TOP) {
        add_wall(b, st->inner, x0, z0, x1, z1, y0, y1 < INNER_TOP ? y1 : INNER_TOP);
        if (y1 > INNER_TOP) add_wall(b, st->wall, x0, z0, x1, z1, INNER_TOP, y1);
    } else {
        add_wall(b, st->wall, x0, z0, x1, z1, y0, y1);
    }
}

/* Horizontal rectangle at height y (floor faces up, ceiling down), split into 2 m cells. */
static void add_flat(builder *b, int surface, float x0, float z0, float x1, float z1, float y, int up) {
    float n[3] = {0, up ? 1.f : -1.f, 0};
    int nx = (int)ceilf((x1 - x0) / 2.0f), nz = (int)ceilf((z1 - z0) / 2.0f), i, j;
    for (i = 0; i < nx; i++)
        for (j = 0; j < nz; j++) {
            float a = x0 + (x1 - x0) * i / nx, c = x0 + (x1 - x0) * (i + 1) / nx;
            float d = z0 + (z1 - z0) * j / nz, e = z0 + (z1 - z0) * (j + 1) / nz;
            float q[4][3] = {{a, y, d}, {a, y, e}, {c, y, e}, {c, y, d}};
            float uv[4][2] = {{a, d}, {a, e}, {c, e}, {c, d}};
            add_quad(b, surface, q, uv, n);
        }
}

/* A wall across side s at distance `at`, spanning -span..span, with an optional doorway. */
static void add_side_wall(builder *b, int style, int s, float at, float span, int hole, float height) {
    float x0, z0, x1, z1;
    if (!hole) {
        turn(s, -span, -at, &x0, &z0); turn(s, span, -at, &x1, &z1);
        add_room_wall(b, style, x0, z0, x1, z1, 0, height);
        return;
    }
    turn(s, -span, -at, &x0, &z0); turn(s, -HOLE, -at, &x1, &z1);
    add_room_wall(b, style, x0, z0, x1, z1, 0, height);
    turn(s, HOLE, -at, &x0, &z0); turn(s, span, -at, &x1, &z1);
    add_room_wall(b, style, x0, z0, x1, z1, 0, height);
    turn(s, -HOLE, -at, &x0, &z0); turn(s, HOLE, -at, &x1, &z1);
    add_room_wall(b, style, x0, z0, x1, z1, HOLE_TOP, height);
}

/* Copy a mesh (tile-local 1/1024 units) turned by quarter turns, keeping its baked light. */
static void add_mesh(builder *b, const bc_mesh *m, int quarter, float ox, float oz) {
    int bi, k;
    for (bi = 0; bi < m->batchCount; bi++) {
        const bc_batch *batch = &m->batches[bi];
        for (k = 0; k < batch->count; k++) {
            const bc_vertex *v = &m->vertices[batch->first + k * 3];
            float p[3][3], uv[3][2], n[3] = {0, 1, 0};
            int light[3], i;
            for (i = 0; i < 3; i++) {
                turn(quarter, v[i].x / (float)BC_POS_ONE, v[i].z / (float)BC_POS_ONE, &p[i][0], &p[i][2]);
                p[i][0] += ox;
                p[i][2] += oz;
                p[i][1] = v[i].y / (float)BC_POS_ONE;
                /* stored in 1/16 texel: back to "metres" of a repeat-1 texture */
                uv[i][0] = v[i].u / (float)(BC_UV_ONE * BC_TEX_SIZE);
                uv[i][1] = v[i].v / (float)(BC_UV_ONE * BC_TEX_SIZE);
                light[i] = v[i].light;
            }
            if (b->count >= MAX_TRIS) return;
            add_tri(b, batch->surface, (const float(*)[3])p, (const float(*)[2])uv, n, light);
            b->tri[b->count - 1].surface |= 0x80; /* uv already scaled by the repeat */
        }
    }
}

/* Pose an actor model (a contained SCP, the 914 machine) into the tile, lit by the fixture. */
static void add_model(builder *b, int model, float x, float z, float yaw) {
    bc_actor a;
    bc_mat34 parts[16];
    const bc_mesh *meshes[16];
    int n, pi;
    memset(&a, 0, sizeof a);
    a.model = model;
    a.x = x; a.z = z; a.yaw = yaw;
    n = bc_actor_parts(&a, parts, meshes);
    for (pi = 0; pi < n; pi++) {
        const bc_mesh *m = meshes[pi];
        int bi, k;
        for (bi = 0; bi < m->batchCount; bi++) {
            const bc_batch *batch = &m->batches[bi];
            for (k = 0; k < batch->count; k++) {
                const bc_vertex *v = &m->vertices[batch->first + k * 3];
                float p[3][3], uv[3][2], ln[3] = {v[0].nx / 127.f, v[0].ny / 127.f, v[0].nz / 127.f}, n3[3];
                int i;
                for (i = 0; i < 3; i++) {
                    float q[3] = {v[i].x / (float)BC_POS_ONE, v[i].y / (float)BC_POS_ONE, v[i].z / (float)BC_POS_ONE};
                    bc_apply(&parts[pi], q, p[i]);
                    uv[i][0] = v[i].u / (float)(BC_UV_ONE * BC_TEX_SIZE);
                    uv[i][1] = v[i].v / (float)(BC_UV_ONE * BC_TEX_SIZE);
                }
                bc_rotate(&parts[pi], ln, n3);
                add_tri(b, batch->surface, (const float(*)[3])p, (const float(*)[2])uv, n3, 0);
                if (b->count) b->tri[b->count - 1].surface |= 0x80;
            }
        }
    }
}

/* Model's footprint (x and z extent around its origin, before turning). */
static void model_extent(int model, float *minX, float *maxX, float *minZ, float *maxZ) {
    const bc_mesh *m = &BC_MODEL[model].body;
    int i, count = 0, bi;
    *minX = *minZ = 1e9f; *maxX = *maxZ = -1e9f;
    for (bi = 0; bi < m->batchCount; bi++) {
        int end = m->batches[bi].first + m->batches[bi].count * 3;
        if (end > count) count = end;
    }
    for (i = 0; i < count; i++) {
        float x = m->vertices[i].x / (float)BC_POS_ONE, z = m->vertices[i].z / (float)BC_POS_ONE;
        if (x < *minX) *minX = x;
        if (x > *maxX) *maxX = x;
        if (z < *minZ) *minZ = z;
        if (z > *maxZ) *maxZ = z;
    }
}

/* Sort the builder's triangles by surface into the pool. */
static void finish_tile(bc_site *site, bc_tile *t, builder *b) {
    int counts[128], s, i, v = 0;
    memset(counts, 0, sizeof counts);
    for (i = 0; i < b->count; i++) counts[b->tri[i].surface & 0x7F]++;
    if (site->poolUsed + b->count * 3 > site->poolSize) { site->full = 1; t->triangles = 0; t->batchCount = 0; return; }
    t->vertices = site->pool + site->poolUsed;
    t->batchCount = 0;
    for (s = 0; s < 128; s++) {
        if (!counts[s]) continue;
        if (t->batchCount < (int)(sizeof t->batches / sizeof t->batches[0])) {
            bc_batch *bt = &t->batches[t->batchCount++];
            bt->surface = (uint16_t)s;
            bt->first = (uint16_t)v;
            bt->count = (uint16_t)counts[s];
        }
        for (i = 0; i < b->count; i++) {
            const tri_t *tr = &b->tri[i];
            float repeat = (tr->surface & 0x80) ? 1.f : BC_WALK_REPEAT[s];
            float su, sv;
            int k;
            if ((tr->surface & 0x7F) != s) continue;
            /* keep texture coordinates near zero: shift by whole repeats */
            su = floorf(fminf(tr->uv[0][0], fminf(tr->uv[1][0], tr->uv[2][0])) * repeat);
            sv = floorf(fminf(tr->uv[0][1], fminf(tr->uv[1][1], tr->uv[2][1])) * repeat);
            for (k = 0; k < 3; k++) {
                bc_vertex *out = &t->vertices[v++];
                out->x = fix16(tr->p[k][0]);
                out->y = fix16(tr->p[k][1]);
                out->z = fix16(tr->p[k][2]);
                out->u = (int16_t)((tr->uv[k][0] * repeat - su) * BC_UV_ONE * BC_TEX_SIZE);
                out->v = (int16_t)((tr->uv[k][1] * repeat - sv) * BC_UV_ONE * BC_TEX_SIZE);
                out->nx = out->ny = out->nz = 0;
                out->light = tr->light[k];
            }
        }
    }
    t->triangles = v / 3;
    site->poolUsed += v;
}

static void add_seg(bc_tile *t, int s, float ax, float az, float bx, float bz) {
    float x0, z0, x1, z1;
    if (t->segCount >= BC_WALK_SEGMENTS) return;
    turn(s, ax, az, &x0, &z0);
    turn(s, bx, bz, &x1, &z1);
    t->seg[t->segCount].x0 = t->cx + x0; t->seg[t->segCount].z0 = t->cz + z0;
    t->seg[t->segCount].x1 = t->cx + x1; t->seg[t->segCount].z1 = t->cz + z1;
    t->segCount++;
}

static void add_box(bc_tile *t, int quarter, float ox, float oz, float x0, float z0, float x1, float z1) {
    float ax, az, bx, bz;
    bc_seg *o;
    if (t->boxCount >= BC_WALK_BOXES) return;
    turn(quarter, x0, z0, &ax, &az);
    turn(quarter, x1, z1, &bx, &bz);
    o = &t->box[t->boxCount++];
    o->x0 = t->cx + ox + fminf(ax, bx); o->x1 = t->cx + ox + fmaxf(ax, bx);
    o->z0 = t->cz + oz + fminf(az, bz); o->z1 = t->cz + oz + fmaxf(az, bz);
}

/* ------------------------------------------------------------------ building */
static void build_tile(bc_site *site, int room) {
    bc_tile *t = &site->tile[room];
    builder *b = &B;
    int visual = BC_ROOM[room].visual, s, i, interior = room == BC_R_CELL914 ? BC_WALK_914 : visual, quarter = 0;
    float ox = 0, oz = 0;
    float height = t->corridor ? HALL_HEIGHT : ROOM_HEIGHT;
    b->count = 0;
    b->lightY = t->corridor ? 2.9f : 3.25f;
    if (t->corridor) {
        float arm0 = -HALL;
        add_flat(b, BC_WALK_SURF.floor, -HALL, -HALL, HALL, HALL, 0, 1);
        add_flat(b, BC_WALK_SURF.ceiling, -HALL, -HALL, HALL, HALL, height, 0);
        for (s = 0; s < 4; s++) {
            float x0, z0, x1, z1, end = t->door[s] >= 0 ? -INSET : -HALF;
            if (t->side[s] < 0) {
                add_side_wall(b, visual, s, HALL, HALL, 0, height);
                add_seg(t, s, -HALL, -HALL, HALL, -HALL);
                continue;
            }
            /* the arm: floor, ceiling, two side walls out to the tile edge */
            turn(s, -HALL, arm0, &x0, &z0); turn(s, HALL, -HALF, &x1, &z1);
            add_flat(b, BC_WALK_SURF.floor, fminf(x0, x1), fminf(z0, z1), fmaxf(x0, x1), fmaxf(z0, z1), 0, 1);
            add_flat(b, BC_WALK_SURF.ceiling, fminf(x0, x1), fminf(z0, z1), fmaxf(x0, x1), fmaxf(z0, z1), height, 0);
            for (i = -1; i <= 1; i += 2) {
                turn(s, i * HALL, arm0, &x0, &z0); turn(s, i * HALL, end, &x1, &z1);
                add_room_wall(b, visual, x0, z0, x1, z1, 0, height);
                add_seg(t, s, i * HALL, arm0, i * HALL, -HALF);
            }
            if (t->door[s] >= 0) {
                add_side_wall(b, visual, s, INSET, HALL, 1, height);
                add_seg(t, s, -HALL, -INSET, -HOLE, -INSET);
                add_seg(t, s, HOLE, -INSET, HALL, -INSET);
            }
        }
        /* the tesla gate is built across a north-south corridor: turn it for east-west, and in a
           corner or a T move it out into one arm so it does not block the other ways */
        if (BC_ROOM[room].kind == BC_K_TESLA) {
            int links = 0, first = -1;
            for (s = 0; s < 4; s++)
                if (t->side[s] >= 0) { links++; if (first < 0) first = s; }
            if (links == 2 && t->side[BC_SIDE_E] >= 0 && t->side[BC_SIDE_W] >= 0) quarter = 1;
            else if (!(links == 2 && t->side[BC_SIDE_N] >= 0 && t->side[BC_SIDE_S] >= 0) && first >= 0) {
                quarter = first & 1;
                turn(first, 0, -2.5f, &ox, &oz);
            }
        }
    } else {
        add_flat(b, BC_WALK_SURF.floor, -INSET, -INSET, INSET, INSET, 0, 1);
        add_flat(b, BC_WALK_SURF.ceiling, -INSET, -INSET, INSET, INSET, height, 0);
        for (s = 0; s < 4; s++) {
            int linked = t->side[s] >= 0;
            add_side_wall(b, visual, s, INSET, INSET, linked, height);
            if (linked) {
                float q[4][3], uv[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}}, n[3], cx, cz;
                float pts[4][2] = {{-.58f, 3.33f}, {-.58f, 2.88f}, {.58f, 2.88f}, {.58f, 3.33f}};
                add_seg(t, s, -INSET, -INSET, -HOLE, -INSET);
                add_seg(t, s, HOLE, -INSET, INSET, -INSET);
                /* the room's sign over the doorway, on the inside */
                for (i = 0; i < 4; i++) {
                    turn(s, pts[i][0], -(INSET - .03f), &cx, &cz);
                    q[i][0] = cx; q[i][1] = pts[i][1]; q[i][2] = cz;
                }
                turn(s, 0, 1, &n[0], &n[2]);
                n[1] = 0;
                add_quad(b, BC_WALK_STYLE[visual].sign, (const float(*)[3])q, (const float(*)[2])uv, n);
                for (i = b->count - 2; i < b->count; i++) b->tri[i].surface |= 0x80;
            } else {
                add_seg(t, s, -INSET, -INSET, INSET, -INSET);
            }
        }
    }
    add_mesh(b, &BC_WALK_INTERIOR[interior].mesh, quarter, ox, oz);
    for (i = 0; i < BC_WALK_INTERIOR[interior].solidCount; i++) {
        const int16_t *sb = BC_WALK_INTERIOR[interior].solids[i];
        add_box(t, quarter, ox, oz, sb[0] / 100.f, sb[1] / 100.f, sb[2] / 100.f, sb[3] / 100.f);
    }
    /* contained SCPs in their cells: against a wall with no doorway, facing in. The objects that never
       leave (914's machine, 106's vessel, the 008 sample, 079's computer, 012's score) are built into the
       tile; the ones that can walk out (173, 049, 939, and 035's mask, which leaves on a host) are drawn
       at the tile's spot while contained (bc_life_view). */
    if (BC_ROOM[room].scp >= 0 && BC_SCP[(int)BC_ROOM[room].scp].cell == room) {
        int scp = BC_ROOM[room].scp, prop = bc_scp_prop(scp), wall = -1, model;
        float minX, maxX, minZ, maxZ, depth, dist, x, z, yaw;
        if (scp == BC_S035) prop = -1;
        model = prop >= 0 ? prop : scp == BC_S173 ? BC_MODEL_SCP173 : scp == BC_S049 ? BC_MODEL_DOCTOR : scp == BC_S939 ? BC_MODEL_HOUND
              : BC_MODEL_MASK035;
        for (s = 0; s < 4 && wall < 0; s++) {
            int opposite = (s + 2) & 3;
            if (t->side[opposite] >= 0 && t->side[s] < 0) wall = s;
        }
        for (s = 0; s < 4 && wall < 0; s++)
            if (t->side[s] < 0) wall = s;
        if (wall < 0) wall = 0;
        model_extent(model, &minX, &maxX, &minZ, &maxZ);
        depth = maxZ - minZ;
        dist = INSET - .05f - depth * .5f;
        /* the model faces +z; turn it so its front faces the room's middle, its back to the wall */
        turn(wall, 0, -dist, &x, &z);
        yaw = -wall * PI_F * .5f;
        /* centre its footprint on the spot */
        {
            float cxm = (minX + maxX) * .5f, czm = (minZ + maxZ) * .5f;
            x -= cosf(yaw) * cxm + sinf(yaw) * czm;
            z -= -sinf(yaw) * cxm + cosf(yaw) * czm;
        }
        if (prop < 0) {
            t->spot = 1;
            t->spotModel = model;
            t->spotX = t->cx + x;
            t->spotZ = t->cz + z;
            t->spotYaw = yaw;
        } else {
            float hw = (maxX - minX) * .5f, hd = depth * .5f, bx, bz, ex, ez;
            add_model(b, model, x, z, yaw);
            turn(wall, 0, -dist, &bx, &bz);
            turn(wall, hw, hd, &ex, &ez);
            add_box(t, 0, 0, 0, bx - fabsf(ex), bz - fabsf(ez), bx + fabsf(ex), bz + fabsf(ez));
        }
    }
    finish_tile(site, t, b);
}

static const bc_vertex *copy_mesh(bc_site *site, const bc_mesh *m) {
    int bi, count = 0;
    bc_vertex *out;
    for (bi = 0; bi < m->batchCount; bi++) {
        int end = m->batches[bi].first + m->batches[bi].count * 3;
        if (end > count) count = end;
    }
    if (site->poolUsed + count > site->poolSize) { site->full = 1; return m->vertices; }
    out = site->pool + site->poolUsed;
    memcpy(out, m->vertices, count * sizeof *out);
    site->poolUsed += count;
    return out;
}

void bc_site_build(bc_site *site, const bc_state *s, int zones, bc_vertex *pool, int poolSize) {
    int r, i, side;
    memset(site, 0, sizeof *site);
    memset(site->grid, -1, sizeof site->grid);
    site->zones = zones;
    site->pool = pool;
    site->poolSize = poolSize;
    site->leafVertices = copy_mesh(site, &BC_WALK_LEAF);
    site->heavyVertices = copy_mesh(site, &BC_WALK_HEAVY_LEAF);
    for (i = 0; i < 4; i++) site->frameVertices[i] = copy_mesh(site, &BC_WALK_FRAME[i]);
    for (r = 0; r < BC_ROOMS; r++) {
        bc_tile *t = &site->tile[r];
        t->built = (zones >> BC_ROOM[r].zone) & 1;
        t->corridor = is_corridor(r);
        t->cx = BC_ROOM[r].x * BC_TILE_SIZE + HALF;
        t->cz = BC_ROOM[r].y * BC_TILE_SIZE + HALF;
        for (side = 0; side < 4; side++) t->side[side] = t->door[side] = -1;
        if (t->built) site->grid[BC_ROOM[r].y][BC_ROOM[r].x] = (int8_t)r;
    }
    /* doors: between two rooms where either is not a corridor, and into checkpoints */
    for (r = 0; r < BC_ROOMS; r++)
        for (i = 0; i < s->linkCount[r]; i++) {
            int o = s->links[r][i], sd = side_of(r, o);
            bc_tile *t = &site->tile[r];
            if (!t->built) continue; /* doors out of the loaded zones are made from the inside */
            t->side[sd] = (int8_t)o;
            if (o < r && site->tile[o].built && t->built) continue; /* door made from the other side */
            if ((is_corridor(r) && is_corridor(o) && BC_ROOM[r].kind != BC_K_CHECK && BC_ROOM[o].kind != BC_K_CHECK &&
                 t->built && site->tile[o].built) || site->doorCount >= BC_WALK_DOORS)
                continue;
            {
                bc_door *d = &site->door[site->doorCount];
                d->a = (uint8_t)r;
                d->b = (uint8_t)o;
                d->side = (uint8_t)sd;
                d->sealed = !t->built || !site->tile[o].built;
                d->heavy = BC_ROOM[r].kind == BC_K_CELL || BC_ROOM[o].kind == BC_K_CELL;
                d->lamp = d->sealed ? 0 : 3;
                d->x = (t->cx + site->tile[o].cx) * .5f;
                d->z = (t->cz + site->tile[o].cz) * .5f;
                site->doorCount++;
            }
        }
    for (i = 0; i < site->doorCount; i++) {
        bc_door *d = &site->door[i];
        site->tile[d->a].door[d->side] = (int8_t)i;
        site->tile[d->b].door[(d->side + 2) & 3] = (int8_t)i;
    }
    /* a link out of the loaded zones still shows its (sealed) doorway */
    for (r = 0; r < BC_ROOMS; r++)
        if (site->tile[r].built) build_tile(site, r);
}

int bc_site_room_at(const bc_site *site, float x, float z) {
    int gx = (int)floorf(x / BC_TILE_SIZE), gy = (int)floorf(z / BC_TILE_SIZE);
    if (gx < 0 || gy < 0 || gx >= BC_MAP_W || gy >= BC_MAP_H) return -1;
    return site->grid[gy][gx];
}

/* The lock on a door's checkpoint (BC_LOCK_*; open while the power is out). */
static int door_lock(const bc_site *site, const bc_state *s, int door) {
    const bc_door *d = &site->door[door];
    int a = BC_ROOM[d->a].kind == BC_K_CHECK ? s->locked[d->a] : 0, b = BC_ROOM[d->b].kind == BC_K_CHECK ? s->locked[d->b] : 0;
    if (!s->power) return BC_LOCK_OPEN;
    if (a == BC_LOCK_SEALED || b == BC_LOCK_SEALED) return BC_LOCK_SEALED;
    return a > b ? a : b;
}

int bc_door_card(const bc_site *site, const bc_state *s, int door) {
    return s && !site->door[door].sealed && door_lock(site, s, door) == BC_LOCK_ALERT && s->scp[BC_S079].state != BC_BREACHED;
}

int bc_door_locked(const bc_site *site, const bc_state *s, int door) {
    const bc_door *d = &site->door[door];
    if (d->sealed) return 1;
    return s && door_lock(site, s, door) != BC_LOCK_OPEN && !bc_door_card(site, s, door);
}

int bc_door_level(const bc_site *site, int door, int from) {
    const bc_door *d;
    if (door < 0 || door >= site->doorCount) return 0;
    d = &site->door[door];
    return bc_room_level(d->a == from ? d->b : d->a);
}

int bc_door_toggle(bc_site *site, const bc_state *s, int door) {
    bc_door *d;
    if (door < 0 || door >= site->doorCount || bc_door_locked(site, s, door)) return 0;
    d = &site->door[door];
    d->target = !d->target;
    return 1;
}

void bc_site_update(bc_site *site, const bc_state *s, float seconds) {
    int i;
    for (i = 0; i < site->doorCount; i++) {
        bc_door *d = &site->door[i];
        float step = seconds * 1.6f;
        if (d->target && bc_door_locked(site, s, i)) d->target = 0; /* a lockdown slams it */
        if (s) {
            int lock = door_lock(site, s, i);
            if (lock == BC_LOCK_ALERT && d->lockWas != BC_LOCK_ALERT) d->target = 0; /* an alert seals it, once */
            d->lockWas = (uint8_t)lock;
        }
        d->lamp = bc_door_locked(site, s, i) ? 0 : 3;
        if (d->target) d->open = d->open + step > 1 ? 1 : d->open + step;
        else d->open = d->open - step < 0 ? 0 : d->open - step;
    }
}

/* ------------------------------------------------------------------ walking */
void bc_walker_place(bc_walker *w, const bc_site *site, int room) {
    const bc_tile *t = &site->tile[room];
    int s;
    memset(w, 0, sizeof *w);
    w->x = t->cx;
    w->z = t->cz;
    w->room = room;
    for (s = 0; s < 4; s++)
        if (t->side[s] >= 0) { w->yaw = s * PI_F * .5f; break; }
}

static void push_from_segment(float *x, float *z, float ax, float az, float bx, float bz, float r) {
    float dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz, t, px, pz, ox, oz, d2;
    t = l2 > 0 ? ((*x - ax) * dx + (*z - az) * dz) / l2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    px = ax + dx * t; pz = az + dz * t;
    ox = *x - px; oz = *z - pz;
    d2 = ox * ox + oz * oz;
    if (d2 >= r * r) return;
    if (d2 < 1e-8f) { ox = -dz; oz = dx; d2 = ox * ox + oz * oz; if (d2 < 1e-8f) return; }
    {
        float d = sqrtf(d2);
        *x += ox / d * (r - d);
        *z += oz / d * (r - d);
    }
}

static void push_from_box(float *x, float *z, const bc_seg *b, float r) {
    push_from_segment(x, z, b->x0, b->z0, b->x1, b->z0, r);
    push_from_segment(x, z, b->x1, b->z0, b->x1, b->z1, r);
    push_from_segment(x, z, b->x1, b->z1, b->x0, b->z1, r);
    push_from_segment(x, z, b->x0, b->z1, b->x0, b->z0, r);
}

/* Segment across a door's opening while it is not open enough to pass. */
static int door_blocks(const bc_door *d, bc_seg *out) {
    if (d->open > .85f) return 0;
    if (d->side == BC_SIDE_N || d->side == BC_SIDE_S) {
        out->x0 = d->x - HOLE; out->x1 = d->x + HOLE; out->z0 = out->z1 = d->z;
    } else {
        out->z0 = d->z - HOLE; out->z1 = d->z + HOLE; out->x0 = out->x1 = d->x;
    }
    return 1;
}

static void collide(const bc_site *site, float *x, float *z) {
    int gx = (int)floorf(*x / BC_TILE_SIZE), gy = (int)floorf(*z / BC_TILE_SIZE), dx, dy, i, pass;
    for (pass = 0; pass < 3; pass++)
        for (dy = -1; dy <= 1; dy++)
            for (dx = -1; dx <= 1; dx++) {
                const bc_tile *t;
                int r;
                if (gx + dx < 0 || gy + dy < 0 || gx + dx >= BC_MAP_W || gy + dy >= BC_MAP_H) continue;
                r = site->grid[gy + dy][gx + dx];
                if (r < 0) continue;
                t = &site->tile[r];
                for (i = 0; i < t->segCount; i++)
                    push_from_segment(x, z, t->seg[i].x0, t->seg[i].z0, t->seg[i].x1, t->seg[i].z1, BC_PLAYER_RADIUS);
                for (i = 0; i < t->boxCount; i++) push_from_box(x, z, &t->box[i], BC_PLAYER_RADIUS);
                for (i = 0; i < 4; i++) {
                    bc_seg d;
                    if (t->door[i] >= 0 && door_blocks(&site->door[t->door[i]], &d))
                        push_from_segment(x, z, d.x0, d.z0, d.x1, d.z1, BC_PLAYER_RADIUS);
                }
            }
}

int bc_walker_move(bc_walker *w, const bc_site *site, float forward, float right) {
    float sy = sinf(w->yaw), cy = cosf(w->yaw);
    float dx = sy * forward + cy * right, dz = -cy * forward + sy * right;
    float dist = sqrtf(dx * dx + dz * dz);
    int steps = (int)ceilf(dist / .15f), i, room;
    if (steps < 1) steps = 1;
    for (i = 0; i < steps; i++) {
        float nx = w->x + dx / steps, nz = w->z + dz / steps;
        collide(site, &nx, &nz);
        if (bc_site_room_at(site, nx, nz) < 0) break; /* never step off the built site */
        w->x = nx;
        w->z = nz;
    }
    w->speed = dist;
    w->bob += dist * 2.2f;
    room = bc_site_room_at(site, w->x, w->z);
    if (room >= 0) w->room = room;
    return w->room;
}

void bc_walker_camera(const bc_walker *w, bc_camera *c) {
    float cy = cosf(w->yaw), sy = sinf(w->yaw), cp = cosf(w->pitch), sp = sinf(w->pitch);
    c->eye[0] = w->x;
    c->eye[1] = BC_EYE_HEIGHT + sinf(w->bob) * .025f;
    c->eye[2] = w->z;
    c->right[0] = cy; c->right[1] = 0; c->right[2] = sy;
    c->up[0] = -sy * sp; c->up[1] = cp; c->up[2] = cy * sp;
    c->forward[0] = sy * cp; c->forward[1] = sp; c->forward[2] = -cy * cp;
}

int bc_walker_door(const bc_walker *w, const bc_site *site) {
    int i, best = -1;
    float bestScore = 1e9f, fx = sinf(w->yaw), fz = -cosf(w->yaw);
    for (i = 0; i < site->doorCount; i++) {
        const bc_door *d = &site->door[i];
        float ox = d->x - w->x, oz = d->z - w->z, dist = sqrtf(ox * ox + oz * oz), facing;
        if (dist > 2.3f) continue;
        facing = dist > 1e-3f ? (ox * fx + oz * fz) / dist : 1;
        if (facing < .35f && dist > .9f) continue;
        if (dist - facing < bestScore) { bestScore = dist - facing; best = i; }
    }
    return best;
}

/* ------------------------------------------------------------------ view list */
static void tile_model(bc_mat34 *m, float x, float y, float z, int quarter) {
    const float k = 1.f / BC_POS_ONE;
    float c = 1, s = 0;
    switch (quarter & 3) { case 1: c = 0; s = 1; break; case 2: c = -1; s = 0; break; case 3: c = 0; s = -1; break; default: break; }
    /* turn(): x' = c x - s z, z' = s x + c z */
    m->m[0][0] = c * k; m->m[0][1] = 0; m->m[0][2] = -s * k; m->m[0][3] = x;
    m->m[1][0] = 0;     m->m[1][1] = k; m->m[1][2] = 0;      m->m[1][3] = y;
    m->m[2][0] = s * k; m->m[2][1] = 0; m->m[2][2] = c * k;  m->m[2][3] = z;
}

int bc_in_view(const bc_walker *w, float x, float z, float radius, float tanHalfX) {
    float fx = sinf(w->yaw), fz = -cosf(w->yaw), rx = cosf(w->yaw), rz = sinf(w->yaw);
    float ox = x - w->x, oz = z - w->z, ahead = ox * fx + oz * fz, side = ox * rx + oz * rz;
    if (ahead < -radius) return 0;
    return fabsf(side) <= ahead * tanHalfX + radius * sqrtf(1 + tanHalfX * tanHalfX);
}

int bc_site_view(const bc_site *site, const bc_walker *w, float tanHalfX, bc_draw *out, int max, uint8_t *seen) {
    int depth[BC_ROOMS], queue[BC_ROOMS], head = 0, tail = 0, n = 0, r, s, i;
    uint8_t doorSeen[BC_WALK_DOORS];
    if (w->room < 0) return 0;
    for (r = 0; r < BC_ROOMS; r++) depth[r] = -1;
    memset(doorSeen, 0, sizeof doorSeen);
    depth[w->room] = 0;
    queue[tail++] = w->room;
    while (head < tail) {
        int room = queue[head++];
        const bc_tile *t = &site->tile[room];
        for (s = 0; s < 4; s++) {
            int o = t->side[s], d = t->door[s];
            if (d >= 0) doorSeen[d] = 1;
            if (o < 0 || !site->tile[o].built || depth[o] >= 0 || depth[room] >= 2) continue;
            if (d >= 0 && site->door[d].open < .02f) continue;
            depth[o] = depth[room] + 1;
            queue[tail++] = o;
        }
    }
    if (seen) {
        memset(seen, 0, BC_ROOMS);
        for (i = 0; i < tail; i++) seen[queue[i]] = (uint8_t)(depth[queue[i]] + 1);
    }
    memset(out, 0, sizeof *out * (size_t)max);
    /* there is little to see past the doors of rooms behind the walker; their own doors still draw */
    for (i = 0; i < tail && n < max; i++) {
        const bc_tile *t = &site->tile[queue[i]];
        if (!t->triangles || (i && !bc_in_view(w, t->cx, t->cz, 5.7f, tanHalfX))) continue;
        out[n].vertices = t->vertices;
        out[n].batches = t->batches;
        out[n].batchCount = t->batchCount;
        out[n].triangles = t->triangles;
        tile_model(&out[n].model, t->cx, 0, t->cz, 0);
        n++;
    }
    for (i = 0; i < site->doorCount && n + 3 <= max; i++) {
        const bc_door *d = &site->door[i];
        int quarter = d->side == BC_SIDE_N || d->side == BC_SIDE_S ? 0 : 1, leaf, lamps;
        /* each leaf slides its own width into the wall; the frame's local +z is world +z (quarter 0)
           or world -x (quarter 1) */
        float slide = d->open * 1.05f, dx = quarter ? 0 : slide, dz = quarter ? slide : 0;
        const bc_mesh *mesh = d->heavy ? &BC_WALK_HEAVY_LEAF : &BC_WALK_LEAF;
        int aPlus = quarter ? site->tile[d->a].cx < d->x : site->tile[d->a].cz > d->z;
        if (!doorSeen[i] || !bc_in_view(w, d->x, d->z, 1.6f, tanHalfX)) continue;
        lamps = aPlus ? d->lamp : ((d->lamp & 1) << 1) | ((d->lamp >> 1) & 1);
        out[n].vertices = site->frameVertices[lamps & 3];
        out[n].batches = BC_WALK_FRAME[lamps & 3].batches;
        out[n].batchCount = BC_WALK_FRAME[lamps & 3].batchCount;
        out[n].triangles = BC_WALK_FRAME[lamps & 3].triangles;
        tile_model(&out[n].model, d->x, 0, d->z, quarter);
        n++;
        if (d->open >= .999f) continue;
        for (leaf = 0; leaf < 2; leaf++) { /* the left leaf, then the right: the same leaf turned round */
            float sign = leaf ? 1.f : -1.f;
            out[n].vertices = d->heavy ? site->heavyVertices : site->leafVertices;
            out[n].batches = mesh->batches;
            out[n].batchCount = mesh->batchCount;
            out[n].triangles = mesh->triangles;
            tile_model(&out[n].model, d->x + sign * dx, 0, d->z + sign * dz, quarter + leaf * 2);
            n++;
        }
    }
    return n;
}

/* ------------------------------------------------------------------ line of sight */
static float ray_seg(float ox, float oz, float dx, float dz, float ax, float az, float bx, float bz) {
    float ex = bx - ax, ez = bz - az, den = dx * ez - dz * ex, t, u;
    if (fabsf(den) < 1e-6f) return 1e9f;
    t = ((ax - ox) * ez - (az - oz) * ex) / den;
    u = ((ax - ox) * dz - (az - oz) * dx) / den;
    return t >= 0 && u >= 0 && u <= 1 ? t : 1e9f;
}

float bc_site_ray(const bc_site *site, float ox, float oz, float dx, float dz, float maxDist) {
    float best = maxDist, len = sqrtf(dx * dx + dz * dz);
    float x0, z0, x1, z1;
    int r, i;
    if (len < 1e-6f) return maxDist;
    dx /= len; dz /= len;
    x0 = fminf(ox, ox + dx * maxDist) - 1; x1 = fmaxf(ox, ox + dx * maxDist) + 1;
    z0 = fminf(oz, oz + dz * maxDist) - 1; z1 = fmaxf(oz, oz + dz * maxDist) + 1;
    for (r = 0; r < BC_ROOMS; r++) {
        const bc_tile *t = &site->tile[r];
        if (!t->built || t->cx + HALF < x0 || t->cx - HALF > x1 || t->cz + HALF < z0 || t->cz - HALF > z1) continue;
        for (i = 0; i < t->segCount; i++) {
            float d = ray_seg(ox, oz, dx, dz, t->seg[i].x0, t->seg[i].z0, t->seg[i].x1, t->seg[i].z1);
            if (d < best) best = d;
        }
    }
    for (i = 0; i < site->doorCount; i++) {
        bc_seg d;
        if (door_blocks(&site->door[i], &d)) {
            float h = ray_seg(ox, oz, dx, dz, d.x0, d.z0, d.x1, d.z1);
            if (h < best) best = h;
        }
    }
    return best;
}
