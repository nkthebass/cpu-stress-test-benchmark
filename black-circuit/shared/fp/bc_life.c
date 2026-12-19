/* Black Circuit 3D - the living site. See bc_life.h. */
#include <math.h>
#include <string.h>
#include "bc_life.h"
#include "../bc_scene.h"

#define PI_F 3.14159265f

void bc_life_reset(bc_life *l) { memset(l, 0, sizeof *l); }

int bc_life_hostile_unit(const bc_state *s, int i) {
    const bc_unit *u = &s->unit[i];
    return u->alive && !u->you && u->state != BC_ST_ARRIVING &&
           (u->type == BC_U_CI || u->type == BC_U_INSTANCE || u->state == BC_ST_HOSTILE);
}

int bc_life_scp_loose(const bc_state *s, int scp) {
    return s->scp[scp].state == BC_BREACHED && (scp == BC_S173 || scp == BC_S049 || scp == BC_S106 || scp == BC_S939);
}

static int scp_model(int scp) {
    switch (scp) {
    case BC_S049: return BC_MODEL_DOCTOR;
    case BC_S106: return BC_MODEL_OLD;
    case BC_S939: return BC_MODEL_HOUND;
    default: return BC_MODEL_SCP173;
    }
}

static int in_box(const bc_tile *t, float x, float z, float pad) {
    int i;
    for (i = 0; i < t->boxCount; i++)
        if (x > t->box[i].x0 - pad && x < t->box[i].x1 + pad && z > t->box[i].z0 - pad && z < t->box[i].z1 + pad) return 1;
    return 0;
}

/* A spot of its own in a room: a ring round the middle, clear of the furniture. */
static void slot(const bc_site *site, int room, int idx, float *x, float *z) {
    const bc_tile *t = &site->tile[room];
    int k;
    for (k = 0; k < 10; k++) {
        float a = (idx + k * 3) * 2.39996f, r = t->corridor ? .2f + ((idx + k) % 3) * .3f : 1.1f + ((idx + k) % 4) * .55f;
        *x = t->cx + cosf(a) * r;
        *z = t->cz + sinf(a) * r;
        if (!in_box(t, *x, *z, .35f)) return;
    }
    *x = t->cx;
    *z = t->cz;
}

static int linked(const bc_state *s, int a, int b) { return a >= 0 && b >= 0 && bc_is_linked(s, a, b); }

/* Doorways from `from` to `to`, counted (at most 4). */
static int hops(const bc_state *s, int from, int to) {
    int n = 0;
    while (from != to && n < 4) {
        int next = linked(s, from, to) ? to : bc_next_hop(s, from, to);
        if (next < 0) return 4;
        from = next;
        n++;
    }
    return n;
}

/* Where to head for to get from tile `at` toward room `room`. */
static void waypoint(bc_body *b, bc_site *site, const bc_state *s, int room, int idx, float *x, float *z) {
    const bc_tile *t;
    int next, side;
    float ex, ez, dx, dz, perp;
    if (b->at == room || b->at < 0) { slot(site, room, idx, x, z); return; }
    next = linked(s, b->at, room) ? room : bc_next_hop(s, b->at, room);
    if (next < 0 || !site->tile[next].built) { slot(site, room, idx, x, z); return; }
    t = &site->tile[b->at];
    ex = (t->cx + site->tile[next].cx) * .5f;
    ez = (t->cz + site->tile[next].cz) * .5f;
    dx = site->tile[next].cx - t->cx;
    dz = site->tile[next].cz - t->cz;
    {
        float len = sqrtf(dx * dx + dz * dz);
        dx /= len; dz /= len;
    }
    /* open the door on the way */
    for (side = 0; side < 4; side++)
        if (t->side[side] == next && t->door[side] >= 0) {
            bc_door *d = &site->door[t->door[side]];
            float ox = d->x - b->x, oz = d->z - b->z;
            if (ox * ox + oz * oz < 3.2f * 3.2f && d->target == 0 && !bc_door_locked(site, s, t->door[side])) d->target = 1;
        }
    perp = fabsf((b->x - t->cx) * -dz + (b->z - t->cz) * dx);
    if (t->corridor && perp > .4f) { *x = t->cx; *z = t->cz; return; }              /* round the corner */
    if (!t->corridor && perp > .8f) { *x = ex - dx * 1.1f; *z = ez - dz * 1.1f; return; } /* line up with the doorway */
    *x = ex + dx * .9f;
    *z = ez + dz * .9f;
}

