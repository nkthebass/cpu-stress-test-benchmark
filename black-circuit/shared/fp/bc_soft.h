/*
 * Black Circuit 3D - software renderer for the first-person view, used by the
 * PC preview and the host tests. The 3DS draws the same bc_draw list on its GPU.
 * Output is RGB565 (BC_TEX_3DS colours), with the same fog as the 3DS.
 */
#ifndef BC_SOFT_H
#define BC_SOFT_H

#include "bc_walk.h"

#define BC_FOG_COLOR_565 0x0882 /* the 3DS clear colour */

/* depth: w*h floats of scratch. tanHalfY: vertical half-angle tangent. Returns triangles drawn. */
int bc_soft_render(uint16_t *px, float *depth, int w, int h, const bc_camera *cam, float tanHalfY, const bc_draw *items, int n);

#endif
