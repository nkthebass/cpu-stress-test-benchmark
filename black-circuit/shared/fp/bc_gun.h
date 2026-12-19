/* Black Circuit 3D - the player's P90, drawn in 3D in front of the camera. See bc_gun.c. */
#ifndef BC_GUN_H
#define BC_GUN_H

#include "bc_life.h"

typedef struct {
    float aim;     /* 0 from the hip .. 1 down the sights */
    float recoil;  /* 0..1 */
    float bob;     /* walk cycle */
    float reload;  /* 0..1 through a reload, 0 when not reloading */
    int flash;     /* muzzle flash this frame */
} bc_gun_pose;

/* Append the gun (and its muzzle flash) to the draw list; they draw over everything. */
int bc_gun_view(const bc_gun_pose *pose, const bc_camera *cam, bc_draw *out, int n, int max);

#endif