static void step(bc_body *b, float tx, float tz, float speed, float stop, float dt) {
    float dx = tx - b->x, dz = tz - b->z, d = sqrtf(dx * dx + dz * dz), move, want, turn;
    if (d > stop + .02f) {
        move = speed * dt;
        if (move > d - stop) move = d - stop;
        b->x += dx / d * move;
        b->z += dz / d * move;
        b->speed = move / (dt > 0 ? dt : 1);
    } else {
        b->speed = 0;
    }
    if (d > .05f) { /* face where it goes */
        want = atan2f(dx, dz);
        turn = want - b->yaw;
        while (turn > PI_F) turn -= 2 * PI_F;
        while (turn < -PI_F) turn += 2 * PI_F;
        b->yaw += turn * (dt * 8 > 1 ? 1 : dt * 8);
    }
}

static float chase_speed(int model) {
    switch (model) {
    case BC_MODEL_HOUND: return 3.6f;
    case BC_MODEL_OLD: return 1.1f;
    case BC_MODEL_DOCTOR: return 1.5f;
    case BC_MODEL_SCP173: return 9.0f;
    case BC_MODEL_CI: return 2.4f;
    default: return 2.0f;
    }
}

static float standoff(int model, int armed) {
    if (model == BC_MODEL_CI) return 5.5f;
    if (model == BC_MODEL_PERSON && armed) return 3.5f;
    if (model == BC_MODEL_SCP173) return .45f;
    return .75f;
}

/* Move one body. room: where the simulation has it. hostile: may chase the player. */
static void move_body(bc_body *b, bc_site *site, const bc_state *s, const bc_walker *p, int playerAlive, const uint8_t *seen,
                      int room, int idx, int hostile, int still, float dt) {
    float tx, tz, dx, dz, dist;
    int behind;
    if (!b->on) {
        slot(site, room, idx, &b->x, &b->z);
        b->yaw = (idx * 1.7f);
        b->at = (int8_t)room;
        b->on = 1;
    }
    b->at = (int8_t)bc_site_room_at(site, b->x, b->z);
    if (b->at < 0) { slot(site, room, idx, &b->x, &b->z); b->at = (int8_t)room; }
    b->chasing = 0;
    if (still) { b->speed = 0; return; }
    if (b->fighting) { /* stand and fight */
        float fx = b->aimX - b->x, fz = b->aimZ - b->z;
        b->speed = 0;
        if (fx * fx + fz * fz > 1e-4f) b->yaw = atan2f(fx, fz);
        return;
    }
    behind = hops(s, b->at, room);
    /* out of sight and well behind: catch up at once */
    if (behind >= 2 && !seen[b->at] && !seen[room]) {
        slot(site, room, idx, &b->x, &b->z);
        b->at = (int8_t)room;
        b->speed = 0;
        return;
    }
    dx = p->x - b->x;
    dz = p->z - b->z;
    dist = sqrtf(dx * dx + dz * dz);
    if (hostile && playerAlive && p->room >= 0 &&
        (b->at == p->room || (dist < 7 && (b->model == BC_MODEL_OLD || bc_site_ray(site, b->x, b->z, dx, dz, dist) >= dist - .1f)))) {
        b->chasing = 1;
        step(b, p->x, p->z, chase_speed(b->model), standoff(b->model, 1), dt);
        if (b->speed == 0 && dist > .05f) b->yaw = atan2f(dx, dz);
        return;
    }
    waypoint(b, site, s, room, idx, &tx, &tz);
    step(b, tx, tz, behind >= 2 ? 3.2f : b->model == BC_MODEL_SCP173 ? 6.f : 1.5f, 0, dt);
}

