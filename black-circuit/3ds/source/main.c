/*
 * Black Circuit: Site Director - Nintendo 3DS adapter (libctru + Citro3D).
 *
 * Top screen (400x240): the site map, or a room's CCTV feed drawn by the GPU
 * from the shared mesh data with the software-drawn overlay on top as a texture.
 * Bottom screen (320x240): the shared touch console, uploaded as a texture.
 * The rules, screen flow and 2D drawing live in core/ and shared/.
 */
#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "feed_shbin.h"
#include "../../core/bc_core.h"
#include "../../shared/bc_app.h"
#include "../../shared/bc_assets.h"
#include "../../shared/bc_render.h"
#include "../../shared/bc_sound.h"

#define SAVE_DIR "sdmc:/3ds"
#define SAVE_PATH "sdmc:/3ds/BlackCircuitDirector.sav"

#define DISPLAY_TRANSFER_FLAGS                                                                          \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |                    \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |     \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

#define CLEAR_COLOR 0x081010FF /* matches the feed background 0x0882 */

#define MAX_ACTOR_VERTICES 24000
#define MAX_ACTOR_BATCHES 512

/* ------------------------------------------------------------------ GPU state */
static DVLB_s *shaderDvlb;
static shaderProgram_s program;
static int uProjection, uScale;
static C3D_RenderTarget *topTarget, *bottomTarget;
static C3D_Tex surfaceTex[BC_MAX_SURFACES];
static C3D_Tex hudTex, bottomTex;

/* Static meshes copied to linear memory once. */
typedef struct {
    const bc_mesh *source;
    bc_vertex *gpu;
} gpu_mesh;
static gpu_mesh gpuMeshes[40];
static int gpuMeshCount;

/* Actor vertices, rebuilt every frame (double buffered). */
static bc_vertex *actorVertices[2];
static bc_batch actorBatches[MAX_ACTOR_BATCHES];
static int actorBuffer;

/* 2D layers */
static bc_vertex *quadVertices; /* two quads: hud, bottom */
static uint16_t hudPixels[400 * 240], bottomPixels[320 * 240];

/* ------------------------------------------------------------------ helpers */
static int mesh_vertex_count(const bc_mesh *m) {
    int b, n = 0;
    for (b = 0; b < m->batchCount; b++) {
        int end = m->batches[b].first + m->batches[b].count * 3;
        if (end > n) n = end;
    }
    return n;
}

static bc_vertex *upload_mesh(const bc_mesh *m) {
    int i, count;
    bc_vertex *gpu;
    for (i = 0; i < gpuMeshCount; i++)
        if (gpuMeshes[i].source == m) return gpuMeshes[i].gpu;
    count = mesh_vertex_count(m);
    if (!count || gpuMeshCount >= (int)(sizeof gpuMeshes / sizeof gpuMeshes[0])) return 0;
    gpu = linearAlloc(count * sizeof(bc_vertex));
    if (!gpu) return 0;
    memcpy(gpu, m->vertices, count * sizeof(bc_vertex));
    GSPGPU_FlushDataCache(gpu, count * sizeof(bc_vertex));
    gpuMeshes[gpuMeshCount].source = m;
    gpuMeshes[gpuMeshCount].gpu = gpu;
    gpuMeshCount++;
    return gpu;
}

static void bind_vertices(const bc_vertex *v) {
    C3D_BufInfo *buf = C3D_GetBufInfo();
    BufInfo_Init(buf);
    /* attribute order in memory: position(0), uv(1), normal(3, unused), light(2) */
    BufInfo_Add(buf, v, sizeof(bc_vertex), 4, 0x2310);
}

