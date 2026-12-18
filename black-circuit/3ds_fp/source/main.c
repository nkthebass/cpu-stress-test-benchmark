/*
 * Black Circuit 3D - Nintendo 3DS adapter (libctru + Citro3D).
 *
 * Step 2 of docs/3DS_FIRST_PERSON_PLAN.md: walk an empty Light Containment Zone.
 * Top screen: the first-person view drawn by the GPU from the site mesh built
 * by shared/fp/bc_walk.c, with fog, and the 2D overlay on top as a texture.
 * Bottom screen: the touch screen (look pad, minimap, pause map), as a texture.
 * Game logic lives in core/ and shared/fp/; the PC preview runs the same code.
 */
#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pass_shbin.h"
#include "../../shared/fp/bc_fp.h"

#define DISPLAY_TRANSFER_FLAGS                                                                          \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |                    \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |     \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

#define CLEAR_COLOR 0x081010FF /* RGBA, the fog colour 0x0882 */
#define FOG_COLOR 0x101008     /* the same colour as 0xBBGGRR */
#define NEAR_PLANE .08f
#define FAR_PLANE 40.f
#define POOL_VERTICES 30000
#define MAX_DRAWS 64
#define STICK_DEAD 18
#define STICK_FULL 150

static DVLB_s *shaderDvlb;
static shaderProgram_s program;
static C3D_RenderTarget *topTarget, *bottomTarget;
static C3D_Tex surfaceTex[64];
static C3D_Tex hudTex, bottomTex;
static C3D_FogLut fogLut;

/* What the GPU reads. The vertex shader only copies these through (see
   pass.v.pica): positions arrive already in clip space and colours already
   worked out, all as floats. A shader doing its own matrix maths, and integer
   vertex data, hung the first frame on real hardware; other 3DS ports found the
   same, and a pass-through shader with float vertices is what runs for them. */
typedef struct {
    float pos[4]; /* clip space */
    float tc[2];  /* texture coordinates, 0-1 */
    float clr[4]; /* vertex colour */
} gpu_vertex;

#define FRAME_VERTICES 24000 /* per frame: the busiest view is about 13,000 */
static gpu_vertex *frameVertices[2];
static int frameBuffer, frameUsed;

static uint16_t hudPixels[400 * 240], bottomPixels[320 * 240];
static bc_draw draws[MAX_DRAWS];
static bc_vertex pool[POOL_VERTICES]; /* the site mesh as built */
static int noFog, noView;             /* test switches: hold L / R while starting */

/* Orientation test switches, changed live while playing (press X, Y, R):
   layerMode  2D screens:   0 as drawn, 1 turned 180, 2 mirrored left-right, 3 upside down
   texMode    3D textures:  0 as drawn, 1 upside down, 2 mirrored, 3 turned 180
   viewMode   3D view:      0 as drawn, 1 turned 180, 2 upside down, 3 mirrored
   The current numbers are printed on both screens; once a mode is right the
   text reads normally. */
static int layerMode = 1, texMode, viewMode;

/* The first frames turn the drawing on one part at a time, so a GPU stall on
   hardware names the part that caused it. Frame 5 on draws everything. */
static const char *const STAGE[] = {
    "", "1: clear the screens only", "2: + the 2D screens", "3: + one 3D batch, no fog",
    "4: + the whole 3D view, no fog", "5: + fog (everything)",
};
#define STAGES 5

/* Startup log on the bottom screen, so a stall on hardware shows where it stopped. */
static void step(const char *text) {
    printf("%s\n", text);
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
}

static void fail(const char *text) {
    printf("\nERROR: %s\nPress START to quit.\n", text);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
}

static void bind_frame_vertices(void) {
    C3D_BufInfo *buf = C3D_GetBufInfo();
    BufInfo_Init(buf);
    /* attribute order in memory: position(0), texcoord(1), colour(2) */
    BufInfo_Add(buf, frameVertices[frameBuffer], sizeof(gpu_vertex), 3, 0x210);
}

/* Room for n vertices in this frame's buffer; the index of the first, or -1 when full. */
static int reserve(int n) {
    int first = frameUsed;
    if (frameUsed + n > FRAME_VERTICES) return -1;
    frameUsed += n;
    return first;
}

