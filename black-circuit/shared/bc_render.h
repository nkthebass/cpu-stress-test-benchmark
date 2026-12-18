/*
 * Per-frame geometry for the top-screen feed, shared by the 3DS and DS
 * renderers. Static room meshes are drawn straight from the exported data;
 * actors are posed, back-face culled and lit on the CPU into a vertex list in
 * the same bc_vertex format (positions in 1/1024 world units, light 0-127).
 */
#ifndef BC_RENDER_H
#define BC_RENDER_H

#include "bc_app.h"
#include "bc_assets.h"
#include "bc_pose.h"

#define BC_MAX_STATICS 4

typedef struct {
    int view;                 /* bc_app_top_view(): -1 booth, -2 no signal, else room */
    const bc_scene *scene;
    bc_camera camera;
    float tanHalfY;           /* vertical half-angle tangent for a 16:9 or 5:3 feed */
    const bc_mesh *statics[BC_MAX_STATICS];
    int staticCount;
    /* actors */
    bc_vertex *vertices;      /* caller-provided storage */
    int vertexCount, maxVertices;
    bc_batch *batches;
    int batchCount, maxBatches;
} bc_feed;

/* aspect: feed width / height (400/240 on 3DS, 256/144 on DS). */
void bc_feed_build(bc_feed *f, const bc_app *app, float aspect);

#endif