static void draw_batches(const bc_vertex *v, const bc_batch *batches, int count) {
    int b;
    if (!v) return;
    bind_vertices(v);
    for (b = 0; b < count; b++) {
        if (!batches[b].count) continue;
        C3D_TexBind(0, &surfaceTex[batches[b].surface]);
        C3D_DrawArrays(GPU_TRIANGLES, batches[b].first, batches[b].count * 3);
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

/* Canvas row y becomes texture row y (t = y / height). alpha: RGB565 -> RGBA5551 with 0 transparent. */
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

static void set_quad(bc_vertex *q, int w, int h) {
    /* two triangles covering (0,0)-(w,h); uv in pixels */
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

static void draw_layer(const bc_vertex *quad, C3D_Tex *tex, int w, int h) {
    C3D_Mtx ortho;
    Mtx_OrthoTilt(&ortho, 0, (float)w, (float)h, 0, -1, 1, true);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProjection, &ortho);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, 1.f / tex->width, 1.f / tex->height, .5f, 0);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(true, GPU_GREATER, 0);
    C3D_TexBind(0, tex);
    bind_vertices(quad);
    C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
}

/* ------------------------------------------------------------------ 3D feed */
static void draw_feed(const bc_app *app) {
    static bc_feed feed;
    C3D_Mtx projection, view, mvp;
    const bc_camera *c;
    int i;
    feed.vertices = actorVertices[actorBuffer];
    feed.maxVertices = MAX_ACTOR_VERTICES;
    feed.batches = actorBatches;
    feed.maxBatches = MAX_ACTOR_BATCHES;
    bc_feed_build(&feed, app, 400.f / 240.f);
    if (!feed.scene) return; /* the site map covers the screen */
    c = &feed.camera;

    Mtx_PerspTilt(&projection, 2 * atanf(feed.tanHalfY), C3D_AspectRatioTop, .1f, 60.f, false);
    /* view: rows right, up, -forward; positions arrive in 1/1024 units */
    Mtx_Zeros(&view);
    {
        const float k = 1.f / BC_POS_ONE;
        const float *r[3] = {c->right, c->up, c->forward};
        int row;
        for (row = 0; row < 3; row++) {
            float sign = row == 2 ? -1.f : 1.f;
            view.r[row].x = sign * r[row][0] * k;
            view.r[row].y = sign * r[row][1] * k;
            view.r[row].z = sign * r[row][2] * k;
            view.r[row].w = -sign * (r[row][0] * c->eye[0] + r[row][1] * c->eye[1] + r[row][2] * c->eye[2]);
        }
        view.r[3].w = 1;
    }
    Mtx_Multiply(&mvp, &projection, &view);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProjection, &mvp);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, 1.f / (BC_UV_ONE * BC_TEX_SIZE), 1.f / (BC_UV_ONE * BC_TEX_SIZE), 1.f / 154.f, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);

    for (i = 0; i < feed.staticCount; i++)
        draw_batches(upload_mesh(feed.statics[i]), feed.statics[i]->batches, feed.statics[i]->batchCount);
    if (feed.vertexCount) {
        GSPGPU_FlushDataCache(feed.vertices, feed.vertexCount * sizeof(bc_vertex));
        draw_batches(feed.vertices, feed.batches, feed.batchCount);
        actorBuffer ^= 1;
    }
}

/* ------------------------------------------------------------------ audio */
static int audioReady;
static int16_t *soundBuffer[2];
static ndspWaveBuf waveBuf[2];
static int soundNext;
#define SOUND_RATE 22050

static void audio_init(void) {
    float mix[12] = {1, 1};
    int i;
    if (R_FAILED(ndspInit())) return; /* no DSP firmware dump: play silently */
    ndspSetOutputMode(NDSP_OUTPUT_MONO);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SOUND_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetMix(0, mix);
    for (i = 0; i < 2; i++) {
        soundBuffer[i] = linearAlloc(SOUND_RATE * sizeof(int16_t));
        if (!soundBuffer[i]) return;
    }
    audioReady = 1;
}

static void audio_play(int cue) {
    int n;
    ndspWaveBuf *wb;
    if (!audioReady || !cue) return;
    ndspChnWaveBufClear(0);
    wb = &waveBuf[soundNext];
    n = bc_sound_render(cue, soundBuffer[soundNext], SOUND_RATE, SOUND_RATE);
    if (n <= 0) return;
    memset(wb, 0, sizeof *wb);
    wb->data_vaddr = soundBuffer[soundNext];
    wb->nsamples = n;
    DSP_FlushDataCache(soundBuffer[soundNext], n * sizeof(int16_t));
    ndspChnWaveBufAdd(0, wb);
    soundNext ^= 1;
}

/* ------------------------------------------------------------------ save */
/* The save is the whole campaign state, written at the end of each day and on quit. */
static void *load_save(int *size) {
    static unsigned char data[sizeof(((bc_app *)0)->saved)];
    FILE *f = fopen(SAVE_PATH, "rb");
    *size = 0;
    if (!f) return 0;
    *size = (int)fread(data, 1, sizeof data, f);
    fclose(f);
    return data;
}

static void write_save(const bc_app *app) {
    FILE *f;
    mkdir(SAVE_DIR, 0777);
    f = fopen(SAVE_PATH, "wb");
    if (!f) return;
    fwrite(bc_app_save_data(app), 1, (size_t)bc_app_save_size(), f);
    fclose(f);
}

/* ------------------------------------------------------------------ input */
static volatile int suspended;
static aptHookCookie hookCookie;
static void apt_hook(APT_HookType hook, void *param) {
    (void)param;
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP) suspended = 1;
}

static void read_input(bc_input *in) {
    u32 down, held;
    static const struct { u32 ctr; unsigned bc; } map[] = {
        {KEY_A, BC_KEY_A}, {KEY_B, BC_KEY_B}, {KEY_X, BC_KEY_X}, {KEY_Y, BC_KEY_Y},
        {KEY_L, BC_KEY_L}, {KEY_R, BC_KEY_R}, {KEY_START, BC_KEY_START}, {KEY_SELECT, BC_KEY_SELECT},
        {KEY_UP, BC_KEY_UP}, {KEY_DOWN, BC_KEY_DOWN}, {KEY_LEFT, BC_KEY_LEFT}, {KEY_RIGHT, BC_KEY_RIGHT},
    };
    unsigned i;
    hidScanInput();
    down = hidKeysDown();
    held = hidKeysHeld();
    memset(in, 0, sizeof *in);
    for (i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (down & map[i].ctr) in->down |= map[i].bc;
        if (held & map[i].ctr) in->held |= map[i].bc;
    }
    if (held & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        in->touchDown = (down & KEY_TOUCH) != 0;
        in->touching = 1;
        in->tx = t.px;
        in->ty = t.py;
    }
    if (suspended) {
        in->suspend = 1;
        suspended = 0;
    }
}

