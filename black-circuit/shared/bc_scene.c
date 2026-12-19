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

int bc_unit_model(const bc_unit *u) {
    switch (u->type) {
    case BC_U_DCLASS: return BC_MODEL_PERSON;
    case BC_U_RESEARCHER: return BC_MODEL_RESEARCHER;
    /* Security Department wears the white suit and yellow-visor helmet; MTF wear dark tactical gear. */
    case BC_U_GUARD: return BC_MODEL_MTF;
    case BC_U_MTF: return BC_MODEL_GUARD;
    case BC_U_SPECIALIST: return BC_MODEL_SPECIALIST;
    case BC_U_CI: return BC_MODEL_CI;
    default: return u->goal == 35 ? BC_MODEL_HOST : BC_MODEL_INSTANCE;
    }
}

int bc_test_in_room(const bc_state *s, int room, float fraction, float *progress, int *phase) {
    int i;
    for (i = 0; i < BC_SCHEDULE; i++) {
        const bc_sched *t = &s->sched[i];
        if (t->state == BC_SCH_RUNNING && t->room == room) {
            int ticks = BC_TEST[t->test].ticks;
            float p = ((float)(ticks - t->timer) + fraction) / (float)ticks;
            if (p < 0) p = 0;
            if (p > 1) p = 1;
            if (progress) *progress = p;
            if (phase) *phase = p < .2f ? 0 : p < .45f ? 1 : p < .8f ? 2 : 3;
            return i;
        }
    }
    return -1;
}

const char *bc_test_phase_name(const bc_state *s, int slot, int phase) {
    static const char *const names[4][4] = {
        {"BRIEFING WORK CREW", "CREW ENTERING", "WORK UNDER WATCH", "CREW WITHDRAWING"},
        {"OPENING CHAMBER", "INSPECTION", "INSPECTION", "LOGGING FINDINGS"},
        {"BRIEFING SUBJECTS", "SUBJECT APPROACHES", "EXPOSURE / OBSERVATION", "RECOVERING SUBJECT"},
        {"SETTING UP EQUIPMENT", "OPENING SESSION", "SESSION IN PROGRESS", "RECORDING RESULTS"},
    };
    const bc_test_info *t = &BC_TEST[s->sched[slot].test];
    int kind = t->maintenance ? (t->need[0] || t->need[BC_U_SPECIALIST] ? 0 : 1) : (t->need[0] ? 2 : 3);
    return names[kind][phase & 3];
}

static float clampx(float x) { return x > 2.2f ? 2.2f : x < -2.2f ? -2.2f : x; }
static float smooth(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

/* Participants act out a running test: researchers observe with clipboards, guards cover the
   anomaly, D-Class (or the lead specialist or researcher) approach it, do the test and withdraw.
   On an upkeep job the D-Class and containment specialists are the work crew. */
static void stage_test(const bc_state *s, int room, int slot, float p, int phase, int frame, const float *S,
                       actor_list *l, uint8_t *placed) {
    const bc_test_info *info = &BC_TEST[s->sched[slot].test];
    int i, nR = 0, nG = 0, nD = 0, nW = 0, crew = 0, kD = 0, kR = 0, lead = -1, eyesOn = info->scp == BC_S173;
    float in = phase == 0 ? 0 : phase == 1 ? smooth((p - .2f) / .25f) : phase == 2 ? 1 : 1 - smooth((p - .8f) / .2f);
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        if (u->alive && u->task == slot && u->room == room && u->state == BC_ST_TASK) {
            if (u->type == BC_U_DCLASS) { if (lead < 0 || s->unit[lead].type != BC_U_DCLASS) lead = i; nD++; }
            else if (u->type == BC_U_SPECIALIST) { if (lead < 0 || s->unit[lead].type == BC_U_RESEARCHER) lead = i; nW++; }
            else if (u->type == BC_U_RESEARCHER && !info->need[0] && lead < 0) lead = i;
        }
    }
    nW += nD;
    crew = info->maintenance && nW > 1;
    for (i = 0; i < BC_MAX_UNITS; i++) {
        const bc_unit *u = &s->unit[i];
        bc_actor *a;
        float x, z, wx, wz, tx, tz, t;
        if (!u->alive || u->task != slot || u->room != room || u->state != BC_ST_TASK) continue;
        if (u->type == BC_U_GUARD || u->type == BC_U_MTF) { /* covering the anomaly from both flanks */
            int side = nG % 2 ? 1 : -1, row = nG / 2;
            x = clampx(S[0] + side * (1.45f + .5f * row));
            z = S[1] + .45f + .45f * row;
            a = add(l, u->type == BC_U_GUARD ? BC_MODEL_MTF : BC_MODEL_GUARD, x, z, face(x, z, S));
            if (!a) return;
            a->reach = -1.2f;
            a->idle = sinf(frame * .15f + i) * .3f;
            nG++;
        } else if (i == lead || ((u->type == BC_U_DCLASS || u->type == BC_U_SPECIALIST) && crew)) { /* the subject (or a work crew member) */
            int k = u->type == BC_U_DCLASS || u->type == BC_U_SPECIALIST ? kD++ : 0;
            float ang = crew ? 3.14159f * (.2f + .6f * (float)k / (float)(nW > 1 ? nW - 1 : 1)) : .6f;
            wx = S[0] + 1.5f + .5f * k;
            wz = S[1] + 1.35f;
            tx = S[0] + .85f * cosf(ang);
            tz = S[1] - .85f * sinf(ang) + (crew ? 0 : 1.1f);
            if (!crew) tz = S[1] + .6f;
            t = in;
            x = clampx(wx + (tx - wx) * t);
            z = wz + (tz - wz) * t;
            a = add(l, bc_unit_model(u), x, z, face(x, z, S));
            if (!a) return;
            if (phase == 1 || phase == 3) a->walk = sinf(frame * .9f + i) * .5f;
            else if (phase == 2 && !eyesOn) a->reach = -.95f + .35f * sinf(frame * .7f + i); /* handling, cleaning, feeding */
            else a->idle = sinf(frame * .2f + i) * .2f;
        } else if (u->type == BC_U_RESEARCHER) { /* observers with clipboards */
            x = clampx(S[0] + .95f + .6f * kR);
            z = S[1] - 1.05f - .25f * (kR % 2);
            a = add(l, BC_MODEL_RESEARCHER, x, z, face(x, z, S));
            if (!a) return;
            a->reach = -.55f + (phase >= 2 ? .15f * sinf(frame * .8f + i) : 0); /* taking notes */
            kR++;
            nR++;
        } else { /* D-Class waiting their turn */
            x = clampx(S[0] + 1.6f + .55f * kD);
            z = S[1] + 1.5f + .25f * (kD % 2);
            kD++;
            a = add(l, bc_unit_model(u), x, z, face(x, z, S));
            if (!a) return;
            a->idle = sinf(frame * .25f + i) * .4f;
        }
        placed[i] = 1;
    }
    (void)nR;
}

