#include "bc_scene.h"

#include <math.h>

static void put(bc_actor *a, int model, float x, float z, float yaw, float walk, float idle, float reach) {
    a->model = model;
    a->x = x;
    a->y = 0;
    a->z = z;
    a->yaw = yaw;
    a->walk = walk;
    a->idle = idle;
    a->reach = reach;
    a->pool = 0;
}

int bc_scene_actors(const bc_state *s, int room, int frame, float fraction, bc_actor *out) {
    const bc_scene *scene = &BC_SCENE[room];
    const float *mark = scene->marks[0], *track = scene->marks[1], *station = scene->marks[2], *extra = scene->marks[3];
    int n = 0, i, slot = 0, people[BC_MAX_PEOPLE], count;
    if (s->scp[BC_SCP173].room == room) put(&out[n++], BC_MODEL_SCP173, mark[0], mark[1], -.22f, 0, 0, 0);
    count = bc_people_at(s, room, people);
    for (i = 0; i < count && n < BC_MAX_ACTORS; i++) {
        const bc_person *p = &s->people[people[i]];
        int arrival = p->next - (p->stage == 2 ? 5 : 4);
        float age = s->tick + fraction - arrival;
        int waiting = p->stage == 2 && s->doors[BC_DOOR_EXIT] && s->tick >= p->next;
        int walking = !waiting && age < 1.25f && age >= 0;
        float travel = walking ? fmaxf(0, 1 - age / 1.25f) : 0;
        put(&out[n++], BC_MODEL_PERSON, track[0] - i * .42f + travel * .78f, track[1] - i * .48f - travel * 1.25f,
            walking ? -.48f : .29f, walking ? sinf(age * 19) * .58f : 0, sinf(frame * .27f + i), 0);
    }
#define PLACE(model, yaw, walk, reach)                                                                       \
    do {                                                                                                     \
        if (n < BC_MAX_ACTORS) {                                                                             \
            put(&out[n], model, extra[0] + slot * .9f, extra[1] + slot * .5f, yaw, walk, sinf(frame * .2f + slot), \
                reach);                                                                                      \
            n++;                                                                                             \
        }                                                                                                    \
        slot++;                                                                                              \
    } while (0)
    if (bc_has(s, BC_SCP049) && s->scp[BC_SCP049].room == room) PLACE(BC_MODEL_DOCTOR, -.15f, 0, -.35f);
    if (bc_has(s, BC_SCP939) && s->scp[BC_SCP939].room == room)
        PLACE(BC_MODEL_HOUND, -.6f + sinf(frame * .05f) * .2f, 0, 0);
    if (bc_has(s, BC_SCP106) && s->stage106 && s->stage106 < 3 && s->scp[BC_SCP106].room == room) {
        PLACE(BC_MODEL_OLD, .1f, 0, -.6f);
        if (n) out[n - 1].pool = 1;
    }
    for (i = 0; i < BC_MAX_PEOPLE; i++)
        if (s->instance[i].alive && s->instance[i].room == room) PLACE(BC_MODEL_INSTANCE, .4f, sinf(frame * .4f + i) * .35f, -1.1f);
#undef PLACE
    if (bc_guard_at(s, room)) {
        for (i = 0; i < 2 && n < BC_MAX_ACTORS; i++) {
            float age = s->tick + fraction - s->guard.arrive;
            int walking = age < .81f;
            float travel = walking ? fmaxf(0, 1 - age / .81f) : 0;
            int threat = s->scp[BC_SCP173].room == room || (bc_has(s, BC_SCP049) && s->scp[BC_SCP049].room == room);
            put(&out[n++], BC_MODEL_GUARD, station[0] + i * .59f + travel * .42f, station[1] + i * .53f - travel * .75f,
                threat ? -1.34f : -.42f, walking ? sinf(age * 19) * .45f : 0, sinf(frame * .23f + i), threat ? -1.2f : 0);
        }
    }
    return n;
}

int bc_booth_actors(const bc_state *s, int frame, bc_actor *out) {
    int n = 0;
    if (!s->doors[BC_DOOR_BOOTH] && bc_has(s, BC_SCP049) && s->scp[BC_SCP049].room == BC_BOOTH)
        put(&out[n++], BC_MODEL_DOCTOR, 3.95f, BC_BOOTH_DOOR_POS[2] - .3f, -1.57f, 0, sinf(frame * .2f), -.5f);
    if (!s->doors[BC_DOOR_VENT] && bc_has(s, BC_SCP939) && s->scp[BC_SCP939].room == BC_BOOTH) {
        put(&out[n], BC_MODEL_HOUND, -5.25f, BC_BOOTH_VENT_POS[2], 1.57f, 0, 0, 0);
        out[n].y = BC_BOOTH_VENT_POS[1] - .95f;
        out[n].pool = 2; /* body only */
        n++;
    }
    return n;
}

int bc_room_door_shut(const bc_state *s, int room) {
    if (room == BC_WEST_HALL) return s->doors[BC_DOOR_WEST];
    if (room == BC_JUNCTION) return s->doors[BC_DOOR_EXIT];
    if (room == BC_EAST_HALL) return s->doors[BC_DOOR_BOOTH];
    return BC_SHUT_ROOM[room];
}
