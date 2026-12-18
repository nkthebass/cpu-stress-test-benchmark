#include <math.h>
#include "bc_render.h"
#include "bc_scene.h"

static int16_t clamp16(float v) {
    v = v * 1024.f;
    v += v < 0 ? -.5f : .5f;
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

static void add_mesh(bc_feed *f, const bc_mesh *m, const bc_mat34 *xf, float flash) {
    const bc_camera *cam = &f->camera;
    int b, t, k;
    for (b = 0; b < m->batchCount; b++) {
        const bc_batch *batch = &m->batches[b];
        int first = f->vertexCount;
        float emissive = BC_SURFACE[batch->surface].emissive;
        if (f->batchCount >= f->maxBatches) return;
        for (t = 0; t < batch->count; t++) {
            const bc_vertex *v = &m->vertices[batch->first + t * 3];
            float w[3][3], e1[3], e2[3], cr[3], toEye[3], n[3], mid[3], len, light;
            if (f->vertexCount + 3 > f->maxVertices) break;
            for (k = 0; k < 3; k++) {
                float p[3] = {v[k].x / 1024.f, v[k].y / 1024.f, v[k].z / 1024.f};
                bc_apply(xf, p, w[k]);
            }
            for (k = 0; k < 3; k++) { e1[k] = w[1][k] - w[0][k]; e2[k] = w[2][k] - w[0][k]; toEye[k] = cam->eye[k] - w[0][k]; }
            cr[0] = e1[1] * e2[2] - e1[2] * e2[1];
            cr[1] = e1[2] * e2[0] - e1[0] * e2[2];
            cr[2] = e1[0] * e2[1] - e1[1] * e2[0];
            len = sqrtf(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]);
            if (len < 1e-6f || cr[0] * toEye[0] + cr[1] * toEye[1] + cr[2] * toEye[2] <= 0) continue;
            for (k = 0; k < 3; k++) { n[k] = cr[k] / len; mid[k] = (w[0][k] + w[1][k] + w[2][k]) / 3; }
            light = bc_face_light(f->scene, n, mid, emissive, flash);
            for (k = 0; k < 3; k++) {
                bc_vertex *o = &f->vertices[f->vertexCount++];
                float o3[3] = {w[k][0] - cam->eye[0], w[k][1] - cam->eye[1], w[k][2] - cam->eye[2]};
                float depth = o3[0] * cam->forward[0] + o3[1] * cam->forward[1] + o3[2] * cam->forward[2];
                float l = light - 2.02f * (depth > .25f ? depth : .25f);
                o->x = clamp16(w[k][0]); o->y = clamp16(w[k][1]); o->z = clamp16(w[k][2]);
                o->u = v[k].u; o->v = v[k].v;
                o->nx = o->ny = o->nz = 0;
                o->light = (uint8_t)(l < 9 ? 9 : l > 127 ? 127 : l);
            }
        }
        if (f->vertexCount > first) {
            bc_batch *out = &f->batches[f->batchCount++];
            out->surface = batch->surface;
            out->first = (uint16_t)first;
            out->count = (uint16_t)((f->vertexCount - first) / 3);
        }
    }
}

void bc_feed_build(bc_feed *f, const bc_app *app, float aspect) {
    const bc_state *s = &app->game;
    bc_actor actors[BC_MAX_ACTORS];
    bc_mat34 m[8];
    const bc_mesh *meshes[8];
    float flash = 0;
    int n, i, p, parts;
    f->view = bc_app_top_view(app);
    f->staticCount = 0;
    f->vertexCount = 0;
    f->batchCount = 0;
    f->scene = 0;
    if (f->view == -2) return;
    f->scene = f->view == -1 ? &BC_BOOTH_SCENE : &BC_SCENE[f->view];
    bc_camera_from(&f->camera, f->scene, f->view == -1 ? app->look : 0);
    /* the feed is focal x width pixels per unit; vertical half-extent is height / 2 */
    f->tanHalfY = .5f / (f->scene->focal * aspect);
    f->statics[f->staticCount++] = &f->scene->mesh;
    if (f->view == -1) {
        if (s->doors[BC_DOOR_BOOTH]) f->statics[f->staticCount++] = &BC_BOOTH_DOOR_SHUT;
        f->statics[f->staticCount++] = s->doors[BC_DOOR_VENT] ? &BC_BOOTH_VENT_SHUT : &BC_BOOTH_VENT_GRILLE;
        n = bc_booth_actors(s, app->frame, actors);
    } else {
        if (bc_room_door_shut(s, f->view)) f->statics[f->staticCount++] = &f->scene->shut;
        n = bc_scene_actors(s, f->view, app->frame, bc_app_fraction(app), actors);
        if (f->view == BC_JUNCTION && s->tick < s->flashUntil) flash = 1 - bc_app_fraction(app) * .64f;
    }
    for (i = 0; i < n; i++) {
        if (actors[i].pool == 1) {
            bc_pose(&m[0], actors[i].x, 0, actors[i].z, 0, 0, 0, 0, 0);
            add_mesh(f, &BC_TAR_POOL, &m[0], 0);
        }
        parts = bc_actor_parts(&actors[i], m, meshes);
        for (p = 0; p < parts; p++) add_mesh(f, meshes[p], &m[p], flash);
    }
}
