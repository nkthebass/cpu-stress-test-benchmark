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

#include "feed_shbin.h"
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
static int uProjection, uScale;
static C3D_RenderTarget *topTarget, *bottomTarget;
static C3D_Tex surfaceTex[64];
static C3D_Tex hudTex, bottomTex;
static C3D_FogLut fogLut;
/* What the GPU reads: bc_vertex padded to 16 bytes, so every attribute and every
   vertex starts on a 4-byte boundary (bc_vertex itself is 14 bytes). */
typedef struct {
    int16_t x, y, z, w;
    int16_t u, v;
    uint8_t light, pad[3];
} gpu_vertex;

static gpu_vertex *quadVertices;
static uint16_t hudPixels[400 * 240], bottomPixels[320 * 240];
static bc_draw draws[MAX_DRAWS];
static bc_vertex pool[POOL_VERTICES]; /* the site mesh as built */
static gpu_vertex *gpuPool;            /* the same, padded, in GPU-readable memory */
static int noFog, noView;              /* test switches: hold L / R while starting */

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

static void bind_vertices(const gpu_vertex *v) {
    C3D_BufInfo *buf = C3D_GetBufInfo();
    BufInfo_Init(buf);
    /* attribute order in memory: position(0), uv(1), light(2) */
    BufInfo_Add(buf, v, sizeof(gpu_vertex), 3, 0x210);
}

static void to_gpu(gpu_vertex *out, const bc_vertex *in, int count) {
    int i;
    for (i = 0; i < count; i++) {
        memset(&out[i], 0, sizeof out[i]);
        out[i].x = in[i].x;
        out[i].y = in[i].y;
        out[i].z = in[i].z;
        out[i].u = in[i].u;
        out[i].v = in[i].v;
        out[i].light = in[i].light;
    }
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

static void set_quad(gpu_vertex *q, int w, int h) {
    static const int corner[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
    int i;
    memset(q, 0, 6 * sizeof *q);
    for (i = 0; i < 6; i++) {
        q[i].x = (int16_t)(corner[i][0] * w);
        q[i].y = (int16_t)(corner[i][1] * h);
        q[i].u = (int16_t)(corner[i][0] * w);
        q[i].v = (int16_t)(corner[i][1] * h);
        q[i].light = 1;
    }
}

static void draw_layer(const gpu_vertex *quad, C3D_Tex *tex, int w, int h) {
    C3D_Mtx ortho;
    Mtx_OrthoTilt(&ortho, 0, (float)w, (float)h, 0, -1, 1, true);
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProjection, &ortho);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, 1.f / tex->width, 1.f / tex->height, .5f, 0);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(true, GPU_GREATER, 0);
    C3D_TexBind(0, tex);
    bind_vertices(quad);
    C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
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

/* limit: draw only the first item's first batch (a test stage). */
static void draw_view(bc_fp *g, int fog, int limit) {
    C3D_Mtx projection, view, pv, model, mvp;
    bc_camera c;
    int n, i, row, b;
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
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, 1.f / (BC_UV_ONE * BC_TEX_SIZE), 1.f / (BC_UV_ONE * BC_TEX_SIZE), 1.f / 154.f, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    if (!fog) {
        C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    } else {
        C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false);
        C3D_FogColor(FOG_COLOR);
        C3D_FogLutBind(&fogLut);
    }
    bind_vertices(gpuPool);
    for (i = 0; i < n; i++) {
        const bc_draw *d = &draws[i];
        int base = (int)(d->vertices - pool);
        if (base < 0 || base >= POOL_VERTICES) continue; /* only the site pool is drawn */
        Mtx_Zeros(&model);
        for (row = 0; row < 3; row++) {
            model.r[row].x = d->model.m[row][0];
            model.r[row].y = d->model.m[row][1];
            model.r[row].z = d->model.m[row][2];
            model.r[row].w = d->model.m[row][3];
        }
        model.r[3].w = 1;
        Mtx_Multiply(&mvp, &pv, &model);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProjection, &mvp);
        /* The buffer is bound once at the pool's start; tiles are reached by index. */
        for (b = 0; b < d->batchCount; b++) {
            if (!d->batches[b].count) continue;
            C3D_TexBind(0, &surfaceTex[d->batches[b].surface]);
            C3D_DrawArrays(GPU_TRIANGLES, base + d->batches[b].first, d->batches[b].count * 3);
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
    shaderDvlb = DVLB_ParseFile((u32 *)feed_shbin, feed_shbin_size);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &shaderDvlb->DVLE[0]);
    C3D_BindProgram(&program);
    uProjection = shaderInstanceGetUniformLocation(program.vertexShader, "projection");
    uScale = shaderInstanceGetUniformLocation(program.vertexShader, "scale");

    attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_SHORT, 4);         /* v0 position (w unused: the shader sets 1) */
    AttrInfo_AddLoader(attr, 1, GPU_SHORT, 2);         /* v1 uv */
    AttrInfo_AddLoader(attr, 2, GPU_UNSIGNED_BYTE, 4); /* v2 light, then padding */

    /* colour = texture * vertex colour * 2: textures are lit for light 77, vertex colour is light / 154 */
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

    quadVertices = linearAlloc(12 * sizeof(gpu_vertex));
    gpuPool = linearAlloc(POOL_VERTICES * sizeof(gpu_vertex));
    if (!quadVertices || !gpuPool) { fail("out of linear memory"); C3D_Fini(); gfxExit(); return 0; }
    set_quad(quadVertices, 400, 240);
    set_quad(quadVertices + 6, 320, 240);
    GSPGPU_FlushDataCache(quadVertices, 12 * sizeof(gpu_vertex));

    /* The site mesh is built once, then copied padded into GPU-readable memory. */
    step("building the site...");
    bc_fp_init(&game, pool, POOL_VERTICES, (uint32_t)osGetTime());
    to_gpu(gpuPool, pool, game.site.poolUsed);
    GSPGPU_FlushDataCache(gpuPool, POOL_VERTICES * sizeof(gpu_vertex));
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
        bc_fp_update(&game, &in, elapsed);

        bc_fp_draw_overlay(&game, &hud);
        bc_fp_draw_bottom(&game, &bottom);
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
        C3D_RenderTargetClear(topTarget, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
        C3D_RenderTargetClear(bottomTarget, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
        C3D_FrameDrawOn(topTarget);
        if (!noView && frames >= 3) draw_view(&game, !noFog && frames >= 5, frames == 3);
        if (frames >= 2) draw_layer(quadVertices, &hudTex, 400, 240);
        C3D_FrameDrawOn(bottomTarget);
        if (frames >= 2) draw_layer(quadVertices + 6, &bottomTex, 320, 240);
        C3D_FrameEnd(0);
    }

    linearFree(gpuPool);
    linearFree(quadVertices);
    C3D_Fini();
    gfxExit();
    return 0;
}
