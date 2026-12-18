/* Actor placement for a camera view. Mirrors sceneActors() in the HTML build. */
#ifndef BC_SCENE_H
#define BC_SCENE_H

#include "../core/bc_core.h"
#include "bc_assets.h"

#define BC_MAX_ACTORS 16

typedef struct {
    int model;          /* BC_MODEL_* */
    float x, y, z, yaw; /* world position (y is lift) and facing */
    float walk, idle, reach;
    int pool;           /* 1: draw SCP-106's corrosion under it; 2: draw the body only (SCP-939 in the vent) */
} bc_actor;

/* frame: render clock in 1/10 s steps; fraction: 0-1 progress through the current tick. */
int bc_scene_actors(const bc_state *s, int room, int frame, float fraction, bc_actor *out);
/* Actors visible from the booth (SCP-049 at an open door, SCP-939 in an open vent). */
int bc_booth_actors(const bc_state *s, int frame, bc_actor *out);
/* Door slab shown on this camera? */
int bc_room_door_shut(const bc_state *s, int room);

#endif