/* ------------------------------------------------------------------ main */
int main(void) {
    static bc_app app;
    bc_canvas hud = {hudPixels, 400, 240, 400}, bottom = {bottomPixels, 320, 240, 320};
    C3D_TexEnv *env;
    C3D_AttrInfo *attr;
    u64 last;
    int i;

    gfxInitDefault();
    gfxSet3D(false);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2);
    aptHook(&hookCookie, apt_hook, NULL);
    audio_init();
    build_morton();

    topTarget = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(topTarget, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    bottomTarget = C3D_RenderTargetCreate(240, 320, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(bottomTarget, GFX_BOTTOM, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

    shaderDvlb = DVLB_ParseFile((u32 *)feed_shbin, feed_shbin_size);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &shaderDvlb->DVLE[0]);
    C3D_BindProgram(&program);
    uProjection = shaderInstanceGetUniformLocation(program.vertexShader, "projection");
    uScale = shaderInstanceGetUniformLocation(program.vertexShader, "scale");

    attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_SHORT, 3);         /* v0 position */
    AttrInfo_AddLoader(attr, 1, GPU_SHORT, 2);         /* v1 uv */
    AttrInfo_AddLoader(attr, 2, GPU_UNSIGNED_BYTE, 1); /* v2 light */
    AttrInfo_AddLoader(attr, 3, GPU_BYTE, 3);          /* v3 normal, unused */

    /* colour = texture * vertex colour * 2: textures are lit for light 77, vertex colour is light / 154 */
    env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    C3D_TexEnvScale(env, C3D_RGB, GPU_TEVSCALE_2);
    C3D_CullFace(GPU_CULL_NONE); /* rooms are culled at export, actors on the CPU */

    for (i = 0; i < BC_SURFACE_COUNT && i < BC_MAX_SURFACES; i++) {
        C3D_TexInit(&surfaceTex[i], 64, 64, GPU_RGB565);
        memcpy(surfaceTex[i].data, BC_TEX_3DS[i], 64 * 64 * 2);
        C3D_TexFlush(&surfaceTex[i]);
        C3D_TexSetFilter(&surfaceTex[i], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&surfaceTex[i], GPU_REPEAT, GPU_REPEAT);
    }
    C3D_TexInit(&hudTex, 512, 256, GPU_RGBA5551);
    C3D_TexSetFilter(&hudTex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexInit(&bottomTex, 512, 256, GPU_RGB565);
    C3D_TexSetFilter(&bottomTex, GPU_NEAREST, GPU_NEAREST);

    for (i = 0; i < 2; i++) actorVertices[i] = linearAlloc(MAX_ACTOR_VERTICES * sizeof(bc_vertex));
    quadVertices = linearAlloc(12 * sizeof(bc_vertex));
    set_quad(quadVertices, 400, 240);
    set_quad(quadVertices + 6, 320, 240);
    GSPGPU_FlushDataCache(quadVertices, 12 * sizeof(bc_vertex));

    {
        int size;
        const void *save = load_save(&size);
        bc_app_init(&app, 320, 240, save, size, (uint32_t)osGetTime());
    }
    last = osGetTime();

    while (aptMainLoop()) {
        bc_input in;
        u64 now = osGetTime();
        int elapsed = (int)(now - last);
        last = now;
        read_input(&in);
        if (app.mode == BC_MODE_TITLE && (in.down & BC_KEY_SELECT)) break; /* SELECT on the title exits */
        bc_app_update(&app, &in, elapsed);
        audio_play(bc_app_take_cue(&app));
        if (app.saveNeeded) {
            write_save(&app);
            app.saveNeeded = 0;
        }

        bc_draw_top(&app, &hud, 0, 0, 240);
        bc_draw_bottom(&app, &bottom);
        swizzle(hudPixels, 400, 240, &hudTex, 1);
        swizzle(bottomPixels, 320, 240, &bottomTex, 0);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C3D_RenderTargetClear(topTarget, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
        C3D_RenderTargetClear(bottomTarget, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
        C3D_FrameDrawOn(topTarget);
        draw_feed(&app);
        draw_layer(quadVertices, &hudTex, 400, 240);
        C3D_FrameDrawOn(bottomTarget);
        draw_layer(quadVertices + 6, &bottomTex, 320, 240);
        C3D_FrameEnd(0);
    }

    if (audioReady) ndspExit();
    C3D_Fini();
    gfxExit();
    return 0;
}
