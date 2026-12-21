/*
 * Black Circuit 3D - the walkable site (first person).
 *
 * Every room of the simulation is one 8 m tile on the 9 x 8 map grid, laid
 * out the way SCP: Containment Breach builds its facility: halls, teslas and
 * checkpoints are corridors shaped by their links (dead end, straight,
 * corner, T, four-way); other rooms are full tiles with a doorway on each
 * linked side. Interiors and doors come from tools/models.js
 * (shared/fp/generated/bc_walk_data.c); walls, floors and ceilings are built
 * here from the links in core/, so the walkable site always matches the map.
 *
 * World units are metres: x east, y up, z south (map rows grow southward).
 * Tile (gx, gy) covers x in [8gx, 8gx + 8], z in [8gy, 8gy + 8]. Meshes are
 * stored per tile in tile-local 1/1024 units and drawn with a transform.
 *
 * Platform independent: the 3DS and the PC preview draw the bc_draw list.
 */
#ifndef BC_WALK_H
#define BC_WALK_H

#include <stdint.h>
#include "../../core/bc_core.h"
#include "../bc_assets.h"
#include "../bc_pose.h"

#define BC_TILE_SIZE 8.0f
#define BC_EYE_HEIGHT 1.62f
#define BC_PLAYER_RADIUS 0.32f

/* ------------------------------------------------------------------ generated data */
typedef struct {
    bc_mesh mesh;          /* props and the ceiling light, tile-local, light baked */
    uint8_t solidCount;
    int16_t solids[12][4]; /* collision boxes x0, z0, x1, z1 in centimetres */
} bc_walk_interior;

typedef struct { uint8_t wall, inner, sign; } bc_walk_style;
typedef struct { uint8_t floor, ceiling, hazard, dark, steel, grate; } bc_walk_surfaces;

#define BC_WALK_914 12 /* interior index of SCP-914's chamber */
extern const bc_walk_interior BC_WALK_INTERIOR[13];
/* Doors part in the middle: a leaf is the left half, turned round for the right. Containment cells
   take the heavy leaf. BC_WALK_FRAME[lamps]: the frame with a keycard reader on each face, lamps bit 0
   green on the reader facing the frame's +z, bit 1 on the one facing -z (red otherwise). */
extern const bc_mesh BC_WALK_LEAF, BC_WALK_HEAVY_LEAF, BC_WALK_FRAME[4];
extern const bc_walk_style BC_WALK_STYLE[12];
extern const bc_walk_surfaces BC_WALK_SURF;
extern const float BC_WALK_REPEAT[];

/* ------------------------------------------------------------------ the site */
enum { BC_SIDE_N = 0, BC_SIDE_E, BC_SIDE_S, BC_SIDE_W };

#define BC_WALK_SEGMENTS 40
#define BC_WALK_BOXES 16
#define BC_WALK_DOORS 48

typedef struct {
    float x0, z0, x1, z1;  /* world metres */
} bc_seg;

typedef struct {
    int built;             /* 1 if this room is walkable (in the loaded zones) */
    int corridor;
    int8_t side[4];        /* room linked on each side, or -1 */
    int8_t door[4];        /* door index on each side, or -1 (open arch) */
    float cx, cz;          /* centre, world metres */
    int spot;              /* an SCP's cell: where it stands while contained (173, 049, 939, 035's mask) */
    int spotModel;         /* the model drawn there */
    float spotX, spotZ, spotYaw;
    /* mesh in the caller's vertex pool */
    bc_vertex *vertices;
    bc_batch batches[48];
    int batchCount, triangles;
    /* collision */
    bc_seg seg[BC_WALK_SEGMENTS];
    int segCount;
    bc_seg box[BC_WALK_BOXES]; /* axis-aligned: x0 z0 x1 z1 */
    int boxCount;
} bc_tile;

typedef struct {
    uint8_t a, b;          /* rooms */
    uint8_t side;          /* side of room a it is on (N or W: doors always sit on a's north or west edge) */
    uint8_t sealed;        /* leads out of the loaded zones: never opens */
    float x, z;            /* centre of the doorway, world metres */
    float open;            /* 0 shut .. 1 open */
    int8_t target;         /* 1 opening, 0 closing */
    uint8_t lockWas;       /* checkpoint lock last frame (BC_LOCK_*): an alert lockdown slams it once */
    uint8_t heavy;         /* into an SCP's cell: a heavy containment door */
    uint8_t lamp;          /* keycard readers lit green: bit 0 the one facing room a, bit 1 facing room b.
                              bc_site_update lights the side a door opens from; the game may refine it. */
} bc_door;