static void transform(const C3D_Mtx *m, float x, float y, float z, float out[4]) {
    out[0] = m->r[0].x * x + m->r[0].y * y + m->r[0].z * z + m->r[0].w;
    out[1] = m->r[1].x * x + m->r[1].y * y + m->r[1].z * z + m->r[1].w;
    out[2] = m->r[2].x * x + m->r[2].y * y + m->r[2].z * z + m->r[2].w;
    out[3] = m->r[3].x * x + m->r[3].y * y + m->r[3].z * z + m->r[3].w;
}

/* 8x8 Morton order inside each tile, as the PICA200 expects. */
static uint8_t mortonTable[64];
static void build_morton(void) {
    int x, y;
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++)
            mortonTable[y * 8 + x] = (uint8_t)((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3));
}

/* Canvas row y becomes texture row y. alpha: RGB565 -> RGBA5551 with 0 transparent. */
static void swizzle(const uint16_t *src, int w, int h, C3D_Tex *tex, int alpha) {
    uint16_t *dst = tex->data;
    int tilesPerRow = tex->width / 8, x, y;
    for (y = 0; y < h; y++) {
        const uint16_t *row = src + y * w;
        uint16_t *tileRow = dst + (y >> 3) * tilesPerRow * 64;
        const uint8_t *m = mortonTable + (y & 7) * 8;
        for (x = 0; x < w; x++) {
            uint16_t c = row[x];
            if (alpha) c = c ? (uint16_t)((c & 0xFFC0) | ((c & 0x1F) << 1) | 1) : 0;
            tileRow[(x >> 3) * 64 + m[x & 7]] = c;
        }
    }
    C3D_TexFlush(tex);
}

