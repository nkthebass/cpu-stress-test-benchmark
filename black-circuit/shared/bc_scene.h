/* Actor placement for a CCTV view: who is standing where in a room. */
#ifndef BC_SCENE_H
#define BC_SCENE_H

#include "../core/bc_core.h"
#include "bc_assets.h"

#define BC_MAX_ACTORS 14

typedef struct {
    int model;          /* BC_MODEL_* */
    float x, y, z, yaw; /* world position (y is lift) and facing */
    float walk, idle, reach;
    int pool;           /* 1: draw SCP-106's corrosion under it */
} bc_actor;

/* prevRoom: unit rooms before the last tick (walk-ins), or 0.
   fraction: 0-1 progress through the current tick. Most important actors come first. */
int bc_scene_actors(const bc_state *s, int room, const uint8_t *prevRoom, int frame, float fraction, bc_actor *out);
/* A test running in a room: its schedule slot (or -1), progress 0-1 and phase 0-3
   (prepare, approach, the test itself, withdraw/record). */
int bc_test_in_room(const bc_state *s, int room, float fraction, float *progress, int *phase);
/* Caption for a test phase, e.g. "SUBJECT APPROACHES". */
const char *bc_test_phase_name(const bc_state *s, int slot, int phase);
/* Door slab shown on this camera? */
int bc_room_door_shut(const bc_state *s, int room);

/* The model a unit is drawn with. Security wear the white suit and yellow-visor helmet (BC_MODEL_MTF);
   MTF wear the dark tactical gear (BC_MODEL_GUARD). Shared by the director's cameras and Black Circuit 3D. */
int bc_unit_model(const bc_unit *u);

#endif