typedef struct {
    int zones;             /* bit mask of BC_LCZ etc. that can be walked */
    bc_tile tile[BC_ROOMS];
    bc_door door[BC_WALK_DOORS];
    int doorCount;
    bc_vertex *pool;       /* vertex pool (linear memory on 3DS) */
    int poolUsed, poolSize;
    const bc_vertex *leafVertices, *heavyVertices, *frameVertices[4]; /* door meshes, copied into the pool */
    int full;              /* 1 if the pool ran out while building */
    int8_t grid[BC_MAP_H][BC_MAP_W]; /* room on each map cell, or -1 */
} bc_site;

/* Build the walkable rooms of `zones` (1 << BC_LCZ, ...) into a vertex pool. */
void bc_site_build(bc_site *site, const bc_state *s, int zones, bc_vertex *pool, int poolSize);
int bc_site_room_at(const bc_site *site, float x, float z); /* walkable room under a point, or -1 */
/* Door locked by the simulation (checkpoint lockdown) or sealed. */
int bc_door_locked(const bc_site *site, const bc_state *s, int door);
/* A checkpoint door shut by an alert lockdown: a staff card opens it (0 while SCP-079 is loose). */
int bc_door_card(const bc_site *site, const bc_state *s, int door);
/* Keycard level a door needs, going from room `from` through it: the level of the room on the far side
   (bc_room_level; leaving a room needs no card). */
int bc_door_level(const bc_site *site, int door, int from);
/* Open or shut a door; returns 0 if it is locked. */
int bc_door_toggle(bc_site *site, const bc_state *s, int door);
void bc_site_update(bc_site *site, const bc_state *s, float seconds); /* door animation */

/* ------------------------------------------------------------------ the walker */
typedef struct {
    float x, z, yaw, pitch;  /* yaw 0 faces north (-z), positive turns right */
    float bob, speed;
    int room;
} bc_walker;

void bc_walker_place(bc_walker *w, const bc_site *site, int room);
/* Move by (forward, right) metres this frame, with collision. Returns the room it is in after. */
int bc_walker_move(bc_walker *w, const bc_site *site, float forward, float right);
void bc_walker_camera(const bc_walker *w, bc_camera *c);
/* The door in front of the walker within reach, or -1. */
int bc_walker_door(const bc_walker *w, const bc_site *site);

/* ------------------------------------------------------------------ drawing */
typedef struct {
    const bc_vertex *vertices;
    const bc_batch *batches;
    int batchCount, triangles;
    bc_mat34 model;          /* vertex (1/1024 units) -> world metres */
    /* People and SCPs (lit = 1) carry normals instead of baked light: light = base + gain * max(0, n . l),
       with l the light's direction in the mesh's own space. */
    int lit;
    float l[3], base, gain;
    /* front = 1: drawn last, over everything, without the depth test (the player's own gun). Its
       triangles must already be in back-to-front order. */
    int front;
} bc_draw;

/* Vertex light on the 0..127 scale (77: the texture as stored). */
static inline float bc_draw_light(const bc_draw *d, const bc_vertex *v) {
    float n;
    if (!d->lit) return v->light;
    n = (v->nx * d->l[0] + v->ny * d->l[1] + v->nz * d->l[2]) * (1.f / 127.f);
    return d->base + d->gain * (n > 0 ? n : 0);
}

/* Distance along a horizontal ray (any length direction) to the first wall or shut door, at most maxDist. */
float bc_site_ray(const bc_site *site, float ox, float oz, float dx, float dz, float maxDist);
/* Is a point (radius r) inside the walker's horizontal view? */
int bc_in_view(const bc_walker *w, float x, float z, float radius, float tanHalfX);

/* What to draw: the walker's room, rooms seen through open doorways, and one ring beyond,
   culled to the view (tanHalfX: horizontal half-angle tangent). Returns the item count.
   seen (BC_ROOMS bytes, may be 0) gets 1 + the number of doorways to each room in sight, 0 for the rest. */
int bc_site_view(const bc_site *site, const bc_walker *w, float tanHalfX, bc_draw *out, int max, uint8_t *seen);
#define BC_FOG_NEAR 9.0f
#define BC_FOG_FAR 22.0f

#endif