/* A w x h canvas uploaded as a texture, drawn over the whole screen. */
static void draw_layer(C3D_Tex *tex, int w, int h) {
    static const int corner[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
    C3D_Mtx ortho;
    int first = reserve(6), i;
    gpu_vertex *v;
    if (first < 0) return;
    v = frameVertices[frameBuffer] + first;
    Mtx_OrthoTilt(&ortho, 0, (float)w, (float)h, 0, -1, 1, true);
    for (i = 0; i < 6; i++) {
        float x = (float)(corner[i][0] * w), y = (float)(corner[i][1] * h);
        transform(&ortho, x, y, 0, v[i].pos);
        /* Sampled turned 180 degrees: read straight across, the canvas showed
           upside down and mirrored on hardware (the 3D view was right). */
        v[i].tc[0] = (layerMode == 1 || layerMode == 2 ? w - x : x) / tex->width;
        v[i].tc[1] = (layerMode == 1 || layerMode == 3 ? h - y : y) / tex->height;
        /* colour 0.5 x texture x 2 = the texture as it is */
        v[i].clr[0] = v[i].clr[1] = v[i].clr[2] = .5f;
        v[i].clr[3] = 1;
    }
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(true, GPU_GREATER, 0);
    C3D_TexBind(0, tex);
    C3D_DrawArrays(GPU_TRIANGLES, first, 6);
}

/* Linear fog over view depth, BC_FOG_NEAR to BC_FOG_FAR, as the software renderer does. */
static void build_fog(void) {
    float data[256];
    int i;
    for (i = 0; i <= 128; i++) {
        float z = FogLut_CalcZ(i / 128.f, NEAR_PLANE, FAR_PLANE);
        float keep = (BC_FOG_FAR - z) / (BC_FOG_FAR - BC_FOG_NEAR);
        keep = keep < 0 ? 0 : keep > 1 ? 1 : keep;
        if (i < 128) data[i] = keep;
        if (i > 0) data[i + 127] = keep - data[i - 1];
    }
    FogLut_FromArray(&fogLut, data);
}

/* The 3D view: every visible batch is transformed on the CPU into this frame's
   buffer. limit: draw only the first batch (a test stage). */
static void draw_view(bc_fp *g, int fog, int limit) {
    const float uvScale = 1.f / (BC_UV_ONE * BC_TEX_SIZE), lightScale = 1.f / 154.f;
    C3D_Mtx projection, view, pv, model, mvp;
    bc_camera c;
    int n, i, row, b, k;
    n = bc_fp_view(g, draws, MAX_DRAWS, &c, BC_FP_TAN_HALF_Y * 400.f / 240.f);
    Mtx_PerspTilt(&projection, 2 * atanf(BC_FP_TAN_HALF_Y), C3D_AspectRatioTop, NEAR_PLANE, FAR_PLANE, false);
    /* view: rows right, up, -forward, in metres */
    Mtx_Zeros(&view);
    {
        const float *r[3] = {c.right, c.up, c.forward};
        for (row = 0; row < 3; row++) {
            float sign = row == 2 ? -1.f : 1.f;
            view.r[row].x = sign * r[row][0];
            view.r[row].y = sign * r[row][1];
            view.r[row].z = sign * r[row][2];
            view.r[row].w = -sign * (r[row][0] * c.eye[0] + r[row][1] * c.eye[1] + r[row][2] * c.eye[2]);
        }
        view.r[3].w = 1;
    }
    Mtx_Multiply(&pv, &projection, &view);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    if (!fog) {
        C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    } else {
        C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false);
        C3D_FogColor(FOG_COLOR);
        C3D_FogLutBind(&fogLut);
    }
    for (i = 0; i < n; i++) {
        const bc_draw *d = &draws[i];
        Mtx_Zeros(&model);
        for (row = 0; row < 3; row++) {
            model.r[row].x = d->model.m[row][0];
            model.r[row].y = d->model.m[row][1];
            model.r[row].z = d->model.m[row][2];
            model.r[row].w = d->model.m[row][3];
        }
        model.r[3].w = 1;
        Mtx_Multiply(&mvp, &pv, &model);
        for (b = 0; b < d->batchCount; b++) {
            const bc_batch *batch = &d->batches[b];
            int count = batch->count * 3, first;
            gpu_vertex *out;
            if (!count) continue;
            if ((first = reserve(count)) < 0) return; /* frame buffer full: drop the rest */
            out = frameVertices[frameBuffer] + first;
            for (k = 0; k < count; k++) {
                const bc_vertex *in = &d->vertices[batch->first + k];
                float l = in->light * lightScale;
                transform(&mvp, in->x, in->y, in->z, out[k].pos);
                if (viewMode == 1 || viewMode == 3) out[k].pos[0] = -out[k].pos[0]; /* clip x, y: turned/mirrored view */
                if (viewMode == 1 || viewMode == 2) out[k].pos[1] = -out[k].pos[1];
                out[k].tc[0] = in->u * uvScale * (texMode >= 2 ? -1 : 1);
                out[k].tc[1] = in->v * uvScale * (texMode & 1 ? -1 : 1);
                out[k].clr[0] = out[k].clr[1] = out[k].clr[2] = l;
                out[k].clr[3] = 1;
            }
            C3D_TexBind(0, &surfaceTex[batch->surface]);
            C3D_DrawArrays(GPU_TRIANGLES, first, count);
            if (limit) return;
        }
    }
}

static float stick(int v) {
    float f;
    if (v > -STICK_DEAD && v < STICK_DEAD) return 0;
    f = (v - (v > 0 ? STICK_DEAD : -STICK_DEAD)) / (float)(STICK_FULL - STICK_DEAD);
    return f > 1 ? 1 : f < -1 ? -1 : f;
}

static void read_input(bc_fp_input *in) {
    static const struct { u32 ctr; unsigned bc; } map[] = {
        {KEY_A, BC_KEY_A}, {KEY_B, BC_KEY_B}, {KEY_X, BC_KEY_X}, {KEY_Y, BC_KEY_Y},
        {KEY_L, BC_KEY_L}, {KEY_R, BC_KEY_R}, {KEY_START, BC_KEY_START}, {KEY_SELECT, BC_KEY_SELECT},
        {KEY_DUP, BC_KEY_UP}, {KEY_DDOWN, BC_KEY_DOWN}, {KEY_DLEFT, BC_KEY_LEFT}, {KEY_DRIGHT, BC_KEY_RIGHT},
    };
    u32 down, held;
    circlePosition pad;
    unsigned i;
    hidScanInput();
    down = hidKeysDown();
    held = hidKeysHeld();
    memset(in, 0, sizeof *in);
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (down & map[i].ctr) in->down |= map[i].bc;
        if (held & map[i].ctr) in->held |= map[i].bc;
    }
    hidCircleRead(&pad);
    in->moveX = stick(pad.dx);
    in->moveY = stick(pad.dy);
    if (held & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        in->touchDown = (down & KEY_TOUCH) != 0;
        in->touching = 1;
        in->tx = t.px;
        in->ty = t.py;
    }
}