void bc_life_update(bc_life *l, bc_site *site, const bc_state *s, const bc_walker *player, int playerAlive,
                    const uint8_t *seen, float dt) {
    int i;
    l->time += dt;
    l->fell = 0;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        bc_body *b = &l->unit[i];
        if (b->on && !u->alive) { /* fell where it stood */
            bc_corpse *c = &l->corpse[l->nextCorpse];
            l->nextCorpse = (l->nextCorpse + 1) % BC_LIFE_CORPSES;
            c->on = 1;
            c->model = b->model;
            c->x = b->x;
            c->z = b->z;
            c->yaw = b->yaw;
            if (l->fell < 8) { l->fellX[l->fell] = b->x; l->fellZ[l->fell] = b->z; l->fell++; }
        }
        if (!u->alive || u->you || u->state == BC_ST_ARRIVING || !site->tile[u->room].built) { b->on = 0; b->fighting = 0; continue; }
        b->model = (uint8_t)bc_unit_model(u);
        move_body(b, site, s, player, playerAlive, seen, u->room, i, bc_life_hostile_unit(s, i), 0, dt);
        b->phase += dt * b->speed * 3.6f;
    }
    for (i = 0; i < BC_SCPS; i++) {
        const bc_scp *c = &s->scp[i];
        bc_body *b = &l->scp[i];
        if (!bc_life_scp_loose(s, i) || !site->tile[c->room].built) { b->on = 0; continue; }
        if (!b->on && i == BC_S173 && site->tile[BC_R_CELL173].spot) { /* it steps out of its cell */
            b->x = site->tile[BC_R_CELL173].spotX;
            b->z = site->tile[BC_R_CELL173].spotZ;
            b->yaw = site->tile[BC_R_CELL173].spotYaw;
            b->on = 1;
        }
        b->model = (uint8_t)scp_model(i);
        move_body(b, site, s, player, playerAlive, seen, c->room, BC_MAX_UNITS + i, !c->down,
                  c->down > 0 || (i == BC_S173 && l->frozen173), dt);
        if (i != BC_S173) b->phase += dt * b->speed * 3.6f;
    }
}

/* ------------------------------------------------------------------ drawing */
typedef struct {
    float dist;
    int model, lying;
    float x, z, yaw, walk, idle, reach, flash;
} cand_t;

/* ------------------------------------------------------------------ small effect meshes */
static bc_vertex fxVerts[2 * 6 + 8 * 3];
static bc_batch fxFlash = {22, 0, 4}, fxPool = {21, 12, 8}; /* light (bright), red */
static int fxReady;

static void fx_vertex(bc_vertex *v, float x, float y, float z, int u, int vv, int light) {
    v->x = (int16_t)(x * BC_POS_ONE); v->y = (int16_t)(y * BC_POS_ONE); v->z = (int16_t)(z * BC_POS_ONE);
    v->u = (int16_t)u; v->v = (int16_t)vv;
    v->nx = 0; v->ny = 127; v->nz = 0;
    v->light = (uint8_t)light;
}

static void fx_build(void) {
    int i, k = 0;
    const float r = .16f;
    /* muzzle flash: two crossed quads round the local z axis (the barrel) */
    for (i = 0; i < 2; i++) {
        float ax = i ? 0 : r, ay = i ? r : 0;
        bc_vertex q[4];
        fx_vertex(&q[0], -ax, -ay, -.05f, 0, 0, 127);
        fx_vertex(&q[1], ax, ay, -.05f, 512, 0, 127);
        fx_vertex(&q[2], ax, ay, .3f, 512, 512, 127);
        fx_vertex(&q[3], -ax, -ay, .3f, 0, 512, 127);
        fxVerts[k++] = q[0]; fxVerts[k++] = q[1]; fxVerts[k++] = q[2];
        fxVerts[k++] = q[0]; fxVerts[k++] = q[2]; fxVerts[k++] = q[3];
    }
    /* blood: an uneven eight-sided pool on the floor */
    for (i = 0; i < 8; i++) {
        float a0 = i * 6.2831853f / 8, a1 = (i + 1) * 6.2831853f / 8;
        float r0 = .55f + .18f * sinf(i * 2.3f), r1 = .55f + .18f * sinf((i + 1) * 2.3f);
        fx_vertex(&fxVerts[k++], 0, 0, 0, 0, 0, 34);
        fx_vertex(&fxVerts[k++], cosf(a0) * r0, 0, sinf(a0) * r0, 256, 0, 30);
        fx_vertex(&fxVerts[k++], cosf(a1) * r1, 0, sinf(a1) * r1, 256, 256, 30);
    }
    fxReady = 1;
}

