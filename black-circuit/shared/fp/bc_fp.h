/*
 * Black Circuit 3D - first-person front end shared by the 3DS build and the PC
 * preview: the simulation clock, walking, doors, the top-screen overlay, the
 * bottom-screen look pad and status strip, and the pause map.
 *
 * Step 2 of docs/3DS_FIRST_PERSON_PLAN.md: an empty Light Containment Zone to
 * walk (the simulation runs underneath; people come in step 3).
 */
#ifndef BC_FP_H
#define BC_FP_H

#include "../bc_app.h"
#include "bc_walk.h"

enum { BC_FP_TITLE = 0, BC_FP_PLAY, BC_FP_MAP };

typedef struct {
    float moveX, moveY;   /* -1..1: strafe right, walk forward (Circle Pad, WASD) */
    float lookX, lookY;   /* extra turn this frame in radians (mouse on PC); the stylus is read from touch */
    unsigned down, held;  /* BC_KEY_* */
    int touchDown, touching, tx, ty; /* bottom screen, 320 x 240 */
} bc_fp_input;

#define BC_FP_LOOK_TOP 22   /* bottom screen: status strip above, look pad below */
#define BC_FP_LOOK_BOTTOM 206

typedef struct {
    int mode;
    bc_state sim;
    bc_site site;
    bc_walker walker;
    int tickMs, clockMs;
    int door;              /* door in reach, or -1 */
    int bannerRoom, bannerMs;
    char message[64];
    int messageMs;
    int lastTx, lastTy, dragging;
    int stats, fps, frames, fpsMs, drawn;
    int mapPick;           /* room tapped on the pause map, or -1 */
    float stepCycle;
} bc_fp;

void bc_fp_init(bc_fp *g, bc_vertex *pool, int poolSize, uint32_t seed);
void bc_fp_update(bc_fp *g, const bc_fp_input *in, int elapsedMs);
/* Draw list and camera for the top screen (tanHalfX: horizontal half-angle tangent). */
int bc_fp_view(bc_fp *g, bc_draw *out, int max, bc_camera *cam, float tanHalfX);
/* Top overlay (400 x 240, 0 = transparent) and the bottom screen (320 x 240). */
void bc_fp_draw_overlay(bc_fp *g, bc_canvas *top);
void bc_fp_draw_bottom(bc_fp *g, bc_canvas *bottom);

#define BC_FP_TAN_HALF_Y 0.5774f /* 60 degree vertical field of view */

#endif
