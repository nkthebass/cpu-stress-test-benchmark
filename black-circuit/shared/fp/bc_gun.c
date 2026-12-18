/*
 * Black Circuit 3D - the player's P90 as a small 3D model, held in front of the
 * camera. Our own low-poly build from boxes (no game's model is copied).
 *
 * It is drawn last and over everything (bc_draw.front), so it never sinks into
 * a wall: each frame only the faces turned toward the eye are kept, and the
 * boxes go far to near, which is enough for boxes this simple.
 */
#include <math.h>
#include <string.h>
#include "bc_gun.h"

/* gun space: x right, y up, z toward the muzzle; metres; y = 0 is the top of the sight */
typedef struct { float x0, y0, z0, x1, y1, z1; uint8_t surface; } box_t;

static const box_t BOX[] = {
    {-.028f, -.135f, -.24f, .028f, -.045f, .20f, 41},  /* receiver */
    {-.026f, -.045f, -.20f, .026f, -.012f, .17f, 7},   /* the long magazine on top */
    {-.010f, -.012f, -.04f, .010f, .000f, .04f, 7},    /* sight */
    {-.009f, -.085f, .20f, .009f, -.067f, .27f, 8},    /* barrel */
    {-.022f, -.210f, .02f, .022f, -.135f, .08f, 41},   /* front of the thumb-hole grip */
    {-.026f, -.200f, -.24f, .026f, -.135f, -.16f, 41}, /* stock */
    {-.020f, -.170f, -.06f, .020f, -.135f, .00f, 7},   /* trigger guard */
};
#define BOXES (int)(sizeof BOX / sizeof BOX[0])

static bc_vertex verts[BOXES * 6 * 6];
static bc_batch batches[BOXES];

/* The muzzle flash seen from behind the gun: a flat star, white in the middle, fading at the tips. */
#define SPIKES 8
static bc_vertex star[SPIKES * 2 * 3];
static const bc_batch starBatch = {22, 0, SPIKES * 2};

static void star_vertex(bc_vertex *v, float x, float y, int light) {
    v->x = (int16_t)(x * BC_POS_ONE);
    v->y = (int16_t)(y * BC_POS_ONE);
    v->z = 0;
    v->u = 128; v->v = 128;
    v->nx = 0; v->ny = 0; v->nz = -127;
    v->light = (uint8_t)light;
}

static void build_star(float turn) {
    int i, k = 0;
    for (i = 0; i < SPIKES; i++) {
        float a = turn + i * 6.2831853f / SPIKES, b = a + 6.2831853f / SPIKES, tip = i & 1 ? .034f : .06f, core = .016f;
        /* a spike, then a wedge of the core */
        star_vertex(&star[k++], cosf(a - .2f) * core, sinf(a - .2f) * core, 120);
        star_vertex(&star[k++], cosf(a) * tip, sinf(a) * tip, 70);
        star_vertex(&star[k++], cosf(a + .2f) * core, sinf(a + .2f) * core, 120);
        star_vertex(&star[k++], 0, 0, 127);
        star_vertex(&star[k++], cosf(a) * core, sinf(a) * core, 124);
        star_vertex(&star[k++], cosf(b) * core, sinf(b) * core, 124);
    }
}

static void vert(bc_vertex *v, float x, float y, float z, const int8_t n[3], int u, int vv) {
    v->x = (int16_t)(x * BC_POS_ONE);
    v->y = (int16_t)(y * BC_POS_ONE);
    v->z = (int16_t)(z * BC_POS_ONE);
    v->u = (int16_t)u;
    v->v = (int16_t)vv;
    v->nx = n[0]; v->ny = n[1]; v->nz = n[2];
    v->light = 0;
}

/* The faces of box b that the eye (gun space) can see; returns vertices written. */
static int box_faces(const box_t *b, const float eye[3], bc_vertex *out) {
    static const int8_t N[6][3] = {{-127, 0, 0}, {127, 0, 0}, {0, -127, 0}, {0, 127, 0}, {0, 0, -127}, {0, 0, 127}};
    int f, k = 0;
    for (f = 0; f < 6; f++) {
        float p[4][3];
        int axis = f / 2, hi = f & 1, i;
        float at = hi ? (axis == 0 ? b->x1 : axis == 1 ? b->y1 : b->z1) : (axis == 0 ? b->x0 : axis == 1 ? b->y0 : b->z0);
        if ((eye[axis] - at) * (hi ? 1 : -1) <= 0) continue; /* turned away */
        for (i = 0; i < 4; i++) {
            /* corners in the plane of the face */
            int a = (i == 1 || i == 2), c = (i >= 2);
            float lo[3] = {b->x0, b->y0, b->z0}, up[3] = {b->x1, b->y1, b->z1};
            int u = (axis + 1) % 3, w = (axis + 2) % 3;
            p[i][axis] = at;
            p[i][u] = a ? up[u] : lo[u];
            p[i][w] = c ? up[w] : lo[w];
        }
        vert(&out[k++], p[0][0], p[0][1], p[0][2], N[f], 0, 0);
        vert(&out[k++], p[1][0], p[1][1], p[1][2], N[f], 256, 0);
        vert(&out[k++], p[2][0], p[2][1], p[2][2], N[f], 256, 256);
        vert(&out[k++], p[0][0], p[0][1], p[0][2], N[f], 0, 0);
        vert(&out[k++], p[2][0], p[2][1], p[2][2], N[f], 256, 256);
        vert(&out[k++], p[3][0], p[3][1], p[3][2], N[f], 0, 256);
    }
    return k;
}