static void mat_mul(bc_mat34 *o, const bc_mat34 *a, const bc_mat34 *b) {
    int r, c;
    for (r = 0; r < 3; r++) {
        for (c = 0; c < 4; c++)
            o->m[r][c] = a->m[r][0] * b->m[0][c] + a->m[r][1] * b->m[1][c] + a->m[r][2] * b->m[2][c] + (c == 3 ? a->m[r][3] : 0);
    }
}

/* An unlit effect: `batch` of the effect mesh, placed by `place` (metres). */
static int add_fx(bc_draw *out, int n, int max, const bc_batch *batch, const bc_mat34 *place) {
    bc_draw *d;
    int r, c;
    if (n >= max) return n;
    if (!fxReady) fx_build();
    d = &out[n];
    memset(d, 0, sizeof *d);
    d->vertices = fxVerts;
    d->batches = batch;
    d->batchCount = 1;
    d->triangles = batch->count;
    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) d->model.m[r][c] = place->m[r][c] / BC_POS_ONE;
        d->model.m[r][3] = place->m[r][3];
    }
    return n + 1;
}

int bc_life_flash(bc_draw *out, int n, int max, const bc_mat34 *place, int front) {
    int m = add_fx(out, n, max, &fxFlash, place);
    if (m > n) out[n].front = front;
    return m;
}

static int add_actor(const cand_t *c, const bc_walker *w, const bc_site *site, bc_draw *out, int n, int max) {
    bc_actor a;
    bc_mat34 parts[16], place;
    const bc_mesh *meshes[16];
    float L[3], len, base, k = 1.f / BC_POS_ONE, sy = sinf(c->yaw), cy = cosf(c->yaw);
    int count, i, r, col, room = bc_site_room_at(site, c->x, c->z);
    memset(&a, 0, sizeof a);
    a.model = c->model;
    if (!c->lying) { a.x = c->x; a.z = c->z; a.yaw = c->yaw; }
    a.walk = c->walk;
    a.idle = c->idle;
    a.reach = c->reach;
    count = bc_actor_parts(&a, parts, meshes);
    if (n + count + 2 > max) return n;
    if (c->lying) { /* on its back: T(x, .14, z) RotY(yaw) RotX(-90 degrees) */
        bc_mat34 lie, tmp;
        lie.m[0][0] = cy; lie.m[0][1] = -sy; lie.m[0][2] = 0;  lie.m[0][3] = c->x;
        lie.m[1][0] = 0;  lie.m[1][1] = 0;   lie.m[1][2] = 1;  lie.m[1][3] = .14f;
        lie.m[2][0] = -sy; lie.m[2][1] = -cy; lie.m[2][2] = 0; lie.m[2][3] = c->z;
        for (i = 0; i < count; i++) { tmp = parts[i]; mat_mul(&parts[i], &lie, &tmp); }
        /* blood under it */
        memset(&place, 0, sizeof place);
        place.m[0][0] = place.m[1][1] = place.m[2][2] = 1;
        place.m[0][3] = c->x - sy * .5f; place.m[1][3] = .012f; place.m[2][3] = c->z - cy * .5f;
        n = add_fx(out, n, max, &fxPool, &place);
    }
    /* light from the viewer's side and above, dimmer away from the room's lamp */
    L[0] = -sinf(w->yaw) * .55f + .25f;
    L[1] = .8f;
    L[2] = cosf(w->yaw) * .55f + .1f;
    len = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
    for (i = 0; i < 3; i++) L[i] /= len;
    base = 30;
    if (room >= 0) {
        float ox = c->x - site->tile[room].cx, oz = c->z - site->tile[room].cz;
        base = 24 + 24 / (1 + .06f * (ox * ox + oz * oz));
    }
    for (i = 0; i < count; i++) {
        bc_draw *d = &out[n++];
        memset(d, 0, sizeof *d);
        d->vertices = meshes[i]->vertices;
        d->batches = meshes[i]->batches;
        d->batchCount = meshes[i]->batchCount;
        d->triangles = meshes[i]->triangles;
        for (r = 0; r < 3; r++) {
            for (col = 0; col < 3; col++) d->model.m[r][col] = parts[i].m[r][col] * k;
            d->model.m[r][3] = parts[i].m[r][3];
        }
        for (col = 0; col < 3; col++) d->l[col] = parts[i].m[0][col] * L[0] + parts[i].m[1][col] * L[1] + parts[i].m[2][col] * L[2];
        d->lit = 1;
        d->base = base;
        d->gain = 60;
    }
    /* muzzle flash, out in front at chest height */
    if (c->flash > 0) {
        memset(&place, 0, sizeof place);
        place.m[0][0] = cy; place.m[0][2] = sy; place.m[0][3] = c->x + sy * .62f + cy * .12f;
        place.m[1][1] = 1; place.m[1][3] = 1.28f;
        place.m[2][0] = -sy; place.m[2][2] = cy; place.m[2][3] = c->z + cy * .62f - sy * .12f;
        n = add_fx(out, n, max, &fxFlash, &place);
    }
    return n;
}