/* Groups, most important first: 0 hostiles, 1 MTF, 2 guards, 3 researchers and specialists, 4 D-Class. */
static int group_of(const bc_unit *u) {
    if (u->state == BC_ST_HOSTILE || u->type == BC_U_CI || u->type == BC_U_INSTANCE) return 0;
    if (u->type == BC_U_MTF) return 1;
    if (u->type == BC_U_GUARD) return 2;
    if (u->type == BC_U_RESEARCHER || u->type == BC_U_SPECIALIST) return 3;
    return 4;
}

int bc_scene_actors(const bc_state *s, int room, const uint8_t *prevRoom, int frame, float fraction, bc_actor *out) {
    const bc_scene *scene = &BC_SCENE[BC_ROOM[room].visual];
    const float *spot = scene->marks[0], *track = scene->marks[1], *station = scene->marks[2], *far = scene->marks[3];
    actor_list l = {out, 0};
    float threat[2] = {0, 0}, progress;
    int hasThreat = 0, scp, group, i, phase, slot;
    uint8_t placed[BC_MAX_UNITS] = {0};

    /* SCPs: breached ones where they are, contained ones in their own cell */
    for (scp = 0; scp < BC_SCPS; scp++) {
        const bc_scp *c = &s->scp[scp];
        int model = scp == BC_S173 ? BC_MODEL_SCP173 : scp == BC_S049 ? BC_MODEL_DOCTOR : scp == BC_S106 ? BC_MODEL_OLD :
                    scp == BC_S939 ? BC_MODEL_HOUND : scp == BC_S914 ? BC_MODEL_SCP914 : -1;
        int prop = bc_scp_prop(scp);
        bc_actor *a;
        /* the objects that stay put: 914's machine, 106's vessel, the 008 sample, 079's computer, 012's score, 035's mask */
        if (prop >= 0 && room == BC_SCP[scp].cell && c->state != BC_MISSING && !(scp == BC_S035 && c->state == BC_BREACHED)) {
            if (scp == BC_S914) add(&l, prop, 0, -.8f, 0); /* the machine fills the back of its chamber, panel toward the camera */
            else add(&l, prop, spot[0] - .2f, spot[1] - .9f, 0);
        }
        if (model < 0 || c->room != room || c->state == BC_MISSING || scp == BC_S914) continue;
        if (c->state != BC_BREACHED && scp == BC_S106) continue; /* sealed in its vessel: only seen once loose */
        a = add(&l, model, spot[0] + (l.n ? .9f : 0), spot[1] - (l.n ? .6f : 0), -.2f);
        if (!a) break;
        if (c->state == BC_BREACHED && c->down) { a->y = -.25f; a->reach = 0; continue; } /* knocked out, slumped */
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

    slot = hasThreat ? -1 : bc_test_in_room(s, room, fraction, &progress, &phase);
    if (slot >= 0) stage_test(s, room, slot, progress, phase, frame, spot, &l, placed);

    for (group = 0; group < 5; group++) {
        const float *base = group == 0 ? far : group <= 2 ? station : track;
        float dz = group == 3 ? 1.0f : group == 2 ? .8f : 0;
        int k = 0;
        for (i = 0; i < BC_MAX_UNITS; i++) {
            const bc_unit *u = &s->unit[i];
            bc_actor *a;
            float x, z, yaw;
            int walking;
            if (!u->alive || u->room != room || u->state == BC_ST_ARRIVING || group_of(u) != group || placed[i]) continue;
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
            a = add(&l, bc_unit_model(u), x, z, yaw);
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
