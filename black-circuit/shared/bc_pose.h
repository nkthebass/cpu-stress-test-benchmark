/* Camera and actor pose math shared by the 3DS, DS and host renderers.
 * Matches cameraView(), pose() and drawActor() in the HTML build. */
#ifndef BC_POSE_H
#define BC_POSE_H

#include <math.h>
#include "bc_assets.h"
#include "bc_scene.h"

typedef struct { float m[3][4]; } bc_mat34; /* rows: x, y, z; column 3 is translation */

typedef struct {
    float eye[3], right[3], up[3], forward[3];
} bc_camera;

static inline void bc_camera_from(bc_camera *c, const bc_scene *scene, float angle) {
    float yaw = scene->yaw + angle, pitch = scene->pitch;
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    c->eye[0] = scene->eye[0]; c->eye[1] = scene->eye[1]; c->eye[2] = scene->eye[2];
    c->right[0] = cy; c->right[1] = 0; c->right[2] = sy;
    c->up[0] = -sy * sp; c->up[1] = cp; c->up[2] = cy * sp;
    c->forward[0] = sy * cp; c->forward[1] = sp; c->forward[2] = -cy * cp;
}

/* T(x,y,z) * RotY(yaw) * T(px,py,pz) * RotX(joint) */
static inline void bc_pose(bc_mat34 *o, float x, float y, float z, float yaw, float joint, float px, float py, float pz) {
    float sy = sinf(yaw), cy = cosf(yaw), sj = sinf(joint), cj = cosf(joint);
    /* local p -> (px + p.x, py + p.y*cj - p.z*sj, pz + p.y*sj + p.z*cj) -> rotate Y -> translate */
    o->m[0][0] = cy; o->m[0][1] = sy * sj;  o->m[0][2] = sy * cj;  o->m[0][3] = x + px * cy + pz * sy;
    o->m[1][0] = 0;  o->m[1][1] = cj;       o->m[1][2] = -sj;      o->m[1][3] = y + py;
    o->m[2][0] = -sy; o->m[2][1] = cy * sj; o->m[2][2] = cy * cj;  o->m[2][3] = z - px * sy + pz * cy;
}

static inline void bc_apply(const bc_mat34 *m, const float p[3], float out[3]) {
    int r;
    for (r = 0; r < 3; r++) out[r] = m->m[r][0] * p[0] + m->m[r][1] * p[1] + m->m[r][2] * p[2] + m->m[r][3];
}

static inline void bc_rotate(const bc_mat34 *m, const float p[3], float out[3]) {
    int r;
    for (r = 0; r < 3; r++) out[r] = m->m[r][0] * p[0] + m->m[r][1] * p[1] + m->m[r][2] * p[2];
}

/* Matrices for every part of an actor: [0] body, then legs, then arms. Returns the count. */
static inline int bc_actor_parts(const bc_actor *a, bc_mat34 *out, const bc_mesh **meshes) {
    const bc_model *model = &BC_MODEL[a->model];
    float height = fabsf(a->walk) * .052f + a->idle * .012f + a->y;
    int n = 0, i;
    bc_pose(&out[n], a->x, height, a->z, a->yaw, 0, 0, 0, 0);
    meshes[n++] = &model->body;
    if (a->pool == 2) return n;
    for (i = 0; i < model->legCount; i++) {
        const bc_part *p = &model->legs[i];
        float joint = a->walk * ((i % 2 == 0) ? .74f : -.74f) * (i > 1 ? -1.f : 1.f);
        bc_pose(&out[n], a->x, height, a->z, a->yaw, joint, p->x / 1024.f, p->y / 1024.f, p->z / 1024.f);
        meshes[n++] = &p->mesh;
    }
    for (i = 0; i < model->armCount; i++) {
        const bc_part *p = &model->arms[i];
        float swing = a->walk * (i == 0 ? -.57f : .57f) + a->idle * .027f + a->reach;
        bc_pose(&out[n], a->x, height, a->z, a->yaw, swing, p->x / 1024.f, p->y / 1024.f, p->z / 1024.f);
        meshes[n++] = &p->mesh;
    }
    return n;
}

/* Light for an actor triangle (world-space normal and midpoint), as in drawMesh(). */
static inline float bc_face_light(const bc_scene *scene, const float n[3], const float mid[3], float emissive, float flash) {
    float ts[3], tf[3], ls, lf, sun, fill;
    int i;
    for (i = 0; i < 3; i++) { ts[i] = scene->sun[i] - mid[i]; tf[i] = scene->point[i] - mid[i]; }
    ls = sqrtf(ts[0] * ts[0] + ts[1] * ts[1] + ts[2] * ts[2]);
    lf = sqrtf(tf[0] * tf[0] + tf[1] * tf[1] + tf[2] * tf[2]);
    sun = (n[0] * ts[0] + n[1] * ts[1] + n[2] * ts[2]) / (ls > 0 ? ls : 1);
    fill = (n[0] * tf[0] + n[1] * tf[1] + n[2] * tf[2]) / (lf > 0 ? lf : 1);
    if (sun < 0) sun = 0;
    if (fill < 0) fill = 0;
    return 57 + sun * 31 + fill * 23 + emissive * 45 + flash * 25;
}

#endif
