/* Actor placement for a CCTV view. See bc_scene.h. */
#include "bc_scene.h"

#include <math.h>

typedef struct {
    bc_actor *out;
    int n;
} actor_list;

static bc_actor *add(actor_list *l, int model, float x, float z, float yaw) {
    bc_actor *a;
    if (l->n >= BC_MAX_ACTORS) return 0;
    a = &l->out[l->n++];
    a->model = model;
    a->x = x;
    a->y = 0;
    a->z = z;
    a->yaw = yaw;
    a->walk = a->idle = a->reach = 0;
    a->pool = 0;
    return a;
}

static float face(float x, float z, const float *target) { return atan2f(target[0] - x, target[1] - z); }

static int model_for(const bc_unit *u) {
    switch (u->type) {
    case BC_U_DCLASS: return BC_MODEL_PERSON;
    case BC_U_RESEARCHER: return BC_MODEL_RESEARCHER;
    /* Security Department wears the white suit and yellow-visor helmet; MTF wear dark tactical gear. */
    case BC_U_GUARD: return BC_MODEL_MTF;
    case BC_U_MTF: return BC_MODEL_GUARD;
    case BC_U_CI: return BC_MODEL_CI;
    default: return u->goal == 35 ? BC_MODEL_HOST : BC_MODEL_INSTANCE;
    }
}

/* Groups, most important first: 0 hostiles, 1 MTF, 2 guards, 3 researchers, 4 D-Class. */
static int group_of(const bc_unit *u) {
    if (u->state == BC_ST_HOSTILE || u->type == BC_U_CI || u->type == BC_U_INSTANCE) return 0;
    if (u->type == BC_U_MTF) return 1;
    if (u->type == BC_U_GUARD) return 2;
    if (u->type == BC_U_RESEARCHER) return 3;
    return 4;
}

int bc_scene_actors(const bc_state *s, int room, const uint8_t *prevRoom, int frame, float fraction, bc_actor *out) {
    const bc_scene *scene = &BC_SCENE[BC_ROOM[room].visual];
    const float *spot = scene->marks[0], *track = scene->marks[1], *station = scene->marks[2], *far = scene->marks[3];
    actor_list l = {out, 0};
    float threat[2] = {0, 0};
    int hasThreat = 0, scp, group, i;

    /* SCPs: breached ones where they are, contained ones in their own cell */
    for (scp = 0; scp < BC_SCPS; scp++) {
        const bc_scp *c = &s->scp[scp];
        int model = scp == BC_S173 ? BC_MODEL_SCP173 : scp == BC_S049 ? BC_MODEL_DOCTOR : scp == BC_S106 ? BC_MODEL_OLD :
                    scp == BC_S939 ? BC_MODEL_HOUND : -1;
        bc_actor *a;
        if (model < 0 || c->room != room || c->state == BC_MISSING) continue;
        if (c->state == BC_CONTAINED && scp == BC_S106) continue; /* sealed inside the chamber cylinder: only seen once loose */
        a = add(&l, model, spot[0] + (l.n ? .9f : 0), spot[1] - (l.n ? .6f : 0), -.2f);
        if (!a) break;
        if (c->state == BC_BREACHED) {
            hasThreat = 1;
            threat[0] = a->x;
            threat[1] = a->z;
        }
        if (model == BC_MODEL_DOCTOR) a->reach = -.35f, a->idle = sinf(frame * .2f);
        if (model == BC_MODEL_HOUND) a->yaw = -.6f + sinf(frame * .05f) * .3f;
        if (model == BC_MODEL_OLD) { a->reach = -.6f; a->pool = 1; }
    }
    for (i = 0; i < BC_MAX_UNITS && !hasThreat; i++) {
        const bc_unit *u = &s->unit[i];
        if (u->alive && u->room == room && u->state != BC_ST_ARRIVING && group_of(u) == 0) {
            hasThreat = 1;
            threat[0] = far[0];
            threat[1] = far[1];
        }
    }

    for (group = 0; group < 5; group++) {
        const float *base = group == 0 ? far : group <= 2 ? station : track;
        float dz = group == 3 ? 1.0f : group == 2 ? .8f : 0;
        int k = 0;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            bc_actor *a;
            float x, z, yaw;
            int walking;
            if (!u->alive || u->room != room || u->state == BC_ST_ARRIVING || group_of(u) != group) continue;
            if (k >= 6) break;
            /* rows of three, staggered, spreading toward the middle of the room */
            x = base[0] * .6f + (float)(k % 3 - 1) * 1.0f + (k / 3 % 2) * .5f;
            z = base[1] + dz - (float)(k / 3) * 1.2f;
            if (x > 2.2f) x = 2.2f;
            if (x < -2.2f) x = -2.2f;
            walking = prevRoom && prevRoom[i] != room && fraction < .7f;
            if (walking) z += (1 - fraction / .7f) * 1.6f;
            if (group == 0) yaw = face(x, z, station);
            else if (hasThreat && (group == 1 || group == 2)) yaw = face(x, z, threat);
            else yaw = group == 4 ? .29f : -.2f;
            a = add(&l, model_for(u), x, z, yaw);
            if (!a) return l.n;
            a->idle = sinf(frame * .23f + i);
            if (walking) a->walk = sinf(fraction * 30 + i) * .55f;
            else if (u->state == BC_ST_MOVING) a->walk = sinf(frame * .9f + i) * .3f;
            if (hasThreat && (group == 1 || group == 2) && !walking) a->reach = -1.2f;
            if (group == 0 && u->type == BC_U_INSTANCE) { a->walk = sinf(frame * .4f + i) * .35f; a->reach = -1.1f; }
            if (group == 0 && u->type == BC_U_CI) a->reach = -1.2f;
            if (group == 0 && u->type == BC_U_DCLASS) a->reach = -.8f, a->walk = sinf(frame * .6f + i) * .4f; /* rioting */
            k++;
        }
    }
    return l.n;
}

int bc_room_door_shut(const bc_state *s, int room) {
    if (BC_ROOM[room].kind == BC_K_CHECK) return s->locked[room];
    if (BC_ROOM[room].kind == BC_K_CELL) return BC_SHUT_ROOM[BC_ROOM[room].visual];
    return 0;
}
