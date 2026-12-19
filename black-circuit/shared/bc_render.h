/*
 * Per-frame geometry for the top-screen feed, shared by the 3DS and PC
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
    int view;                 /* bc_app_top_view(): room, or -1 for no feed */
    const bc_scene *scene;    /* 0 when there is no feed */
    bc_camera camera;
    float tanHalfY;           /* vertical half-angle tangent for the feed */
    const bc_mesh *statics[BC_MAX_STATICS];
    int staticCount;
    bc_actor actors[BC_MAX_ACTORS];
    int actorCount;
    float flash;
    /* actors posed on the CPU (skipped when maxVertices is 0) */
    bc_vertex *vertices;      /* caller-provided storage */
    int vertexCount, maxVertices;
    bc_batch *batches;
    int batchCount, maxBatches;
} bc_feed;

/* aspect: feed width / height (400/240 on 3DS, 256/144 on DS). */
void bc_feed_build(bc_feed *f, const bc_app *app, float aspect);

#endif