int main(void) {
    static bc_fp game;
    bc_canvas hud = {hudPixels, 400, 240, 400}, bottom = {bottomPixels, 320, 240, 320};
    C3D_TexEnv *env;
    C3D_AttrInfo *attr;
    u64 last;
    int i, frames = 0;

    gfxInitDefault();
    gfxSet3D(false);
    consoleInit(GFX_BOTTOM, NULL);
    step("Black Circuit 3D (walk test)");
    hidScanInput();
    noFog = (hidKeysHeld() & KEY_L) != 0;
    noView = (hidKeysHeld() & KEY_R) != 0;
    if (noFog) step("test: fog off (L held)");
    if (noView) step("test: 3D view off (R held)");
    step("graphics...");
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2)) { fail("C3D_Init failed"); gfxExit(); return 0; }
    build_morton();
    build_fog();

    topTarget = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(topTarget, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    bottomTarget = C3D_RenderTargetCreate(240, 320, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(bottomTarget, GFX_BOTTOM, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

    step("shader...");
    shaderDvlb = DVLB_ParseFile((u32 *)pass_shbin, pass_shbin_size);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &shaderDvlb->DVLE[0]);
    C3D_BindProgram(&program);

    attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 4); /* v0 clip-space position */
    AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 2); /* v1 texture coordinates */
    AttrInfo_AddLoader(attr, 2, GPU_FLOAT, 4); /* v2 colour */

    /* colour = texture x vertex colour x 2: textures are lit for light 77, vertex colour is light / 154 */
    env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    C3D_TexEnvScale(env, C3D_RGB, GPU_TEVSCALE_2);
    C3D_CullFace(GPU_CULL_NONE);

    step("textures...");
    for (i = 0; i < BC_SURFACE_COUNT && i < 64; i++) {
        if (!C3D_TexInit(&surfaceTex[i], 64, 64, GPU_RGB565)) { fail("out of texture memory"); C3D_Fini(); gfxExit(); return 0; }
        memcpy(surfaceTex[i].data, BC_TEX_3DS[i], 64 * 64 * 2);
        C3D_TexFlush(&surfaceTex[i]);
        C3D_TexSetFilter(&surfaceTex[i], GPU_LINEAR, GPU_NEAREST);
        C3D_TexSetWrap(&surfaceTex[i], GPU_REPEAT, GPU_REPEAT);
    }
    if (!C3D_TexInit(&hudTex, 512, 256, GPU_RGBA5551) || !C3D_TexInit(&bottomTex, 512, 256, GPU_RGB565)) {
        fail("out of texture memory");
        C3D_Fini();
        gfxExit();
        return 0;
    }
    C3D_TexSetFilter(&hudTex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetFilter(&bottomTex, GPU_NEAREST, GPU_NEAREST);

    for (i = 0; i < 2; i++) frameVertices[i] = linearAlloc(FRAME_VERTICES * sizeof(gpu_vertex));
    if (!frameVertices[0] || !frameVertices[1]) { fail("out of linear memory"); C3D_Fini(); gfxExit(); return 0; }

    step("building the site...");
    bc_fp_init(&game, pool, POOL_VERTICES, (uint32_t)osGetTime());
    {
        int built = 0;
        for (i = 0; i < BC_ROOMS; i++) built += game.site.tile[i].built;
        printf("site: %d rooms walkable, %d vertices%s\n", built, game.site.poolUsed, game.site.full ? " (POOL FULL)" : "");
    }
    {
        bc_camera cam;
        int n = bc_fp_view(&game, draws, MAX_DRAWS, &cam, BC_FP_TAN_HALF_Y * 400.f / 240.f), batches = 0, b;
        for (i = 0; i < n; i++)
            for (b = 0; b < draws[i].batchCount; b++) batches += draws[i].batches[b].count > 0;
        printf("first view: %d items, %d draw calls, %d tris\n", n, batches, game.drawn);
    }
    step("first frame... (if this stays, the GPU stalled)");
    /* hand the bottom screen back to the GPU; the log stays up until a frame is shown */
    gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    last = osGetTime();

    while (aptMainLoop()) {
        bc_fp_input in;
        u64 now = osGetTime();
        int elapsed = (int)(now - last);
        last = now;
        read_input(&in);
        if (game.mode == BC_FP_TITLE && (in.down & BC_KEY_SELECT)) break; /* SELECT on the title exits */
        if (in.down & BC_KEY_X) layerMode = (layerMode + 1) & 3;
        if (in.down & BC_KEY_Y) texMode = (texMode + 1) & 3;
        if (in.down & BC_KEY_R) viewMode = (viewMode + 1) & 3;
        bc_fp_update(&game, &in, elapsed);

        bc_fp_draw_overlay(&game, &hud);
        {
            char modes[48];
            snprintf(modes, sizeof modes, "X 2D:%d  Y TEX:%d  R VIEW:%d", layerMode, texMode, viewMode);
            bc_fill(&hud, 96, 56, 208, 14, BC_RGB(16, 20, 18));
            bc_text(&hud, 100, 59, modes, BC_RGB(255, 214, 90), 1);
        }
        bc_fp_draw_bottom(&game, &bottom);
        {
            char modes[48];
            snprintf(modes, sizeof modes, "X 2D:%d  Y TEX:%d  R VIEW:%d", layerMode, texMode, viewMode);
            bc_fill(&bottom, 56, 112, 208, 14, BC_RGB(16, 20, 18));
            bc_text(&bottom, 60, 115, modes, BC_RGB(255, 214, 90), 1);
        }
        swizzle(hudPixels, 400, 240, &hudTex, 1);
        swizzle(bottomPixels, 320, 240, &bottomTex, 0);

        /* Wait for the last frame, but give up after 3 s and say so: a stalled GPU
           otherwise freezes the whole system with no clue. */
        if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW | C3D_FRAME_NONBLOCK)) {
            u64 start = osGetTime();
            int ok = 0;
            while (!(ok = C3D_FrameBegin(C3D_FRAME_SYNCDRAW | C3D_FRAME_NONBLOCK)) && osGetTime() - start < 3000)
                svcSleepThread(2000000);
            if (!ok) {
                gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES);
                gfxSetDoubleBuffering(GFX_BOTTOM, false);
                consoleInit(GFX_BOTTOM, NULL);
                printf("GPU STALLED in frame %d\n", frames);
                if (frames <= STAGES) printf("stage %s\n", STAGE[frames]);
                printf("fog %s, 3D view %s\n", noFog ? "off (L)" : "on", noView ? "off (R)" : "on");
                printf("view: %d tris\n", game.drawn);
                fail("the graphics chip stopped");
                gfxExit();
                return 0;
            }
        }
        frames++;
        frameUsed = 0;
        bind_frame_vertices();
        C3D_RenderTargetClear(topTarget, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
        C3D_RenderTargetClear(bottomTarget, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
        C3D_FrameDrawOn(topTarget);
        if (!noView && frames >= 3) draw_view(&game, !noFog && frames >= 5, frames == 3);
        if (frames >= 2) draw_layer(&hudTex, 400, 240);
        C3D_FrameDrawOn(bottomTarget);
        if (frames >= 2) draw_layer(&bottomTex, 320, 240);
        /* the GPU reads this frame's vertices once the frame is submitted */
        GSPGPU_FlushDataCache(frameVertices[frameBuffer], frameUsed * sizeof(gpu_vertex));
        C3D_FrameEnd(0);
        frameBuffer ^= 1;
    }

    linearFree(frameVertices[0]);
    linearFree(frameVertices[1]);
    C3D_Fini();
    gfxExit();
    return 0;
}
