/*
 * Mesh and texture data shared by the handheld builds. The data files in
 * shared/generated/ are written by tools/export_assets.mjs from tools/models.js
 * and tools/imported/. Do not edit them by hand.
 *
 * Units: positions are 1/1024 world units (x right, y up, z toward the camera).
 * Texture coordinates are 1/16 texel on a 64x64 texture and repeat.
 */
#ifndef BC_ASSETS_H
#define BC_ASSETS_H

#include <stdint.h>

#define BC_POS_ONE 1024
#define BC_UV_ONE 16
#define BC_TEX_SIZE 64

typedef struct {
    int16_t x, y, z;  /* position */
    int16_t u, v;     /* texture coordinate */
    int8_t nx, ny, nz; /* face normal, x127 (actors only) */
    uint8_t light;    /* baked light 0-127 (rooms only) */
} bc_vertex;

typedef struct {
    uint16_t surface; /* index into BC_SURFACE */
    uint16_t first;   /* first vertex */
    uint16_t count;   /* number of triangles */
} bc_batch;

typedef struct {
    const bc_vertex *vertices;
    const bc_batch *batches;
    uint16_t batchCount;
    uint16_t triangles;
} bc_mesh;

typedef struct {
    bc_mesh mesh;
    int16_t x, y, z; /* pivot, 1/1024 units */
} bc_part;

typedef struct {
    bc_mesh body;
    const bc_part *legs;
    const bc_part *arms;
    uint8_t legCount, armCount;
} bc_model;

typedef struct {
    float eye[3], yaw, pitch, focal; /* focal is a fraction of the feed width */
    float sun[3], point[3];
    bc_mesh mesh;   /* static geometry, culled for this camera, light baked */
    bc_mesh shut;   /* door slab, drawn while the door is closed */
    float marks[4][2]; /* SCP spot, entry track, security station, far spot */
} bc_scene;

typedef struct {
    float emissive;
    uint8_t sign;
} bc_surface_info;

enum { BC_MODEL_SCP173 = 0, BC_MODEL_PERSON, BC_MODEL_GUARD, BC_MODEL_DOCTOR, BC_MODEL_HOUND, BC_MODEL_OLD,
       BC_MODEL_INSTANCE, BC_MODEL_RESEARCHER, BC_MODEL_MTF, BC_MODEL_CI, BC_MODEL_HOST, BC_MODEL_SCP914, BC_MODEL_SPECIALIST,
       /* contained SCPs' props: 106's sealed vessel, the 008 sample, 079's computer, 012's score, 035's mask in its case */
       BC_MODEL_VESSEL106, BC_MODEL_SAMPLE008, BC_MODEL_COMPUTER079, BC_MODEL_SCORE012, BC_MODEL_MASK035, BC_MODEL_COUNT };

extern const bc_scene BC_SCENE[12];
extern const bc_mesh BC_TAR_POOL;
extern const bc_model BC_MODEL[BC_MODEL_COUNT];
/* The model an SCP's cell shows whatever happens (it doesn't walk out): the 914 machine, 106's vessel,
   the 008 sample, 079's computer, 012's score, 035's mask in its case (gone while it has a host). -1: none. */
static inline int bc_scp_prop(int scp) {
    switch (scp) {
    case 2: return BC_MODEL_VESSEL106;   /* BC_S106 */
    case 4: return BC_MODEL_SAMPLE008;   /* BC_S008 */
    case 5: return BC_MODEL_SCP914;      /* BC_S914 */
    case 6: return BC_MODEL_COMPUTER079; /* BC_S079 */
    case 7: return BC_MODEL_SCORE012;    /* BC_S012 */
    case 8: return BC_MODEL_MASK035;     /* BC_S035 */
    default: return -1;
    }
}
extern const bc_surface_info BC_SURFACE[];
extern const int BC_SURFACE_COUNT;
/* The most surfaces the handheld builds hold: the DS keeps 128 64x64 4bpp textures in VRAM banks A and D
   (2 KB each). tools/export_assets.mjs and tests/test_fp.c check BC_SURFACE_COUNT against it. */
#define BC_MAX_SURFACES 128
extern const uint8_t BC_SHUT_ROOM[12];

/* 3DS: 64x64 RGB565 textures, already in the GPU's tiled (Morton) order, lit at 77/127. */
extern const uint16_t BC_TEX_3DS[][64 * 64];
/* DS: 64x64 4bpp paletted textures (16 colours, low nibble first) and RGB15 palettes. */
extern const uint8_t BC_TEX_NDS[][64 * 64 / 2];
extern const uint16_t BC_PAL_NDS[][16];
#define BC_NDS_REFERENCE_LIGHT 96

#endif
