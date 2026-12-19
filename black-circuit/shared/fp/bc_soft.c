/* Black Circuit 3D - software renderer. See bc_soft.h. */
#include <math.h>
#include <string.h>
#include "bc_soft.h"

#define NEAR_Z 0.08f

typedef struct { float x, y, z, u, v, l; } sv; /* view space before projection; screen after (z = 1/depth) */

static uint16_t texel(int surface, int u, int v) {
    static const uint8_t morton[8] = {0, 1, 4, 5, 16, 17, 20, 21};
    u &= 63;
    v &= 63;
    return BC_TEX_3DS[surface][(((v >> 3) * 8 + (u >> 3)) << 6) + morton[u & 7] + (morton[v & 7] << 1)];
}

static uint16_t fog_mix(int r, int g, int b, float fog) {
    /* fog colour 0x0882: r 1, g 4, b 2 in 5/6/5 */
    float k = 1 - fog;
    int R = (int)(r * k + 1 * fog), G = (int)(g * k + 4 * fog), B = (int)(b * k + 2 * fog);
    return (uint16_t)((R << 11) | (G << 5) | B);
}

static void raster(uint16_t *px, float *depth, int w, int h, const sv *a, const sv *b, const sv *c, int surface, int front) {
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x), inv;
    int x0, x1, y0, y1, x, y;
    if (fabsf(area) < 1e-4f) return;
    inv = 1 / area;
    x0 = (int)fmaxf(0, floorf(fminf(a->x, fminf(b->x, c->x))));
    x1 = (int)fminf(w - 1, ceilf(fmaxf(a->x, fmaxf(b->x, c->x))));
    y0 = (int)fmaxf(0, floorf(fminf(a->y, fminf(b->y, c->y))));
    y1 = (int)fminf(h - 1, ceilf(fmaxf(a->y, fmaxf(b->y, c->y))));
    for (y = y0; y <= y1; y++) {
        float py = y + .5f, pxf = x0 + .5f;
        float wa = ((b->x - pxf) * (c->y - py) - (b->y - py) * (c->x - pxf)) * inv;
        float wb = ((c->x - pxf) * (a->y - py) - (c->y - py) * (a->x - pxf)) * inv;
        float da = -(c->y - b->y) * inv, db = -(a->y - c->y) * inv;
        for (x = x0; x <= x1; x++, wa += da, wb += db) {
            float wc = 1 - wa - wb, q, u, v, l, d, fog;
            int i = y * w + x;
            uint16_t t;
            int r, g, bl;
            if (wa < -1e-5f || wb < -1e-5f || wc < -1e-5f) continue;
            q = wa * a->z + wb * b->z + wc * c->z;
            if (!front) {
                if (q <= depth[i]) continue;
                depth[i] = q;
            }
            u = (wa * a->u * a->z + wb * b->u * b->z + wc * c->u * c->z) / q;
            v = (wa * a->v * a->z + wb * b->v * b->z + wc * c->v * c->z) / q;
            l = (wa * a->l * a->z + wb * b->l * b->z + wc * c->l * c->z) / q / 77.f;
            t = texel(surface, (int)floorf(u / BC_UV_ONE), (int)floorf(v / BC_UV_ONE));
            r = (int)(((t >> 11) & 31) * l); g = (int)(((t >> 5) & 63) * l); bl = (int)((t & 31) * l);
            r = r > 31 ? 31 : r; g = g > 63 ? 63 : g; bl = bl > 31 ? 31 : bl;
            d = 1 / q;
            fog = (d - BC_FOG_NEAR) / (BC_FOG_FAR - BC_FOG_NEAR);
            fog = fog < 0 ? 0 : fog > 1 ? 1 : fog;
            px[i] = fog > 0 ? fog_mix(r, g, bl, fog) : (uint16_t)((r << 11) | (g << 5) | bl);
        }
    }
}

int bc_soft_render(uint16_t *px, float *depth, int w, int h, const bc_camera *cam, float tanHalfY, const bc_draw *items, int n) {
    float focal = (h * .5f) / tanHalfY;
    int item, drawn = 0, i;
    for (i = 0; i < w * h; i++) { px[i] = BC_FOG_COLOR_565; depth[i] = 0; }
    for (item = 0; item < n; item++) {
        const bc_draw *it = &items[item];
        int bi, k;
        for (bi = 0; bi < it->batchCount; bi++) {
            const bc_batch *batch = &it->batches[bi];
            for (k = 0; k < batch->count; k++) {
                const bc_vertex *v = &it->vertices[batch->first + k * 3];
                sv in[3], poly[4], out[4];
                int j, count = 0;
                for (j = 0; j < 3; j++) {
                    float p[3] = {v[j].x, v[j].y, v[j].z}, wpos[3], o[3];
                    bc_apply(&it->model, p, wpos);
                    o[0] = wpos[0] - cam->eye[0]; o[1] = wpos[1] - cam->eye[1]; o[2] = wpos[2] - cam->eye[2];
                    in[j].x = o[0] * cam->right[0] + o[1] * cam->right[1] + o[2] * cam->right[2];
                    in[j].y = o[0] * cam->up[0] + o[1] * cam->up[1] + o[2] * cam->up[2];
                    in[j].z = o[0] * cam->forward[0] + o[1] * cam->forward[1] + o[2] * cam->forward[2];
                    in[j].u = v[j].u; in[j].v = v[j].v; in[j].l = bc_draw_light(it, &v[j]);
                }
                if (in[0].z < NEAR_Z && in[1].z < NEAR_Z && in[2].z < NEAR_Z) continue;
                if (in[0].z > BC_FOG_FAR + 6 && in[1].z > BC_FOG_FAR + 6 && in[2].z > BC_FOG_FAR + 6) continue;
                /* clip to the near plane */
                for (j = 0; j < 3; j++) {
                    const sv *p = &in[j], *q = &in[(j + 1) % 3];
                    if (p->z >= NEAR_Z) poly[count++] = *p;
                    if ((p->z >= NEAR_Z) != (q->z >= NEAR_Z)) {
                        float t = (NEAR_Z - p->z) / (q->z - p->z);
                        sv *r = &poly[count++];
                        r->x = p->x + (q->x - p->x) * t; r->y = p->y + (q->y - p->y) * t; r->z = NEAR_Z;
                        r->u = p->u + (q->u - p->u) * t; r->v = p->v + (q->v - p->v) * t; r->l = p->l + (q->l - p->l) * t;
                    }
                }
                for (j = 0; j < count; j++) {
                    float iz = 1 / poly[j].z;
                    out[j].x = w * .5f + poly[j].x * iz * focal;
                    out[j].y = h * .5f - poly[j].y * iz * focal;
                    out[j].z = iz;
                    out[j].u = poly[j].u; out[j].v = poly[j].v; out[j].l = poly[j].l;
                }
                if (count >= 3) raster(px, depth, w, h, &out[0], &out[1], &out[2], batch->surface, it->front);
                if (count == 4) raster(px, depth, w, h, &out[0], &out[2], &out[3], batch->surface, it->front);
                drawn++;
            }
        }
    }
    return drawn;
}