int bc_gun_view(const bc_gun_pose *pose, const bc_camera *cam, bc_draw *out, int n, int max) {
    float a = pose->aim < 0 ? 0 : pose->aim > 1 ? 1 : pose->aim;
    float right = .15f + (.03f - .15f) * a, down = .13f + (.036f - .13f) * a, fwd = .35f + .05f * a;
    float kick = pose->recoil, cp, sp, R[3][3], org[3], eye[3], dist[BOXES], L[3] = {-.45f, .8f, -.4f}, len;
    int order[BOXES], i, j, v = 0, nb = 0;
    bc_draw *d;
    if (n >= max - 1) return n;
    right += cosf(pose->bob * .5f) * .006f * (1 - a);
    down += sinf(pose->bob) * .008f * (1 - a) + .17f * sinf(3.14159265f * pose->reload);
    fwd -= kick * .035f;
    /* basis: the camera's, the muzzle tipped up by the recoil (and down while reloading) */
    sp = sinf(kick * .09f - .35f * sinf(3.14159265f * pose->reload));
    cp = cosf(kick * .09f - .35f * sinf(3.14159265f * pose->reload));
    for (i = 0; i < 3; i++) {
        R[i][0] = cam->right[i];
        R[i][1] = cam->up[i] * cp - cam->forward[i] * sp;
        R[i][2] = cam->forward[i] * cp + cam->up[i] * sp;
        org[i] = cam->eye[i] + cam->right[i] * right - cam->up[i] * down + cam->forward[i] * fwd;
    }
    /* the eye in gun space: which faces show, and the boxes far to near */
    for (j = 0; j < 3; j++) eye[j] = R[0][j] * (cam->eye[0] - org[0]) + R[1][j] * (cam->eye[1] - org[1]) + R[2][j] * (cam->eye[2] - org[2]);
    for (i = 0; i < BOXES; i++) {
        float cx = (BOX[i].x0 + BOX[i].x1) * .5f - eye[0], cy = (BOX[i].y0 + BOX[i].y1) * .5f - eye[1],
              cz = (BOX[i].z0 + BOX[i].z1) * .5f - eye[2];
        dist[i] = cx * cx + cy * cy + cz * cz;
        for (j = i; j > 0 && dist[order[j - 1]] < dist[i]; j--) order[j] = order[j - 1];
        order[j] = i;
    }
    for (i = 0; i < BOXES; i++) {
        int k = box_faces(&BOX[order[i]], eye, verts + v);
        if (!k) continue;
        batches[nb].surface = BOX[order[i]].surface;
        batches[nb].first = (uint16_t)v;
        batches[nb].count = (uint16_t)(k / 3);
        nb++;
        v += k;
    }
    d = &out[n++];
    memset(d, 0, sizeof *d);
    d->vertices = verts;
    d->batches = batches;
    d->batchCount = nb;
    d->triangles = v / 3;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) d->model.m[i][j] = R[i][j] / BC_POS_ONE;
        d->model.m[i][3] = org[i];
    }
    /* light from over the left shoulder, in gun space */
    len = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
    for (j = 0; j < 3; j++) {
        float w[3];
        int r;
        for (r = 0; r < 3; r++) w[r] = (cam->right[r] * L[0] + cam->up[r] * L[1] + cam->forward[r] * L[2]) / len;
        d->l[j] = R[0][j] * w[0] + R[1][j] * w[1] + R[2][j] * w[2];
    }
    d->lit = 1;
    d->base = 36;
    d->gain = 58;
    d->front = 1;
    /* muzzle flash: the star at the barrel's end, facing the eye */
    if (pose->flash && n < max) {
        const float tip[3] = {0, -.076f, .29f};
        build_star(kick * 7.f);
        d = &out[n++];
        memset(d, 0, sizeof *d);
        d->vertices = star;
        d->batches = &starBatch;
        d->batchCount = 1;
        d->triangles = SPIKES * 2;
        for (i = 0; i < 3; i++) {
            d->model.m[i][0] = cam->right[i] / BC_POS_ONE;
            d->model.m[i][1] = cam->up[i] / BC_POS_ONE;
            d->model.m[i][2] = cam->forward[i] / BC_POS_ONE;
            d->model.m[i][3] = org[i] + R[i][0] * tip[0] + R[i][1] * tip[1] + R[i][2] * tip[2];
        }
        d->front = 1;
    }
    return n;
}
