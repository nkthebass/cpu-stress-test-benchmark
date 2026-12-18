/* Black Circuit 3D - the living site. See bc_life.h. */
#include <math.h>
#include <string.h>
#include "bc_life.h"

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

static int unit_model(const bc_unit *u) {
    switch (u->type) {
    case BC_U_RESEARCHER: return BC_MODEL_RESEARCHER;
    case BC_U_GUARD: return BC_MODEL_GUARD;
    case BC_U_MTF: return BC_MODEL_MTF;
    case BC_U_CI: return BC_MODEL_CI;
    case BC_U_INSTANCE: return u->goal == 35 ? BC_MODEL_HOST : BC_MODEL_INSTANCE;
    default: return BC_MODEL_PERSON;
    }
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
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        bc_body *b = &l->unit[i];
        if (!u->alive || u->you || u->state == BC_ST_ARRIVING || !site->tile[u->room].built) { b->on = 0; continue; }
        b->model = (uint8_t)unit_model(u);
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
typedef struct { float dist; int model; float x, z, yaw, walk, idle; } cand_t;

static int add_actor(const cand_t *c, const bc_walker *w, const bc_site *site, bc_draw *out, int n, int max) {
    bc_actor a;
    bc_mat34 parts[16];
    const bc_mesh *meshes[16];
    float L[3], len, base, k = 1.f / BC_POS_ONE;
    int count, i, r, col, room = bc_site_room_at(site, c->x, c->z);
    memset(&a, 0, sizeof a);
    a.model = c->model;
    a.x = c->x; a.z = c->z; a.yaw = c->yaw;
    a.walk = c->walk;
    a.idle = c->idle;
    count = bc_actor_parts(&a, parts, meshes);
    if (n + count > max) return n;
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
        c.model = b->model; c.x = b->x; c.z = b->z; c.yaw = b->yaw;
        c.walk = sinf(b->phase) * amp * .75f;
        c.idle = sinf(l->time * 1.7f + i);
        consider(list, &count, cap, w, seen, site, tanHalfX, &c);
    }
    /* SCP-173 in its cell while contained (or under test) */
    if (s->scp[BC_S173].state != BC_BREACHED && s->scp[BC_S173].state != BC_MISSING && site->tile[BC_R_CELL173].spot) {
        const bc_tile *t = &site->tile[BC_R_CELL173];
        c.model = BC_MODEL_SCP173; c.x = t->spotX; c.z = t->spotZ; c.yaw = t->spotYaw; c.walk = 0; c.idle = 0;
        consider(list, &count, cap, w, seen, site, tanHalfX, &c);
    }
    for (i = 0; i < count; i++) n = add_actor(&list[i], w, site, out, n, max);
    return n;
}