/* Keep the nearest `cap` candidates, sorted by distance. */
static void consider(cand_t *list, int *count, int cap, const bc_walker *w, const uint8_t *seen, const bc_site *site,
                     float tanHalfX, const cand_t *c) {
    float dx = c->x - w->x, dz = c->z - w->z, dist = sqrtf(dx * dx + dz * dz);
    int room = bc_site_room_at(site, c->x, c->z), i;
    if (room < 0 || !seen[room] || dist > BC_FOG_FAR + 1 || !bc_in_view(w, c->x, c->z, 1.2f, tanHalfX)) return;
    for (i = *count; i > 0 && list[i - 1].dist > dist; i--)
        if (i < cap) list[i] = list[i - 1];
    if (i >= cap) return;
    list[i] = *c;
    list[i].dist = dist;
    if (*count < cap) (*count)++;
}

int bc_life_view(const bc_life *l, const bc_site *site, const bc_state *s, const bc_walker *w, const uint8_t *seen,
                 float tanHalfX, bc_draw *out, int n, int max, int maxBodies) {
    cand_t list[24], c;
    int count = 0, i, cap = maxBodies < 24 ? maxBodies : 24;
    for (i = 0; i < BC_MAX_UNITS + BC_SCPS; i++) {
        const bc_body *b = i < BC_MAX_UNITS ? &l->unit[i] : &l->scp[i - BC_MAX_UNITS];
        float amp = b->speed > 1.6f ? 1 : b->speed / 1.6f;
        if (!b->on) continue;
        memset(&c, 0, sizeof c);
        c.model = b->model; c.x = b->x; c.z = b->z; c.yaw = b->yaw;
        c.walk = sinf(b->phase) * amp * .75f;
        c.idle = sinf(l->time * 1.7f + i);
        c.reach = b->fighting ? -1.35f : 0;
        c.flash = b->flash;
        c.lying = i >= BC_MAX_UNITS && s->scp[i - BC_MAX_UNITS].down > 0;
        if (c.lying) c.walk = c.idle = 0;
        consider(list, &count, cap, w, seen, site, tanHalfX, &c);
    }
    for (i = 0; i < BC_LIFE_CORPSES; i++) {
        const bc_corpse *k = &l->corpse[i];
        if (!k->on) continue;
        memset(&c, 0, sizeof c);
        c.model = k->model; c.x = k->x; c.z = k->z; c.yaw = k->yaw; c.lying = 1;
        consider(list, &count, cap, w, seen, site, tanHalfX, &c);
    }
    /* SCPs in their cells while contained (or under test): 173, 049, 939, 035's mask */
    for (i = 0; i < BC_SCPS; i++) {
        const bc_tile *t = &site->tile[BC_SCP[i].cell];
        if (s->scp[i].state == BC_BREACHED || s->scp[i].state == BC_MISSING || !t->built || !t->spot) continue;
        memset(&c, 0, sizeof c);
        c.model = t->spotModel; c.x = t->spotX; c.z = t->spotZ; c.yaw = t->spotYaw;
        c.idle = i == BC_S173 ? 0 : sinf(l->time * .9f + i);
        consider(list, &count, cap, w, seen, site, tanHalfX, &c);
    }
    for (i = 0; i < count; i++) n = add_actor(&list[i], w, site, out, n, max);
    return n;
}
