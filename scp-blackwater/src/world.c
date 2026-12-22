/* The Blackwater floor plan turned into a 3D facility: rooms on a 9 m grid,
   doors in shared walls, baked lighting, props, collision, pathing and
   portal visibility. */
#include "game.h"
#include "mapdata.h"

Room  rooms[MAP_ROOMS];
Door  doors[MAP_EDGES];
int   nrooms, ndoors;
#define MAX_WALLS 16384
Box2  walls[MAX_WALLS];
int   nwalls;
int   g_flags;
int   g_card;
int   map_start_room = MAP_START, map_exit_rooms[2];
int   map_grid_w, map_grid_h;

const MapRoom *map_room_def(int i) { return &map_rooms[i]; }
int room_by_id(const char *id) { int i; for (i = 0; i < nrooms; i++) if (strcmp(map_rooms[i].id, id) == 0) return i; return -1; }
V3 room_center(int r) { return v3((rooms[r].x0 + rooms[r].x1) / 2, 0, (rooms[r].z0 + rooms[r].z1) / 2); }
/* a spot at least m inside room r that is clear of furniture: people spawn there and walk to it */
V3 room_random_point(int r, float m) {
    V3 p, q;
    int t;
    for (t = 0; ; t++) {
        p = v3(rooms[r].x0 + m + frand() * (rooms[r].x1 - rooms[r].x0 - 2*m), 0,
               rooms[r].z0 + m + frand() * (rooms[r].z1 - rooms[r].z0 - 2*m));
        q = p;
        collide_move(&q, 0.35f, 1);
        if (fabsf(q.x - p.x) < 0.001f && fabsf(q.z - p.z) < 0.001f) return p;
        if (t >= 15) return q;   /* crowded: take the pushed-out spot */
    }
}
/* case-insensitive: does the room name contain s / equal s */
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int name_has(int r, const char *s) {
    const char *n = map_rooms[r].name;
    for (; *n; n++) {
        int i = 0;
        while (s[i] && lower((unsigned char)n[i]) == lower((unsigned char)s[i])) i++;
        if (!s[i]) return 1;
    }
    return 0;
}
static int name_eq(int r, const char *s) { return strlen(map_rooms[r].name) == strlen(s) && name_has(r, s); }
/* stable pseudo-random numbers for set dressing (never rand(): the facility is the same every run) */
static unsigned hash2(unsigned a, unsigned b) {
    unsigned h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2));
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return h;
}

static void add_wall(float x0, float z0, float x1, float z1) {
    if (nwalls >= MAX_WALLS) return;
    walls[nwalls].x0 = x0 < x1 ? x0 : x1; walls[nwalls].x1 = x0 < x1 ? x1 : x0;
    walls[nwalls].z0 = z0 < z1 ? z0 : z1; walls[nwalls].z1 = z0 < z1 ? z1 : z0;
    walls[nwalls].glass = 0;
    nwalls++;
}
/* glass blocks movement but not sight */
static void add_glass(float x0, float z0, float x1, float z1) {
    add_wall(x0, z0, x1, z1);
    if (nwalls) walls[nwalls - 1].glass = 1;
}

/* ---------------- spatial grid: walls per 4.5 m cell, room per cell ---------------- */
static int *wg_start, *wg_list, wg_w, wg_h;
static short *cell_room;
static int wg_cell(float v, int n) { int c = (int)floorf(v / CELL); return c < 0 ? 0 : c >= n ? n - 1 : c; }
static void build_grids(void) {
    int i, x, z, total = 0;
    int *cnt;
    wg_w = map_grid_w + 1; wg_h = map_grid_h + 1;
    cnt = (int *)calloc(wg_w * wg_h, sizeof(int));
    wg_start = (int *)calloc(wg_w * wg_h + 1, sizeof(int));
    for (i = 0; i < nwalls; i++)
        for (z = wg_cell(walls[i].z0 - 0.6f, wg_h); z <= wg_cell(walls[i].z1 + 0.6f, wg_h); z++)
            for (x = wg_cell(walls[i].x0 - 0.6f, wg_w); x <= wg_cell(walls[i].x1 + 0.6f, wg_w); x++) { cnt[z * wg_w + x]++; total++; }
    for (i = 0; i < wg_w * wg_h; i++) wg_start[i + 1] = wg_start[i] + cnt[i];
    wg_list = (int *)malloc(sizeof(int) * (total + 1));
    memset(cnt, 0, sizeof(int) * wg_w * wg_h);
    for (i = 0; i < nwalls; i++)
        for (z = wg_cell(walls[i].z0 - 0.6f, wg_h); z <= wg_cell(walls[i].z1 + 0.6f, wg_h); z++)
            for (x = wg_cell(walls[i].x0 - 0.6f, wg_w); x <= wg_cell(walls[i].x1 + 0.6f, wg_w); x++) {
                int c = z * wg_w + x;
                wg_list[wg_start[c] + cnt[c]++] = i;
            }
    free(cnt);
    cell_room = (short *)malloc(sizeof(short) * wg_w * wg_h);
    for (i = 0; i < wg_w * wg_h; i++) cell_room[i] = -1;
    for (i = 0; i < nrooms; i++) {
        const MapRoom *m = &map_rooms[i];
        for (z = m->y; z < m->y + m->h; z++) for (x = m->x; x < m->x + m->w; x++) cell_room[z * wg_w + x] = (short)i;
    }
}

/* ---------------- textures used by the world ---------------- */
static GLuint T_wall, T_stone, T_wallblue, T_wallwarm, T_wallpale, T_floor, T_ceiling, T_dark, T_steel, T_edge,
              T_lead, T_rubber, T_amber, T_hazard, T_panel, T_desk, T_document, T_sheet, T_grate, T_toxic,
              T_monitor, T_door, T_heavydoor, T_red, T_green, T_blue, T_tan, T_olive, T_gun, T_sign[13], T_signb[5],
              T_suit, T_flesh, T_orange, T_stained, T_tar;
static void load_world_textures(void) {
    int i; char n[16];
    T_wall = tex_load("bc_wall", 2); T_stone = tex_load("bc_stone", 2); T_wallblue = tex_load("bc_wallblue", 2);
    T_wallwarm = tex_load("bc_wallwarm", 2); T_wallpale = tex_load("bc_wallpale", 2); T_floor = tex_load("bc_floor", 2);
    T_ceiling = tex_load("bc_ceiling", 2); T_dark = tex_load("bc_dark", 2); T_steel = tex_load("bc_steel", 2);
    T_edge = tex_load("bc_edge", 2); T_lead = tex_load("bc_lead", 2); T_rubber = tex_load("bc_rubber", 2);
    T_amber = tex_load("bc_amber", 2); T_hazard = tex_load("bc_hazard", 2); T_panel = tex_load("bc_panel", 2);
    T_desk = tex_load("bc_desk", 2); T_document = tex_load("bc_document", 2);
    T_sheet = tex_load("bc_sheet", 2); T_grate = tex_load("bc_grate", 2); T_toxic = tex_load("bc_toxic", 2);
    T_monitor = tex_load("bc_monitor", 2); T_door = tex_load("bc_door", 2); T_heavydoor = tex_load("bc_heavydoor", 2);
    T_red = tex_load("bc_red", 2); T_green = tex_load("bc_green", 2); T_blue = tex_load("bc_blue", 2);
    T_tan = tex_load("bc_tan", 2); T_olive = tex_load("bc_olive", 2); T_gun = tex_load("bc_gun", 2);
    T_suit = tex_load("bc_suit", 2); T_flesh = tex_load("bc_flesh", 2); T_orange = tex_load("bc_orange", 2);
    T_stained = tex_load("bc_stained", 2); T_tar = tex_load("bc_tar", 2);
    for (i = 0; i < 13; i++) { sprintf(n, "bc_sign%d", i); T_sign[i] = tex_load(n, 2); }
    for (i = 0; i < 5; i++) { sprintf(n, "bc_signb%d", i); T_signb[i] = tex_load(n, 2); }
}

/* ---------------- the look of each zone ---------------- */
enum { FX_TROFFER, FX_TUBES, FX_PANEL, FX_CAGE, FX_SODIUM };
typedef struct {
    GLuint wall, floor, ceil, stripe;
    float amb[3], lamp[3], glow[3];   /* shadow fill, lamp light (with power), fitting colour */
    float wain;                       /* shade of the lower wall */
    int fixture;
} Style;
static void set3(float *d, float a, float b, float c) { d[0] = a; d[1] = b; d[2] = c; }
static void room_style(int r, Style *S) {
    S->wall = T_wall; S->floor = T_floor; S->ceil = T_ceiling; S->stripe = 0; S->wain = 0.82f; S->fixture = FX_TROFFER;
    switch (rooms[r].sector) {
    case 'L': S->wall = T_wallwarm; S->stripe = T_olive; set3(S->amb, 0.29f, 0.27f, 0.26f); set3(S->lamp, 3.7f, 3.4f, 2.9f); set3(S->glow, 1.12f, 1.05f, 0.9f); break;
    case 'H': S->stripe = T_flesh; S->fixture = FX_CAGE; S->wain = 0.74f; set3(S->amb, 0.21f, 0.24f, 0.28f); set3(S->lamp, 3.0f, 3.45f, 3.8f); set3(S->glow, 0.9f, 1.05f, 1.14f); break;
    case 'R': S->wall = T_wallpale; S->stripe = T_suit; S->fixture = FX_TUBES; set3(S->amb, 0.31f, 0.32f, 0.33f); set3(S->lamp, 3.3f, 3.45f, 3.45f); set3(S->glow, 1.05f, 1.1f, 1.1f); break;
    case 'E': S->wall = T_wallblue; S->stripe = T_blue; S->fixture = FX_PANEL; set3(S->amb, 0.28f, 0.29f, 0.32f); set3(S->lamp, 3.4f, 3.6f, 3.9f); set3(S->glow, 1.04f, 1.09f, 1.16f); break;
    case 'P': S->wall = T_panel; S->floor = T_grate; S->stripe = T_hazard; S->fixture = FX_SODIUM; S->wain = 0.7f; set3(S->amb, 0.2f, 0.19f, 0.2f); set3(S->lamp, 4.4f, 3.0f, 1.6f); set3(S->glow, 1.15f, 0.78f, 0.35f); break;
    case 'S': S->wall = T_stone; S->stripe = T_stained; S->fixture = FX_CAGE; set3(S->amb, 0.24f, 0.23f, 0.22f); set3(S->lamp, 3.4f, 3.1f, 2.6f); set3(S->glow, 1.12f, 1.02f, 0.82f); break;
    default:  S->stripe = T_orange; set3(S->amb, 0.24f, 0.26f, 0.26f); set3(S->lamp, 3.2f, 3.5f, 3.5f); set3(S->glow, 1.0f, 1.1f, 1.1f); break;
    }
    {   /* overall exposure: dim and moody, but doors and furniture stay readable */
        int k;
        for (k = 0; k < 3; k++) { S->amb[k] *= 1.52f; S->lamp[k] *= 1.3f; }
    }
    if (name_has(r, "Pressure")) { S->wall = T_lead; S->floor = T_dark; for (int k = 0; k < 3; k++) { S->amb[k] *= 1.25f; S->lamp[k] *= 1.3f; } }
    if (name_has(r, "Showers") || name_has(r, "Washdown") || name_has(r, "Clinic") || name_has(r, "Infirmary") || name_has(r, "Toilets")) S->wall = T_wallpale;
    if (name_has(r, "Vault") && !name_has(r, "Archive")) S->wall = T_steel;
    if (name_eq(r, "Tesla gate")) { S->stripe = T_hazard; }
}

/* ---------------- ceiling lamps ---------------- */
#define LAMP_Y (WALL_H - 0.3f)
/* where a room's fittings hang; returns how many */
static int lamp_layout(int r, V3 *p) {
    Room *R = &rooms[r];
    float w = R->x1 - R->x0, d = R->z1 - R->z0;
    int nx = (int)(w / 4.5f + 0.5f), nz = (int)(d / 4.5f + 0.5f), i, j, n = 0;
    if (nx < 1) nx = 1;
    if (nz < 1) nz = 1;
    for (i = 0; i < nx; i++) for (j = 0; j < nz; j++)
        if (n < 16) p[n++] = v3(R->x0 + w * (i + 0.5f) / nx, LAMP_Y, R->z0 + d * (j + 0.5f) / nz);
    return n;
}
/* a few hallway tubes have failed */
static int lamp_dead(int r) { return rooms[r].corridor && hash2((unsigned)r, 7) % 9 == 0; }
/* does this hallway run north-south? */
static int hall_axis_z(int r) {
    int k, z = 0, x = 0;
    for (k = 0; k < rooms[r].ndoors; k++) { const Door *D = &doors[rooms[r].doors[k]]; if (D->type == E_HALL) { if (D->vertical) x++; else z++; } }
    return z >= x;
}
static int add_lamps(int r, GeoLamp *L, int n) {
    V3 p[16];
    Style S;
    int i, np = lamp_layout(r, p), az = rooms[r].corridor && hall_axis_z(r);
    if (lamp_dead(r)) return n;
    room_style(r, &S);
    for (i = 0; i < np && n < 24; i++, n++) {
        L[n].p = p[i]; L[n].r = S.lamp[0]; L[n].g = S.lamp[1]; L[n].b = S.lamp[2];
        L[n].hx = az ? 0.3f : 0.65f; L[n].hz = az ? 0.65f : 0.3f;
    }
    return n;
}

/* ---------------- occlusion: the corners and junctions of the current room ---------------- */
static struct { float x0, z0, x1, z1; int open[4]; } occ_room;   /* sides 0=N 1=S 2=W 3=E */
static float soft(float d, float reach) { float t = d / reach; if (t >= 1) return 1; if (t <= 0) return 0; return t * (2 - t); }
static float room_occlusion(V3 p, V3 n) {
    float d[4], o = 1;
    int k;
    d[0] = occ_room.open[0] ? 9 : p.z - occ_room.z0;
    d[1] = occ_room.open[1] ? 9 : occ_room.z1 - p.z;
    d[2] = occ_room.open[2] ? 9 : p.x - occ_room.x0;
    d[3] = occ_room.open[3] ? 9 : occ_room.x1 - p.x;
    if (fabsf(n.y) > 0.5f) {
        if (p.y < 0.06f || p.y > WALL_H - 0.1f) for (k = 0; k < 4; k++) o *= 1 - 0.36f * (1 - soft(d[k], 0.75f));
    } else {
        int a = fabsf(n.x) > 0.5f ? 0 : 2, b = a + 1;   /* the walls that meet this surface */
        o *= 1 - 0.34f * (1 - soft(p.y, 0.6f));
        o *= 1 - 0.3f * (1 - soft(WALL_H - p.y, 0.7f));
        o *= 1 - 0.34f * (1 - soft(d[a], 0.75f));
        o *= 1 - 0.34f * (1 - soft(d[b], 0.75f));
    }
    return o;
}

/* ---------------- floor and wall paint ---------------- */
typedef struct { float x0, z0, x1, z1; GLuint tex; float shade; } Paint;
static Paint paint[24];
static int npaint;
static void add_paint(float x0, float z0, float x1, float z1, GLuint tex, float shade) {
    if (npaint >= 24) return;
    paint[npaint].x0 = x0; paint[npaint].x1 = x1; paint[npaint].z0 = z0; paint[npaint].z1 = z1;
    paint[npaint].tex = tex; paint[npaint].shade = shade; npaint++;
}
/* four strips around a rectangle */
static void paint_frame(float x0, float z0, float x1, float z1, float w, GLuint tex, float shade) {
    add_paint(x0, z0, x1, z0 + w, tex, shade); add_paint(x0, z1 - w, x1, z1, tex, shade);
    add_paint(x0, z0 + w, x0 + w, z1 - w, tex, shade); add_paint(x1 - w, z0 + w, x1, z1 - w, tex, shade);
}

/* grid lines for tessellating: hard lines are exact edges, soft ones only sample the lighting */
typedef struct { float v[64]; int n; float lo, hi; } Brk;
static void brk_init(Brk *b, float lo, float hi) { b->n = 0; b->lo = lo; b->hi = hi; b->v[b->n++] = lo; b->v[b->n++] = hi; }
static void brk_add(Brk *b, float v, float merge) {
    int i;
    if (v <= b->lo + 0.02f || v >= b->hi - 0.02f || b->n >= 60) return;
    for (i = 0; i < b->n; i++) if (fabsf(b->v[i] - v) < merge) return;
    b->v[b->n++] = v;
}
static void brk_hard(Brk *b, float v) { brk_add(b, v, 0.02f); }
static void brk_soft(Brk *b, float v) { brk_add(b, v, 0.3f); }
static void brk_finish(Brk *b, float maxstep) {
    int i, j;
    for (i = 1; i < b->n; i++) for (j = i; j > 0 && b->v[j] < b->v[j-1]; j--) { float t = b->v[j]; b->v[j] = b->v[j-1]; b->v[j-1] = t; }
    for (i = 0; i + 1 < b->n && b->n < 63; i++)
        if (b->v[i+1] - b->v[i] > maxstep) {
            float mid = (b->v[i] + b->v[i+1]) / 2;
            for (j = b->n; j > i + 1; j--) b->v[j] = b->v[j-1];
            b->v[i+1] = mid; b->n++; i--;
        }
}

/* a quad turned to face along n */
static void face_quad(V3 a, V3 b, V3 c, V3 d, V3 n, GLuint t, float br) {
    V3 p[4];
    float uv[8], lu, lv;
    p[0] = a; p[1] = b; p[2] = c; p[3] = d;
    if (vdot(vcross(vsub(b, a), vsub(d, a)), n) < 0) { p[1] = d; p[3] = b; }
    lu = vlen(vsub(p[1], p[0])); lv = vlen(vsub(p[3], p[0]));
    uv[0] = 0; uv[1] = 0; uv[2] = lu; uv[3] = 0; uv[4] = lu; uv[5] = lv; uv[6] = 0; uv[7] = lv;
    geo_poly(p, uv, t, br);
}

/* ---------------- room shell ---------------- */
typedef struct { float s0, s1, h, sill; int heavy, type, door; } Gap;
/* the room being built */
static struct {
    int r; Room *R; Style st;
    float cx, cz;
    int open[4], hasdoor[4];
    Gap gap[4][8]; int ngap[4];
} B;

/* Texture contract: a wall texture is 2.25 m wide and WALL_H tall (bottom row = floor),
   floor and ceiling textures are 2.25 m square; all are aligned to world coordinates. */
#define WALL_TU 2.25f
#define FLAT_TU 2.25f

/* the point at s along a side, `inset` metres into the room (negative: into the wall) */
static V3 side_point(Room *R, int side, float s, float y, float inset) {
    switch (side) {
    case 0: return v3(s, y, R->z0 + inset);
    case 1: return v3(s, y, R->z1 - inset);
    case 2: return v3(R->x0 + inset, y, s);
    default: return v3(R->x1 - inset, y, s);
    }
}
static V3 side_normal(int side) { return side == 0 ? v3(0, 0, 1) : side == 1 ? v3(0, 0, -1) : side == 2 ? v3(1, 0, 0) : v3(-1, 0, 0); }
/* box hugging a wall: s0..s1 along the wall, y0..y1, protruding 0..depth into the room.
   The face against the wall is never built. */
static void wall_box(Room *R, int side, float s0, float s1, float y0, float y1, float depth, GLuint t, float br) {
    static const int back[4] = {GEO_NZ, GEO_PZ, GEO_NX, GEO_PX};
    V3 a = side_point(R, side, s0, y0, -0.02f), b = side_point(R, side, s1, y1, depth);
    V3 lo = v3(a.x < b.x ? a.x : b.x, y0, a.z < b.z ? a.z : b.z), hi = v3(a.x > b.x ? a.x : b.x, y1, a.z > b.z ? a.z : b.z);
    geo_box_faces(lo, hi, t, 0.6f, br, back[side]);
}

static void floor_and_ceiling(const GeoLamp *L, int nl) {
    Room *R = B.R;
    Brk xs, zs;
    int i, j, k, pass;
    float x0 = R->x0 - (B.open[2] ? WALL_T : 0), x1 = R->x1 + (B.open[3] ? WALL_T : 0);
    float z0 = R->z0 - (B.open[0] ? WALL_T : 0), z1 = R->z1 + (B.open[1] ? WALL_T : 0);
    for (pass = 0; pass < 2; pass++) {   /* 0 floor, 1 ceiling */
        brk_init(&xs, x0, x1); brk_init(&zs, z0, z1);
        if (pass == 0)
            for (i = 0; i < npaint; i++) { brk_hard(&xs, paint[i].x0); brk_hard(&xs, paint[i].x1); brk_hard(&zs, paint[i].z0); brk_hard(&zs, paint[i].z1); }
        if (!B.open[2]) brk_soft(&xs, R->x0 + 0.75f);
        if (!B.open[3]) brk_soft(&xs, R->x1 - 0.75f);
        if (!B.open[0]) brk_soft(&zs, R->z0 + 0.75f);
        if (!B.open[1]) brk_soft(&zs, R->z1 - 0.75f);
        for (i = 0; i < nl; i++) {
            if (L[i].p.x < x0 || L[i].p.x > x1 || L[i].p.z < z0 || L[i].p.z > z1) continue;
            if (pass == 0) { brk_soft(&xs, L[i].p.x); brk_soft(&zs, L[i].p.z); }
            else {
                brk_soft(&xs, L[i].p.x - L[i].hx); brk_soft(&xs, L[i].p.x + L[i].hx);
                brk_soft(&zs, L[i].p.z - L[i].hz); brk_soft(&zs, L[i].p.z + L[i].hz);
                brk_soft(&xs, L[i].p.x - L[i].hx - 0.8f); brk_soft(&xs, L[i].p.x + L[i].hx + 0.8f);
                brk_soft(&zs, L[i].p.z - L[i].hz - 0.8f); brk_soft(&zs, L[i].p.z + L[i].hz + 0.8f);
            }
        }
        brk_finish(&xs, pass ? 2.3f : 1.5f); brk_finish(&zs, pass ? 2.3f : 1.5f);
        for (i = 0; i + 1 < xs.n; i++) for (j = 0; j + 1 < zs.n; j++) {
            float a = xs.v[i], b = xs.v[i+1], c = zs.v[j], d = zs.v[j+1], y = pass ? WALL_H : 0, mx = (a + b) / 2, mz = (c + d) / 2;
            V3 p[4];
            float uv[8];
            GLuint t = pass ? B.st.ceil : B.st.floor;
            float shade = 1;
            if (pass == 0) {
                for (k = 0; k < npaint; k++)
                    if (mx > paint[k].x0 && mx < paint[k].x1 && mz > paint[k].z0 && mz < paint[k].z1) { t = paint[k].tex; shade = paint[k].shade; }
                p[0] = v3(a, y, d); p[1] = v3(b, y, d); p[2] = v3(b, y, c); p[3] = v3(a, y, c);
                for (k = 0; k < 4; k++) { uv[k*2] = p[k].x / FLAT_TU; uv[k*2+1] = -p[k].z / FLAT_TU; }
            } else {
                /* ceiling tiles hidden by a fitting are left out */
                for (k = 0; k < nl; k++) if (a >= L[k].p.x - L[k].hx - 0.01f && b <= L[k].p.x + L[k].hx + 0.01f && c >= L[k].p.z - L[k].hz - 0.01f && d <= L[k].p.z + L[k].hz + 0.01f) break;
                if (k < nl && B.st.fixture != FX_SODIUM) continue;
                p[0] = v3(a, y, c); p[1] = v3(b, y, c); p[2] = v3(b, y, d); p[3] = v3(a, y, d);
                for (k = 0; k < 4; k++) { uv[k*2] = p[k].x / FLAT_TU; uv[k*2+1] = p[k].z / FLAT_TU; }
            }
            geo_tint(shade, shade, shade);
            geo_poly(p, uv, t, 1);
        }
    }
    geo_tint(1, 1, 1);
}

static void wall_face(int side, const GeoLamp *L, int nl) {
    Room *R = B.R;
    Brk ss, ys;
    int i, j, k, along_x = side < 2;
    float lo = along_x ? R->x0 : R->z0, hi = along_x ? R->x1 : R->z1;
    float a0 = along_x ? (B.open[2] ? lo - WALL_T : lo) : (B.open[0] ? lo - WALL_T : lo);
    float a1 = along_x ? (B.open[3] ? hi + WALL_T : hi) : (B.open[1] ? hi + WALL_T : hi);
    float sgn = (side == 0 || side == 3) ? 1.0f : -1.0f;
    V3 n = side_normal(side);
    if (B.open[side]) return;
    brk_init(&ss, a0, a1); brk_init(&ys, 0, WALL_H);
    for (k = 0; k < B.ngap[side]; k++) {
        Gap *g = &B.gap[side][k];
        brk_hard(&ss, g->s0); brk_hard(&ss, g->s1);
        brk_hard(&ys, g->h);
        if (g->sill > 0) brk_hard(&ys, g->sill);
    }
    if (B.st.stripe) { brk_hard(&ys, 0.98f); brk_hard(&ys, 1.1f); }
    brk_soft(&ss, lo + 0.75f); brk_soft(&ss, hi - 0.75f);
    for (i = 0; i < nl; i++) {
        float s = along_x ? L[i].p.x : L[i].p.z;
        brk_soft(&ss, s);
    }
    brk_soft(&ys, 0.55f); brk_soft(&ys, WALL_H - 0.65f); brk_soft(&ys, 2.0f);
    brk_finish(&ss, 1.7f); brk_finish(&ys, 1.3f);
    for (i = 0; i + 1 < ss.n; i++) for (j = 0; j + 1 < ys.n; j++) {
        float s0 = ss.v[i], s1 = ss.v[i+1], y0 = ys.v[j], y1 = ys.v[j+1], ms = (s0 + s1) / 2, my = (y0 + y1) / 2, u0, u1, shade = 1;
        V3 p[4];
        float uv[8];
        GLuint t = B.st.wall;
        for (k = 0; k < B.ngap[side]; k++) {
            Gap *g = &B.gap[side][k];
            if (ms > g->s0 && ms < g->s1 && my < g->h && my > g->sill) break;
        }
        if (k < B.ngap[side]) continue;
        if (B.st.stripe && my < 0.98f) shade = B.st.wain;
        if (B.st.stripe && my > 0.98f && my < 1.1f) { t = B.st.stripe; shade = B.st.stripe == T_blue || B.st.stripe == T_flesh ? 0.62f : 0.95f; }
        p[0] = side_point(R, side, sgn > 0 ? s0 : s1, y0, 0); p[1] = side_point(R, side, sgn > 0 ? s1 : s0, y0, 0);
        p[2] = side_point(R, side, sgn > 0 ? s1 : s0, y1, 0); p[3] = side_point(R, side, sgn > 0 ? s0 : s1, y1, 0);
        u0 = (sgn > 0 ? s0 : -s1) / WALL_TU; u1 = (sgn > 0 ? s1 : -s0) / WALL_TU;
        uv[0] = u0; uv[1] = y0 / WALL_H; uv[2] = u1; uv[3] = y0 / WALL_H; uv[4] = u1; uv[5] = y1 / WALL_H; uv[6] = u0; uv[7] = y1 / WALL_H;
        if (vdot(vcross(vsub(p[1], p[0]), vsub(p[3], p[0])), n) < 0) continue;
        geo_tint(shade, shade, shade);
        geo_poly(p, uv, t, 1);
    }
    geo_tint(1, 1, 1);
}

/* where two open hallway joints meet, the quarter of the corner post that is ours
   (without it there is a slot you can see the void through) */
static void corner_posts(void) {
    Room *R = B.R;
    static const float cut[5] = {0, 0.98f, 1.1f, 2.35f, WALL_H};
    int ex, ez, f, j;
    for (ex = 2; ex <= 3; ex++) for (ez = 0; ez <= 1; ez++) {
        if (!B.open[ex] || !B.open[ez]) continue;
        for (f = 0; f < 2; f++) {
            int side = f ? ez : ex;
            float sgn = (side == 0 || side == 3) ? 1.0f : -1.0f;
            float at = f ? (ex == 3 ? R->x1 : R->x0) : (ez == 0 ? R->z0 : R->z1);
            float out = f ? (ex == 3 ? WALL_T : -WALL_T) : (ez == 0 ? -WALL_T : WALL_T);
            float s0 = out > 0 ? at : at + out, s1 = out > 0 ? at + out : at;
            for (j = 0; j < 4; j++) {
                float y0 = cut[j], y1 = cut[j+1], u0 = (sgn > 0 ? s0 : -s1) / WALL_TU, u1 = (sgn > 0 ? s1 : -s0) / WALL_TU, shade = 1, uv[8];
                GLuint t = B.st.wall;
                V3 p[4];
                if (B.st.stripe && j == 0) shade = B.st.wain;
                if (B.st.stripe && j == 1) { t = B.st.stripe; shade = B.st.stripe == T_blue || B.st.stripe == T_flesh ? 0.62f : 0.95f; }
                p[0] = side_point(R, side, sgn > 0 ? s0 : s1, y0, 0); p[1] = side_point(R, side, sgn > 0 ? s1 : s0, y0, 0);
                p[2] = side_point(R, side, sgn > 0 ? s1 : s0, y1, 0); p[3] = side_point(R, side, sgn > 0 ? s0 : s1, y1, 0);
                uv[0] = u0; uv[1] = y0 / WALL_H; uv[2] = u1; uv[3] = y0 / WALL_H; uv[4] = u1; uv[5] = y1 / WALL_H; uv[6] = u0; uv[7] = y1 / WALL_H;
                geo_tint(shade, shade, shade);
                geo_poly(p, uv, t, 1);
            }
        }
    }
    geo_tint(1, 1, 1);
}

/* the half of a doorway's lining that belongs to this room: from its face to the door plane */
static void door_jamb(int side, const Gap *g) {
    Room *R = B.R;
    V3 n = side_normal(side);
    V3 along = side < 2 ? v3(1, 0, 0) : v3(0, 0, 1);
    float y0 = g->sill, h = g->h, t = -WALL_T;
    geo_tint(0.8f, 0.8f, 0.82f);
    face_quad(side_point(R, side, g->s0, y0 + 0.005f, 0), side_point(R, side, g->s1, y0 + 0.005f, 0),
              side_point(R, side, g->s1, y0 + 0.005f, t), side_point(R, side, g->s0, y0 + 0.005f, t), v3(0, 1, 0), T_steel, 1);
    face_quad(side_point(R, side, g->s0, h, 0), side_point(R, side, g->s1, h, 0),
              side_point(R, side, g->s1, h, t), side_point(R, side, g->s0, h, t), v3(0, -1, 0), T_steel, 1);
    face_quad(side_point(R, side, g->s0, y0, 0), side_point(R, side, g->s0, y0, t),
              side_point(R, side, g->s0, h, t), side_point(R, side, g->s0, h, 0), along, T_steel, 1);
    face_quad(side_point(R, side, g->s1, y0, 0), side_point(R, side, g->s1, y0, t),
              side_point(R, side, g->s1, h, t), side_point(R, side, g->s1, h, 0), vmul(along, -1), T_steel, 1);
    (void)n;
    geo_tint(1, 1, 1);
}

/* door signs: a blank panel in the display list, the words drawn live on top */
typedef struct { V3 o, u, n; char l1[16], l2[16], l3[12]; int style, room; } Sign;
#define MAX_SIGNS 1200
static Sign signs[MAX_SIGNS];
static int nsigns;
static const float sign_ink[5][3] = {{0.84f, 0.83f, 0.71f}, {0.87f, 0.83f, 0.74f}, {0.97f, 0.8f, 0.48f}, {0.94f, 0.83f, 0.81f}, {1.0f, 0.83f, 0.65f}};

static int sign_style(const char *n) {
    if (!strncmp(n, "Cell ", 5) || strstr(n, "Holding")) return 4;
    if (strstr(n, "SCP-") || strstr(n, "Pressure") || strstr(n, "Femur") || strstr(n, "Isolation Cells") || strstr(n, "Tesla") || strstr(n, "Specimens")) return 1;
    if (strstr(n, "Generator") || strstr(n, "Turbine") || strstr(n, "Capacitor") || strstr(n, "Exciter") || strstr(n, "Switches") || strstr(n, "Cooling") || strstr(n, "Electrical")) return 2;
    if (strstr(n, "Medical") || strstr(n, "Clinic") || strstr(n, "Infirmary")) return 3;
    return 0;
}
static void upcase(char *d, const char *s, int n) { int i; for (i = 0; s[i] && i < n - 1; i++) d[i] = (s[i] >= 'a' && s[i] <= 'z') ? s[i] - 32 : s[i]; d[i] = 0; }
/* the words for a door into room r */
static void sign_words(Sign *S, int r, int d) {
    const MapRoom *m = &map_rooms[r];
    const char *n = m->name, *dash = strstr(n, " - ");
    char buf[64];
    S->l1[0] = S->l2[0] = S->l3[0] = 0;
    S->style = sign_style(n);
    if (rooms[r].corridor) {
        strcpy(S->l1, "CORRIDOR");
        strcpy(S->l2, m->y <= 12 ? "ENTRANCE" : m->y <= 28 ? "HEAVY CONT." : "LIGHT CONT.");
    } else if (dash) {
        int k = (int)(dash - n); if (k > 15) k = 15;
        upcase(S->l1, n, k + 1); upcase(S->l2, dash + 3, 16);
    } else {
        upcase(buf, n, 64);
        if (strlen(buf) <= 13) strcpy(S->l1, buf);
        else {   /* break at the space nearest the middle */
            int i, best = -1, mid = (int)strlen(buf) / 2;
            for (i = 0; buf[i]; i++) if (buf[i] == ' ' && (best < 0 || abs(i - mid) < abs(best - mid))) best = i;
            if (best < 0) { memcpy(S->l1, buf, 15); S->l1[15] = 0; }
            else { buf[best] = 0; snprintf(S->l1, 16, "%s", buf); snprintf(S->l2, 16, "%s", buf + best + 1); }
        }
    }
    if (doors[d].type == E_KEY || doors[d].type == E_LOCK) sprintf(S->l3, "LEVEL %d", doors[d].level);
    else if (doors[d].type == E_SEAL) strcpy(S->l3, "SEALED");
}
static int sign_for(int r, int d) {
    const char *n = map_rooms[r].name;
    int t = doors[d].type;
    char s = rooms[r].sector;
    if (doors[d].a == map_exit_rooms[0] || doors[d].b == map_exit_rooms[0] || doors[d].a == map_exit_rooms[1] || doors[d].b == map_exit_rooms[1]) return 5;
    if (t != E_OPEN && t != E_DROP) return 8;
    if (strstr(n, "Genetics")) return 6;
    if (strstr(n, "Pressure")) return 9;
    if (strstr(n, "Infirmary") || strstr(n, "Clinic") || strstr(n, "Triage") || strstr(n, "First aid")) return 7;
    if (strstr(n, "Generator") || strstr(n, "Controls") || strstr(n, "Scan")) return 2;
    if (strstr(n, "Security") || strstr(n, "Armory") || strstr(n, "Barracks")) return 12;
    switch (s) {
    case 'L': return 4; case 'H': return 0; case 'C': return 1; case 'P': return (r & 1) ? 3 : 10;
    case 'R': return 11; case 'S': return 1; default: return 12;
    }
}
/* a sign panel on a wall: top edge at sy + sh, 1.1 m wide, centred on s */
static Sign *sign_panel(int side, float s, float sy, float sh, float depth, GLuint tx, int live) {
    Room *R = B.R;
    float sw = 0.55f;
    V3 p0 = side_point(R, side, s - sw, sy, depth), p1 = side_point(R, side, s + sw, sy, depth);
    V3 p2 = side_point(R, side, s + sw, sy + sh, depth), p3 = side_point(R, side, s - sw, sy + sh, depth);
    Sign *S = NULL;
    if (live && nsigns < MAX_SIGNS) {
        S = &signs[nsigns++];
        memset(S, 0, sizeof *S);
        S->room = B.r;
        if (side == 0 || side == 3) { S->u = vnorm(vsub(p1, p0)); S->o = p3; }
        else { S->u = vnorm(vsub(p0, p1)); S->o = p2; }
        S->n = vnorm(vcross(S->u, v3(0, 1, 0)));
        S->o = vadd(S->o, vmul(S->n, 0.006f));
    }
    if (side == 0 || side == 3) geo_quad(p0, p1, p2, p3, tx, 0, 0, 1.3f);
    else geo_quad(p1, p0, p3, p2, tx, 0, 0, 1.3f);
    return S;
}

/* the mechanical frame around a doorway, on this room's side, and its sign */
static void door_frame(int side, const Gap *g) {
    Room *R = B.R;
    float s0 = g->s0, s1 = g->s1, h = g->h, c = (s0 + s1) / 2;
    int heavy = g->heavy > 0, d = g->door;
    GLuint casing = heavy ? T_hazard : T_steel;
    float ht = heavy ? 0.06f : 0.16f;   /* header height: a heavy door leaves less room for the sign */
    /* casing, header */
    wall_box(R, side, s0 - 0.2f, s0, 0, h, 0.08f, casing, 1);
    wall_box(R, side, s1, s1 + 0.2f, 0, h, 0.08f, casing, 1);
    wall_box(R, side, s0 - 0.2f, s1 + 0.2f, h, h + ht, 0.085f, casing, 1);
    /* inner stop, dark, standing proud of the casing */
    geo_tint(0.8f, 0.8f, 0.8f);
    wall_box(R, side, s0 - 0.055f, s0, 0, h, 0.12f, T_lead, 1);
    wall_box(R, side, s1, s1 + 0.055f, 0, h, 0.12f, T_lead, 1);
    geo_tint(1, 1, 1);
    /* corner blocks and foot blocks */
    wall_box(R, side, s0 - 0.24f, s0 + 0.04f, h - 0.14f, h + ht, 0.13f, T_edge, 1);
    wall_box(R, side, s1 - 0.04f, s1 + 0.24f, h - 0.14f, h + ht, 0.13f, T_edge, 1);
    wall_box(R, side, s0 - 0.23f, s0, 0, 0.26f, 0.12f, T_edge, 0.8f);
    wall_box(R, side, s1, s1 + 0.23f, 0, 0.26f, 0.12f, T_edge, 0.8f);
    if (heavy) {   /* hydraulic housings on the jambs */
        wall_box(R, side, s0 - 0.17f, s0 - 0.06f, 1.55f, 2.45f, 0.15f, T_dark, 1);
        wall_box(R, side, s1 + 0.06f, s1 + 0.17f, 1.55f, 2.45f, 0.15f, T_dark, 1);
    }
    {
        int other = doors[d].a == B.r ? doors[d].b : doors[d].a, sg = sign_for(other, d);
        float sh = heavy ? 0.5f : 0.54f;
        float sy = heavy ? h + ht : h + 0.22f;
        if (sy + sh > WALL_H - 0.02f) sh = WALL_H - 0.02f - sy;
        if (sg != 5) {
            Sign *S = sign_panel(side, c, sy, sh, heavy ? 0.1f : 0.035f, T_signb[sign_style(map_rooms[other].name)], 1);
            if (S) { V3 o = S->o, u = S->u, n = S->n; int room = S->room; sign_words(S, other, d); S->o = o; S->u = u; S->n = n; S->room = room; }
        } else sign_panel(side, c, sy, sh, 0.1f, T_sign[sg], 0);
    }
}

/* ---------------- light fittings ---------------- */
static void emit_down(float x0, float z0, float x1, float z1, float y, const float *c, float k) {
    V3 p[4];
    p[0] = v3(x0, y, z0); p[1] = v3(x1, y, z0); p[2] = v3(x1, y, z1); p[3] = v3(x0, y, z1);
    geo_emit(p, tex_white, c[0] * k, c[1] * k, c[2] * k);
}
static void fixture(const GeoLamp *L, int dead) {
    float x = L->p.x, z = L->p.z, hx = L->hx, hz = L->hz, k = dead ? 0.1f : 1.0f, H = WALL_H;
    int along_x = hx > hz;
    const float *c = B.st.glow;
    switch (B.st.fixture) {
    case FX_TUBES:    /* open fitting, two tubes */
        geo_tint(1.1f, 1.1f, 1.1f);
        geo_box_faces(v3(x - hx, H - 0.05f, z - hz), v3(x + hx, H, z + hz), T_steel, 1, 1, GEO_PY);
        if (along_x) { emit_down(x - hx + 0.05f, z - 0.2f, x + hx - 0.05f, z - 0.07f, H - 0.055f, c, k); emit_down(x - hx + 0.05f, z + 0.07f, x + hx - 0.05f, z + 0.2f, H - 0.055f, c, k); }
        else { emit_down(x - 0.2f, z - hz + 0.05f, x - 0.07f, z + hz - 0.05f, H - 0.055f, c, k); emit_down(x + 0.07f, z - hz + 0.05f, x + 0.2f, z + hz - 0.05f, H - 0.055f, c, k); }
        break;
    case FX_PANEL:    /* flush square diffuser in a thin rim */
        geo_tint(0.8f, 0.8f, 0.85f);
        geo_box_faces(v3(x - hx, H - 0.04f, z - hz), v3(x + hx, H, z + hz), T_edge, 1, 1, GEO_PY);
        emit_down(x - hx + 0.06f, z - hz + 0.06f, x + hx - 0.06f, z + hz - 0.06f, H - 0.045f, c, k);
        break;
    case FX_CAGE:     /* heavy bulkhead lamp behind bars */
        geo_tint(0.7f, 0.72f, 0.75f);
        geo_box_faces(v3(x - hx, H - 0.11f, z - hz), v3(x + hx, H, z + hz), T_dark, 1, 1.3f, GEO_PY);
        if (along_x) {
            int i;
            emit_down(x - hx + 0.08f, z - 0.14f, x + hx - 0.08f, z + 0.14f, H - 0.115f, c, k);
            for (i = -1; i <= 1; i++) geo_box_faces(v3(x + i * 0.32f - 0.015f, H - 0.15f, z - 0.2f), v3(x + i * 0.32f + 0.015f, H - 0.11f, z + 0.2f), T_dark, 1, 1, GEO_PY);
        } else {
            int i;
            emit_down(x - 0.14f, z - hz + 0.08f, x + 0.14f, z + hz - 0.08f, H - 0.115f, c, k);
            for (i = -1; i <= 1; i++) geo_box_faces(v3(x - 0.2f, H - 0.15f, z + i * 0.32f - 0.015f), v3(x + 0.2f, H - 0.11f, z + i * 0.32f + 0.015f), T_dark, 1, 1, GEO_PY);
        }
        break;
    case FX_SODIUM: { /* a shaded lamp on a stem */
        float y1 = H - 0.34f, y0 = H - 0.58f;
        V3 t[4], b[4];
        int i;
        geo_tint(0.6f, 0.6f, 0.62f);
        geo_box_faces(v3(x - 0.03f, y1, z - 0.03f), v3(x + 0.03f, H, z + 0.03f), T_dark, 1, 1, GEO_PY | GEO_NY);
        t[0] = v3(x - 0.13f, y1, z - 0.13f); t[1] = v3(x + 0.13f, y1, z - 0.13f); t[2] = v3(x + 0.13f, y1, z + 0.13f); t[3] = v3(x - 0.13f, y1, z + 0.13f);
        b[0] = v3(x - 0.3f, y0, z - 0.3f); b[1] = v3(x + 0.3f, y0, z - 0.3f); b[2] = v3(x + 0.3f, y0, z + 0.3f); b[3] = v3(x - 0.3f, y0, z + 0.3f);
        for (i = 0; i < 4; i++) {
            int j = (i + 1) & 3;
            V3 out = v3(i == 1 ? 1.0f : i == 3 ? -1.0f : 0, 0.5f, i == 0 ? -1.0f : i == 2 ? 1.0f : 0);
            face_quad(b[i], b[j], t[j], t[i], out, T_olive, 1.2f);
        }
        face_quad(t[0], t[1], t[2], t[3], v3(0, 1, 0), T_olive, 1);
        emit_down(x - 0.24f, z - 0.24f, x + 0.24f, z + 0.24f, y0 + 0.01f, c, k);
        break; }
    default:          /* boxed fluorescent troffer */
        geo_tint(0.75f, 0.75f, 0.78f);
        geo_box_faces(v3(x - hx, H - 0.07f, z - hz), v3(x + hx, H, z + hz), T_steel, 1, 1, GEO_PY);
        emit_down(x - hx + 0.07f, z - hz + 0.07f, x + hx - 0.07f, z + hz - 0.07f, H - 0.075f, c, k);
        break;
    }
    geo_tint(1, 1, 1);
}

/* ---------------- furniture placement ----------------
   Pieces are built in a local frame: u runs along the wall, d into the room.
   Every solid piece claims its footprint, so nothing blocks a doorway, a path
   between doors, an item, a body, an interaction spot or another piece. */
typedef struct { float ox, oz, ux, uz, dx, dz; int wall; } Fr;
typedef struct { float x0, z0, x1, z1, h; } Foot;
static Foot foot[128]; static int nfoot;
static struct { float x, z, r; } keep[24]; static int nkeep;
static struct { V3 a, b; } aisle[12]; static int naisle;
typedef struct { int side; float s0, s1, y0, y1; } Deco;
static Deco deco[64]; static int ndeco;

static int seg_box(V3 a, V3 b, const Box2 *bx);

static Fr wallf(int side, float s) {
    Fr f;
    V3 o = side_point(B.R, side, s, 0, 0), n = side_normal(side);
    f.ox = o.x; f.oz = o.z; f.ux = side < 2 ? 1.0f : 0; f.uz = side < 2 ? 0 : 1.0f; f.dx = n.x; f.dz = n.z; f.wall = 1;
    return f;
}
/* free-standing: rot 0: depth toward +z, 1: -x, 2: -z, 3: +x */
static Fr freef(float x, float z, int rot) {
    static const float t[4][4] = {{1, 0, 0, 1}, {0, 1, -1, 0}, {-1, 0, 0, -1}, {0, -1, 1, 0}};
    Fr f;
    f.ox = x; f.oz = z; f.ux = t[rot][0]; f.uz = t[rot][1]; f.dx = t[rot][2]; f.dz = t[rot][3]; f.wall = 0;
    return f;
}
static V3 fp(Fr f, float u, float y, float d) { return v3(f.ox + f.ux * u + f.dx * d, y, f.oz + f.uz * u + f.dz * d); }
static void fbounds(Fr f, float u0, float u1, float d0, float d1, Box2 *b) {
    V3 a = fp(f, u0, 0, d0), c = fp(f, u1, 0, d1);
    b->x0 = a.x < c.x ? a.x : c.x; b->x1 = a.x < c.x ? c.x : a.x; b->z0 = a.z < c.z ? a.z : c.z; b->z1 = a.z < c.z ? c.z : a.z; b->glass = 0;
}
/* a box in a frame; faces that can never be seen are not built */
static void fbox(Fr f, float u0, float u1, float y0, float y1, float d0, float d1, GLuint t, float br) {
    V3 a = fp(f, u0, y0, d0), c = fp(f, u1, y1, d1);
    V3 lo = v3(a.x < c.x ? a.x : c.x, y0, a.z < c.z ? a.z : c.z), hi = v3(a.x < c.x ? c.x : a.x, y1, a.z < c.z ? c.z : a.z);
    int skip = 0;
    if (y1 > 1.75f) skip |= GEO_PY;       /* above eye height */
    if (y0 < 0.9f) skip |= GEO_NY;
    if (f.wall && d0 < 0.05f) skip |= f.dx > 0.5f ? GEO_NX : f.dx < -0.5f ? GEO_PX : f.dz > 0.5f ? GEO_NZ : GEO_PZ;
    geo_box_faces(lo, hi, t, 0.8f, br, skip);
}
/* a flat panel facing +d (screens, labels, lines): lit, or glowing if lit == 0 */
static void fpanel(Fr f, float u0, float u1, float y0, float y1, float d, GLuint t, float r, float g, float b, int lit) {
    V3 p[4], n = v3(f.dx, 0, f.dz);
    static const float uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
    p[0] = fp(f, u0, y0, d); p[1] = fp(f, u1, y0, d); p[2] = fp(f, u1, y1, d); p[3] = fp(f, u0, y1, d);
    if (vdot(vcross(vsub(p[1], p[0]), vsub(p[3], p[0])), n) < 0) { V3 q = p[0]; p[0] = p[1]; p[1] = q; q = p[2]; p[2] = p[3]; p[3] = q; }
    if (lit) { geo_tint(r, g, b); geo_poly(p, uv, t, 1); geo_tint(1, 1, 1); }
    else geo_emit(p, t, r, g, b);
}
/* a flat panel lying at height y */
static void ftop(Fr f, float u0, float u1, float d0, float d1, float y, GLuint t, float br) {
    face_quad(fp(f, u0, y, d0), fp(f, u1, y, d0), fp(f, u1, y, d1), fp(f, u0, y, d1), v3(0, 1, 0), t, br);
}

enum { SOLID = 1, SHADOW = 2, FORCE = 4 };   /* FORCE: ignore keep-clear spots and paths (not doorways) */
static int in_doorway(float x0, float z0, float x1, float z1) {
    Room *R = B.R;
    int k;
    for (k = 0; k < R->ndoors; k++) {
        Door *D = &doors[R->doors[k]];
        float hw = D->width / 2 + 0.45f, dep = 1.7f;
        float a0, a1, b0, b1;
        if (D->type == E_WINDOW) dep = 0.55f;
        if (D->vertical) { a0 = D->pos.x - dep; a1 = D->pos.x + dep; b0 = D->pos.z - hw; b1 = D->pos.z + hw; }
        else { a0 = D->pos.x - hw; a1 = D->pos.x + hw; b0 = D->pos.z - dep; b1 = D->pos.z + dep; }
        if (x1 > a0 && x0 < a1 && z1 > b0 && z0 < b1) return 1;
    }
    return 0;
}
static int area_free(const Box2 *b, int flags) {
    int i;
    Room *R = B.R;
    if (b->x0 < R->x0 - 0.05f || b->x1 > R->x1 + 0.05f || b->z0 < R->z0 - 0.05f || b->z1 > R->z1 + 0.05f) return 0;
    if (in_doorway(b->x0, b->z0, b->x1, b->z1)) return 0;
    for (i = 0; i < nfoot; i++)
        if (b->x1 > foot[i].x0 + 0.03f && b->x0 < foot[i].x1 - 0.03f && b->z1 > foot[i].z0 + 0.03f && b->z0 < foot[i].z1 - 0.03f) return 0;
    if (flags & FORCE) return 1;
    for (i = 0; i < nkeep; i++) {
        float dx = keep[i].x - clampf(keep[i].x, b->x0, b->x1), dz = keep[i].z - clampf(keep[i].z, b->z0, b->z1);
        if (dx*dx + dz*dz < keep[i].r * keep[i].r) return 0;
    }
    for (i = 0; i < naisle; i++) {
        Box2 g = *b;
        g.x0 -= 0.42f; g.x1 += 0.42f; g.z0 -= 0.42f; g.z1 += 0.42f;
        if (seg_box(aisle[i].a, aisle[i].b, &g)) return 0;
    }
    return 1;
}
static void collide_box(const Box2 *b, float h) {
    float x, z, sx, sz;
    int nx, nz, i, j;
    if (h >= 1.45f) { add_wall(b->x0, b->z0, b->x1, b->z1); return; }
    /* low things are split so that they stop bodies but not eyes (line_clear ignores small boxes) */
    nx = (int)((b->x1 - b->x0) / 1.15f) + 1; nz = (int)((b->z1 - b->z0) / 1.15f) + 1;
    sx = (b->x1 - b->x0) / nx; sz = (b->z1 - b->z0) / nz;
    for (i = 0; i < nx; i++) for (j = 0; j < nz; j++) {
        x = b->x0 + i * sx; z = b->z0 + j * sz;
        add_wall(x, z, x + sx, z + sz);
    }
}
static int claim_box(const Box2 *b, float h, int flags) {
    if (!area_free(b, flags)) return 0;
    if (nfoot < 128) { foot[nfoot].x0 = b->x0; foot[nfoot].z0 = b->z0; foot[nfoot].x1 = b->x1; foot[nfoot].z1 = b->z1; foot[nfoot].h = h; nfoot++; }
    if (flags & SOLID) collide_box(b, h);
    if (flags & SHADOW) geo_shadow(b->x0, b->z0, b->x1, b->z1, 0.004f, 0.24f, 0.5f, 0);
    return 1;
}
static int claim(Fr f, float u0, float u1, float d0, float d1, float h, int flags) {
    Box2 b;
    fbounds(f, u0, u1, d0, d1, &b);
    return claim_box(&b, h, flags);
}

/* a vertical prism with 8 sides (tanks, drums, stools) */
static void cyl(float x, float z, float y0, float y1, float r, GLuint t, float br, int cap) {
    int i;
    V3 ring[8];
    for (i = 0; i < 8; i++) { float a = (i + 0.5f) * PI / 4; ring[i] = v3(x + cosf(a) * r, 0, z + sinf(a) * r); }
    for (i = 0; i < 8; i++) {
        V3 a = ring[i], b = ring[(i + 1) & 7], n = v3((a.x + b.x) / 2 - x, 0, (a.z + b.z) / 2 - z);
        face_quad(v3(a.x, y0, a.z), v3(b.x, y0, b.z), v3(b.x, y1, b.z), v3(a.x, y1, a.z), n, t, br);
    }
    if (cap) for (i = 1; i < 7; i += 2)
        face_quad(v3(ring[0].x, y1, ring[0].z), v3(ring[i].x, y1, ring[i].z), v3(ring[i+1].x, y1, ring[i+1].z), v3(ring[(i+2)&7].x, y1, ring[(i+2)&7].z), v3(0, 1, 0), t, br * 1.1f);
}
/* half a hexagonal pipe (the visible underside of something hung near the ceiling) */
static void pipe_run(V3 a, V3 b, float r, GLuint t, float br) {
    V3 d = vsub(b, a), side = fabsf(d.x) > fabsf(d.z) ? v3(0, 0, 1) : v3(1, 0, 0);
    float prof[4][2] = {{-1, 0.15f}, {-0.5f, -0.85f}, {0.5f, -0.85f}, {1, 0.15f}};
    int i, s, ns = vlen(d) > 3.0f ? 2 : 1;
    for (i = 0; i < 3; i++) {
        V3 o0 = vadd(vmul(side, prof[i][0] * r), v3(0, prof[i][1] * r, 0));
        V3 o1 = vadd(vmul(side, prof[i+1][0] * r), v3(0, prof[i+1][1] * r, 0));
        V3 n = vadd(vmul(side, i == 0 ? -0.87f : i == 2 ? 0.87f : 0), v3(0, i == 1 ? -1.0f : -0.5f, 0));
        for (s = 0; s < ns; s++) {
            V3 p = vadd(a, vmul(d, (float)s / ns)), q = vadd(a, vmul(d, (float)(s + 1) / ns));
            face_quad(vadd(p, o0), vadd(q, o0), vadd(q, o1), vadd(p, o1), n, t, br * (i == 1 ? 1.0f : i == 0 ? 0.8f : 1.2f));
        }
    }
}

/* a pipe along the north (side 0) or south (side 1) wall that stays out of the way of the signs over the
   doors: it stops short of each doorway and turns up into the ceiling */
static void pipe_past_doors(int side, float y, float z, float r, GLuint t, float br) {
    Room *R = B.R;
    float x = R->x0;
    int k;
    for (k = 0; k <= B.ngap[side]; k++) {
        const Gap *g = k < B.ngap[side] ? &B.gap[side][k] : NULL;
        float end = R->x1;
        if (g) {
            if (g->heavy < 0) continue;   /* hallway joints and windows have no sign */
            end = (g->s0 + g->s1) / 2 - 1.05f;
            if (end > g->s0) end = g->s0;
        }
        if (end > x + 0.05f) pipe_run(v3(x, y, z), v3(end, y, z), r, t, br);
        if (g) {
            float again = (g->s0 + g->s1) / 2 + 1.05f;
            if (again < g->s1) again = g->s1;
            if (end > R->x0 + 0.05f) geo_box(v3(end - r, y - r, z - r), v3(end + r, WALL_H, z + r), t, 1, br);
            if (again < R->x1 - 0.05f) geo_box(v3(again - r, y - r, z - r), v3(again + r, WALL_H, z + r), t, 1, br);
            x = again;
        }
    }
}
static int over_door(int side, float x) {
    int k;
    for (k = 0; k < B.ngap[side]; k++) if (B.gap[side][k].heavy >= 0 && fabsf(x - (B.gap[side][k].s0 + B.gap[side][k].s1) / 2) < 1.05f) return 1;
    return 0;
}

/* ---------------- furniture ---------------- */
static void p_chair(Fr f, float u, float d, float back) {
    float bd = d + back * 0.2f;
    if (!claim(f, u - 0.22f, u + 0.22f, d - 0.22f, d + 0.22f, 0.9f, SOLID | SHADOW)) return;
    fbox(f, u - 0.22f, u + 0.22f, 0.42f, 0.49f, d - 0.22f, d + 0.22f, T_rubber, 1.3f);
    fbox(f, u - 0.2f, u + 0.2f, 0.56f, 0.98f, bd - 0.025f, bd + 0.025f, T_rubber, 1.3f);
    fbox(f, u - 0.035f, u + 0.035f, 0.04f, 0.42f, d - 0.035f, d + 0.035f, T_steel, 0.9f);
    fbox(f, u - 0.2f, u + 0.2f, 0, 0.045f, d - 0.035f, d + 0.035f, T_dark, 1);
    fbox(f, u - 0.035f, u + 0.035f, 0, 0.045f, d - 0.2f, d + 0.2f, T_dark, 1);
}
enum { D_PLAIN = 0, D_ITEM = 1, D_NOCHAIR = 2 };
static int p_desk(Fr f, int opt, int flags) {
    float mu = (opt & D_ITEM) ? -0.48f : 0;
    if (!claim(f, -0.8f, 0.8f, 0.04f, 0.76f, 0.78f, SOLID | SHADOW | flags)) return 0;
    fbox(f, -0.8f, 0.8f, 0.72f, 0.78f, 0.04f, 0.76f, T_desk, 1.05f);
    fbox(f, -0.78f, -0.73f, 0, 0.72f, 0.08f, 0.72f, T_steel, 1);
    fbox(f, 0.73f, 0.78f, 0, 0.72f, 0.08f, 0.72f, T_steel, 1);
    fbox(f, -0.73f, 0.73f, 0.3f, 0.72f, 0.1f, 0.13f, T_steel, 0.8f);
    fbox(f, 0.3f, 0.73f, 0.14f, 0.72f, 0.13f, 0.7f, T_panel, 1);
    fpanel(f, 0.33f, 0.7f, 0.5f, 0.515f, 0.705f, T_dark, 1, 1, 1, 1);
    fpanel(f, 0.33f, 0.7f, 0.3f, 0.315f, 0.705f, T_dark, 1, 1, 1, 1);
    fbox(f, mu - 0.05f, mu + 0.05f, 0.78f, 0.86f, 0.2f, 0.27f, T_dark, 1);
    fbox(f, mu - 0.27f, mu + 0.27f, 0.86f, 1.21f, 0.18f, 0.25f, T_dark, 1);
    fpanel(f, mu - 0.24f, mu + 0.24f, 0.89f, 1.18f, 0.253f, T_monitor, 1.15f, 1.35f, 1.3f, 0);
    if (!(opt & D_ITEM)) { fbox(f, -0.25f, 0.15f, 0.78f, 0.8f, 0.5f, 0.64f, T_dark, 1.2f); fbox(f, 0.24f, 0.31f, 0.78f, 0.8f, 0.54f, 0.64f, T_dark, 1.2f); }
    ftop(f, 0.42f, 0.66f, 0.22f, 0.54f, 0.782f, T_document, 1);
    ftop(f, -0.72f, -0.5f, 0.42f, 0.7f, 0.783f, T_document, 0.9f);
    fbox(f, 0.52f, 0.6f, 0.78f, 0.88f, 0.6f, 0.68f, hash2((unsigned)(f.ox * 7), (unsigned)(f.oz * 13)) & 1 ? T_red : T_suit, 1);
    if (!(opt & D_NOCHAIR)) p_chair(f, -0.02f, 1.12f, 1);
    return 1;
}
static int p_cabinet(Fr f) {
    int i;
    if (!claim(f, -0.27f, 0.27f, 0.02f, 0.62f, 1.38f, SOLID | SHADOW)) return 0;
    fbox(f, -0.26f, 0.26f, 0, 1.36f, 0.02f, 0.6f, T_panel, 1.05f);
    for (i = 0; i < 3; i++) {
        float y = 0.06f + i * 0.43f;
        fpanel(f, -0.23f, 0.23f, y, y + 0.012f, 0.603f, T_dark, 1, 1, 1, 1);
        fbox(f, -0.08f, 0.08f, y + 0.27f, y + 0.3f, 0.6f, 0.63f, T_edge, 1.2f);
        fpanel(f, -0.06f, 0.06f, y + 0.33f, y + 0.38f, 0.603f, T_document, 1, 1, 1, 1);
    }
    return 1;
}
/* open shelving: kind 0 stores, 1 specimen jars, 2 archive boxes, 3 medical */
static int p_shelf(Fr f, int kind, int flags) {
    int i, j;
    if (!claim(f, -0.62f, 0.62f, 0.02f, 0.48f, 2.1f, SOLID | SHADOW | flags)) return 0;
    fbox(f, -0.62f, -0.57f, 0, 2.1f, 0.02f, 0.47f, T_steel, 0.9f);
    fbox(f, 0.57f, 0.62f, 0, 2.1f, 0.02f, 0.47f, T_steel, 0.9f);
    for (i = 0; i < 4; i++) {
        float y = 0.1f + i * 0.54f, u = -0.53f;
        fbox(f, -0.57f, 0.57f, y - 0.04f, y, 0.04f, 0.46f, T_steel, 1.1f);
        for (j = 0; j < 4 && u < 0.4f; j++) {
            unsigned h = hash2((unsigned)(f.ox * 31 + j), (unsigned)(f.oz * 17 + i * 5));
            float w = 0.2f + (h % 100) * 0.0022f, ht = 0.17f + ((h >> 8) % 100) * 0.0022f;
            GLuint t;
            if (u + w > 0.54f) w = 0.54f - u;
            if (kind == 1) {
                if ((h >> 16) % 4) { cyl(fp(f, u + 0.09f, 0, 0.25f).x, fp(f, u + 0.09f, 0, 0.25f).z, y, y + ht + 0.06f, 0.085f, (h >> 18) & 1 ? T_toxic : T_blue, 0.75f, 0); fbox(f, u + 0.03f, u + 0.15f, y + ht + 0.06f, y + ht + 0.1f, 0.2f, 0.3f, T_dark, 1); }
                u += 0.28f;
                continue;
            }
            t = kind == 2 ? ((h >> 16) & 1 ? T_tan : T_document) : kind == 3 ? ((h >> 16) % 3 == 0 ? T_suit : T_sheet) :
                ((h >> 16) % 4 == 0 ? T_olive : (h >> 16) % 4 == 1 ? T_panel : T_tan);
            if ((h >> 20) % 7) {
                fbox(f, u, u + w, y, y + ht, 0.06f, 0.42f - ((h >> 24) % 5) * 0.015f, t, kind == 3 ? 0.85f : 1);
                if (kind == 2 || (h >> 26) & 1) fpanel(f, u + w * 0.3f, u + w * 0.7f, y + ht * 0.45f, y + ht * 0.7f, 0.423f, kind == 2 ? T_sheet : T_document, 0.9f, 0.9f, 0.9f, 1);
            }
            u += w + 0.03f;
        }
    }
    fbox(f, -0.57f, 0.57f, 2.06f, 2.1f, 0.04f, 0.46f, T_steel, 1);
    return 1;
}
static int p_locker(Fr f) {
    int i;
    if (!claim(f, -0.45f, 0.45f, 0.02f, 0.57f, 2.02f, SOLID | SHADOW)) return 0;
    fbox(f, -0.44f, 0.44f, 0, 2.0f, 0.02f, 0.55f, T_panel, 1.05f);
    fpanel(f, -0.006f, 0.006f, 0.04f, 1.96f, 0.553f, T_dark, 1, 1, 1, 1);
    for (i = 0; i < 2; i++) {
        float u = i ? 0.22f : -0.22f;
        int k;
        for (k = 0; k < 3; k++) fpanel(f, u - 0.12f, u + 0.12f, 1.7f + k * 0.07f, 1.725f + k * 0.07f, 0.553f, T_dark, 1, 1, 1, 1);
        fpanel(f, u - 0.08f, u + 0.08f, 1.48f, 1.58f, 0.553f, T_document, 0.8f, 0.8f, 0.8f, 1);
        fbox(f, i ? 0.05f : -0.1f, i ? 0.1f : -0.05f, 0.95f, 1.15f, 0.55f, 0.59f, T_edge, 1.3f);
    }
    return 1;
}
static int p_bed(Fr f, GLuint blanket) {
    int i;
    if (!claim(f, -0.49f, 0.49f, 0.02f, 2.08f, 0.55f, SOLID | SHADOW)) return 0;
    for (i = 0; i < 4; i++) fbox(f, i & 1 ? 0.41f : -0.47f, i & 1 ? 0.47f : -0.41f, 0, 0.26f, i & 2 ? 1.99f : 0.06f, i & 2 ? 2.05f : 0.12f, T_steel, 1);
    fbox(f, -0.47f, 0.47f, 0.24f, 0.34f, 0.06f, 2.05f, T_steel, 0.95f);
    fbox(f, -0.43f, 0.43f, 0.34f, 0.49f, 0.08f, 2.0f, T_sheet, 0.9f);
    fbox(f, -0.3f, 0.3f, 0.49f, 0.58f, 0.14f, 0.45f, T_sheet, 1.1f);
    fbox(f, -0.45f, 0.45f, 0.41f, 0.515f, 0.78f, 2.02f, blanket, 1);
    ftop(f, -0.45f, 0.45f, 0.64f, 0.8f, 0.517f, T_sheet, 1.05f);
    fbox(f, -0.47f, 0.47f, 0, 0.85f, 0.02f, 0.07f, T_steel, 0.9f);
    fbox(f, -0.47f, 0.47f, 0.24f, 0.62f, 2.02f, 2.07f, T_steel, 0.9f);
    return 1;
}
static int p_toilet(Fr f) {
    if (!claim(f, -0.24f, 0.24f, 0.02f, 0.66f, 0.8f, SOLID | SHADOW)) return 0;
    fbox(f, -0.22f, 0.22f, 0.36f, 0.8f, 0.02f, 0.2f, T_steel, 1.5f);
    fbox(f, -0.1f, 0.1f, 0, 0.3f, 0.2f, 0.5f, T_steel, 1.4f);
    fbox(f, -0.19f, 0.19f, 0.28f, 0.44f, 0.2f, 0.66f, T_steel, 1.6f);
    ftop(f, -0.12f, 0.12f, 0.3f, 0.58f, 0.443f, T_dark, 1);
    return 1;
}
static int p_sink(Fr f) {
    if (!claim(f, -0.36f, 0.36f, 0.02f, 0.48f, 0.9f, SOLID)) return 0;
    fbox(f, -0.33f, 0.33f, 0.74f, 0.9f, 0.02f, 0.46f, T_steel, 1.5f);
    ftop(f, -0.24f, 0.24f, 0.14f, 0.4f, 0.903f, T_dark, 1.4f);
    fbox(f, -0.05f, 0.05f, 0, 0.74f, 0.04f, 0.14f, T_steel, 1);
    fbox(f, -0.025f, 0.025f, 0.9f, 1.02f, 0.06f, 0.1f, T_edge, 1.3f);
    fbox(f, -0.025f, 0.025f, 0.99f, 1.02f, 0.06f, 0.22f, T_edge, 1.3f);
    fbox(f, -0.32f, 0.32f, 1.18f, 1.82f, 0.02f, 0.05f, T_steel, 1);
    fpanel(f, -0.28f, 0.28f, 1.22f, 1.78f, 0.053f, T_wallblue, 1.5f, 1.6f, 1.7f, 1);
    return 1;
}
static int p_bench(Fr f, float len) {
    float h = len / 2;
    if (!claim(f, -h, h, 0.04f, 0.5f, 0.46f, SOLID | SHADOW)) return 0;
    fbox(f, -h, h, 0.4f, 0.46f, 0.06f, 0.48f, T_desk, 1.1f);
    fbox(f, -h + 0.08f, -h + 0.14f, 0, 0.4f, 0.1f, 0.44f, T_steel, 1);
    fbox(f, h - 0.14f, h - 0.08f, 0, 0.4f, 0.1f, 0.44f, T_steel, 1);
    return 1;
}
static int p_table(float x, float z, float w, float d, float h, GLuint top, int flags) {
    Fr f = freef(x, z, 0);
    float hw = w / 2, hd = d / 2;
    int i;
    if (!claim(f, -hw, hw, -hd, hd, h, SOLID | SHADOW | flags)) return 0;
    fbox(f, -hw, hw, h - 0.06f, h, -hd, hd, top, 1.05f);
    for (i = 0; i < 4; i++) {
        float u = i & 1 ? hw - 0.1f : -hw + 0.04f, v = i & 2 ? hd - 0.1f : -hd + 0.04f;
        fbox(f, u, u + 0.06f, 0, h - 0.06f, v, v + 0.06f, T_steel, 1);
    }
    return 1;
}
/* a canteen table with its two benches */
static void p_mess_table(float x, float z) {
    Fr f = freef(x, z, 0);
    int i;
    if (!claim(f, -1.15f, 1.15f, -0.82f, 0.82f, 0.78f, SOLID | SHADOW)) return;
    fbox(f, -1.15f, 1.15f, 0.72f, 0.78f, -0.4f, 0.4f, T_sheet, 0.72f);
    for (i = -1; i <= 1; i += 2) {
        fbox(f, -1.15f, 1.15f, 0.42f, 0.47f, i * 0.68f - 0.14f, i * 0.68f + 0.14f, T_desk, 1.1f);
        fbox(f, i * 0.85f - 0.04f, i * 0.85f + 0.04f, 0, 0.72f, -0.04f, 0.04f, T_steel, 1);
        fbox(f, i * 0.85f - 0.04f, i * 0.85f + 0.04f, 0.06f, 0.12f, -0.72f, 0.72f, T_steel, 0.9f);
        fbox(f, i * 0.85f - 0.03f, i * 0.85f + 0.03f, 0.12f, 0.42f, -0.71f, -0.65f, T_steel, 1);
        fbox(f, i * 0.85f - 0.03f, i * 0.85f + 0.03f, 0.12f, 0.42f, 0.65f, 0.71f, T_steel, 1);
    }
    for (i = 0; i < 3; i++) {   /* trays and cups */
        unsigned h = hash2((unsigned)(x * 11 + i), (unsigned)(z * 7));
        float u = -0.8f + i * 0.75f, v = (h & 1) ? 0.1f : -0.34f;
        if (h % 3 == 0) continue;
        fbox(f, u - 0.2f, u + 0.2f, 0.78f, 0.8f, v, v + 0.26f, T_suit, 1.1f);
        fbox(f, u + 0.06f, u + 0.14f, 0.8f, 0.9f, v + 0.06f, v + 0.14f, T_sheet, 0.9f);
    }
}
static int p_labbench(Fr f, float len, int salt) {
    float h = len / 2, u;
    int k = 0;
    if (!claim(f, -h, h, 0.02f, 0.8f, 0.92f, SOLID | SHADOW)) return 0;
    fbox(f, -h, h, 0.08f, 0.86f, 0.04f, 0.72f, T_panel, 1.15f);
    fbox(f, -h + 0.05f, h - 0.05f, 0, 0.08f, 0.06f, 0.64f, T_dark, 1);
    fbox(f, -h, h, 0.86f, 0.92f, 0.02f, 0.78f, T_sheet, 0.8f);
    for (u = -h + 0.6f; u < h - 0.2f; u += 0.6f) fpanel(f, u - 0.005f, u + 0.005f, 0.12f, 0.82f, 0.723f, T_dark, 1, 1, 1, 1);
    for (u = -h + 0.3f; u < h - 0.1f; u += 0.6f) fbox(f, u - 0.07f, u + 0.07f, 0.7f, 0.73f, 0.72f, 0.745f, T_edge, 1.2f);
    for (u = -h + 0.35f; u < h - 0.25f; u += 0.55f, k++) {
        unsigned v = hash2((unsigned)(f.ox * 13 + f.oz * 5) + k, (unsigned)salt);
        V3 c = fp(f, u, 0, 0.3f);
        switch (v % 6) {
        case 0: cyl(c.x, c.z, 0.92f, 1.08f, 0.07f, T_toxic, 0.9f, 1); cyl(c.x, c.z, 1.08f, 1.16f, 0.025f, T_sheet, 1, 0); break;
        case 1:   /* microscope */
            fbox(f, u - 0.1f, u + 0.1f, 0.92f, 0.97f, 0.18f, 0.44f, T_dark, 1.3f);
            fbox(f, u - 0.03f, u + 0.03f, 0.97f, 1.26f, 0.2f, 0.27f, T_dark, 1.3f);
            fbox(f, u - 0.035f, u + 0.035f, 1.16f, 1.3f, 0.24f, 0.36f, T_sheet, 0.9f);
            break;
        case 2:   /* analyser */
            fbox(f, u - 0.22f, u + 0.22f, 0.92f, 1.2f, 0.14f, 0.5f, T_sheet, 0.85f);
            fpanel(f, u - 0.16f, u + 0.02f, 1.02f, 1.14f, 0.503f, T_monitor, 1.1f, 1.3f, 1.25f, 0);
            fpanel(f, u + 0.1f, u + 0.13f, 1.06f, 1.09f, 0.503f, tex_white, 0.4f, 2.2f, 0.6f, 0);
            break;
        case 3:   /* rack of tubes */
            fbox(f, u - 0.16f, u + 0.16f, 0.92f, 0.98f, 0.24f, 0.36f, T_steel, 1.2f);
            { int t; for (t = 0; t < 4; t++) fbox(f, u - 0.13f + t * 0.075f, u - 0.1f + t * 0.075f, 0.98f, 1.1f, 0.28f, 0.31f, t & 1 ? T_red : T_blue, 1.1f); }
            break;
        case 4: ftop(f, u - 0.14f, u + 0.12f, 0.3f, 0.66f, 0.922f, T_document, 1); break;
        default: break;
        }
    }
    return 1;
}
/* kitchen and serving counters */
static int p_counter(Fr f, float len, GLuint body) {
    float h = len / 2, u;
    if (!claim(f, -h, h, 0.02f, 0.75f, 0.93f, SOLID | SHADOW)) return 0;
    fbox(f, -h, h, 0.08f, 0.87f, 0.04f, 0.68f, body, 1.1f);
    fbox(f, -h + 0.05f, h - 0.05f, 0, 0.08f, 0.06f, 0.6f, T_dark, 1);
    fbox(f, -h, h, 0.87f, 0.93f, 0.02f, 0.74f, T_steel, 1.35f);
    for (u = -h + 0.6f; u < h - 0.2f; u += 0.6f) fpanel(f, u - 0.005f, u + 0.005f, 0.12f, 0.83f, 0.683f, T_dark, 1, 1, 1, 1);
    for (u = -h + 0.3f; u < h - 0.1f; u += 0.6f) fbox(f, u - 0.09f, u + 0.09f, 0.72f, 0.745f, 0.68f, 0.71f, T_edge, 1.2f);
    return 1;
}
static int p_fridge(Fr f) {
    if (!claim(f, -0.47f, 0.47f, 0.02f, 0.78f, 2.05f, SOLID | SHADOW)) return 0;
    fbox(f, -0.45f, 0.45f, 0.05f, 2.02f, 0.02f, 0.74f, T_sheet, 0.72f);
    fpanel(f, -0.43f, 0.43f, 1.28f, 1.3f, 0.743f, T_dark, 1, 1, 1, 1);
    fbox(f, 0.3f, 0.36f, 0.55f, 1.15f, 0.74f, 0.8f, T_edge, 1.1f);
    fbox(f, 0.3f, 0.36f, 1.42f, 1.8f, 0.74f, 0.8f, T_edge, 1.1f);
    fpanel(f, -0.3f, -0.06f, 1.72f, 1.84f, 0.743f, T_monitor, 0.8f, 1.2f, 1.4f, 0);
    return 1;
}
static int p_stove(Fr f) {
    int i;
    if (!claim(f, -0.62f, 0.62f, 0.02f, 0.76f, 0.93f, SOLID | SHADOW)) return 0;
    fbox(f, -0.6f, 0.6f, 0, 0.9f, 0.02f, 0.72f, T_steel, 1);
    ftop(f, -0.55f, 0.55f, 0.08f, 0.68f, 0.903f, T_dark, 1);
    for (i = 0; i < 4; i++) ftop(f, (i & 1 ? 0.14f : -0.4f), (i & 1 ? 0.4f : -0.14f), (i & 2 ? 0.44f : 0.12f), (i & 2 ? 0.66f : 0.34f), 0.906f, T_lead, 1.6f);
    fpanel(f, -0.45f, 0.45f, 0.15f, 0.6f, 0.723f, T_dark, 1.2f, 1.2f, 1.2f, 1);
    fbox(f, -0.4f, 0.4f, 0.63f, 0.66f, 0.72f, 0.76f, T_edge, 1.3f);
    for (i = 0; i < 4; i++) fpanel(f, -0.4f + i * 0.24f, -0.34f + i * 0.24f, 0.76f, 0.82f, 0.723f, T_dark, 1, 1, 1, 1);
    /* extraction hood and duct */
    fbox(f, -0.66f, 0.66f, 2.0f, 2.3f, 0.02f, 0.72f, T_steel, 1.1f);
    fbox(f, -0.2f, 0.2f, 2.3f, WALL_H, 0.02f, 0.4f, T_steel, 0.9f);
    return 1;
}
static int p_washer(Fr f) {
    int i;
    V3 n;
    if (!claim(f, -0.4f, 0.4f, 0.02f, 0.74f, 1.1f, SOLID | SHADOW)) return 0;
    fbox(f, -0.38f, 0.38f, 0.04f, 1.08f, 0.02f, 0.7f, T_sheet, 0.8f);
    fpanel(f, -0.34f, 0.34f, 0.88f, 1.02f, 0.703f, T_panel, 1.1f, 1.1f, 1.1f, 1);
    fpanel(f, 0.18f, 0.22f, 0.93f, 0.97f, 0.706f, tex_white, 2.0f, 1.2f, 0.2f, 0);
    n = v3(f.dx, 0, f.dz);
    for (i = 0; i < 2; i++) {   /* round door: rim then glass, as two octagons */
        float r = i ? 0.17f : 0.25f, d = i ? 0.709f : 0.705f, a = r * 0.414f;
        float pts[8][2];
        V3 p[8];
        int k;
        pts[0][0] = -a; pts[0][1] = -r; pts[1][0] = a; pts[1][1] = -r; pts[2][0] = r; pts[2][1] = -a; pts[3][0] = r; pts[3][1] = a;
        pts[4][0] = a; pts[4][1] = r; pts[5][0] = -a; pts[5][1] = r; pts[6][0] = -r; pts[6][1] = a; pts[7][0] = -r; pts[7][1] = -a;
        for (k = 0; k < 8; k++) p[k] = fp(f, pts[k][0], 0.5f + pts[k][1], d);
        for (k = 1; k < 7; k += 2) face_quad(p[0], p[k], p[k+1], p[(k+2)&7], n, i ? T_dark : T_edge, i ? 0.8f : 1.2f);
    }
    return 1;
}
static int p_rack(Fr f, int flags) {
    int i, k;
    if (!claim(f, -0.38f, 0.38f, 0.02f, 0.86f, 2.2f, SOLID | SHADOW | flags)) return 0;
    fbox(f, -0.36f, 0.36f, 0, 2.2f, 0.02f, 0.82f, T_dark, 1.2f);
    for (i = 0; i < 9; i++) {
        float y = 0.12f + i * 0.22f;
        unsigned h = hash2((unsigned)(f.ox * 23 + f.oz * 3), (unsigned)i);
        fpanel(f, -0.3f, 0.3f, y, y + 0.17f, 0.823f, T_gun, 1.4f, 1.4f, 1.5f, 1);
        for (k = 0; k < 3; k++) if ((h >> k) & 1) {
            float r = (h >> (8 + k)) & 1 ? 0.3f : 2.2f, g = (h >> (8 + k)) & 1 ? 2.2f : 1.3f;
            if ((h >> (16 + k)) % 7 == 0) { r = 2.4f; g = 0.2f; }
            fpanel(f, -0.26f + k * 0.06f, -0.235f + k * 0.06f, y + 0.07f, y + 0.095f, 0.826f, tex_white, r, g, 0.3f, 0);
        }
    }
    return 1;
}
static int p_breaker(Fr f) {
    int i;
    unsigned h = hash2((unsigned)(f.ox * 5), (unsigned)(f.oz * 29));
    if (!claim(f, -0.47f, 0.47f, 0.02f, 0.42f, 2.0f, SOLID | SHADOW)) return 0;
    fbox(f, -0.45f, 0.45f, 0.1f, 1.95f, 0.02f, 0.38f, T_olive, 1.15f);
    fbox(f, -0.45f, 0.45f, 0, 0.1f, 0.02f, 0.4f, T_dark, 1);
    fpanel(f, -0.008f, 0.008f, 0.14f, 1.9f, 0.383f, T_dark, 1, 1, 1, 1);
    for (i = 0; i < 4; i++) {
        float u = -0.34f + i * 0.2f;
        int on = (h >> i) & 1;
        fpanel(f, u, u + 0.06f, 1.7f, 1.76f, 0.383f, tex_white, on ? 0.3f : 2.2f, on ? 2.0f : 0.4f, 0.2f, 0);
        fbox(f, u, u + 0.06f, 1.2f + on * 0.1f, 1.3f + on * 0.1f, 0.38f, 0.42f, T_dark, 1.3f);
    }
    fpanel(f, 0.08f, 0.36f, 0.62f, 0.84f, 0.383f, T_hazard, 1, 1, 1, 1);
    fpanel(f, -0.34f, -0.1f, 0.66f, 0.8f, 0.383f, T_document, 1, 1, 1, 1);
    fbox(f, -0.06f, 0.06f, 1.95f, WALL_H, 0.04f, 0.14f, T_steel, 0.9f);
    return 1;
}
static int p_couch(Fr f) {
    if (!claim(f, -1.05f, 1.05f, 0.02f, 0.92f, 0.9f, SOLID | SHADOW)) return 0;
    fbox(f, -0.86f, 0.86f, 0.08f, 0.34f, 0.06f, 0.88f, T_suit, 0.8f);
    fbox(f, -0.86f, -0.01f, 0.34f, 0.46f, 0.26f, 0.9f, T_suit, 1.05f);
    fbox(f, 0.01f, 0.86f, 0.34f, 0.46f, 0.26f, 0.9f, T_suit, 1.05f);
    fbox(f, -0.86f, 0.86f, 0.34f, 0.9f, 0.04f, 0.28f, T_suit, 0.95f);
    fbox(f, -1.04f, -0.86f, 0.08f, 0.62f, 0.04f, 0.9f, T_suit, 0.85f);
    fbox(f, 0.86f, 1.04f, 0.08f, 0.62f, 0.04f, 0.9f, T_suit, 0.85f);
    return 1;
}
static int p_vending(Fr f) {
    int i, j;
    if (!claim(f, -0.52f, 0.52f, 0.02f, 0.82f, 1.95f, SOLID | SHADOW)) return 0;
    fbox(f, -0.5f, 0.5f, 0, 1.95f, 0.02f, 0.78f, hash2((unsigned)f.ox, (unsigned)f.oz) & 1 ? T_red : T_suit, 0.55f);
    fpanel(f, -0.42f, 0.18f, 0.55f, 1.78f, 0.783f, T_dark, 1.6f, 1.8f, 2.0f, 1);
    for (j = 0; j < 4; j++) for (i = 0; i < 3; i++) {
        unsigned h = hash2((unsigned)(i + 3 * j), (unsigned)(f.ox + f.oz));
        fpanel(f, -0.37f + i * 0.18f, -0.26f + i * 0.18f, 0.66f + j * 0.29f, 0.84f + j * 0.29f, 0.786f,
               tex_white, (h & 1) ? 0.9f : 0.25f, (h & 2) ? 0.75f : 0.35f, (h & 4) ? 0.8f : 0.2f, 0);
    }
    fpanel(f, 0.24f, 0.42f, 1.35f, 1.62f, 0.783f, T_monitor, 1.0f, 1.3f, 1.2f, 0);
    fpanel(f, 0.28f, 0.38f, 0.95f, 1.2f, 0.783f, T_dark, 1, 1, 1, 1);
    fpanel(f, -0.35f, 0.15f, 0.18f, 0.38f, 0.783f, T_dark, 0.8f, 0.8f, 0.8f, 1);
    return 1;
}
static void p_cross(Fr f, float y, float s, float d) {
    fpanel(f, -s, s, y - s, y + s, d, T_sheet, 1, 1, 1, 1);
    fpanel(f, -s * 0.22f, s * 0.22f, y - s * 0.7f, y + s * 0.7f, d + 0.003f, T_red, 1.1f, 0.6f, 0.6f, 1);
    fpanel(f, -s * 0.7f, -s * 0.22f, y - s * 0.22f, y + s * 0.22f, d + 0.003f, T_red, 1.1f, 0.6f, 0.6f, 1);
    fpanel(f, s * 0.22f, s * 0.7f, y - s * 0.22f, y + s * 0.22f, d + 0.003f, T_red, 1.1f, 0.6f, 0.6f, 1);
}
static int p_medcab(Fr f) {
    if (!claim(f, -0.62f, 0.62f, 0.02f, 0.46f, 1.9f, SOLID | SHADOW)) return 0;
    fbox(f, -0.6f, 0.6f, 0.04f, 1.88f, 0.02f, 0.42f, T_sheet, 0.8f);
    fpanel(f, -0.54f, -0.03f, 0.95f, 1.8f, 0.423f, T_wallblue, 0.9f, 1.0f, 1.1f, 1);
    fpanel(f, 0.03f, 0.54f, 0.95f, 1.8f, 0.423f, T_wallblue, 0.9f, 1.0f, 1.1f, 1);
    fpanel(f, -0.54f, 0.54f, 0.88f, 0.9f, 0.423f, T_dark, 1, 1, 1, 1);
    fpanel(f, -0.006f, 0.006f, 0.08f, 1.84f, 0.426f, T_dark, 1, 1, 1, 1);
    p_cross(f, 0.5f, 0.16f, 0.43f);
    return 1;
}
static void p_iv(float x, float z) {
    Fr f = freef(x, z, 0);
    if (!claim(f, -0.15f, 0.15f, -0.15f, 0.15f, 0.5f, 0)) return;
    fbox(f, -0.018f, 0.018f, 0.04f, 1.75f, -0.018f, 0.018f, T_steel, 1.4f);
    fbox(f, -0.18f, 0.18f, 0, 0.04f, -0.02f, 0.02f, T_steel, 1);
    fbox(f, -0.02f, 0.02f, 0, 0.04f, -0.18f, 0.18f, T_steel, 1);
    fbox(f, -0.14f, 0.14f, 1.73f, 1.76f, -0.012f, 0.012f, T_steel, 1.4f);
    fbox(f, 0.06f, 0.15f, 1.46f, 1.68f, -0.03f, 0.03f, T_blue, 0.9f);
}
/* a privacy screen on castors */
static void p_screen_wall(Fr f, float len) {
    if (!claim(f, -0.05f, 0.05f, 0.35f, len, 1.8f, SOLID | SHADOW)) return;
    fbox(f, -0.04f, 0.04f, 0, 1.82f, 0.35f, 0.41f, T_steel, 1.2f);
    fbox(f, -0.04f, 0.04f, 0, 1.82f, len - 0.06f, len, T_steel, 1.2f);
    fbox(f, -0.015f, 0.015f, 0.3f, 1.74f, 0.41f, len - 0.06f, T_suit, 1.5f);
}
/* stacked crates: 1..3, the second on top of the first */
static void p_crate_at(float x, float y, float z, float s) {
    Fr f = freef(x, z, 0);
    float h = s / 2;
    fbox(f, -h, h, y, y + s, -h, h, T_tan, 1.05f);
    fbox(f, -h - 0.012f, h + 0.012f, y + 0.05f, y + 0.11f, -h - 0.012f, h + 0.012f, T_desk, 0.85f);
    fbox(f, -h - 0.012f, h + 0.012f, y + s - 0.11f, y + s - 0.05f, -h - 0.012f, h + 0.012f, T_desk, 0.85f);
}
static int p_crates(float x, float z, float s, int flags) {
    Box2 b;
    unsigned h = hash2((unsigned)(x * 9), (unsigned)(z * 21));
    b.x0 = x - s / 2; b.x1 = x + s / 2; b.z0 = z - s / 2; b.z1 = z + s / 2; b.glass = 0;
    if (!claim_box(&b, s, SOLID | SHADOW | flags)) return 0;
    p_crate_at(x, 0, z, s);
    if (h % 3 == 0) p_crate_at(x + 0.05f, s, z - 0.04f, s * 0.68f);
    else if (h % 3 == 1) p_crate_at(x - 0.1f, s, z + 0.08f, s * 0.45f);
    return 1;
}
static int p_barrel(float x, float z, GLuint t, int flags) {
    Box2 b;
    b.x0 = x - 0.32f; b.x1 = x + 0.32f; b.z0 = z - 0.32f; b.z1 = z + 0.32f; b.glass = 0;
    if (!claim_box(&b, 0.95f, SOLID | SHADOW | flags)) return 0;
    cyl(x, z, 0, 0.94f, 0.31f, t, 1, 1);
    cyl(x, z, 0.22f, 0.28f, 0.325f, T_dark, 1, 0);
    cyl(x, z, 0.66f, 0.72f, 0.325f, T_dark, 1, 0);
    return 1;
}
static int p_pallet(float x, float z) {
    Fr f = freef(x, z, 0);
    unsigned h = hash2((unsigned)(x * 3), (unsigned)(z * 41));
    int i;
    if (!claim(f, -0.65f, 0.65f, -0.55f, 0.55f, 1.0f, SOLID | SHADOW)) return 0;
    for (i = -1; i <= 1; i++) fbox(f, i * 0.55f - 0.07f, i * 0.55f + 0.07f, 0, 0.1f, -0.52f, 0.52f, T_desk, 0.9f);
    for (i = 0; i < 4; i++) fbox(f, -0.62f, 0.62f, 0.1f, 0.14f, -0.52f + i * 0.3f, -0.34f + i * 0.3f, T_desk, 1.05f);
    fbox(f, -0.55f, -0.02f, 0.14f, 0.62f + (h % 3) * 0.1f, -0.45f, 0.42f, T_tan, 1.05f);
    fbox(f, 0.05f, 0.55f, 0.14f, 0.5f + ((h >> 4) % 3) * 0.14f, -0.42f, 0.0f, h & 1 ? T_olive : T_tan, 1);
    if (h & 2) fbox(f, 0.06f, 0.5f, 0.14f, 0.48f, 0.05f, 0.45f, T_panel, 1.1f);
    return 1;
}
static int p_gunrack(Fr f) {
    int i;
    if (!claim(f, -0.66f, 0.66f, 0.02f, 0.45f, 1.9f, SOLID | SHADOW)) return 0;
    fbox(f, -0.65f, -0.59f, 0, 1.9f, 0.02f, 0.42f, T_dark, 1.2f);
    fbox(f, 0.59f, 0.65f, 0, 1.9f, 0.02f, 0.42f, T_dark, 1.2f);
    fbox(f, -0.59f, 0.59f, 0, 0.45f, 0.02f, 0.4f, T_olive, 1);
    fbox(f, -0.59f, 0.59f, 1.82f, 1.9f, 0.02f, 0.4f, T_dark, 1.2f);
    fbox(f, -0.59f, 0.59f, 1.15f, 1.2f, 0.02f, 0.12f, T_steel, 1);
    for (i = 0; i < 4; i++) {
        float u = -0.42f + i * 0.28f;
        if (hash2((unsigned)(f.ox * 3 + i), (unsigned)(f.oz * 7)) % 5 == 0) continue;
        fbox(f, u - 0.03f, u + 0.03f, 0.45f, 1.45f, 0.1f, 0.2f, T_gun, 1.5f);
        fbox(f, u - 0.045f, u + 0.045f, 0.45f, 0.75f, 0.09f, 0.24f, T_gun, 1.2f);
        fbox(f, u - 0.015f, u + 0.015f, 1.45f, 1.68f, 0.13f, 0.17f, T_dark, 1.5f);
        fbox(f, u - 0.02f, u + 0.02f, 0.86f, 1.05f, 0.2f, 0.26f, T_gun, 1.2f);
    }
    return 1;
}
/* a sloped operator console with screens above it */
static int p_console(Fr f, float len, int flags) {
    float h = len / 2, u;
    int k = 0;
    if (!claim(f, -h, h, 0.02f, 0.72f, 1.3f, SOLID | SHADOW | flags)) return 0;
    fbox(f, -h, h, 0, 0.8f, 0.04f, 0.66f, T_steel, 1);
    face_quad(fp(f, -h, 0.8f, 0.7f), fp(f, h, 0.8f, 0.7f), fp(f, h, 1.02f, 0.24f), fp(f, -h, 1.02f, 0.24f), v3(f.dx, 1.6f, f.dz), T_lead, 1.3f);
    fbox(f, -h, h, 0.8f, 1.02f, 0.04f, 0.24f, T_steel, 0.9f);
    fbox(f, -h, h, 1.02f, 1.55f, 0.03f, 0.16f, T_dark, 1.2f);
    for (u = -h + 0.1f; u < h - 0.55f; u += 0.62f, k++) fpanel(f, u, u + 0.52f, 1.08f, 1.48f, 0.163f, T_monitor, 1.1f, 1.3f, 1.25f, 0);
    for (u = -h + 0.12f, k = 0; u < h - 0.1f; u += 0.16f, k++) {
        unsigned v = hash2((unsigned)(f.ox * 7 + f.oz * 11) + k, 5);
        float t = 0.25f + (v % 100) * 0.005f, y = 0.8f + 0.22f * t + 0.006f, d = 0.7f - 0.46f * t;
        V3 p[4];
        p[0] = fp(f, u, y, d); p[1] = fp(f, u + 0.06f, y, d); p[2] = fp(f, u + 0.06f, y + 0.024f, d - 0.05f); p[3] = fp(f, u, y + 0.024f, d - 0.05f);
        if (vdot(vcross(vsub(p[1], p[0]), vsub(p[3], p[0])), v3(f.dx, 1.6f, f.dz)) < 0) { V3 q = p[0]; p[0] = p[1]; p[1] = q; q = p[2]; p[2] = p[3]; p[3] = q; }
        geo_emit(p, tex_white, (v >> 8) % 4 == 0 ? 2.4f : 0.5f, (v >> 8) % 4 == 1 ? 2.0f : (v >> 8) % 4 == 0 ? 0.3f : 0.9f, (v >> 8) % 4 == 2 ? 2.2f : 0.4f);
    }
    return 1;
}
/* a banded tank with a feed pipe to the ceiling */
static int p_tank(float x, float z, float r, float h, GLuint t, int flags) {
    Box2 b;
    b.x0 = x - r; b.x1 = x + r; b.z0 = z - r; b.z1 = z + r; b.glass = 0;
    if (!claim_box(&b, h, SOLID | SHADOW | flags)) return 0;
    cyl(x, z, 0, 0.18f, r * 1.04f, T_dark, 1, 1);
    cyl(x, z, 0.18f, h, r * 0.94f, t, 1, 1);
    cyl(x, z, h * 0.34f, h * 0.34f + 0.09f, r, T_steel, 1, 0);
    cyl(x, z, h - 0.22f, h - 0.13f, r, T_steel, 1, 0);
    cyl(x, z, h, h + 0.14f, r * 0.45f, T_steel, 0.9f, 1);
    cyl(x, z, h + 0.14f, WALL_H, 0.09f, T_steel, 1, 0);
    return 1;
}

/* ---------------- wall dressing (flat, never solid) ---------------- */
/* is this stretch of wall free of doors, signs, readers, tall furniture and other dressing? */
static int wall_free(int side, float s0, float s1, float y0, float y1) {
    Room *R = B.R;
    int k;
    float lo = side < 2 ? R->x0 : R->z0, hi = side < 2 ? R->x1 : R->z1;
    if (B.open[side] || s0 < lo + 0.04f || s1 > hi - 0.04f) return 0;
    for (k = 0; k < B.ngap[side]; k++) {
        Gap *g = &B.gap[side][k];
        float m = g->type == E_WINDOW ? 0.2f : 0.72f;
        if (s1 > g->s0 - m && s0 < g->s1 + m && y0 < g->h + 0.7f) return 0;
    }
    for (k = 0; k < nfoot; k++) {
        Foot *f = &foot[k];
        float a = side < 2 ? f->x0 : f->z0, b = side < 2 ? f->x1 : f->z1;
        int touch = side == 0 ? f->z0 < R->z0 + 0.1f : side == 1 ? f->z1 > R->z1 - 0.1f : side == 2 ? f->x0 < R->x0 + 0.1f : f->x1 > R->x1 - 0.1f;
        if (touch && f->h > y0 && s1 > a && s0 < b) return 0;
    }
    for (k = 0; k < ndeco; k++)
        if (deco[k].side == side && s1 > deco[k].s0 - 0.08f && s0 < deco[k].s1 + 0.08f && y1 > deco[k].y0 && y0 < deco[k].y1) return 0;
    if (ndeco < 64) { deco[ndeco].side = side; deco[ndeco].s0 = s0; deco[ndeco].s1 = s1; deco[ndeco].y0 = y0; deco[ndeco].y1 = y1; ndeco++; }
    return 1;
}
static void d_vent(int side, float s, float y) {
    Fr f = wallf(side, s);
    int i;
    if (!wall_free(side, s - 0.36f, s + 0.36f, y - 0.22f, y + 0.22f)) return;
    fbox(f, -0.36f, 0.36f, y - 0.22f, y + 0.22f, 0, 0.035f, T_steel, 1);
    fpanel(f, -0.31f, 0.31f, y - 0.17f, y + 0.17f, 0.038f, T_dark, 0.7f, 0.7f, 0.7f, 1);
    for (i = 0; i < 4; i++) fpanel(f, -0.31f, 0.31f, y - 0.14f + i * 0.085f, y - 0.115f + i * 0.085f, 0.041f, T_steel, 0.9f, 0.9f, 0.9f, 1);
}
static void d_extinguisher(int side, float s) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.22f, s + 0.22f, 0.45f, 1.75f)) return;
    fbox(f, -0.16f, 0.16f, 0.5f, 1.22f, 0, 0.02f, T_dark, 1);
    fbox(f, -0.09f, 0.09f, 0.55f, 1.05f, 0.02f, 0.18f, T_red, 0.8f);
    fbox(f, -0.035f, 0.035f, 1.05f, 1.14f, 0.06f, 0.14f, T_dark, 1.5f);
    fbox(f, -0.11f, 0.03f, 1.12f, 1.15f, 0.08f, 0.12f, T_dark, 1.5f);
    fpanel(f, -0.06f, 0.06f, 0.72f, 0.86f, 0.183f, T_sheet, 1, 1, 1, 1);
    fpanel(f, -0.13f, 0.13f, 1.42f, 1.68f, 0.012f, T_red, 1.2f, 0.7f, 0.7f, 1);
    fpanel(f, -0.03f, 0.03f, 1.47f, 1.63f, 0.015f, T_sheet, 1, 1, 1, 1);
}
static void d_speaker(int side, float s) {
    Fr f = wallf(side, s);
    int i;
    if (!wall_free(side, s - 0.18f, s + 0.18f, 2.6f, 2.95f)) return;
    fbox(f, -0.17f, 0.17f, 2.62f, 2.92f, 0, 0.1f, T_panel, 1.1f);
    for (i = 0; i < 4; i++) fpanel(f, -0.12f, 0.12f, 2.66f + i * 0.06f, 2.685f + i * 0.06f, 0.103f, T_dark, 1, 1, 1, 1);
}
static void d_camera(int side, float s) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.14f, s + 0.14f, 2.85f, 3.25f)) return;
    fbox(f, -0.06f, 0.06f, 3.06f, 3.22f, 0, 0.04f, T_dark, 1);
    fbox(f, -0.025f, 0.025f, 3.08f, 3.13f, 0.04f, 0.2f, T_steel, 1);
    fbox(f, -0.08f, 0.08f, 2.9f, 3.08f, 0.12f, 0.42f, T_sheet, 0.75f);
    fbox(f, -0.05f, 0.05f, 2.93f, 3.04f, 0.42f, 0.46f, T_dark, 1.2f);
    fpanel(f, 0.04f, 0.065f, 3.05f, 3.07f, 0.423f, tex_white, 2.6f, 0.2f, 0.2f, 0);
}
static void d_ebox(int side, float s) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.28f, s + 0.28f, 0.95f, 1.85f)) return;
    fbox(f, -0.26f, 0.26f, 1.05f, 1.75f, 0, 0.12f, T_panel, 1.25f);
    fpanel(f, -0.21f, 0.21f, 1.1f, 1.7f, 0.123f, T_steel, 0.85f, 0.85f, 0.85f, 1);
    fbox(f, 0.12f, 0.16f, 1.32f, 1.48f, 0.12f, 0.15f, T_dark, 1.5f);
    fpanel(f, -0.14f, 0.06f, 1.5f, 1.63f, 0.126f, T_hazard, 1, 1, 1, 1);
    fbox(f, -0.04f, 0.04f, 1.75f, WALL_H, 0, 0.06f, T_steel, 0.85f);
}
static void d_alarm(int side, float s) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.34f, s + 0.34f, 1.15f, 1.7f)) return;
    fbox(f, -0.3f, -0.12f, 1.3f, 1.5f, 0, 0.06f, T_red, 0.9f);
    fpanel(f, -0.25f, -0.17f, 1.36f, 1.44f, 0.063f, T_sheet, 1, 1, 1, 1);
    fbox(f, 0.04f, 0.28f, 1.2f, 1.62f, 0, 0.07f, T_dark, 1.3f);
    fbox(f, 0.07f, 0.13f, 1.25f, 1.57f, 0.07f, 0.12f, T_rubber, 1.5f);
    fpanel(f, 0.17f, 0.24f, 1.3f, 1.44f, 0.073f, T_edge, 1, 1, 1, 1);
}
static void d_notice(int side, float s) {
    Fr f = wallf(side, s);
    int i;
    if (!wall_free(side, s - 0.55f, s + 0.55f, 1.1f, 2.0f)) return;
    fbox(f, -0.55f, 0.55f, 1.15f, 1.95f, 0, 0.03f, T_steel, 1);
    fpanel(f, -0.5f, 0.5f, 1.2f, 1.9f, 0.033f, T_desk, 1.1f, 1.1f, 1.1f, 1);
    for (i = 0; i < 4; i++) {
        unsigned h = hash2((unsigned)(f.ox * 3 + i), (unsigned)(f.oz * 5));
        float u = -0.44f + i * 0.23f, y = 1.28f + (h % 25) * 0.01f;
        fpanel(f, u, u + 0.17f, y, y + 0.22f + ((h >> 8) % 10) * 0.012f, 0.036f + i * 0.001f, T_document, 1.05f, 1.05f, 1.0f, 1);
    }
}
static void d_poster(int side, float s) {
    Fr f = wallf(side, s);
    unsigned h = hash2((unsigned)(f.ox * 3), (unsigned)(f.oz * 3));
    if (!wall_free(side, s - 0.34f, s + 0.34f, 1.2f, 2.1f)) return;
    fbox(f, -0.3f, 0.3f, 1.25f, 2.05f, 0, 0.025f, T_dark, 1);
    fpanel(f, -0.27f, 0.27f, 1.28f, 2.02f, 0.028f, T_document, 1, 1, 1, 1);
    fpanel(f, -0.22f, 0.22f, 1.72f, 1.96f, 0.031f, h % 3 == 0 ? T_red : h % 3 == 1 ? T_suit : T_amber, 0.9f, 0.9f, 0.9f, 1);
    fpanel(f, -0.22f, 0.22f, 1.55f, 1.6f, 0.031f, T_dark, 1.4f, 1.4f, 1.4f, 1);
    fpanel(f, -0.22f, 0.14f, 1.44f, 1.48f, 0.031f, T_dark, 1.4f, 1.4f, 1.4f, 1);
}
static void d_board(int side, float s) {
    Fr f = wallf(side, s);
    int i;
    if (!wall_free(side, s - 1.05f, s + 1.05f, 0.9f, 2.25f)) return;
    fbox(f, -1.05f, 1.05f, 1.0f, 2.2f, 0, 0.035f, T_edge, 1);
    fpanel(f, -0.99f, 0.99f, 1.06f, 2.14f, 0.038f, T_sheet, 1.05f, 1.05f, 1.05f, 1);
    for (i = 0; i < 6; i++) {
        unsigned h = hash2((unsigned)(f.ox * 7 + i), (unsigned)(f.oz * 9));
        float u = -0.86f + (i % 3) * 0.62f + (h % 10) * 0.01f, y = (i < 3 ? 1.84f : 1.4f) - ((h >> 4) % 10) * 0.012f;
        fpanel(f, u, u + 0.18f + ((h >> 8) % 30) * 0.01f, y, y + 0.022f, 0.041f, h & 1 ? T_suit : T_dark, 0.8f, 0.8f, 0.9f, 1);
    }
    fbox(f, -0.8f, 0.8f, 0.96f, 1.0f, 0, 0.09f, T_steel, 1.2f);
}
static void d_screen(int side, float s, float y) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.75f, s + 0.75f, y - 0.45f, y + 0.45f)) return;
    fbox(f, -0.72f, 0.72f, y - 0.43f, y + 0.43f, 0, 0.07f, T_dark, 1.3f);
    fpanel(f, -0.66f, 0.66f, y - 0.37f, y + 0.37f, 0.073f, T_monitor, 1.1f, 1.3f, 1.25f, 0);
}
static void d_clock(int side, float s) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.22f, s + 0.22f, 2.4f, 2.85f)) return;
    fbox(f, -0.2f, 0.2f, 2.44f, 2.84f, 0, 0.05f, T_dark, 1.2f);
    fpanel(f, -0.17f, 0.17f, 2.47f, 2.81f, 0.053f, T_sheet, 1.1f, 1.1f, 1.1f, 1);
    fpanel(f, -0.008f, 0.008f, 2.63f, 2.76f, 0.056f, T_dark, 1, 1, 1, 1);
    fpanel(f, 0.0f, 0.1f, 2.63f, 2.646f, 0.056f, T_dark, 1, 1, 1, 1);
}
static void d_plate(int side, float s, float y, float w, float h, GLuint t) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - w / 2, s + w / 2, y - h / 2, y + h / 2)) return;
    fbox(f, -w / 2, w / 2, y - h / 2, y + h / 2, 0, 0.03f, t, 1);
}
/* a stencilled sector plate with live lettering */
static void d_sector(int side, float s) {
    Fr f = wallf(side, s);
    Sign *S;
    const MapRoom *m = &map_rooms[B.r];
    if (!wall_free(side, s - 0.55f, s + 0.55f, 1.75f, 2.35f)) return;
    fbox(f, -0.57f, 0.57f, 1.77f, 2.33f, 0, 0.02f, T_dark, 1);
    S = sign_panel(side, s, 1.8f, 0.5f, 0.028f, T_signb[m->y <= 12 ? 0 : m->y <= 28 ? 1 : 2], 1);
    if (S) {
        S->style = m->y <= 12 ? 0 : m->y <= 28 ? 1 : 2;
        snprintf(S->l1, 16, "%s", m->y <= 12 ? "ENTRANCE ZONE" : m->y <= 28 ? "HEAVY CONT." : "LIGHT CONT.");
        snprintf(S->l2, 16, "SECTOR %02d-%02d", m->x, m->y);
    }
}
/* a strip light or beacon set into the wall */
static void d_beacon(int side, float s, float r, float g, float b) {
    Fr f = wallf(side, s);
    if (!wall_free(side, s - 0.13f, s + 0.13f, 2.5f, 2.75f)) return;
    fbox(f, -0.11f, 0.11f, 2.52f, 2.72f, 0, 0.07f, T_dark, 1.2f);
    fpanel(f, -0.07f, 0.07f, 2.56f, 2.68f, 0.073f, tex_white, r, g, b, 0);
}
/* vertical pipe bundle */
static void d_risers(int side, float s) {
    Room *R = B.R;
    int i;
    if (!wall_free(side, s - 0.3f, s + 0.3f, 0, WALL_H)) return;
    for (i = 0; i < 3; i++) {
        V3 p = side_point(R, side, s - 0.2f + i * 0.2f, 0, 0.11f);
        cyl(p.x, p.z, 0, WALL_H, i == 1 ? 0.075f : 0.05f, i == 1 ? T_red : T_steel, i == 1 ? 0.7f : 1, 0);
    }
    wall_box(R, side, s - 0.3f, s + 0.3f, 0.9f, 0.98f, 0.14f, T_dark, 1);
    wall_box(R, side, s - 0.3f, s + 0.3f, 2.6f, 2.68f, 0.14f, T_dark, 1);
}

/* ---------------- places that must stay clear (positions game.c uses) ---------------- */
static const struct { const char *room; float x, z, r; } keep_tab[] = {
    {"Observation 173", 1.5f, 1.5f, 0.6f},    {"Observation 173", -3.05f, 0, 0.8f},  {"Observation 173", 1.6f, 1.2f, 0.7f},
    {"Observation 173", -2.75f, -1.4f, 0.9f}, {"Observation 173", -2.05f, -1.0f, 0.6f}, {"Observation 173", 2.85f, 1.0f, 0.9f},
    {"Lab 02 - SCP-914", -5.0f, 4.0f, 0.6f},  {"Records", 1, 1, 0.6f},               {"Admin offices", -2.5f, 2.5f, 0.6f},
    {"Storage", 0, 1, 0.7f},                  {"Archive", 0, 1, 0.7f},               {"Femur breaker", 0, 1, 0.7f},
    {"Observation 096", 0, 1, 0.7f},          {"Observation 049", 1.5f, 1.5f, 0.6f}, {"Observation 049", -0.8f, -1.0f, 1.0f},
    {"Turbine hall", -2, -2.5f, 0.6f},        {"Turbine hall", 0, 1.5f, 0.6f},       {"Capacitor bank", 0, 1.0f, 0.9f},
    {"Containment Controls", 2, 2, 0.6f},     {"Isolation hall", 0, 1, 0.7f},        {"Specimens", 1, 1, 0.6f},
    {"Specimens", -1, -1.5f, 0.6f},           {"Washdown", 0, 1, 0.7f},              {"Clinic", -1, 2.0f, 0.6f},
    {"Medical bay", 0, 1.5f, 0.7f},           {"Supply room", 0, 1, 0.7f},           {"Security wing", 1, 1, 0.6f},
    {"Heavy armory", 1, 0, 0.6f},             {"Heavy armory", -1, 0, 0.6f},         {"Armory", 0, 1.5f, 0.6f},
    {"Armory", 1, 0, 0.6f},                   {"Security HQ", -2, 1.5f, 0.6f},
    {"Security HQ", 0.8f, 0.6f, 0.9f},        {"Security chief", 0.8f, 0.6f, 0.9f},  {"Director's office", 0.8f, 0.6f, 0.9f},
    {"Server room", 0.8f, 0.6f, 0.9f},        {"Security chief", 0.5f, 0.5f, 0.5f},  {"Director's office", 0.5f, 0.5f, 0.5f},
    {"Server room", 0.5f, 0.5f, 0.5f},
    {"Lockers", 0.5f, 0.8f, 1.0f},            {"Lockers", 1.1f, 0.4f, 0.5f},         {"Lockers", -1, 1, 0.6f},
    {"Genetics lab", -1.0f, 1.6f, 1.0f},      {"Genetics lab", -0.3f, 1.2f, 0.5f},   {"Transfer bay", 1.0f, 0.5f, 1.0f},
    {"Watch desk", -1.5f, -2.0f, 0.6f},       {"Watch desk", -0.9f, -1.6f, 0.45f},   {"Watch desk", -2.0f, -1.4f, 0.45f},
    {"SCP-096 containment", -3.5f, -2.5f, 1.2f}, {"SCP-096 containment", 0.3f, 3.7f, 1.6f},
    {"Generator", 0, 1.9f, 0.7f},             {"Exciter room", 0, 1.9f, 0.7f},
};
static void add_keep(float x, float z, float r) { if (nkeep < 24) { keep[nkeep].x = x; keep[nkeep].z = z; keep[nkeep].r = r; nkeep++; } }
static void collect_clearances(void) {
    Room *R = B.R;
    int i, j, k, n = 0;
    V3 in[6];
    for (i = 0; i < (int)(sizeof keep_tab / sizeof keep_tab[0]); i++)
        if (name_eq(B.r, keep_tab[i].room)) add_keep(B.cx + keep_tab[i].x, B.cz + keep_tab[i].z, keep_tab[i].r);
    /* straight walking lines between the doors (NPCs don't steer round things) */
    for (k = 0; k < R->ndoors && n < 4; k++) {
        const Door *D = &doors[R->doors[k]];
        V3 p = D->pos;
        if (D->type == E_WINDOW || D->type == E_HALL) continue;
        if (D->vertical) p.x += p.x < B.cx ? 1.3f : -1.3f; else p.z += p.z < B.cz ? 1.3f : -1.3f;
        in[n++] = p;
    }
    if (n == 1) { aisle[naisle].a = in[0]; aisle[naisle].b = v3(B.cx, 0, B.cz); naisle++; }
    for (i = 0; i < n; i++) for (j = i + 1; j < n; j++) if (naisle < 12) { aisle[naisle].a = in[i]; aisle[naisle].b = in[j]; naisle++; }
}

/* ---------------- floor markings ---------------- */
static int is_wet(int r) { return name_has(r, "Showers") || name_has(r, "Washdown") || name_has(r, "Sluice") || name_has(r, "Decon"); }
static void room_paint(void) {
    Room *R = B.R;
    int r = B.r, side, k;
    float cx = B.cx, cz = B.cz;
    /* yellow and black in front of heavy doors */
    for (side = 0; side < 4; side++) for (k = 0; k < B.ngap[side]; k++) {
        Gap *g = &B.gap[side][k];
        V3 a, b;
        if (g->type == E_HALL || g->type == E_WINDOW || g->heavy <= 0) continue;
        a = side_point(R, side, g->s0, 0, 0.06f); b = side_point(R, side, g->s1, 0, 0.42f);
        add_paint(a.x < b.x ? a.x : b.x, a.z < b.z ? a.z : b.z, a.x < b.x ? b.x : a.x, a.z < b.z ? b.z : a.z, T_hazard, 0.85f);
    }
    if (R->corridor) {
        const MapRoom *m = &map_rooms[r];
        unsigned h = hash2((unsigned)(m->y / 9), (unsigned)R->sector);
        GLuint t = R->sector == 'H' ? T_amber : R->sector == 'L' ? T_sheet : R->sector == 'E' ? T_blue : T_amber;
        float sh = R->sector == 'H' ? 0.55f : 0.5f, x0 = R->x0 - (B.open[2] ? WALL_T : 0), x1 = R->x1 + (B.open[3] ? WALL_T : 0);
        float z0 = R->z0 - (B.open[0] ? WALL_T : 0), z1 = R->z1 + (B.open[1] ? WALL_T : 0);
        if (h % 5 != 0) {   /* guide lines down both walls */
            if (!B.open[0]) add_paint(x0, R->z0 + 0.42f, x1, R->z0 + 0.52f, t, sh);
            if (!B.open[1]) add_paint(x0, R->z1 - 0.52f, x1, R->z1 - 0.42f, t, sh);
            if (!B.open[2]) add_paint(R->x0 + 0.42f, z0, R->x0 + 0.52f, z1, t, sh);
            if (!B.open[3]) add_paint(R->x1 - 0.52f, z0, R->x1 - 0.42f, z1, t, sh);
        }
        if (hash2((unsigned)r, 31) % 11 == 0) add_paint(cx - 0.6f, cz - 0.6f, cx + 0.6f, cz + 0.6f, T_grate, 1);
        return;
    }
    if (is_wet(r)) add_paint(cx - 1.6f, R->z0 + 1, cx + 1.6f, R->z1 - 1, T_grate, 1);
    else if (name_has(r, "Rail")) { add_paint(R->x0, R->z0, R->x1, R->z0 + 3.2f, T_grate, 0.7f); add_paint(R->x0, R->z0 + 3.2f, R->x1, R->z0 + 3.6f, T_hazard, 1); }
    else if (name_has(r, "914")) add_paint(cx - 6.2f, R->z0 + 4.4f, cx + 6.2f, R->z0 + 4.6f, T_hazard, 0.9f);
    else if (name_eq(r, "Generator") || name_has(r, "Turbine") || name_has(r, "Exciter") || name_has(r, "Boilers")) paint_frame(cx - 2.0f, cz - 1.6f, cx + 2.0f, cz + 1.6f, 0.18f, T_hazard, 0.9f);
    else if (name_has(r, "Testing")) paint_frame(cx - 2.6f, cz - 2.6f, cx + 2.6f, cz + 2.6f, 0.2f, T_hazard, 0.9f);
    else if (name_has(r, "Cargo lift")) { paint_frame(cx - 2.6f, cz - 2.6f, cx + 2.6f, cz + 2.6f, 0.3f, T_hazard, 0.9f); add_paint(cx - 2.3f, cz - 2.3f, cx + 2.3f, cz + 2.3f, T_grate, 1); }
    else if (name_has(r, "Lobby") && !name_has(r, "Elevator")) {
        add_paint(cx - 2.4f, cz - 2.4f, cx + 2.4f, cz + 2.4f, T_dark, 1.5f);
        add_paint(cx - 2.0f, cz - 2.0f, cx + 2.0f, cz + 2.0f, T_wallpale, 0.75f);
        add_paint(cx - 1.1f, cz - 1.1f, cx + 1.1f, cz + 1.1f, T_dark, 1.5f);
        add_paint(cx - 0.45f, cz - 0.45f, cx + 0.45f, cz + 0.45f, T_suit, 0.9f);
    }
    else if (name_has(r, "Director")) add_paint(cx - 3.0f, cz - 1.4f, cx + 3.0f, cz + 2.6f, T_flesh, 0.45f);
    else if (name_has(r, "Day room")) add_paint(R->x0 + 1.4f, cz - 2.8f, R->x0 + 5.2f, cz + 2.8f, T_suit, 0.6f);
    else if (name_has(r, "Gate A")) { add_paint(cx - 3.0f, R->z0 + 0.6f, cx - 2.7f, R->z1 - 2.0f, T_amber, 0.6f); add_paint(cx + 2.7f, R->z0 + 0.6f, cx + 3.0f, R->z1 - 2.0f, T_amber, 0.6f); add_paint(cx - 2.7f, R->z0 + 0.6f, cx + 2.7f, R->z0 + 1.0f, T_hazard, 0.9f); }
    else if (name_has(r, "Transfer") || name_has(r, "Loading") || name_has(r, "Vehicle")) { add_paint(R->x0 + 2.0f, R->z0, R->x0 + 2.15f, R->z1, T_amber, 0.55f); add_paint(R->x1 - 2.15f, R->z0, R->x1 - 2.0f, R->z1, T_amber, 0.55f); }
    else if (name_eq(r, "Tesla gate")) {
        if (B.hasdoor[0] || B.hasdoor[1] || B.open[0] || B.open[1]) { add_paint(R->x0, cz - 0.95f, R->x1, cz - 0.7f, T_hazard, 1); add_paint(R->x0, cz - 0.5f, R->x1, cz + 0.5f, T_grate, 1); add_paint(R->x0, cz + 0.7f, R->x1, cz + 0.95f, T_hazard, 1); }
        else { add_paint(cx - 0.95f, R->z0, cx - 0.7f, R->z1, T_hazard, 1); add_paint(cx - 0.5f, R->z0, cx + 0.5f, R->z1, T_grate, 1); add_paint(cx + 0.7f, R->z0, cx + 0.95f, R->z1, T_hazard, 1); }
    }
    else if (name_has(r, "Checkpoint")) add_paint(R->x0, cz - 0.15f, R->x1, cz + 0.15f, T_amber, 0.6f);
    else if (name_has(r, "035")) paint_frame(cx - 1.4f, cz - 1.4f, cx + 1.4f, cz + 1.4f, 0.15f, T_hazard, 0.9f);
    else if (name_has(r, "096")) { paint_frame(cx - 0.8f, cz - 0.8f, cx + 0.8f, cz + 0.8f, 0.1f, T_dark, 1); add_paint(cx - 0.7f, cz - 0.7f, cx + 0.7f, cz + 0.7f, T_grate, 1); }
    else if (name_has(r, "106 Pressure")) {   /* the black sump under the hanging cell */
        paint_frame(cx - 4.3f, cz - 3.3f, cx + 4.3f, cz + 3.3f, 0.3f, T_hazard, 0.9f);
        add_paint(cx - 4.0f, cz - 3.0f, cx + 4.0f, cz + 3.0f, T_dark, 0.45f);
        add_paint(cx - 2.6f, cz - 1.9f, cx + 2.6f, cz + 1.9f, T_grate, 0.8f);
    }
    else if (name_has(r, "Femur")) {
        paint_frame(cx - 4.0f, cz + 1.1f, cx - 0.8f, cz + 4.1f, 0.16f, T_hazard, 0.9f);
        add_paint(cx - 3.84f, cz + 1.26f, cx - 0.96f, cz + 3.94f, T_flesh, 0.35f);
    }
    else if (name_has(r, "049 chamber")) {
        paint_frame(cx - 1.8f, cz + 0.6f, cx + 1.4f, cz + 4.0f, 0.1f, T_suit, 0.6f);
        add_paint(cx - 1.7f, cz + 0.7f, cx + 1.3f, cz + 3.9f, T_wallpale, 0.55f);
    }
    else if (name_has(r, "173 chamber")) {   /* the line nobody crosses, and where the Class-D stand */
        int i;
        add_paint(R->x0, cz - 0.75f, R->x1, cz - 0.5f, T_hazard, 0.9f);
        paint_frame(cx - 1.7f, cz - 4.4f, cx + 1.7f, cz - 1.4f, 0.12f, T_red, 0.7f);
        for (i = -1; i <= 1; i++) paint_frame(cx + i * 2.2f - 0.4f, cz + 0.8f, cx + i * 2.2f + 0.4f, cz + 1.6f, 0.07f, T_amber, 0.8f);
    }
    /* the stains in the 173 and 106 chambers are blended splats, drawn by the game */
}

/* ---------------- rooms ---------------- */
static float side_lo(int side) { return side < 2 ? B.R->x0 : B.R->z0; }
static float side_hi(int side) { return side < 2 ? B.R->x1 : B.R->z1; }
/* line a wall with a piece every `step` metres; claims reject what would be in the way */
static void line_shelves(int side, int kind, float step) { float s; for (s = side_lo(side) + 0.75f; s <= side_hi(side) - 0.7f; s += step) p_shelf(wallf(side, s), kind, 0); }
static void line_lockers(int side, float from, float to) { float s; for (s = from; s <= to; s += 0.95f) p_locker(wallf(side, s)); }
/* a row of free-standing back-to-back shelving running north-south at x */
static void shelf_row(float x, float z0, float z1, int kind) {
    float z;
    for (z = z0 + 0.62f; z + 0.62f <= z1; z += 1.26f) { p_shelf(freef(x + 0.005f, z, 1), kind, 0); p_shelf(freef(x - 0.005f, z, 3), kind, 0); }
}
/* the little things every ordinary room gets on whatever wall is left */
static void room_fittings(int extras) {
    unsigned h = hash2((unsigned)B.r, 101);
    int side, i;
    for (i = 0; i < extras; i++) {
        unsigned v = hash2(h, (unsigned)i);
        float lo, hi, s;
        side = (i + h) % 4;
        lo = side_lo(side); hi = side_hi(side);
        s = lo + 0.6f + (hi - lo - 1.2f) * ((v % 1000) / 1000.0f);
        switch ((v >> 12) % 8) {
        case 0: d_vent(side, s, 2.85f); break;
        case 1: d_extinguisher(side, s); break;
        case 2: d_speaker(side, s); break;
        case 3: d_camera(side, s); break;
        case 4: d_ebox(side, s); break;
        case 5: d_alarm(side, s); break;
        case 6: d_notice(side, s); break;
        default: d_clock(side, s); break;
        }
    }
}
static void machine(float x0, float z0, float x1, float z1, float h, int flags) {
    Box2 b;
    b.x0 = x0; b.x1 = x1; b.z0 = z0; b.z1 = z1; b.glass = 0;
    if (!claim_box(&b, h, SOLID | SHADOW | flags)) return;
    geo_box(v3(x0, 0, z0), v3(x1, 0.24f, z1), T_dark, 1, 1);
    geo_box(v3(x0 + 0.08f, 0.24f, z0 + 0.08f), v3(x1 - 0.08f, h, z1 - 0.08f), T_panel, 1, 0.95f);
    geo_box(v3(x0 + 0.05f, h * 0.55f, z0 + 0.05f), v3(x1 - 0.05f, h * 0.62f, z1 - 0.05f), T_hazard, 0.5f, 1);
    geo_box(v3(x0 + 0.3f, h, z0 + 0.3f), v3(x1 - 0.3f, h + 0.14f, z1 - 0.3f), T_steel, 1, 1);
}

static void furnish_power(int r) {
    Room *R = B.R;
    float cx = B.cx, cz = B.cz;
    int i;
    float x, z;
    if (name_has(r, "Generator") || name_has(r, "Turbine") || name_has(r, "Boilers") || name_has(r, "Exciter")) {
        machine(cx - 1.6f, cz - 1.2f, cx + 1.6f, cz + 1.2f, 2.4f, FORCE);
        if (name_eq(r, "Generator")) {   /* exhaust stacks and cylinder heads */
            for (i = -1; i <= 1; i += 2) { cyl(cx + i * 0.9f, cz - 0.3f, 2.54f, WALL_H, 0.24f, T_steel, 0.8f, 0); cyl(cx + i * 0.9f, cz - 0.3f, 3.1f, 3.2f, 0.28f, T_dark, 1, 0); }
            for (x = cx - 1.2f; x < cx + 1.3f; x += 0.6f) geo_box(v3(x - 0.2f, 2.54f, cz + 0.25f), v3(x + 0.2f, 2.8f, cz + 0.7f), T_olive, 1, 1);
        } else if (name_has(r, "Exciter")) {   /* coil pack */
            cyl(cx, cz, 2.54f, 3.1f, 0.75f, T_stained, 0.9f, 1);
            for (z = 2.6f; z < 3.1f; z += 0.14f) cyl(cx, cz, z, z + 0.04f, 0.8f, T_dark, 1, 0);
            cyl(cx, cz, 3.1f, WALL_H, 0.1f, T_steel, 1, 0);
        } else {   /* turbine casing and its steam main */
            geo_box(v3(cx - 1.3f, 2.54f, cz - 0.55f), v3(cx + 1.3f, 3.0f, cz + 0.55f), T_steel, 1, 0.9f);
            for (x = cx - 1.0f; x < cx + 1.1f; x += 0.5f) geo_box(v3(x - 0.05f, 2.5f, cz - 0.62f), v3(x + 0.05f, 3.07f, cz + 0.62f), T_dark, 1, 1);
            pipe_run(v3(R->x0, 3.0f, cz), v3(cx - 1.3f, 3.0f, cz), 0.22f, T_steel, 0.9f);
        }
        {   /* gauges on the front face */
            Fr f = freef(cx, cz + 1.12f, 0);
            for (i = 0; i < 4; i++) {
                float u = -1.1f + i * 0.34f;
                fpanel(f, u, u + 0.24f, 1.68f, 1.92f, 0.005f, T_sheet, 1, 1, 1, 1);
                fpanel(f, u + 0.11f, u + 0.13f, 1.8f, 1.9f, 0.008f, T_red, 1, 0.6f, 0.6f, 1);
            }
            fpanel(f, 0.45f, 0.53f, 1.72f, 1.8f, 0.006f, tex_white, 0.3f, 2.2f, 0.4f, 0);
            fpanel(f, 0.62f, 0.7f, 1.72f, 1.8f, 0.006f, tex_white, 2.4f, 1.4f, 0.2f, 0);
        }
        for (z = R->z0 + 1.2f; z < R->z1 - 1; z += 2.4f) p_breaker(wallf(3, z));
        p_console(wallf(2, cz - 2.5f), 1.8f, 0);
        p_barrel(R->x0 + 0.5f, R->z1 - 0.55f, T_olive, 0); p_barrel(R->x0 + 1.2f, R->z1 - 0.55f, T_red, 0);
    } else if (name_has(r, "Capacitor")) {
        for (i = 0; i < 2; i++) for (x = R->x0 + 1.3f; x < R->x1 - 0.9f; x += 1.7f) {
            z = i ? R->z1 - 0.75f : R->z0 + 0.75f;
            if (p_tank(x, z, 0.55f, 2.1f, T_suit, 0)) { cyl(x, z, 2.24f, 2.36f, 0.12f, T_stained, 1, 1); }
        }
        pipe_past_doors(0, 2.9f, R->z0 + 0.75f, 0.07f, T_red, 0.8f);
        pipe_past_doors(1, 2.9f, R->z1 - 0.75f, 0.07f, T_red, 0.8f);
    } else if (name_has(r, "Switches") || name_has(r, "Metering") || name_has(r, "Electrical")) {
        for (z = R->z0 + 0.7f; z < R->z1 - 0.6f; z += 0.96f) { p_breaker(wallf(2, z)); p_breaker(wallf(3, z)); }
        if (name_has(r, "Electrical")) { machine(cx - 3.6f, cz - 1.0f, cx - 2.0f, cz + 1.0f, 1.7f, 0); machine(cx + 2.0f, cz - 1.0f, cx + 3.6f, cz + 1.0f, 1.7f, 0); }
    } else if (name_has(r, "Cistern") || name_has(r, "Cooling") || name_has(r, "Filters")) {
        p_tank(cx, cz, 1.35f, 2.6f, T_steel, FORCE);
        for (i = 0; i < 2; i++) { z = i ? R->z1 - 0.9f : R->z0 + 0.9f; p_tank(R->x0 + 0.8f, z, 0.6f, 2.0f, T_suit, 0); p_tank(R->x1 - 0.8f, z, 0.6f, 2.0f, T_suit, 0); }
    }
    d_risers(2, R->z0 + 0.45f); d_risers(3, R->z1 - 0.45f);
    d_ebox(0, R->x0 + 1.0f); d_extinguisher(1, R->x1 - 0.8f); d_camera(0, R->x1 - 0.5f);
    d_plate(0, R->x0 + 2.0f, 1.6f, 0.6f, 0.4f, T_hazard);
    /* steam and coolant mains overhead */
    for (i = 0; i < 3; i++) pipe_past_doors(0, WALL_H - 0.2f - i * 0.03f, R->z0 + 0.45f + i * 0.4f, 0.12f - i * 0.02f, i == 1 ? T_red : T_steel, i == 1 ? 0.7f : 1);
    for (x = R->x0 + 1.5f; x < R->x1; x += 3.0f) if (!over_door(0, x)) geo_box(v3(x - 0.04f, WALL_H - 0.25f, R->z0 + 0.3f), v3(x + 0.04f, WALL_H, R->z0 + 1.4f), T_dark, 1, 1);
}

static void furnish_medical(int r) {
    Room *R = B.R;
    float cx = B.cx, cz = B.cz, x;
    int i = 0;
    /* the trolley the first aid kit lies on */
    if (name_eq(r, "Clinic") || name_eq(r, "Infirmary")) {
        float tx = name_eq(r, "Clinic") ? cx + 1 : cx, tz = cz - 2.3f;
        Fr f = freef(tx, tz, 0);
        if (claim(f, -0.45f, 0.45f, -0.3f, 0.3f, 0.52f, SOLID | SHADOW | FORCE)) {
            fbox(f, -0.45f, 0.45f, 0.47f, 0.52f, -0.3f, 0.3f, T_steel, 1.35f);
            fbox(f, -0.4f, 0.4f, 0.18f, 0.21f, -0.27f, 0.27f, T_steel, 1.1f);
            for (i = 0; i < 4; i++) fbox(f, i & 1 ? 0.39f : -0.43f, i & 1 ? 0.43f : -0.39f, 0, 0.47f, i & 2 ? 0.24f : -0.28f, i & 2 ? 0.28f : -0.24f, T_steel, 1);
            fbox(f, -0.3f, -0.05f, 0.21f, 0.32f, -0.15f, 0.15f, T_sheet, 0.8f);
        }
    }
    for (i = 0, x = R->x0 + 1.1f; x < R->x1 - 0.8f; x += 2.35f, i++) {
        if (!p_bed(wallf(0, x), T_suit)) continue;
        if (i & 1) p_iv(x + 0.72f, R->z0 + 0.5f); else p_screen_wall(wallf(0, x + 1.15f), 1.9f);
    }
    if (R->z1 - R->z0 > 10) for (x = R->x0 + 1.1f; x < R->x1 - 0.8f; x += 2.35f) p_bed(wallf(1, x), T_suit);
    p_medcab(wallf(3, cz - 0.7f)); p_medcab(wallf(3, cz + 0.7f));
    p_desk(wallf(2, cz + 0.6f), D_PLAIN, 0);
    p_cabinet(wallf(2, cz - 1.0f));
    p_sink(wallf(2, cz - 2.2f));
    { Fr f = wallf(2, cz + 2.6f); if (wall_free(2, cz + 2.2f, cz + 3.0f, 1.7f, 2.5f)) p_cross(f, 2.1f, 0.34f, 0.02f); }
    d_board(3, cz + 2.8f);
    d_screen(2, cz - 1.0f, 2.3f);
    room_fittings(5);
}

/* the first of these walls with no doorway, window or open joint in it */
static int blank_side(int a, int b, int c, int d) {
    int o[4], i;
    o[0] = a; o[1] = b; o[2] = c; o[3] = d;
    for (i = 0; i < 4; i++) if (!B.open[o[i]] && !B.ngap[o[i]]) return o[i];
    return a;
}

static void furnish_offices(int r) {
    Room *R = B.R;
    float cx = B.cx, cz = B.cz, x, z, w = R->x1 - R->x0, d = R->z1 - R->z0;
    int l5 = name_eq(r, "Security chief") || name_eq(r, "Director's office") || name_eq(r, "Security HQ") || name_eq(r, "Server room");
    int i;
    /* desks that keycards and the S-NAV are lying on */
    if (l5) p_desk(freef(cx - 1.2f, cz - 1.8f - 0.4f, 0), D_ITEM, FORCE);
    if (name_eq(r, "Admin offices")) p_desk(freef(cx + 1.5f, cz - 3.0f - 0.4f, 0), D_ITEM, FORCE);
    if (name_has(r, "Server")) {
        for (z = R->z0 + 0.6f; z < R->z1 - 0.5f; z += 0.78f) { p_rack(wallf(2, z), 0); p_rack(wallf(3, z), 0); }
        for (x = cx - 3.4f; x <= cx + 3.5f; x += 6.8f) for (z = R->z0 + 2.6f; z < R->z1 - 2.0f; z += 0.78f) p_rack(freef(x, z, x < cx ? 3 : 1), 0);
        for (x = R->x0 + 2.0f; x < R->x1 - 1; x += 2.0f) p_rack(wallf(0, x), 0);
    } else if (name_has(r, "Director") || name_has(r, "chief")) {
        p_shelf(wallf(2, cz - 2.2f), 2, 0); p_shelf(wallf(2, cz - 0.9f), 2, 0); p_shelf(wallf(2, cz + 0.4f), 2, 0);
        p_couch(wallf(3, cz + 0.6f));
        p_table(cx + 2.7f, cz + 0.6f, 0.8f, 1.2f, 0.45f, T_desk, 0);
        p_cabinet(wallf(0, cx + 3.4f)); p_cabinet(wallf(0, cx + 4.0f));
        p_chair(freef(cx - 1.2f, cz - 0.4f, 0), 0, 0, 1);
        d_board(0, cx + 0.8f); d_screen(1, cx - 3.6f, 1.9f);
    } else if (name_has(r, "Security") || name_has(r, "Gatehouse") || name_has(r, "Duty") || name_has(r, "Dispatch") || name_has(r, "Controls")) {
        int cs = blank_side(0, 1, 3, 2), ls = cs == 2 ? 3 : 2, gs = cs == 3 ? 1 : 3;
        float mid = cs < 2 ? cx : cz;
        for (x = mid - 2.2f; x <= mid + 2.3f; x += 2.2f) p_console(wallf(cs, x), 2.0f, 0);
        for (x = mid - 2.2f; x <= mid + 2.3f; x += 1.55f) d_screen(cs, x, 2.25f);
        for (x = mid - 2.2f; x <= mid + 2.3f; x += 2.2f) {   /* operators' chairs, facing the bank */
            V3 c = side_point(R, cs, x, 0, 1.3f);
            p_chair(freef(c.x, c.z, 0), 0, 0, cs == 0 ? 1.0f : cs == 1 ? -1.0f : 1.0f);
        }
        line_lockers(ls, side_lo(ls) + 2.0f, side_hi(ls) - 2.0f);
        for (z = side_lo(gs) + 1.8f; z < side_hi(gs) - 1.5f; z += 1.6f) if (name_has(r, "Security")) p_gunrack(wallf(gs, z)); else p_cabinet(wallf(gs, z));
        p_desk(wallf(1, R->x0 + 1.8f), D_PLAIN, 0);
        p_desk(wallf(1, R->x1 - 1.8f), D_PLAIN, 0);
        d_board(1, R->x1 - 4.0f);
    } else {
        for (x = R->x0 + 1.5f; x < R->x1 - 1.0f; x += 2.5f) p_desk(wallf(0, x), D_PLAIN, 0);
        for (z = R->z0 + 2.4f; z < R->z1 - 1.2f; z += 2.6f) p_desk(wallf(2, z), D_PLAIN, 0);
        for (i = 0, z = R->z0 + 1.6f; z < R->z1 - 1.2f; z += 0.62f, i++) if ((i % 6) < 4) p_cabinet(wallf(3, z));
        if (w > 16 && d > 10 && !name_eq(r, "Reception")) {   /* cubicles */
            for (x = cx - 4.6f; x <= cx + 4.7f; x += 3.1f) {
                if (!p_desk(freef(x, cz - 0.02f, 0), D_PLAIN, 0)) continue;
                { Box2 b; b.x0 = x - 0.95f; b.x1 = x + 0.95f; b.z0 = cz - 0.09f; b.z1 = cz - 0.03f; b.glass = 0;
                  if (claim_box(&b, 1.25f, SOLID)) geo_box(v3(b.x0, 0.1f, b.z0), v3(b.x1, 1.3f, b.z1), T_suit, 1, 1.15f); }
            }
        }
        if (name_eq(r, "Reception")) {
            for (x = cx - 2.4f; x <= cx - 0.4f; x += 1.95f) if (p_counter(freef(x, R->z0 + 1.7f, 0), 1.9f, T_suit)) fbox(freef(x, R->z0 + 1.7f, 0), -0.95f, 0.95f, 0.93f, 1.14f, 0.66f, 0.74f, T_wallpale, 1);
            p_couch(wallf(1, cx - 3.5f));
        }
        d_board(0, cx); d_board(1, cx - 3.0f); d_screen(0, cx + 3.5f, 2.3f);
    }
    d_clock(1, cx); d_notice(1, cx + 4.6f); d_poster(2, cz); d_poster(3, cz - 1.0f); d_camera(0, R->x1 - 0.45f);
    /* a water cooler in a corner */
    { Fr f = wallf(1, R->x1 - 0.5f); if (claim(f, -0.22f, 0.22f, 0.03f, 0.45f, 1.4f, SOLID | SHADOW)) { fbox(f, -0.2f, 0.2f, 0, 0.95f, 0.04f, 0.42f, T_sheet, 0.8f); cyl(fp(f, 0, 0, 0.23f).x, fp(f, 0, 0, 0.23f).z, 0.95f, 1.36f, 0.14f, T_blue, 0.75f, 1); } }
    room_fittings(3);
}

static void furnish_chamber(int r) {   /* containment: bare floor, hard walls */
    Room *R = B.R;
    float cx = B.cx, cz = B.cz, z, x;
    int side;
    if (name_has(r, "1162")) (void)wall_free(0, cx - 0.45f, cx + 0.45f, 0.9f, 1.7f);   /* keep the hole and its label clear */
    for (side = 0; side < 4; side++) {   /* bolted armour plating */
        float s, lo = side_lo(side), hi = side_hi(side);
        for (s = lo + 1.5f; s < hi - 1.0f; s += 2.6f)
            if (wall_free(side, s - 0.08f, s + 0.08f, 0.14f, 2.45f)) {
                wall_box(R, side, s - 0.07f, s + 0.07f, 0.14f, 2.45f, 0.06f, T_lead, 1.1f);
                wall_box(R, side, s - 0.11f, s + 0.11f, 0.5f, 0.62f, 0.085f, T_steel, 0.8f);
                wall_box(R, side, s - 0.11f, s + 0.11f, 1.95f, 2.07f, 0.085f, T_steel, 0.8f);
            }
    }
    d_camera(0, R->x0 + 0.5f); d_camera(0, R->x1 - 0.5f); d_camera(1, R->x1 - 0.5f);
    d_speaker(0, cx + 1.8f); d_speaker(2, cz);
    d_beacon(0, cx - 1.8f, 2.4f, 0.5f, 0.15f); d_beacon(1, cx + 1.8f, 2.4f, 0.5f, 0.15f);
    d_vent(0, cx, 2.9f); d_vent(3, cz - 2.5f, 2.9f); d_vent(2, cz + 2.5f, 2.9f);
    d_plate(1, cx - 2.4f, 1.6f, 0.8f, 0.45f, T_hazard);
    if (name_has(r, "049")) {   /* its "surgery" */
        {   /* the operating table under a surgical lamp, and what it has done there */
            float tx = cx - 0.2f, tz = cz + 2.3f;
            Box2 b; b.x0 = tx - 0.45f; b.x1 = tx + 0.45f; b.z0 = tz - 1.05f; b.z1 = tz + 1.05f; b.glass = 0;
            if (claim_box(&b, 1.0f, SOLID | SHADOW | FORCE)) {
                int i;
                geo_box(v3(tx - 0.12f, 0, tz - 0.3f), v3(tx + 0.12f, 0.78f, tz + 0.3f), T_dark, 1, 1.3f);
                geo_box(v3(tx - 0.4f, 0, tz - 0.5f), v3(tx + 0.4f, 0.06f, tz + 0.5f), T_steel, 1, 0.9f);
                geo_box(v3(tx - 0.42f, 0.78f, tz - 1.02f), v3(tx + 0.42f, 0.86f, tz + 1.02f), T_steel, 1, 1.2f);
                geo_box(v3(tx - 0.36f, 0.86f, tz - 0.95f), v3(tx + 0.36f, 0.92f, tz + 0.95f), T_sheet, 1, 0.75f);
                for (i = 0; i < 3; i++) geo_box(v3(tx - 0.43f, 0.9f, tz - 0.7f + i * 0.62f), v3(tx + 0.43f, 0.935f, tz - 0.62f + i * 0.62f), T_tan, 1, 0.7f);
                cyl(tx, tz, 2.62f, WALL_H, 0.045f, T_steel, 1, 0);
                cyl(tx, tz, 2.42f, 2.62f, 0.42f, T_steel, 1.1f, 1);
                {
                    V3 q[4];
                    q[0] = v3(tx - 0.27f, 2.41f, tz - 0.27f); q[1] = v3(tx + 0.27f, 2.41f, tz - 0.27f); q[2] = v3(tx + 0.27f, 2.41f, tz + 0.27f); q[3] = v3(tx - 0.27f, 2.41f, tz + 0.27f);
                    geo_emit(q, tex_white, 1.6f, 1.55f, 1.35f);
                }
            }
            p_iv(tx + 0.95f, tz + 0.6f);
        }
        if (p_bed(wallf(2, cz + 3.6f), T_stained)) p_iv(R->x0 + 0.5f, cz + 2.6f);
        for (x = -1.1f; x < 1.2f; x += 0.75f) d_poster(3, cz + x);
        p_desk(wallf(1, R->x1 - 2.0f), D_NOCHAIR, 0);
        p_labbench(wallf(2, cz - 2.6f), 2.2f, 4);
        p_shelf(wallf(1, R->x0 + 1.4f), 1, 0);
    } else if (name_has(r, "106")) {
        /* the lead-lined cell hangs over a black sump, between four magnet towers */
        {
            int i;
            Box2 b; b.x0 = cx - 1.5f; b.x1 = cx + 1.5f; b.z0 = cz - 1.2f; b.z1 = cz + 1.2f; b.glass = 0;
            if (claim_box(&b, 3.0f, SOLID | SHADOW | FORCE)) {
                geo_box(v3(cx - 1.5f, 0.35f, cz - 1.2f), v3(cx + 1.5f, 0.6f, cz + 1.2f), T_lead, 1, 1.0f);
                geo_box(v3(cx - 1.4f, 0.6f, cz - 1.1f), v3(cx + 1.4f, 2.7f, cz + 1.1f), T_stained, 0.8f, 0.42f);
                geo_box(v3(cx - 1.5f, 2.7f, cz - 1.2f), v3(cx + 1.5f, 2.95f, cz + 1.2f), T_lead, 1, 1.0f);
                for (i = 0; i < 4; i++) {
                    float sx = i & 1 ? 1.0f : -1.0f, sz = i & 2 ? 1.0f : -1.0f;
                    geo_box(v3(cx + sx * 1.38f - 0.14f, 0.35f, cz + sz * 1.08f - 0.14f), v3(cx + sx * 1.38f + 0.14f, 2.95f, cz + sz * 1.08f + 0.14f), T_steel, 1, 0.9f);
                    cyl(cx + sx * 1.1f, cz + sz * 0.85f, 2.95f, WALL_H, 0.07f, T_steel, 1, 0);
                    cyl(cx + sx * 1.1f, cz + sz * 0.85f, 0, 0.35f, 0.09f, T_dark, 1, 0);
                }
            }
            for (i = 0; i < 4; i++) {   /* magnet towers: a core with copper windings */
                float mx = cx + (i & 1 ? 3.45f : -3.45f), mz = cz + (i & 2 ? 2.45f : -2.45f), y;
                Box2 m; m.x0 = mx - 0.42f; m.x1 = mx + 0.42f; m.z0 = mz - 0.42f; m.z1 = mz + 0.42f; m.glass = 0;
                if (!claim_box(&m, 3.0f, SOLID | SHADOW | FORCE)) continue;
                geo_box(v3(mx - 0.42f, 0, mz - 0.42f), v3(mx + 0.42f, 0.3f, mz + 0.42f), T_steel, 1, 0.8f);
                cyl(mx, mz, 0.3f, WALL_H, 0.2f, T_dark, 1.3f, 0);
                for (y = 0.45f; y < 2.7f; y += 0.42f) { geo_tint(1.1f, 0.6f, 0.32f); cyl(mx, mz, y, y + 0.27f, 0.37f, T_steel, 1.1f, 1); geo_tint(1, 1, 1); }
                pipe_run(v3(mx, 3.15f, mz), v3(cx, 3.15f, mz), 0.05f, T_dark, 1.4f);
            }
        }
        for (z = R->z0 + 1.0f; z < R->z1 - 1; z += 3.2f) { d_risers(2, z); d_risers(3, z + 1.2f); }
        for (x = R->x0 + 1.5f; x < R->x1 - 1; x += 2.8f) d_plate(0, x, 1.2f, 0.9f, 0.6f, T_stained);
    } else if (name_has(r, "Femur")) {   /* the press */
        float px = cx - 2.4f, pz = cz + 2.6f;
        Box2 b; b.x0 = px - 0.9f; b.x1 = px + 0.9f; b.z0 = pz - 0.6f; b.z1 = pz + 0.6f; b.glass = 0;
        if (claim_box(&b, 2.4f, SOLID | SHADOW)) {
            geo_box(v3(px - 0.9f, 0, pz - 0.5f), v3(px - 0.65f, 2.5f, pz + 0.5f), T_stained, 1, 0.8f);
            geo_box(v3(px + 0.65f, 0, pz - 0.5f), v3(px + 0.9f, 2.5f, pz + 0.5f), T_stained, 1, 0.8f);
            geo_box(v3(px - 0.9f, 2.5f, pz - 0.55f), v3(px + 0.9f, 2.85f, pz + 0.55f), T_hazard, 0.5f, 1);
            geo_box(v3(px - 0.65f, 0, pz - 0.5f), v3(px + 0.65f, 0.7f, pz + 0.5f), T_steel, 1, 0.9f);
            geo_box(v3(px - 0.55f, 1.55f, pz - 0.4f), v3(px + 0.55f, 1.85f, pz + 0.4f), T_lead, 1, 1.2f);
            cyl(px, pz, 1.85f, 2.5f, 0.12f, T_steel, 1, 0);
            geo_box(v3(px - 0.3f, 0.7f, pz - 0.44f), v3(px + 0.3f, 0.78f, pz + 0.44f), T_stained, 1, 1);
            geo_box(v3(px - 0.45f, 0.78f, pz - 0.3f), v3(px + 0.45f, 0.83f, pz - 0.22f), T_tan, 1, 0.7f);
            geo_box(v3(px - 0.45f, 0.78f, pz + 0.22f), v3(px + 0.45f, 0.83f, pz + 0.3f), T_tan, 1, 0.7f);
            for (x = -1; x <= 1; x += 2) { cyl(px + x * 0.45f, pz, 2.85f, WALL_H, 0.08f, T_steel, 1, 0); geo_tint(1.5f, 0.78f, 0.38f); cyl(px + x * 0.45f, pz, 2.95f, 3.3f, 0.16f, T_steel, 1.1f, 1); geo_tint(1, 1, 1); }
        }
        p_console(wallf(3, cz + 1.0f), 1.6f, 0);
    } else if (name_has(r, "079")) {
        Box2 b; b.x0 = cx - 0.7f; b.x1 = cx + 0.7f; b.z0 = R->z0; b.z1 = R->z0 + 0.8f; b.glass = 0;
        if (claim_box(&b, 1.8f, SOLID | SHADOW | FORCE)) {   /* cable trunks into the terminal */
            pipe_run(v3(cx - 0.4f, WALL_H - 0.1f, R->z0 + 0.3f), v3(R->x0, WALL_H - 0.1f, R->z0 + 0.3f), 0.09f, T_dark, 1.4f);
            geo_box(v3(cx - 0.5f, 1.8f, R->z0), v3(cx - 0.36f, WALL_H, R->z0 + 0.14f), T_dark, 1, 1.4f);
            geo_box(v3(cx + 0.36f, 1.8f, R->z0), v3(cx + 0.5f, WALL_H, R->z0 + 0.14f), T_dark, 1, 1.4f);
        }
        for (z = R->z0 + 1.0f; z < R->z1 - 2.0f; z += 0.8f) { p_rack(wallf(2, z), 0); p_rack(wallf(3, z), 0); }
    } else if (name_has(r, "035")) {
        Box2 b; b.x0 = cx - 0.4f; b.x1 = cx + 0.4f; b.z0 = cz - 0.4f; b.z1 = cz + 0.4f; b.glass = 0;
        if (claim_box(&b, 1.0f, SOLID | SHADOW | FORCE)) {
            int i;
            for (i = 0; i < 4; i++) {   /* the posts of its case */
                float x0 = cx + (i & 1 ? 0.9f : -0.96f), z0 = cz + (i & 2 ? 0.9f : -0.96f);
                Box2 c; c.x0 = x0; c.x1 = x0 + 0.06f; c.z0 = z0; c.z1 = z0 + 0.06f; c.glass = 0;
                if (claim_box(&c, 1.1f, SOLID | FORCE)) geo_box(v3(c.x0, 0, c.z0), v3(c.x1, 1.1f, c.z1), T_steel, 1, 1);
            }
        }
        d_plate(0, cx + 3.0f, 1.6f, 0.8f, 0.45f, T_hazard);
    } else if (name_has(r, "012")) {
        for (z = cz - 4.0f; z < cz + 1.0f; z += 1.3f) { d_poster(2, z); d_poster(3, z + 0.5f); }
        d_plate(2, cz + 2.6f, 1.1f, 0.5f, 0.8f, T_flesh);
    } else if (name_has(r, "1162")) {
        p_table(R->x0 + 0.55f, cz, 0.8f, 1.8f, 0.78f, T_desk, 0);
        p_shelf(wallf(3, R->z0 + 2.0f), 0, 0);
        p_cabinet(wallf(2, R->z0 + 1.0f));
    } else if (name_has(r, "939")) {
        for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 1.0f) { p_fridge(wallf(2, z)); p_fridge(wallf(3, z)); }
        d_plate(0, cx - 3.0f, 1.0f, 1.2f, 0.7f, T_flesh);
    } else if (name_has(r, "096")) {
        d_plate(1, cx - 3.6f, 1.3f, 0.5f, 0.9f, T_flesh);
        for (x = -1.6f; x < 1.7f; x += 0.22f) d_plate(1, cx + x, 1.0f + (hash2((unsigned)(x * 50 + 99), 3) % 40) * 0.01f, 0.03f, 0.3f, T_lead);
    } else if (name_has(r, "173")) {
        d_plate(0, cx + 2.6f, 1.2f, 0.9f, 0.5f, T_flesh);
        d_plate(2, cz - 2.6f, 0.7f, 0.6f, 0.7f, T_stained);
    }
}

static void furnish_observation(int r) {
    Room *R = B.R;
    float cx = B.cx, cz = B.cz, x, z;
    int window_w = 0, k;
    for (k = 0; k < B.ngap[2]; k++) if (B.gap[2][k].type == E_WINDOW) window_w = 1;
    for (x = R->x0 + 1.2f; x < R->x1 - 0.9f; x += 2.1f) p_console(wallf(0, x), 1.9f, 0);
    for (x = R->x0 + 1.2f; x < R->x1 - 0.9f; x += 1.55f) d_screen(0, x, 2.25f);
    for (z = R->z0 + 2.2f; z < R->z1 - 1.0f; z += 2.2f) if (!p_desk(wallf(3, z), D_NOCHAIR, 0)) p_cabinet(wallf(3, z));
    p_cabinet(wallf(1, R->x0 + 0.6f)); p_cabinet(wallf(1, R->x0 + 1.2f)); p_cabinet(wallf(1, R->x0 + 1.8f));
    d_board(1, cx + 1.6f);
    d_beacon(window_w ? 2 : 3, cz - 2.6f, 2.4f, 0.4f, 0.2f);
    d_clock(1, cx - 0.8f);
    room_fittings(3);
    (void)r;
}

/* props that game.c draws itself: solid, and furniture keeps out of them */
static void game_prop(float x0, float z0, float x1, float z1, float h) {
    Box2 b;
    b.x0 = x0; b.x1 = x1; b.z0 = z0; b.z1 = z1; b.glass = 0;
    collide_box(&b, h);
    if (nfoot < 128) { foot[nfoot].x0 = x0; foot[nfoot].z0 = z0; foot[nfoot].x1 = x1; foot[nfoot].z1 = z1; foot[nfoot].h = h; nfoot++; }
}
static void game_props(int r) {
    Room *R = B.R;
    float cx = B.cx, cz = B.cz;
    int i;
    if (name_eq(r, "Containment Controls") || name_eq(r, "Maintenance tunnel")) game_prop(R->x0, cz - 1.43f, R->x0 + 0.66f, cz + 1.43f, 1.9f);
    if (name_eq(r, "Generator") || name_eq(r, "Exciter room")) game_prop(cx - 0.24f, cz + 1.25f, cx + 0.24f, cz + 1.66f, 1.1f);
    if (name_eq(r, "Tesla gate")) for (i = 0; i < 2; i++) {   /* the two uprights */
        float a = i ? 0.66f : 0.0f;
        if (B.hasdoor[0] || B.hasdoor[1] || B.open[0] || B.open[1]) game_prop(i ? R->x1 - a : R->x0, cz - 0.42f, i ? R->x1 : R->x0 + 0.66f, cz + 0.42f, 3.0f);
        else game_prop(cx - 0.42f, i ? R->z1 - a : R->z0, cx + 0.42f, i ? R->z1 : R->z0 + 0.66f, 3.0f);
    }
}

/* what each ordinary room is for */
static void furnish(int r) {
    Room *R = B.R;
    float cx = B.cx, cz = B.cz, w = R->x1 - R->x0, d = R->z1 - R->z0, x, z;
    char s = R->sector;
    int i;

    game_props(r);
    if (!strncmp(map_rooms[r].name, "Cell ", 5)) {
        p_bed(freef(R->x0 + 0.5f, R->z1 - 0.02f, 2), T_olive);
        p_toilet(wallf(1, R->x1 - 0.4f));
        p_sink(wallf(3, R->z1 - 1.35f));
        d_vent(1, cx, 2.9f); d_camera(3, R->z0 + 0.4f);
        for (i = 0; i < 9; i++) d_plate(2, R->z0 + 1.0f + i * 0.09f + (i / 5) * 0.12f, 1.5f, 0.018f, 0.17f, T_lead);
        d_poster(3, R->z0 + 1.1f);
    } else if (name_has(r, "914")) {
        /* SCP-914 is drawn by the game; this is its footprint: intake booth, works, output booth */
        add_wall(cx - 6.0f, R->z0, cx - 2.6f, R->z0 + 3.0f);
        add_wall(cx - 2.3f, R->z0, cx + 2.3f, R->z0 + 1.8f);
        add_wall(cx + 2.6f, R->z0, cx + 6.0f, R->z0 + 3.0f);
        geo_shadow(cx - 6.0f, R->z0, cx - 2.6f, R->z0 + 3.0f, 0.004f, 0.45f, 0.6f, 0);
        geo_shadow(cx - 2.3f, R->z0, cx + 2.3f, R->z0 + 1.8f, 0.004f, 0.45f, 0.6f, 0);
        geo_shadow(cx + 2.6f, R->z0, cx + 6.0f, R->z0 + 3.0f, 0.004f, 0.45f, 0.6f, 0);
        if (nfoot < 128) { foot[nfoot].x0 = R->x0; foot[nfoot].x1 = R->x1; foot[nfoot].z0 = R->z0; foot[nfoot].z1 = R->z0 + 5.2f; foot[nfoot].h = 0.1f; nfoot++; }
        for (z = R->z0 + 6.0f; z < R->z1 - 1.0f; z += 2.3f) { p_labbench(wallf(2, z), 2.1f, 1); p_labbench(wallf(3, z), 2.1f, 2); }
        p_desk(wallf(1, R->x0 + 2.2f), D_PLAIN, 0); p_cabinet(wallf(1, R->x0 + 4.0f)); p_cabinet(wallf(1, R->x0 + 4.6f));
        d_board(1, cx - 1.5f); d_screen(1, cx - 4.0f, 2.2f);
        d_beacon(2, R->z0 + 4.0f, 2.4f, 1.6f, 0.2f); d_beacon(3, R->z0 + 4.0f, 2.4f, 1.6f, 0.2f);
        /* the works are fed from the ceiling */
        for (i = -1; i <= 1; i += 2) { cyl(cx + i * 1.7f, R->z0 + 0.7f, 2.8f, WALL_H, 0.2f, T_stained, 0.9f, 0); cyl(cx + i * 4.3f, R->z0 + 1.4f, 2.9f, WALL_H, 0.14f, T_steel, 1, 0); }
        d_extinguisher(2, R->z0 + 4.6f);
    } else if (name_has(r, "Observation")) {
        furnish_observation(r);
    } else if (name_has(r, "Checkpoint")) {
        p_desk(wallf(2, cz - 1.7f), D_PLAIN, 0);
        line_lockers(2, cz + 0.8f, cz + 3.0f);
        p_console(wallf(3, cz - 2.0f), 1.6f, 0);
        for (i = 0; i < 4; i++) {   /* bollards */
            Box2 b; float bx = i & 1 ? R->x1 - 0.25f : R->x0 + 0.25f, bz = cz + (i & 2 ? 0.45f : -0.45f);
            b.x0 = bx - 0.1f; b.x1 = bx + 0.1f; b.z0 = bz - 0.1f; b.z1 = bz + 0.1f; b.glass = 0;
            if (claim_box(&b, 1.0f, SOLID | SHADOW)) { cyl(bx, bz, 0, 0.95f, 0.09f, T_hazard, 1, 1); }
        }
        d_beacon(2, cz, 2.4f, 1.5f, 0.2f); d_beacon(3, cz, 2.4f, 1.5f, 0.2f);
        d_screen(2, cz - 1.7f, 2.1f); d_camera(0, R->x0 + 0.5f); d_camera(1, R->x1 - 0.5f);
        d_plate(3, cz + 2.0f, 1.6f, 1.2f, 0.5f, T_hazard); d_alarm(3, cz + 3.6f); d_vent(1, R->x0 + 1.2f, 2.9f);
    } else if (name_has(r, "SCP-") || name_has(r, "Femur")) {
        if (name_has(r, "Filtration")) {   /* SCP-008 tanks */
            for (x = R->x0 + 1.5f; x < R->x1 - 1; x += 2.2f) p_tank(x, R->z0 + 1.1f, 0.72f, 2.4f, T_toxic, 0);
            pipe_run(v3(R->x0, 2.85f, R->z0 + 1.1f), v3(R->x1, 2.85f, R->z0 + 1.1f), 0.1f, T_steel, 1);
            p_console(wallf(3, cz + 1.0f), 1.6f, 0); p_breaker(wallf(2, cz + 1.2f));
            d_plate(1, cx - 3.0f, 1.6f, 1.0f, 0.5f, T_hazard); d_beacon(1, cx + 3.0f, 2.4f, 1.6f, 0.2f); d_vent(2, cz, 2.9f); d_extinguisher(1, cx + 4.5f);
        } else furnish_chamber(r);
    } else if (name_eq(r, "Containment Controls")) {
        Box2 b; b.x0 = R->x0; b.x1 = R->x0 + 0.55f; b.z0 = cz - 1.4f; b.z1 = cz + 1.4f; b.glass = 0;
        claim_box(&b, 1.6f, SOLID | SHADOW | FORCE);   /* the console the game draws */
        for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 0.8f) p_rack(wallf(3, z), 0);
        p_console(wallf(0, cx - 3.0f), 2.0f, 0); p_console(wallf(1, cx - 3.0f), 2.0f, 0);
        p_desk(wallf(0, cx - 0.4f), D_PLAIN, 0); p_desk(wallf(1, cx - 0.4f), D_PLAIN, 0);
        d_screen(0, cx - 3.0f, 2.3f); d_screen(1, cx - 3.0f, 2.3f); d_screen(2, cz, 2.3f); d_screen(2, cz - 1.55f, 2.3f); d_screen(2, cz + 1.55f, 2.3f);
        d_board(2, cz - 3.6f); d_board(2, cz + 3.6f);
        d_beacon(0, cx + 4.6f, 1.8f, 0.3f, 0.2f); room_fittings(4);
    } else if (name_eq(r, "Maintenance tunnel")) {
        Box2 b; b.x0 = R->x0; b.x1 = R->x0 + 0.55f; b.z0 = cz - 1.4f; b.z1 = cz + 1.4f; b.glass = 0;
        claim_box(&b, 1.6f, SOLID | SHADOW | FORCE);
        for (z = R->z0 + 1.2f; z < R->z1 - 1.0f; z += 2.2f) p_labbench(wallf(3, z), 1.9f, 9);
        for (x = R->x0 + 1.0f; x < R->x1 - 1.0f; x += 1.3f) { p_shelf(wallf(0, x), 0, 0); }
        p_barrel(R->x0 + 0.6f, R->z1 - 0.6f, T_olive, 0); p_barrel(R->x0 + 1.35f, R->z1 - 0.55f, T_olive, 0);
        p_crates(R->x0 + 0.65f, R->z0 + 1.6f, 0.8f, 0);
        for (i = 0; i < 2; i++) pipe_run(v3(R->x0, WALL_H - 0.14f, cz - 1.2f + i * 0.5f), v3(R->x1, WALL_H - 0.14f, cz - 1.2f + i * 0.5f), 0.11f, i ? T_red : T_steel, i ? 0.7f : 1);
        d_risers(2, cz + 2.4f); d_risers(2, cz - 2.4f); d_ebox(3, cz + 4.5f); d_beacon(2, cz, 2.0f, 1.6f, 0.2f); room_fittings(4);
    } else if (name_has(r, "Isolation Cells")) {
        for (x = R->x0 + 4.0f; x < R->x1 - 2; x += 4.4f) {   /* cell partitions */
            Box2 b; b.x0 = x - 0.05f; b.x1 = x + 0.05f; b.z0 = R->z0; b.z1 = R->z0 + 2.5f; b.glass = 0;
            if (claim_box(&b, 3.0f, SOLID)) { geo_box(v3(b.x0, 0, b.z0), v3(b.x1, 3.0f, b.z1), T_lead, 1, 1.1f); geo_box(v3(b.x0 - 0.03f, 2.9f, b.z0), v3(b.x1 + 0.03f, 3.05f, b.z1 + 0.03f), T_hazard, 0.5f, 1); }
        }
        for (i = 0; i < 4; i++) {
            x = R->x0 + 0.7f + i * 4.4f;
            p_bed(wallf(0, x), T_olive); p_toilet(wallf(0, x + 2.6f));
            d_beacon(0, x + 1.5f, 1.8f, 0.3f, 0.15f);
        }
        d_camera(1, R->x0 + 0.5f); d_camera(1, R->x1 - 0.5f); d_alarm(1, cx - 2.0f); p_desk(wallf(1, R->x0 + 2.5f), D_PLAIN, 0);
    } else if (name_has(r, "Holding")) {
        for (x = R->x0 + 1.1f; x < R->x1 - 0.8f; x += 2.6f) p_bed(wallf(0, x), T_olive);
        for (x = R->x0 + 1.6f; x < R->x1 - 1.2f; x += 2.8f) p_bench(wallf(1, x), 2.0f);
        p_toilet(wallf(2, R->z1 - 1.0f)); p_toilet(wallf(3, R->z1 - 1.0f));
        d_camera(2, R->z0 + 0.5f); d_beacon(3, cz, 2.4f, 1.2f, 0.2f); room_fittings(3);
    } else if (name_has(r, "Interrogation")) {
        float tx = cx + 2.6f;
        if (p_table(tx, cz, 1.6f, 0.9f, 0.78f, T_steel, 0)) {
            p_chair(freef(tx, cz - 0.9f, 0), 0, 0, -1); p_chair(freef(tx, cz + 0.9f, 0), 0, 0, 1);
            ftop(freef(tx, cz, 0), -0.3f, 0.0f, -0.2f, 0.2f, 0.782f, T_document, 1);
        }
        d_plate(2, cz, 1.7f, 3.0f, 1.2f, T_dark);   /* one-way glass */
        d_beacon(3, cz - 1.8f, 1.6f, 0.2f, 0.15f); d_camera(3, R->z1 - 0.5f); d_clock(0, cx + 3.0f);
        p_cabinet(wallf(3, cz + 1.8f)); room_fittings(2);
    } else if (name_has(r, "Mess") && !name_has(r, "tunnel")) {
        for (x = R->x0 + 3.0f; x < R->x1 - 2.0f; x += 2.9f) { p_mess_table(x, cz - 2.0f); p_mess_table(x, cz + 2.0f); }
        p_counter(wallf(2, cz), 4.8f, T_panel);
        for (i = 0; i < 4; i++) {   /* the hot line */
            Fr f = wallf(2, cz - 1.8f + i * 0.9f);
            if (nfoot) { fbox(f, -0.32f, 0.32f, 0.93f, 1.0f, 0.15f, 0.6f, T_edge, 1.1f); ftop(f, -0.27f, 0.27f, 0.2f, 0.55f, 1.004f, i & 1 ? T_olive : T_stained, 1); }
        }
        p_vending(wallf(3, cz - 1.6f)); p_vending(wallf(3, cz - 0.4f));
        p_barrel(R->x1 - 0.5f, cz + 1.2f, T_suit, 0); p_barrel(R->x1 - 0.5f, cz + 2.0f, T_suit, 0);
        p_counter(wallf(3, cz + 4.2f), 2.0f, T_panel);
        d_clock(0, cx + 2.4f); d_notice(0, cx - 3.0f); d_poster(0, cx - 5.6f); d_poster(1, cx + 3.4f); d_screen(1, cx - 3.6f, 2.3f);
        d_speaker(0, cx + 5.0f); d_vent(2, cz - 4.4f, 2.9f); room_fittings(4);
    } else if (name_has(r, "Day room")) {
        p_couch(freef(R->x0 + 1.0f, cz - 1.3f, 3)); p_couch(freef(R->x0 + 1.0f, cz + 1.3f, 3));
        p_table(R->x0 + 3.1f, cz, 0.8f, 1.6f, 0.45f, T_desk, 0);
        d_screen(2, cz, 2.2f);
        for (x = cx + 2.6f; x < R->x1 - 1.5f; x += 2.8f) for (i = -1; i <= 1; i += 2)
            if (p_table(x, cz + i * 2.2f, 1.1f, 1.1f, 0.76f, T_sheet, 0)) { p_chair(freef(x, cz + i * 2.2f - 0.95f, 0), 0, 0, -1); p_chair(freef(x, cz + i * 2.2f + 0.95f, 0), 0, 0, 1); }
        for (z = R->z0 + 1.2f; z < R->z1 - 1; z += 1.3f) p_shelf(wallf(3, z), 2, 0);
        p_vending(wallf(0, cx - 1.6f)); p_bench(wallf(1, cx - 2.5f), 2.4f);
        d_board(0, cx - 4.4f); d_clock(1, cx); d_poster(0, cx + 4.8f); d_poster(1, cx - 5.6f); room_fittings(3);
    } else if (name_has(r, "Briefing")) {
        for (z = cz - 1.0f; z < cz + 3.4f; z += 1.1f) for (x = cx - 4.4f; x <= cx + 4.5f; x += 0.95f) p_chair(freef(x, z, 0), 0, 0, 1);
        p_table(cx - 2.0f, R->z0 + 2.4f, 1.0f, 0.5f, 1.05f, T_desk, 0);
        d_board(0, cx - 3.0f); d_screen(0, cx + 2.6f, 2.0f); d_screen(0, cx + 4.3f, 2.0f);
        line_lockers(2, cz - 2.0f, cz + 2.0f); d_clock(1, cx + 2.5f); room_fittings(5);
    } else if (name_has(r, "Conference")) {
        static const float at[6][3] = {{-0.6f, 0.2f, 5.2f}, {0, 1.9f, 5.2f}, {-3.2f, 0.6f, 4.0f}, {3.2f, 0.6f, 4.0f}, {-3.4f, 1.9f, 3.2f}, {3.4f, 1.9f, 3.2f}};
        for (i = 0; i < 6; i++) {
            float tx = cx + at[i][0], tz = cz + at[i][1], tw = at[i][2];
            if (!p_table(tx, tz, tw, 1.5f, 0.78f, T_desk, 0)) continue;
            for (x = tx - tw / 2 + 0.55f; x < tx + tw / 2 - 0.4f; x += 1.0f) { p_chair(freef(x, tz - 1.15f, 0), 0, 0, -1); p_chair(freef(x, tz + 1.15f, 0), 0, 0, 1); }
            break;
        }
        d_screen(2, cz, 1.9f); d_board(0, cx - 2.0f); d_board(0, cx + 2.0f); p_cabinet(wallf(3, cz - 1.0f)); p_cabinet(wallf(3, cz - 0.4f));
        p_shelf(wallf(3, cz + 1.4f), 2, 0); room_fittings(4);
    } else if (name_has(r, "Kitchen")) {
        p_fridge(wallf(0, R->x0 + 0.7f)); p_fridge(wallf(0, R->x0 + 1.65f));
        p_stove(wallf(0, cx - 1.9f)); p_stove(wallf(0, cx - 0.65f));
        p_counter(wallf(0, cx + 1.3f), 2.2f, T_panel); p_counter(wallf(0, cx + 3.7f), 2.4f, T_panel);
        for (z = R->z0 + 2.3f; z < R->z1 - 2.0f; z += 2.4f) p_counter(wallf(2, z), 2.3f, T_panel);
        p_sink(wallf(3, cz - 2.6f)); p_sink(wallf(3, cz - 1.8f));
        p_shelf(wallf(3, cz - 0.3f), 0, 0); p_shelf(wallf(3, cz + 1.0f), 0, 0);
        p_crates(R->x1 - 0.65f, R->z1 - 0.65f, 1.0f, 0); p_crates(R->x1 - 0.55f, R->z1 - 1.75f, 0.8f, 0);
        d_vent(1, cx - 3.0f, 2.9f); d_extinguisher(1, cx + 2.6f); d_notice(1, cx - 3.0f); d_clock(3, cz + 2.4f);
    } else if (name_has(r, "Lockers") || name_has(r, "Linen") || name_has(r, "Tool crib") || name_has(r, "Mail")) {
        line_lockers(2, R->z0 + 1.3f, R->z1 - 1.2f);
        line_lockers(3, R->z0 + 1.3f, R->z1 - 1.2f);
        for (x = R->x0 + 1.7f; x < R->x1 - 1.6f; x += 0.95f) { p_locker(wallf(0, x)); p_locker(wallf(1, x)); }
        for (x = cx - 3.6f; x <= cx - 1.0f; x += 2.4f) { p_bench(freef(x, cz - 2.4f, 0), 2.0f); p_bench(freef(x, cz + 2.4f, 0), 2.0f); }
        d_vent(2, R->z0 + 0.5f, 2.9f); d_clock(0, cx - 1.0f); d_camera(3, R->z0 + 0.5f); room_fittings(3);
    } else if (name_has(r, "Toilets")) {
        for (z = R->z0 + 1.2f, i = 0; z < R->z1 - 0.8f; z += 1.25f, i++) {
            Box2 b; b.x0 = R->x0; b.x1 = R->x0 + 1.15f; b.z0 = z + 0.6f; b.z1 = z + 0.65f; b.glass = 0;
            p_toilet(wallf(2, z));
            if (claim_box(&b, 2.0f, SOLID)) geo_box(v3(b.x0, 0.15f, b.z0), v3(b.x1, 2.05f, b.z1), T_suit, 1, 1.15f);
        }
        for (z = R->z0 + 1.6f; z < R->z1 - 1.2f; z += 1.3f) p_sink(wallf(3, z));
        p_barrel(R->x1 - 0.45f, R->z1 - 0.5f, T_suit, 0); d_vent(0, cx - 2.0f, 2.9f); d_vent(1, cx - 2.0f, 2.9f);
    } else if (name_has(r, "Showers") || name_has(r, "Washdown") || name_has(r, "Sluice")) {
        for (z = R->z0 + 1.4f; z < R->z1 - 0.9f; z += 1.5f) for (i = 2; i < 4; i++) {
            Fr f = wallf(i, z);
            Box2 b; float x0 = i == 2 ? R->x0 : R->x1 - 1.1f;
            b.x0 = x0; b.x1 = x0 + 1.1f; b.z0 = z + 0.72f; b.z1 = z + 0.78f; b.glass = 0;
            if (claim_box(&b, 2.0f, SOLID)) geo_box(v3(b.x0, 0.12f, b.z0), v3(b.x1, 2.05f, b.z1), T_sheet, 1, 0.75f);
            if (wall_free(i, z - 0.3f, z + 0.3f, 0.9f, 2.4f)) {   /* valve and shower head */
                fbox(f, -0.02f, 0.02f, 1.0f, 2.3f, 0, 0.04f, T_edge, 1.2f);
                fbox(f, -0.02f, 0.02f, 2.26f, 2.3f, 0.04f, 0.3f, T_edge, 1.2f);
                fbox(f, -0.07f, 0.07f, 2.18f, 2.26f, 0.24f, 0.38f, T_steel, 1.3f);
                fbox(f, -0.08f, 0.08f, 1.04f, 1.12f, 0.03f, 0.09f, T_edge, 1);
            }
        }
        for (x = cx - 2.0f; x <= cx + 2.0f; x += 4.0f) p_bench(freef(x, cz - 0.2f, 0), 1.4f);
        pipe_run(v3(R->x0 + 0.1f, 2.55f, R->z0), v3(R->x0 + 0.1f, 2.55f, R->z1), 0.05f, T_steel, 1.2f);
        pipe_run(v3(R->x1 - 0.1f, 2.55f, R->z0), v3(R->x1 - 0.1f, 2.55f, R->z1), 0.05f, T_steel, 1.2f);
        d_vent(0, cx - 3.4f, 2.9f); d_vent(1, cx + 3.4f, 2.9f);
    } else if (name_has(r, "Decon")) {
        for (i = -1; i <= 1; i += 2) {   /* spray arches */
            z = cz + i * 2.0f;
            geo_box(v3(R->x0, 0, z - 0.09f), v3(R->x0 + 0.14f, 3.0f, z + 0.09f), T_steel, 1, 1);
            geo_box(v3(R->x1 - 0.14f, 0, z - 0.09f), v3(R->x1, 3.0f, z + 0.09f), T_steel, 1, 1);
            geo_box(v3(R->x0, 3.0f, z - 0.12f), v3(R->x1, 3.18f, z + 0.12f), T_hazard, 0.5f, 1);
            for (x = R->x0 + 0.8f; x < R->x1 - 0.5f; x += 1.1f) geo_box(v3(x - 0.07f, 2.86f, z - 0.07f), v3(x + 0.07f, 3.0f, z + 0.07f), T_dark, 1, 1.4f);
        }
        p_tank(R->x0 + 0.6f, cz, 0.45f, 1.8f, T_toxic, 0);
        d_beacon(3, cz, 2.4f, 1.6f, 0.9f); d_vent(2, cz - 3.6f, 2.9f); d_vent(3, cz + 3.6f, 2.9f); room_fittings(4);
    } else if (name_has(r, "Laundry")) {
        for (z = R->z0 + 1.0f; z < R->z1 - 1.0f; z += 0.85f) p_washer(wallf(2, z));
        for (x = R->x0 + 2.0f; x < cx - 0.8f; x += 0.85f) p_washer(wallf(0, x));
        p_shelf(wallf(3, cz - 3.0f), 3, 0); p_shelf(wallf(3, cz - 1.7f), 3, 0); p_shelf(wallf(3, cz - 0.4f), 3, 0);
        if (p_table(cx + 2.4f, cz + 1.0f, 1.2f, 2.4f, 0.85f, T_sheet, 0))
            for (i = 0; i < 3; i++) fbox(freef(cx + 2.4f, cz + 0.3f + i * 0.7f, 0), -0.3f, 0.3f, 0.85f, 0.97f + i * 0.05f, -0.22f, 0.22f, i & 1 ? T_orange : T_sheet, 0.85f);
        for (i = 0; i < 3; i++) p_crates(cx + 1.0f + i * 1.1f, R->z1 - 0.6f, 0.75f, 0);
        pipe_run(v3(R->x0, WALL_H - 0.15f, R->z0 + 0.5f), v3(R->x1, WALL_H - 0.15f, R->z0 + 0.5f), 0.1f, T_steel, 1);
        d_vent(0, cx + 3.0f, 2.9f); room_fittings(3);
    } else if (name_has(r, "Janitor")) {
        p_shelf(wallf(2, cz - 1.0f), 0, 0); p_shelf(wallf(2, cz + 0.4f), 3, 0);
        p_sink(wallf(3, cz - 0.4f));
        p_barrel(R->x1 - 0.55f, R->z1 - 0.55f, T_amber, 0);
        p_crates(R->x0 + 0.6f, R->z1 - 0.6f, 0.8f, 0);
        for (i = 0; i < 3; i++) { Fr f = wallf(1, cx - 0.4f + i * 0.3f); if (wall_free(1, cx - 0.5f + i * 0.3f, cx - 0.3f + i * 0.3f, 0.1f, 1.7f)) { fbox(f, -0.015f, 0.015f, 0.2f, 1.6f, 0.02f, 0.05f, T_desk, 1.3f); fbox(f, -0.1f, 0.1f, 0.06f, 0.24f, 0.02f, 0.09f, i ? T_dark : T_suit, 1.2f); } }
        d_ebox(0, cx - 2.0f); d_vent(1, cx - 1.6f, 2.9f);
    } else if (name_has(r, "Infirmary") || name_has(r, "Clinic") || name_has(r, "Triage") || name_has(r, "First aid") || name_has(r, "Medical")) {
        furnish_medical(r);
    } else if (name_has(r, "Armory") || name_has(r, "armory")) {
        for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 1.4f) { p_gunrack(wallf(2, z)); p_gunrack(wallf(3, z)); }
        p_labbench(wallf(0, cx - 2.8f), 2.0f, 6); p_console(wallf(1, cx - 3.0f), 1.4f, 0);
        for (x = cx + 2.0f; x < R->x1 - 0.9f; x += 1.3f) { p_crates(x, R->z0 + 0.6f, 0.8f, 0); p_crates(x, R->z1 - 0.6f, 0.8f, 0); }
        if (p_table(cx - 2.6f, cz, 1.0f, 2.2f, 0.85f, T_steel, 0))
            for (i = 0; i < 4; i++) fbox(freef(cx - 2.6f, cz - 0.8f + i * 0.5f, 0), -0.3f, 0.3f, 0.85f, 0.93f, -0.09f, 0.09f, i & 1 ? T_olive : T_gun, 1.2f);
        d_camera(0, R->x0 + 0.5f); d_beacon(1, cx + 2.0f, 2.4f, 1.6f, 0.2f); d_plate(0, cx + 1.6f, 1.8f, 0.8f, 0.45f, T_hazard); room_fittings(3);
    } else if (name_eq(r, "Vault")) {
        for (z = R->z0 + 1.1f; z < R->z1 - 0.9f; z += 0.95f) { p_locker(wallf(2, z)); p_locker(wallf(3, z)); }
        p_crates(R->x0 + 2.2f, cz, 0.8f, 0); d_camera(0, R->x0 + 0.5f); d_beacon(1, cx - 2.0f, 2.4f, 1.6f, 0.2f); room_fittings(2);
    } else if (name_has(r, "Specimens")) {
        for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 1.28f) { p_shelf(wallf(2, z), 1, 0); p_shelf(wallf(3, z), 1, 0); }
        for (i = -1; i <= 1; i += 2) { p_tank(cx + i * 3.0f, cz - 2.4f, 0.5f, 2.3f, T_toxic, 0); p_tank(cx + i * 3.0f, cz + 2.4f, 0.5f, 2.3f, T_blue, 0); }
        p_labbench(wallf(0, cx - 3.0f), 2.0f, 8); d_vent(1, cx - 3.0f, 2.9f); d_beacon(0, cx + 2.0f, 0.3f, 1.6f, 1.2f); room_fittings(3);
    } else if (name_has(r, "Cold storage") || name_has(r, "cold storage")) {
        for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 0.98f) { p_fridge(wallf(2, z)); p_fridge(wallf(3, z)); }
        for (x = R->x0 + 1.9f; x < R->x1 - 1.8f; x += 0.98f) p_fridge(wallf(0, x));
        pipe_run(v3(R->x0, WALL_H - 0.15f, cz), v3(R->x1, WALL_H - 0.15f, cz), 0.12f, T_sheet, 0.8f);
        d_vent(1, cx - 2.2f, 2.9f);
    } else if (name_has(r, "archive") || name_eq(r, "Archive") || name_eq(r, "Records") || name_has(r, "Records annex")) {
        if (d > 10) {   /* stacks of shelving, with an aisle */
            for (x = R->x0 + 2.4f; x < R->x1 - 2.0f; x += 2.7f) shelf_row(x, R->z0 + 1.4f, R->z0 + 5.4f, 2);
            for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 1.28f) p_shelf(wallf(2, z), 2, 0);
            p_desk(wallf(3, cz + 0.5f), D_PLAIN, 0); p_desk(wallf(3, cz + 3.0f), D_PLAIN, 0);
            for (z = R->z0 + 1.0f; z < cz - 1.0f; z += 0.62f) p_cabinet(wallf(3, z));
            line_shelves(0, 2, 1.28f);
        } else {
            line_shelves(0, 2, 1.28f);
            if (d > 6) { for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 1.28f) { p_shelf(wallf(2, z), 2, 0); p_shelf(wallf(3, z), 2, 0); }
                         for (x = R->x0 + 3.0f; x < R->x1 - 2.6f; x += 3.0f) shelf_row(x, R->z0 + 1.5f, R->z0 + 4.6f, 2); }
            p_crates(R->x0 + 0.5f, R->z1 - 0.5f, 0.6f, 0);
        }
        d_vent(1, R->x0 + 1.5f, 2.9f); d_clock(1, cx - 1.0f); d_extinguisher(1, cx + 4.0f); room_fittings(2);
    } else if (name_has(r, "Pantry") || name_has(r, "Stores") || name_has(r, "Storage") || name_has(r, "storage") || name_has(r, "Supply") || name_has(r, "Server closet")) {
        if (name_has(r, "Server")) {
            for (z = R->z0 + 1.0f; z < R->z1 - 0.8f; z += 0.8f) { p_rack(wallf(2, z), 0); p_rack(wallf(3, z), 0); }
            d_ebox(0, cx - 1.4f); d_extinguisher(1, cx - 1.4f); d_vent(0, cx, 2.9f);
        } else {
            for (z = R->z0 + 0.9f; z < R->z1 - 0.7f; z += 1.28f) { p_shelf(wallf(2, z), 0, 0); if (w > 10) p_shelf(wallf(3, z), name_has(r, "Supply") ? 3 : 0, 0); }
            if (w > 10 && d > 10) { shelf_row(cx - 3.4f, cz - 3.4f, cz + 3.4f, 0); shelf_row(cx + 3.4f, cz - 3.4f, cz + 3.4f, 0); }
            else if (w > 10) shelf_row(cx - 2.8f, R->z0 + 0.8f, R->z1 - 1.8f, 0);
            line_shelves(0, 0, 1.28f);
            p_crates(R->x1 - 0.7f, R->z1 - 0.7f, 1.0f, 0); p_crates(R->x1 - 0.6f, R->z1 - 1.8f, 0.8f, 0); p_crates(R->x0 + 0.65f, R->z1 - 0.65f, 0.9f, 0);
            p_pallet(cx + 5.6f, cz); p_crates(R->x1 - 0.6f, cz + 1.3f, 0.8f, 0);
            d_vent(1, cx - 2.6f, 2.9f); room_fittings(4);
        }
    } else if (name_has(r, "Genetics") || name_has(r, "Lab") || name_has(r, "Wet lab") || name_has(r, "Scan") || name_has(r, "Sample prep") || name_has(r, "Testing")) {
        for (x = R->x0 + 1.5f; x < R->x1 - 2.4f; x += 2.3f) p_labbench(wallf(0, x), 2.2f, 3);
        p_fridge(wallf(0, R->x1 - 0.7f)); p_fridge(wallf(0, R->x1 - 1.65f));
        for (z = R->z0 + 2.2f; z < R->z1 - 1.6f; z += 2.3f) p_labbench(wallf(2, z), 2.2f, 5);
        p_shelf(wallf(3, cz - 2.0f), 1, 0); p_shelf(wallf(3, cz - 0.7f), 1, 0); p_sink(wallf(3, cz + 0.5f));
        p_labbench(wallf(3, cz + 2.4f), 2.2f, 7);
        if (name_has(r, "Testing")) {
            for (i = 0; i < 4; i++) {   /* instrument masts at the corners of the test square */
                float px = cx + (i & 1 ? 2.9f : -2.9f), pz = cz + (i & 2 ? 2.9f : -2.9f);
                Box2 b; b.x0 = px - 0.14f; b.x1 = px + 0.14f; b.z0 = pz - 0.14f; b.z1 = pz + 0.14f; b.glass = 0;
                if (claim_box(&b, 1.1f, SOLID | SHADOW)) { cyl(px, pz, 0, 0.08f, 0.14f, T_dark, 1, 1); cyl(px, pz, 0.08f, 2.1f, 0.035f, T_steel, 1, 0); geo_box(v3(px - 0.12f, 2.1f, pz - 0.12f), v3(px + 0.12f, 2.34f, pz + 0.12f), T_dark, 1, 1.4f); }
            }
        } else if (d > 10) {
            for (x = cx - 3.4f; x <= cx + 3.5f; x += 6.8f) { p_table(x, cz - 0.2f, 2.0f, 1.1f, 0.9f, T_sheet, 0) ? (void)(cyl(x - 0.5f, cz - 0.2f, 0.9f, 1.1f, 0.09f, T_toxic, 0.9f, 1), fbox(freef(x, cz - 0.2f, 0), 0.2f, 0.7f, 0.9f, 1.14f, -0.25f, 0.2f, T_sheet, 0.85f)) : (void)0; }
        }
        for (x = cx - 2.0f; x <= cx + 2.1f; x += 4.0f) p_desk(wallf(1, x - 1.4f), D_PLAIN, 0);
        d_board(1, cx - 5.0f); d_screen(1, cx - 0.6f, 2.2f); d_extinguisher(3, cz - 3.4f); d_vent(0, cx, 2.95f); if (wall_free(3, cz + 4.3f, cz + 4.9f, 1.8f, 2.4f)) p_cross(wallf(3, cz + 4.6f), 2.1f, 0.3f, 0.02f); room_fittings(3);
    } else if (name_has(r, "Lobby") || name_has(r, "Reception")) {
        for (x = cx - 5.0f; x <= cx + 5.1f; x += 2.6f) p_bench(wallf(0, x), 2.2f);
        if (name_has(r, "Elevator")) {   /* lift doors */
            int k;
            for (k = 0; k < 2; k++) {
                int ls = k ? blank_side(2, 1, 0, 3) : blank_side(3, 1, 0, 2);
                float at = ls < 2 ? cx + (k ? -2.4f : 2.4f) : cz;
                Fr f = wallf(ls, at);
                if (!wall_free(ls, at - 1.1f, at + 1.1f, 0, 2.9f)) continue;
                fbox(f, -1.1f, 1.1f, 2.6f, 2.85f, 0, 0.1f, T_steel, 1);
                fbox(f, -1.1f, -0.95f, 0, 2.6f, 0, 0.1f, T_steel, 1); fbox(f, 0.95f, 1.1f, 0, 2.6f, 0, 0.1f, T_steel, 1);
                fbox(f, -0.95f, -0.01f, 0, 2.6f, 0, 0.04f, T_edge, 0.9f); fbox(f, 0.01f, 0.95f, 0, 2.6f, 0, 0.04f, T_edge, 0.9f);
                fpanel(f, -0.14f, 0.14f, 2.66f, 2.79f, 0.103f, tex_white, k ? 2.4f : 0.3f, k ? 0.9f : 2.0f, 0.2f, 0);
            }
        } else {
            for (i = -1; i <= 1; i += 2) for (x = 0; x < 2; x += 1) {
                float px = i < 0 ? R->x0 + 0.5f : R->x1 - 0.5f, pz = x < 1 ? R->z0 + 0.55f : R->z1 - 0.55f;
                Box2 b; b.x0 = px - 0.3f; b.x1 = px + 0.3f; b.z0 = pz - 0.3f; b.z1 = pz + 0.3f; b.glass = 0;
                if (claim_box(&b, 1.2f, SOLID | SHADOW)) { cyl(px, pz, 0, 0.45f, 0.26f, T_lead, 1.2f, 1); cyl(px, pz, 0.45f, 0.75f, 0.2f, T_olive, 1.1f, 0); cyl(px, pz, 0.75f, 1.05f, 0.34f, T_olive, 0.9f, 1); cyl(px, pz, 1.05f, 1.35f, 0.18f, T_olive, 1.2f, 1); }
            }
            p_couch(wallf(2, cz - 2.4f)); p_couch(wallf(2, cz + 2.4f));
            p_counter(wallf(3, cz), 3.6f, T_suit);
        }
        d_screen(0, cx, 2.3f); d_notice(1, cx - 3.4f); d_clock(1, cx - 0.5f); d_camera(0, R->x1 - 0.5f); d_poster(1, cx + 4.6f); room_fittings(4);
    } else if (name_eq(r, "Guard post") || name_has(r, "desk") || name_has(r, "Booking") || name_has(r, "office") || name_has(r, "Dispatch") || name_has(r, "Director") ||
               name_has(r, "Controls") || name_has(r, "Duty") || name_has(r, "Security") || name_has(r, "Gatehouse") || name_has(r, "Screening") ||
               name_has(r, "Server room") || name_has(r, "Ticket") || name_has(r, "chief")) {
        if (name_eq(r, "Watch desk")) {
            if (p_counter(freef(cx - 1.55f, cz - 0.75f, 0), 2.9f, T_suit)) {
                Fr f = freef(cx - 1.55f, cz - 0.75f, 0);
                fbox(f, -1.45f, 1.45f, 0.93f, 1.14f, 0.66f, 0.74f, T_wallpale, 0.9f);
                for (i = -1; i <= 1; i += 2) { fbox(f, i * 0.8f - 0.25f, i * 0.8f + 0.25f, 0.93f, 1.3f, 0.3f, 0.36f, T_dark, 1); fpanel(f, i * 0.8f - 0.22f, i * 0.8f + 0.22f, 0.97f, 1.26f, 0.297f, T_monitor, 1.1f, 1.3f, 1.25f, 0); }
            }
            line_lockers(2, cz - 3.0f, cz + 3.0f);
            for (x = cx - 4.5f; x <= cx + 0.5f; x += 1.55f) d_screen(0, x, 2.2f);
            p_console(wallf(0, cx - 3.6f), 2.0f, 0); p_console(wallf(0, cx - 0.4f), 2.0f, 0);
            p_bench(wallf(1, cx - 3.0f), 2.4f); p_vending(wallf(3, cz + 3.0f)); p_gunrack(wallf(3, cz - 2.0f)); p_gunrack(wallf(3, cz - 0.6f));
            d_clock(1, cx - 0.6f); d_board(1, cx - 5.4f); room_fittings(4);
        } else if (name_eq(r, "Guard post")) {
            p_desk(wallf(2, cz), D_PLAIN, 0); line_lockers(3, cz - 3.6f, cz - 0.6f);
            p_gunrack(wallf(3, cz + 1.4f)); p_console(wallf(0, cx - 1.6f), 1.6f, 0); p_bench(wallf(2, cz + 3.0f), 1.8f);
            d_screen(2, cz, 2.2f); d_camera(0, R->x0 + 0.5f); d_board(2, cz - 3.0f); room_fittings(4);
        } else if (name_has(r, "Ticket")) {
            for (i = 0, x = cx - 4.4f; x <= cx + 4.5f && i < 3; x += 2.0f) if (p_counter(freef(x, cz - 2.0f, 0), 1.95f, T_suit) || p_counter(freef(x, cz + 2.0f, 0), 1.95f, T_suit)) i++;
            for (x = cx - 3.6f; x <= cx + 3.7f; x += 2.4f) p_bench(wallf(1, x), 2.0f);
            line_lockers(3, cz - 3.0f, cz + 3.0f); p_vending(wallf(2, cz + 2.0f));
            d_screen(0, cx + 2.4f, 2.3f); d_notice(2, cz - 2.0f); d_clock(1, cx + 1.0f); room_fittings(4);
        } else furnish_offices(r);
    } else if (name_has(r, "Break")) {
        p_vending(wallf(0, R->x0 + 0.6f)); p_vending(wallf(0, R->x0 + 1.7f));
        p_counter(wallf(2, d > 6 ? cz : R->z1 - 1.6f), 2.4f, T_panel);
        p_couch(wallf(3, d > 6 ? cz : R->z1 - 1.6f));
        for (x = cx - 3.4f; x <= cx + 3.5f; x += 3.4f) if (p_table(x, R->z1 - 1.6f, 1.0f, 1.0f, 0.76f, T_sheet, 0)) { p_chair(freef(x - 0.8f, R->z1 - 1.6f, 0), 0, 0, 1); p_chair(freef(x + 0.8f, R->z1 - 1.6f, 0), 0, 0, 1); }
        d_clock(1, cx - 1.7f); d_screen(1, cx + 1.8f, 2.2f); d_notice(1, cx - 4.4f); room_fittings(3);
    } else if (s == 'P' || name_has(r, "Electrical")) {
        furnish_power(r);
    } else if (name_eq(r, "Tesla gate")) {
        /* the gate itself is drawn by the game across the middle of the passage */
        int ns = B.hasdoor[0] || B.hasdoor[1] || B.open[0] || B.open[1];
        for (i = -1; i <= 1; i += 2) {
            d_plate(ns ? 2 : 0, (ns ? cz : cx) + i * 1.15f, 1.6f, 0.62f, 0.45f, T_hazard);
            d_beacon(ns ? 3 : 1, (ns ? cz : cx) + i * 0.9f, 2.4f, 0.4f, 0.1f);
            d_ebox(ns ? 3 : 1, (ns ? cz : cx) + i * 1.4f);
        }
    } else if (name_eq(r, "Isolation hall")) {
        for (x = R->x0 + 1.4f; x < R->x1 - 1.0f; x += 2.4f) p_console(wallf(blank_side(0, 1, 3, 2), x), 1.8f, 0);
        for (z = R->z0 + 1.4f; z < R->z1 - 1.0f; z += 0.95f) p_locker(wallf(2, z));
        for (z = R->z0 + 1.6f; z < R->z1 - 1.4f; z += 2.6f) p_bench(wallf(3, z), 2.0f);
        for (x = cx - 4.0f; x <= cx + 4.1f; x += 8.0f) { p_iv(x + 0.75f, cz - 2.4f); p_bed(freef(x, cz - 3.0f, 0), T_suit); }
        p_barrel(R->x1 - 0.5f, R->z1 - 0.55f, T_toxic, 0); p_barrel(R->x1 - 1.2f, R->z1 - 0.55f, T_toxic, 0);
        d_beacon(0, cx - 3.0f, 2.4f, 1.6f, 0.2f); d_beacon(1, cx + 3.0f, 2.4f, 1.6f, 0.2f); d_camera(0, R->x1 - 0.5f); d_board(1, cx - 2.0f); room_fittings(5);
    } else if (name_has(r, "Loading") || name_has(r, "Cargo") || name_has(r, "Transfer") || name_has(r, "Vehicle") || name_has(r, "Waste")) {
        if (name_has(r, "Waste")) {
            for (z = R->z0 + 1.0f; z < R->z1 - 0.7f; z += 0.8f) p_barrel(R->x0 + 0.45f, z, (hash2((unsigned)(z * 10), 2) & 1) ? T_toxic : T_amber, 0);
            for (x = R->x0 + 1.4f; x < cx; x += 0.8f) p_barrel(x, R->z0 + 0.45f, T_amber, 0);
            machine(R->x1 - 1.5f, cz - 3.2f, R->x1 - 0.1f, cz + 0.2f, 1.6f, 0);
            p_tank(R->x1 - 1.0f, cz + 2.6f, 0.75f, 2.4f, T_olive, 0);
            pipe_run(v3(R->x1 - 0.8f, 2.9f, R->z0), v3(R->x1 - 0.8f, 2.9f, R->z1), 0.14f, T_stained, 0.8f);
        } else {
            for (x = R->x0 + 1.0f; x < R->x1 - 0.8f; x += 1.55f) { if (hash2((unsigned)(x * 4), (unsigned)r) % 3) p_pallet(x, R->z0 + 0.65f); else p_crates(x, R->z0 + 0.65f, 1.1f, 0); }
            if (d > 6) {
                for (z = R->z0 + 2.4f; z < R->z1 - 1.0f; z += 1.6f) { p_pallet(R->x0 + 0.75f, z); if (hash2((unsigned)(z * 4), (unsigned)r) & 1) p_crates(R->x1 - 0.7f, z, 1.1f, 0); else p_barrel(R->x1 - 0.5f, z, T_olive, 0); }
                for (x = cx - 3.2f; x <= cx + 3.3f; x += 6.4f) p_crates(x, cz + 2.2f, 1.3f, 0);
                p_pallet(cx - 3.4f, cz - 1.8f);
            } else for (x = R->x0 + 1.5f; x < R->x1 - 1.0f; x += 2.6f) p_shelf(wallf(1, x), 0, 0);
        }
        d_beacon(2, cz + (d > 6 ? 0 : 0.8f), 2.4f, 2.2f, 1.2f); d_extinguisher(1, cx + 3.6f); d_plate(1, cx - 3.6f, 1.8f, 1.0f, 0.5f, T_hazard); d_camera(1, R->x1 - 0.5f); room_fittings(4);
    } else if (name_has(r, "Maintenance") || name_has(r, "Utility")) {
        for (x = R->x0 + 1.2f; x < R->x1 - 1.0f; x += 2.2f) p_labbench(wallf(0, x), 2.0f, 9);
        for (x = R->x0 + 1.2f; x < R->x1 - 1.0f; x += 2.2f) d_plate(0, x, 1.7f, 1.5f, 0.9f, T_desk);
        p_barrel(R->x0 + 0.5f, R->z1 - 0.55f, T_olive, 0); p_barrel(R->x0 + 1.25f, R->z1 - 0.55f, T_red, 0);
        for (z = cz - 1.0f; z < cz + 2.0f; z += 0.96f) p_breaker(wallf(3, z));
        p_shelf(wallf(2, cz - 0.7f), 0, 0); p_shelf(wallf(2, cz + 0.6f), 0, 0);
        p_crates(R->x1 - 0.65f, R->z1 - 0.65f, 0.9f, 0);
        pipe_run(v3(R->x0, WALL_H - 0.15f, R->z1 - 0.6f), v3(R->x1, WALL_H - 0.15f, R->z1 - 0.6f), 0.1f, T_steel, 1);
        d_risers(2, R->z0 + 1.4f); room_fittings(3);
    } else if (name_has(r, "Gate A")) {
        for (i = 0; i < 4; i++) {   /* vehicle barriers */
            float bx = cx + (i & 1 ? 5.0f : -5.0f), bz = cz + (i & 2 ? 2.0f : -2.6f);
            Box2 b; b.x0 = bx - 1.0f; b.x1 = bx + 1.0f; b.z0 = bz - 0.25f; b.z1 = bz + 0.25f; b.glass = 0;
            if (claim_box(&b, 0.9f, SOLID | SHADOW)) { geo_box(v3(b.x0, 0, b.z0), v3(b.x1, 0.3f, b.z1), T_edge, 1, 0.9f); geo_box(v3(b.x0 + 0.06f, 0.3f, bz - 0.13f), v3(b.x1 - 0.06f, 0.9f, bz + 0.13f), T_edge, 1, 1.05f); geo_box(v3(b.x0 + 0.05f, 0.68f, bz - 0.14f), v3(b.x1 - 0.05f, 0.8f, bz + 0.14f), T_hazard, 0.5f, 1); }
        }
        p_desk(wallf(2, cz - 1.0f), D_PLAIN, 0); line_lockers(2, cz + 0.6f, cz + 2.6f);
        for (x = R->x0 + 1.0f; x < R->x0 + 4.0f; x += 1.3f) p_crates(x, R->z0 + 0.7f, 1.1f, 0);
        p_barrel(R->x1 - 0.6f, R->z0 + 0.6f, T_olive, 0);
        d_beacon(0, cx - 3.4f, 2.4f, 1.4f, 0.2f); d_beacon(0, cx + 3.4f, 2.4f, 1.4f, 0.2f); d_screen(0, cx, 2.4f);
        d_plate(0, cx + 5.6f, 1.6f, 1.6f, 0.6f, T_hazard); d_camera(0, R->x1 - 0.5f); room_fittings(3);
    } else if (name_has(r, "Rail")) {
        add_wall(R->x0, R->z0, R->x1, R->z0 + 3.2f);   /* the track bed */
        for (i = 0; i < 2; i++) geo_box(v3(R->x0, 0, R->z0 + 0.8f + i * 1.45f), v3(R->x1, 0.12f, R->z0 + 0.92f + i * 1.45f), T_edge, 1, 1.1f);
        for (x = R->x0 + 0.5f; x < R->x1; x += 1.1f) geo_box(v3(x - 0.12f, 0, R->z0 + 0.55f), v3(x + 0.12f, 0.05f, R->z0 + 2.7f), T_desk, 1, 0.8f);
        for (x = cx - 7.5f; x <= cx + 7.6f; x += 5.0f) p_bench(wallf(1, x), 2.4f);
        p_vending(wallf(1, cx + 5.0f)); p_crates(R->x1 - 0.8f, R->z1 - 0.8f, 1.1f, 0); p_crates(R->x1 - 0.7f, R->z1 - 2.0f, 0.9f, 0);
        d_screen(1, cx - 5.0f, 2.3f); d_clock(1, cx + 1.0f); d_beacon(3, cz + 2.0f, 2.4f, 1.6f, 0.2f); d_plate(0, cx, 1.8f, 3.0f, 0.5f, T_hazard); room_fittings(4);
    } else {   /* anything else: a few crates and fittings */
        p_crates(R->x0 + 0.8f, R->z0 + 0.8f, 1.1f, 0); p_crates(R->x0 + 2.0f, R->z0 + 0.65f, 0.8f, 0); p_crates(R->x1 - 0.8f, R->z1 - 0.8f, 1.2f, 0);
        p_shelf(wallf(2, cz), 0, 0); p_cabinet(wallf(3, cz));
        room_fittings(6);
    }
}

/* ---------------- hallways ---------------- */
/* a frame at the joint on the north (side 0) or west (side 2) of a hallway cell */
static void hall_rib(int side, int gussets) {
    Room *R = B.R;
    char s = R->sector;
    float hw = s == 'H' || s == 'P' ? 0.13f : 0.08f, dp = s == 'H' || s == 'P' ? 0.14f : 0.09f, bh = s == 'H' || s == 'P' ? 0.19f : 0.14f;
    float zb = side == 0 ? R->z0 - WALL_T : R->x0 - WALL_T, a = side == 0 ? R->x0 : R->z0, b = side == 0 ? R->x1 : R->z1;
    GLuint t = s == 'H' ? T_lead : s == 'E' ? T_edge : T_steel;
    int k;
    for (k = 0; k < 2; k++) {
        float u0 = k ? b - dp : a, u1 = k ? b : a + dp;
        V3 lo = side == 0 ? v3(u0, 0, zb - hw) : v3(zb - hw, 0, u0), hi = side == 0 ? v3(u1, WALL_H, zb + hw) : v3(zb + hw, WALL_H, u1);
        geo_box_faces(lo, hi, t, 0.8f, 1, GEO_PY | (side == 0 ? (k ? GEO_PX : GEO_NX) : (k ? GEO_PZ : GEO_NZ)));
        if (s == 'H' || s == 'P') {   /* hazard shoe */
            V3 l2 = side == 0 ? v3(u0 - 0.01f, 0, zb - hw - 0.012f) : v3(zb - hw - 0.012f, 0, u0 - 0.01f);
            V3 h2 = side == 0 ? v3(u1 + 0.01f, 0.55f, zb + hw + 0.012f) : v3(zb + hw + 0.012f, 0.55f, u1 + 0.01f);
            geo_box_faces(l2, h2, T_hazard, 0.4f, 0.9f, side == 0 ? (k ? GEO_PX : GEO_NX) : (k ? GEO_PZ : GEO_NZ));
        }
        if (gussets) {   /* a haunch that rounds off the corner */
            float u = k ? b - dp : a + dp, v = k ? b - 0.6f : a + 0.6f, w = k ? b : a;
            float y0 = WALL_H - bh - 0.46f, y1 = WALL_H - bh;
            int f;
            for (f = 0; f < 2; f++) {
                float z = zb + (f ? hw : -hw);
                V3 p0 = side == 0 ? v3(u, y0, z) : v3(z, y0, u), p1 = side == 0 ? v3(v, y1, z) : v3(z, y1, v);
                V3 p2 = side == 0 ? v3(w, y1, z) : v3(z, y1, w), p3 = side == 0 ? v3(w, y0, z) : v3(z, y0, w);
                face_quad(p0, p1, p2, p3, side == 0 ? v3(0, 0, f ? 1.0f : -1.0f) : v3(f ? 1.0f : -1.0f, 0, 0), t, 0.9f);
            }
            {
                V3 p0 = side == 0 ? v3(u, y0, zb - hw) : v3(zb - hw, y0, u), p1 = side == 0 ? v3(v, y1, zb - hw) : v3(zb - hw, y1, v);
                V3 p2 = side == 0 ? v3(v, y1, zb + hw) : v3(zb + hw, y1, v), p3 = side == 0 ? v3(u, y0, zb + hw) : v3(zb + hw, y0, u);
                face_quad(p0, p1, p2, p3, side == 0 ? v3(k ? -1.0f : 1.0f, -1, 0) : v3(0, -1, k ? -1.0f : 1.0f), t, 0.75f);
            }
        }
    }
    {
        V3 lo = side == 0 ? v3(a, WALL_H - bh, zb - hw) : v3(zb - hw, WALL_H - bh, a), hi = side == 0 ? v3(b, WALL_H, zb + hw) : v3(zb + hw, WALL_H, b);
        geo_box_faces(lo, hi, t, 0.8f, 1.1f, GEO_PY);
    }
}
/* pipes, duct and cable tray along one axis (0: x, 1: z); run = the hash shared by the whole line */
static void hall_services(int along_z, unsigned run) {
    Room *R = B.R;
    float a, b, lo, hi, y = along_z ? 3.22f : 3.36f, mid;
    int opp = run & 1, kind = (run >> 2) % 5;
    V3 p, q;
    a = along_z ? R->z0 : R->x0; b = along_z ? R->z1 : R->x1;
    if (B.open[along_z ? 0 : 2]) a -= WALL_T;
    if (B.open[along_z ? 1 : 3]) b += WALL_T;
    lo = along_z ? R->x0 : R->z0; hi = along_z ? R->x1 : R->z1;
    mid = (a + b) / 2;
    #define AT(s, y_, off) (along_z ? v3((opp ? hi - (off) : lo + (off)), (y_), (s)) : v3((s), (y_), (opp ? hi - (off) : lo + (off))))
    #define ACROSS(s, y_, off) (along_z ? v3((opp ? lo + (off) : hi - (off)), (y_), (s)) : v3((s), (y_), (opp ? lo + (off) : hi - (off))))
    if (kind <= 2) {   /* two or three pipes, with a hanger */
        GLuint t1 = kind == 1 ? T_olive : T_steel, t2 = R->sector == 'H' ? T_red : kind == 2 ? T_stained : T_steel;
        pipe_run(AT(a, y, 0.3f), AT(b, y, 0.3f), 0.085f, t1, 1.05f);
        pipe_run(AT(a, y - 0.02f, 0.56f), AT(b, y - 0.02f, 0.56f), 0.055f, t2, 0.8f);
        if (kind == 2) pipe_run(AT(a, y - 0.04f, 0.76f), AT(b, y - 0.04f, 0.76f), 0.035f, T_dark, 1.3f);
        p = AT(mid + 0.9f, y - 0.11f, 0.16f); q = AT(mid + 0.96f, WALL_H, kind == 2 ? 0.84f : 0.66f);
        {
            V3 l = v3(p.x < q.x ? p.x : q.x, p.y, p.z < q.z ? p.z : q.z), h = v3(p.x < q.x ? q.x : p.x, p.y + 0.02f, p.z < q.z ? q.z : p.z);
            geo_box_faces(l, h, T_dark, 1, 1.2f, GEO_PY);
            p = AT(mid + 0.9f, y - 0.11f, 0.64f); q = AT(mid + 0.96f, WALL_H, 0.66f);
            l = v3(p.x < q.x ? p.x : q.x, p.y, p.z < q.z ? p.z : q.z); h = v3(p.x < q.x ? q.x : p.x, q.y, p.z < q.z ? q.z : p.z);
            geo_box_faces(l, h, T_dark, 1, 1.2f, GEO_PY);
        }
    } else {   /* a ventilation duct */
        p = AT(a, WALL_H - 0.3f, 0.18f); q = AT(b, WALL_H, 0.66f);
        {
            V3 l = v3(p.x < q.x ? p.x : q.x, p.y, p.z < q.z ? p.z : q.z), h = v3(p.x < q.x ? q.x : p.x, q.y, p.z < q.z ? q.z : p.z);
            geo_box_faces(l, h, T_edge, 1, 0.8f, GEO_PY | (along_z ? GEO_PZ | GEO_NZ : GEO_PX | GEO_NX));
            p = AT(mid - 0.05f, WALL_H - 0.32f, 0.16f); q = AT(mid + 0.05f, WALL_H, 0.68f);
            l = v3(p.x < q.x ? p.x : q.x, p.y, p.z < q.z ? p.z : q.z); h = v3(p.x < q.x ? q.x : p.x, q.y, p.z < q.z ? q.z : p.z);
            geo_box_faces(l, h, T_steel, 1, 1, GEO_PY);
        }
    }
    if ((run >> 6) % 3) {   /* a cable tray down the other side */
        face_quad(ACROSS(a, y + 0.02f, 0.16f), ACROSS(b, y + 0.02f, 0.16f), ACROSS(b, y + 0.02f, 0.58f), ACROSS(a, y + 0.02f, 0.58f), v3(0, -1, 0), T_grate, 1.4f);
        pipe_run(ACROSS(a, y + 0.02f, 0.28f), ACROSS(b, y + 0.02f, 0.28f), 0.045f, T_rubber, 1.3f);
        pipe_run(ACROSS(a, y + 0.02f, 0.42f), ACROSS(b, y + 0.02f, 0.42f), 0.03f, (run >> 9) & 1 ? T_amber : T_suit, 0.9f);
        {
            V3 n = along_z ? v3(opp ? 1.0f : -1.0f, 0, 0) : v3(0, 0, opp ? 1.0f : -1.0f);
            face_quad(ACROSS(a, y, 0.58f), ACROSS(b, y, 0.58f), ACROSS(b, y + 0.1f, 0.58f), ACROSS(a, y + 0.1f, 0.58f), n, T_steel, 1);
        }
    }
    #undef AT
    #undef ACROSS
}
static void hall_dressing(int r) {
    Room *R = B.R;
    const MapRoom *m = &map_rooms[r];
    char s = R->sector;
    unsigned runx = hash2((unsigned)m->y * 131u + (unsigned)s, 1), runz = hash2((unsigned)m->x * 131u + (unsigned)s, 2);
    int xpass = B.open[2] && B.open[3], zpass = B.open[0] && B.open[1];
    int xany = B.open[2] || B.open[3], zany = B.open[0] || B.open[1];
    int side, k;

    if (name_has(r, "Tesla")) return;
    if (xpass || (xany && !zany)) hall_services(0, runx);
    if (zpass || (zany && !xany)) hall_services(1, runz);
    /* frames at the joints */
    if (B.open[0] && (s == 'H' || s == 'E' || s == 'P' || (runz >> 11) % 3)) hall_rib(0, s != 'E' && ((runz >> 13) & 1));
    if (B.open[2] && (s == 'H' || s == 'E' || s == 'P' || (runx >> 11) % 3)) hall_rib(2, s != 'E' && ((runx >> 13) & 1));
    /* things on the walls */
    for (side = 0; side < 4; side++) {
        unsigned h = hash2((unsigned)r, 40u + side);
        if (B.open[side] || B.hasdoor[side]) continue;
        for (k = 0; k < 2; k++) {
            unsigned v = hash2(h, (unsigned)k);
            float c = side < 2 ? B.cx : B.cz, sv = c + (k ? 0.95f : -0.95f) + ((int)(v % 100) - 50) * 0.006f;
            switch ((v >> 8) % 16) {
            case 0: d_vent(side, sv, 2.75f); break;
            case 1: d_vent(side, sv, 0.45f); break;
            case 2: d_extinguisher(side, sv); break;
            case 3: d_speaker(side, sv); break;
            case 4: d_camera(side, sv); break;
            case 5: d_ebox(side, sv); break;
            case 6: d_alarm(side, sv); break;
            case 7: d_notice(side, sv); break;
            case 8: d_sector(side, c); break;
            case 9: d_risers(side, sv); break;
            case 10: d_beacon(side, sv, s == 'H' ? 2.4f : 1.6f, s == 'H' ? 0.5f : 1.3f, 0.2f); break;
            case 11: d_poster(side, sv); break;
            case 12: d_plate(side, sv, 0.62f, 0.7f, 0.5f, T_panel); break;
            default: break;
            }
        }
    }
    /* floor-level clutter that nobody trips over: cable runs to a box */
    if (lamp_dead(r)) {   /* the failed fitting hangs by its wires */
        geo_box(v3(B.cx + 0.2f, WALL_H - 0.55f, B.cz + 0.15f), v3(B.cx + 0.22f, WALL_H - 0.05f, B.cz + 0.17f), T_dark, 1, 1.5f);
        geo_box(v3(B.cx - 0.12f, WALL_H - 0.36f, B.cz - 0.21f), v3(B.cx - 0.1f, WALL_H - 0.05f, B.cz - 0.19f), T_red, 1, 0.9f);
    }
}

/* ---------------- building one room ---------------- */
static int room_tris_max;
static void build_room(int r) {
    Room *R = &rooms[r];
    GeoLamp L[24];
    V3 lp[16];
    int side, i, k, j, nl = 0, nlp;

    memset(&B, 0, sizeof B);
    B.r = r; B.R = R;
    B.cx = (R->x0 + R->x1) / 2; B.cz = (R->z0 + R->z1) / 2;
    room_style(r, &B.st);
    for (side = 0; side < 4; side++) {
        for (k = 0; k < R->ndoors; k++) {
            Door *D = &doors[R->doors[k]];
            int ds, ng = B.ngap[side];
            float c;
            Gap *g;
            if (D->vertical) { ds = fabsf(D->pos.x - R->x0) < 0.5f ? 2 : fabsf(D->pos.x - R->x1) < 0.5f ? 3 : -1; c = D->pos.z; }
            else { ds = fabsf(D->pos.z - R->z0) < 0.5f ? 0 : fabsf(D->pos.z - R->z1) < 0.5f ? 1 : -1; c = D->pos.x; }
            if (ds != side || ng >= 8) continue;
            g = &B.gap[side][ng]; B.ngap[side]++;
            g->s0 = c - D->width / 2; g->s1 = c + D->width / 2; g->h = D->height; g->heavy = D->heavy; g->sill = 0; g->type = D->type; g->door = R->doors[k];
            if (D->type == E_HALL) {
                g->heavy = -1;
                if (D->width >= (side < 2 ? R->x1 - R->x0 : R->z1 - R->z0) - 0.05f) B.open[side] = 1;
            } else if (D->type == E_WINDOW) { g->heavy = -2; g->sill = D->sill; }
            else B.hasdoor[side] = 1;
        }
        for (k = 0; k < B.ngap[side]; k++) for (j = k + 1; j < B.ngap[side]; j++)
            if (B.gap[side][j].s0 < B.gap[side][k].s0) { Gap t = B.gap[side][k]; B.gap[side][k] = B.gap[side][j]; B.gap[side][j] = t; }
    }

    /* lamps: ours, and the ones just through any open hallway joint so light carries across it */
    nlp = lamp_layout(r, lp);
    memcpy(R->lights, lp, sizeof(V3) * nlp); R->nlights = nlp;
    nl = add_lamps(r, L, nl);
    for (k = 0; k < R->ndoors; k++) {
        const Door *D = &doors[R->doors[k]];
        if (D->type == E_HALL) nl = add_lamps(D->a == r ? D->b : D->a, L, nl);
    }
    occ_room.x0 = R->x0; occ_room.x1 = R->x1; occ_room.z0 = R->z0; occ_room.z1 = R->z1;
    memcpy(occ_room.open, B.open, sizeof occ_room.open);
    geo_lighting(L, nl, B.st.amb[0], B.st.amb[1], B.st.amb[2], room_occlusion);
    geo_begin();
    npaint = nfoot = nkeep = naisle = ndeco = 0;

    room_paint();
    floor_and_ceiling(L, nl);
    for (side = 0; side < 4; side++) {
        float lo = side_lo(side), hi = side_hi(side), cur, ext0, ext1;
        int ng = B.ngap[side];
        Gap *g = B.gap[side];
        wall_face(side, L, nl);
        /* skirting */
        if (!B.open[side]) {
            ext0 = B.open[side < 2 ? 2 : 0] ? WALL_T : 0; ext1 = B.open[side < 2 ? 3 : 1] ? WALL_T : 0;
            cur = lo - ext0;
            for (k = 0; k <= ng; k++) {
                float e;
                if (k < ng && g[k].heavy == -2) continue;   /* skirting runs on under a window */
                e = k < ng ? g[k].s0 - (g[k].heavy < 0 ? 0 : 0.2f) : hi + ext1;
                if (e > cur) wall_box(R, side, cur, e, 0, 0.14f, 0.03f, T_dark, 1);
                if (k < ng) cur = g[k].s1 + (g[k].heavy < 0 ? 0 : 0.2f);
            }
        }
        for (k = 0; k < ng; k++) {
            if (g[k].type == E_HALL) continue;
            door_jamb(side, &g[k]);
            if (g[k].type == E_WINDOW) {
                float a = g[k].s0, b = g[k].s1, sl = g[k].sill, tp = g[k].h;
                wall_box(R, side, a - 0.12f, a, sl, tp, 0.06f, T_steel, 1);
                wall_box(R, side, b, b + 0.12f, sl, tp, 0.06f, T_steel, 1);
                wall_box(R, side, a - 0.12f, b + 0.12f, sl - 0.1f, sl, 0.14f, T_steel, 1);
                wall_box(R, side, a - 0.12f, b + 0.12f, tp, tp + 0.1f, 0.06f, T_steel, 1);
                wall_box(R, side, (a + b) / 2 - 0.025f, (a + b) / 2 + 0.025f, sl, tp, 0.04f, T_dark, 1);
            } else door_frame(side, &g[k]);
        }
        /* collision boxes from the interior face to the cell boundary */
        cur = lo - WALL_T;
        for (k = 0; k <= ng; k++) {
            float e = k < ng ? g[k].s0 : hi + WALL_T;
            if (e > cur) {
                if (side == 0) add_wall(cur, R->z0 - WALL_T, e, R->z0);
                if (side == 1) add_wall(cur, R->z1, e, R->z1 + WALL_T);
                if (side == 2) add_wall(R->x0 - WALL_T, cur, R->x0, e);
                if (side == 3) add_wall(R->x1, cur, R->x1 + WALL_T, e);
            }
            if (k < ng) cur = g[k].s1;
        }
        for (k = 0; k < ng; k++) if (g[k].heavy == -2) {   /* glass: blocks you, not your eyes */
            if (side == 0) add_glass(g[k].s0, R->z0 - WALL_T, g[k].s1, R->z0);
            if (side == 1) add_glass(g[k].s0, R->z1, g[k].s1, R->z1 + WALL_T);
            if (side == 2) add_glass(R->x0 - WALL_T, g[k].s0, R->x0, g[k].s1);
            if (side == 3) add_glass(R->x1, g[k].s0, R->x1 + WALL_T, g[k].s1);
        }
    }
    corner_posts();
    /* the light fittings */
    for (i = 0; i < nlp; i++) {
        GeoLamp f;
        int az = R->corridor && hall_axis_z(r);
        memset(&f, 0, sizeof f);
        f.p = lp[i]; f.hx = az ? 0.3f : 0.65f; f.hz = az ? 0.65f : 0.3f;
        fixture(&f, lamp_dead(r));
    }
    if (R->corridor) hall_dressing(r);
    else { collect_clearances(); furnish(r); }
    R->list = geo_end(); R->tris = geo_last_tris();
    R->shadows = geo_end_shadows(); if (R->shadows) R->tris += geo_last_tris();
    if (R->tris > room_tris_max) room_tris_max = R->tris;
}

/* ---------------- door leaves and card readers: built once, moved as display lists ----------------
   A leaf runs from x=0 (the edge that slides into the wall) to x=len (the seam). */
static GLuint leaf_list[2], reader_list;
static float leaf_occ(V3 p, V3 n) { (void)n; return 0.72f + 0.28f * soft(p.y, 0.9f) - (p.y > 2.75f ? 0.12f : 0); }

static void both_faces_oct(float x, float y, float r, float z, GLuint t, float br) {
    float a = r * 0.414f, pts[8][2];
    int k, s;
    pts[0][0] = -a; pts[0][1] = -r; pts[1][0] = a; pts[1][1] = -r; pts[2][0] = r; pts[2][1] = -a; pts[3][0] = r; pts[3][1] = a;
    pts[4][0] = a; pts[4][1] = r; pts[5][0] = -a; pts[5][1] = r; pts[6][0] = -r; pts[6][1] = a; pts[7][0] = -r; pts[7][1] = -a;
    for (s = -1; s <= 1; s += 2) {
        V3 p[8];
        for (k = 0; k < 8; k++) p[k] = v3(x + pts[k][0], y + pts[k][1], s * z);
        for (k = 1; k < 7; k += 2) face_quad(p[0], p[k], p[k+1], p[(k+2)&7], v3(0, 0, (float)s), t, br);
    }
}
/* a plate that stands proud of both faces of the leaf */
static void lbox(float x0, float x1, float y0, float y1, float z, GLuint t, float br) {
    geo_box_faces(v3(x0, y0, -z), v3(x1, y1, z), t, 1.0f, br, 0);
}
static GLuint build_leaf(int heavy) {
    float len = (heavy ? 1.2f : 0.75f) + 0.12f + 0.01f, top = (heavy ? 3.0f : 2.4f) + 0.1f;
    int i;
    geo_lighting(NULL, 0, 0.66f, 0.66f, 0.66f, leaf_occ);
    geo_begin();
    if (!heavy) {
        geo_box_faces(v3(0, 0, -0.07f), v3(len, top, 0.07f), T_door, 1.0f, 1, GEO_PY | GEO_NY);
        lbox(len - 0.045f, len, 0, top, 0.085f, T_rubber, 1.1f);                     /* seam strip */
        lbox(0.16f, len - 0.07f, 0.05f, 0.34f, 0.084f, T_edge, 0.85f);              /* kick plate */
        lbox(0.16f, len - 0.07f, 1.04f, 1.1f, 0.086f, T_steel, 1.0f);               /* mid brace */
        lbox(0.16f, len - 0.07f, 2.17f, 2.25f, 0.086f, T_steel, 0.9f);              /* top rail */
        lbox(len - 0.33f, len - 0.15f, 1.38f, 1.96f, 0.09f, T_dark, 1.1f);          /* window slit */
        lbox(len - 0.3f, len - 0.18f, 1.42f, 1.92f, 0.095f, T_wallblue, 0.55f);
        lbox(len - 0.15f, len - 0.1f, 0.86f, 1.02f, 0.125f, T_steel, 1.5f);         /* pull handle */
        lbox(0.24f, 0.5f, 1.54f, 1.68f, 0.078f, T_document, 0.9f);                  /* room plate */
        lbox(0.24f, 0.5f, 1.5f, 1.525f, 0.078f, T_hazard, 1.0f);
    } else {
        geo_box_faces(v3(0, 0, -0.085f), v3(len, top, 0.085f), T_heavydoor, 1.0f, 1, GEO_PY | GEO_NY);
        lbox(len - 0.08f, len, 0, top, 0.11f, T_lead, 1.15f);                        /* interlock edge */
        lbox(0.14f, len - 0.08f, 0, 0.24f, 0.115f, T_edge, 0.85f);                   /* sill beam */
        lbox(0.14f, len - 0.08f, 2.74f, 2.96f, 0.115f, T_edge, 0.95f);               /* head beam */
        lbox(0.14f, 0.24f, 0.24f, 2.74f, 0.11f, T_steel, 0.95f);                     /* ribs */
        lbox(len - 0.56f, len - 0.49f, 0.24f, 1.04f, 0.108f, T_steel, 0.95f);
        lbox(0.14f, len - 0.08f, 1.04f, 1.3f, 0.096f, T_hazard, 1.0f);              /* warning band */
        lbox(0.14f, len - 0.08f, 1.3f, 1.34f, 0.108f, T_dark, 1.0f);
        lbox(0.14f, len - 0.08f, 1.0f, 1.04f, 0.108f, T_dark, 1.0f);
        lbox(0.32f, len - 0.64f, 0.38f, 0.9f, 0.092f, T_lead, 1.25f);                /* pressed panels */
        lbox(0.34f, len - 0.62f, 1.5f, 2.56f, 0.092f, T_lead, 1.25f);
        both_faces_oct(len - 0.34f, 2.02f, 0.2f, 0.094f, T_edge, 1.2f);             /* port */
        both_faces_oct(len - 0.34f, 2.02f, 0.13f, 0.099f, T_dark, 1.3f);
        lbox(len - 0.2f, len - 0.12f, 0.6f, 0.96f, 0.13f, T_dark, 1.6f);            /* manual release */
        for (i = 0; i < 4; i++) {
            float x = i & 1 ? len - 0.19f : 0.34f, y = i & 2 ? 2.82f : 0.09f;
            lbox(x, x + 0.06f, y, y + 0.06f, 0.132f, T_steel, 1.3f);
        }
    }
    return geo_end();
}
/* origin: the centre of the reader, just off the wall face; +z into the room */
static float reader_occ(V3 p, V3 n) { (void)p; (void)n; return 1; }
static GLuint build_reader(void) {
    V3 p[4];
    geo_lighting(NULL, 0, 0.7f, 0.7f, 0.72f, reader_occ);
    geo_begin();
    geo_box_faces(v3(-0.11f, -0.17f, -0.045f), v3(0.11f, 0.17f, 0.015f), T_dark, 0.4f, 1.2f, GEO_NZ);
    geo_box_faces(v3(-0.085f, -0.14f, 0.015f), v3(0.085f, 0.045f, 0.028f), T_steel, 0.4f, 1.0f, GEO_NZ);
    geo_box_faces(v3(-0.055f, -0.015f, 0.028f), v3(0.055f, 0.005f, 0.034f), T_dark, 0.4f, 0.8f, GEO_NZ);   /* card slot */
    p[0] = v3(-0.03f, -0.115f, 0.0295f); p[1] = v3(0.03f, -0.115f, 0.0295f); p[2] = v3(0.03f, -0.06f, 0.0295f); p[3] = v3(-0.03f, -0.06f, 0.0295f);
    geo_emit(p, tex_white, 0.45f, 0.5f, 0.52f);   /* touch pad */
    return geo_end();
}

/* ---------------- portal visibility ----------------
   Start in the camera's room and walk through open joints, windows and doors,
   narrowing a screen rectangle at each one. A room is drawn when some chain of
   openings to it is still on screen. */
static int vframe = 1, vmark[MAP_ROOMS], vlist[MAP_ROOMS], nvis;
static float vrect[MAP_ROOMS][4];
static float vview[16], vmvp[16], vfar;

static void vis_setup(void) {
    float proj[16], fog_end = 34;
    int i, j;
    glGetFloatv(GL_MODELVIEW_MATRIX, vview);
    glGetFloatv(GL_PROJECTION_MATRIX, proj);
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++)
        vmvp[i*4+j] = proj[j] * vview[i*4] + proj[4+j] * vview[i*4+1] + proj[8+j] * vview[i*4+2] + proj[12+j] * vview[i*4+3];
    if (glIsEnabled(GL_FOG)) glGetFloatv(GL_FOG_END, &fog_end);
    vfar = fog_end + 0.5f;
}
/* is every part of the room further away than the fog reaches? */
static int room_fogged_out(const Room *R) {
    float dmin = 1e9f;
    int k;
    for (k = 0; k < 8; k++) {
        float x = k & 1 ? R->x1 + WALL_T : R->x0 - WALL_T, y = k & 2 ? WALL_H : 0, z = k & 4 ? R->z1 + WALL_T : R->z0 - WALL_T;
        float d = -(vview[2] * x + vview[6] * y + vview[10] * z + vview[14]);
        if (d < dmin) dmin = d;
    }
    return dmin > vfar;
}
/* screen rectangle of a quad, clipped to the near plane; 0 if nothing is in front */
static int project_quad(const V3 *q, float *out) {
    float c[4][4], p[8][4];
    int i, j, n = 0;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) c[i][j] = vmvp[j] * q[i].x + vmvp[4+j] * q[i].y + vmvp[8+j] * q[i].z + vmvp[12+j];
    for (i = 0; i < 4; i++) {
        float *a = c[i], *b = c[(i + 1) & 3], da = a[2] + a[3], db = b[2] + b[3];
        if (da >= 0) { memcpy(p[n], a, sizeof p[n]); n++; }
        if ((da >= 0) != (db >= 0)) { float t = da / (da - db); for (j = 0; j < 4; j++) p[n][j] = a[j] + (b[j] - a[j]) * t; n++; }
    }
    if (!n) return 0;
    out[0] = out[1] = 1e9f; out[2] = out[3] = -1e9f;
    for (i = 0; i < n; i++) {
        float w = p[i][3] > 1e-5f ? p[i][3] : 1e-5f, x = p[i][0] / w, y = p[i][1] / w;
        if (x < out[0]) out[0] = x;
        if (y < out[1]) out[1] = y;
        if (x > out[2]) out[2] = x;
        if (y > out[3]) out[3] = y;
    }
    return 1;
}
#define VSTACK 4096
static int vstack[VSTACK], vsp;
static int vis_add(int r, const float *rc) {   /* 0: stack full */
    float *v = vrect[r];
    if (vmark[r] != vframe) {
        vmark[r] = vframe; vlist[nvis++] = r;
        memcpy(v, rc, 4 * sizeof(float));
    } else {
        if (rc[0] >= v[0] - 0.002f && rc[1] >= v[1] - 0.002f && rc[2] <= v[2] + 0.002f && rc[3] <= v[3] + 0.002f) return 1;
        if (rc[0] < v[0]) v[0] = rc[0];
        if (rc[1] < v[1]) v[1] = rc[1];
        if (rc[2] > v[2]) v[2] = rc[2];
        if (rc[3] > v[3]) v[3] = rc[3];
    }
    if (vsp >= VSTACK) return 0;
    vstack[vsp++] = r;
    return 1;
}
static void vis_everything(V3 eye) {   /* the fallback: everything in range */
    int i;
    for (i = 0; i < nrooms; i++) {
        Room *R = &rooms[i];
        float dx = clampf(eye.x, R->x0, R->x1) - eye.x, dz = clampf(eye.z, R->z0, R->z1) - eye.z;
        if (vmark[i] != vframe && dx*dx + dz*dz < 55 * 55 && !room_fogged_out(R)) { vmark[i] = vframe; vlist[nvis++] = i; }
    }
}
static void vis_update(V3 eye) {
    static const float full[4] = {-1, -1, 1, 1};
    int i, k;
    vis_setup();
    vframe++; nvis = 0; vsp = 0;
    for (i = 0; i < nrooms; i++) {
        Room *R = &rooms[i];
        if (eye.x > R->x0 - 0.55f && eye.x < R->x1 + 0.55f && eye.z > R->z0 - 0.55f && eye.z < R->z1 + 0.55f) vis_add(i, full);
    }
    if (!nvis || eye.y < 0 || eye.y > WALL_H) { vis_everything(eye); return; }
    while (vsp > 0) {
        int r = vstack[--vsp];
        Room *R = &rooms[r];
        float parent[4];
        memcpy(parent, vrect[r], sizeof parent);
        for (k = 0; k < R->ndoors; k++) {
            const Door *D = &doors[R->doors[k]];
            int other = D->a == r ? D->b : D->a;
            float hw = D->width / 2 + 0.02f, y0 = D->type == E_WINDOW ? D->sill - 0.02f : -0.02f, y1 = D->height + 0.02f;
            float face, beyond, along, da, rc[4];
            V3 q[4];
            if (D->type != E_HALL && D->type != E_WINDOW && D->open <= 0 && !D->broken) continue;
            if (D->vertical) {
                face = D->pos.x > (R->x0 + R->x1) / 2 ? R->x1 : R->x0;
                beyond = face == R->x1 ? eye.x - face : face - eye.x;
                along = eye.z - D->pos.z;
                q[0] = v3(face, y0, D->pos.z - hw); q[1] = v3(face, y0, D->pos.z + hw); q[2] = v3(face, y1, D->pos.z + hw); q[3] = v3(face, y1, D->pos.z - hw);
            } else {
                face = D->pos.z > (R->z0 + R->z1) / 2 ? R->z1 : R->z0;
                beyond = face == R->z1 ? eye.z - face : face - eye.z;
                along = eye.x - D->pos.x;
                q[0] = v3(D->pos.x - hw, y0, face); q[1] = v3(D->pos.x + hw, y0, face); q[2] = v3(D->pos.x + hw, y1, face); q[3] = v3(D->pos.x - hw, y1, face);
            }
            if (beyond > 0.6f) continue;   /* we are on the far side of this wall */
            if (room_fogged_out(&rooms[other])) continue;
            da = fabsf(along) - hw;
            if (da < 0) da = 0;
            if (beyond > -0.6f && da < 0.6f) {   /* standing in the opening */
                memcpy(rc, parent, sizeof rc);
            } else {
                if (!project_quad(q, rc)) continue;
                if (rc[0] < parent[0]) rc[0] = parent[0];
                if (rc[1] < parent[1]) rc[1] = parent[1];
                if (rc[2] > parent[2]) rc[2] = parent[2];
                if (rc[3] > parent[3]) rc[3] = parent[3];
                if (rc[0] >= rc[2] || rc[1] >= rc[3]) continue;
            }
            if (!vis_add(other, rc)) { vis_everything(eye); return; }
        }
    }
}

int room_visible(int r) { return r < 0 || vmark[r] == vframe; }   /* was it drawn this frame? */

/* ---------------- drawing ---------------- */
void world_draw(V3 eye, float yaw) {
    int i;
    (void)yaw;
    vis_update(eye);
    glColor3f(1, 1, 1);
    for (i = 0; i < nvis; i++) glCallList(rooms[vlist[i]].list);
    {   /* contact shadows under furniture: one blended pass over what was just drawn */
        int lit = glIsEnabled(GL_LIGHTING);
        glDisable(GL_LIGHTING);
        glBindTexture(GL_TEXTURE_2D, tex_white);
        glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -2);
        for (i = 0; i < nvis; i++) if (rooms[vlist[i]].shadows) glCallList(rooms[vlist[i]].shadows);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_TRUE); glDisable(GL_BLEND);
        if (lit) glEnable(GL_LIGHTING);
        glColor3f(1, 1, 1);
    }
}

static void slab(V3 lo, V3 hi, GLuint t) {
    /* immediate mode box with normals */
    V3 p[8]; int i;
    static const int f[6][4] = {{4,5,7,6},{1,0,2,3},{5,1,3,7},{0,4,6,2},{6,7,3,2},{0,1,5,4}};
    static const float n[6][3] = {{0,0,1},{0,0,-1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
    for (i = 0; i < 8; i++) p[i] = v3(i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z);
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_QUADS);
    for (i = 0; i < 6; i++) {
        glNormal3fv(n[i]);
        glTexCoord2f(0, 0); glVertex3f(p[f[i][0]].x, p[f[i][0]].y, p[f[i][0]].z);
        glTexCoord2f(1, 0); glVertex3f(p[f[i][1]].x, p[f[i][1]].y, p[f[i][1]].z);
        glTexCoord2f(1, 1); glVertex3f(p[f[i][2]].x, p[f[i][2]].y, p[f[i][2]].z);
        glTexCoord2f(0, 1); glVertex3f(p[f[i][3]].x, p[f[i][3]].y, p[f[i][3]].z);
    }
    glEnd();
}

static void draw_leaf(GLuint list, float x, float z, int vertical, int mirror) {
    glPushMatrix();
    glTranslatef(x, 0, z);
    if (vertical) glRotatef(-90, 0, 1, 0);
    if (mirror) glScalef(-1, 1, 0.95f);
    glCallList(list);
    glPopMatrix();
}

void door_draw_all(V3 eye) {
    int d, side;
    (void)eye;   /* visibility (which already stops at the fog) decides what to draw */
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        float hw, ov = 0.12f, off, k;
        V3 c = D->pos;
        if (D->type == E_HALL || D->type == E_WINDOW) continue;
        if (vmark[D->a] != vframe && vmark[D->b] != vframe) continue;
        hw = D->width / 2; off = D->open * (hw + 0.02f);
        if (!D->broken) {   /* two leaves that slide into the wall */
            GLuint list = leaf_list[D->heavy ? 1 : 0];
            float reach = hw + ov + off;
            if (D->vertical) { draw_leaf(list, c.x, c.z - reach, 1, 0); draw_leaf(list, c.x, c.z + reach, 1, 1); }
            else { draw_leaf(list, c.x - reach, c.z, 0, 0); draw_leaf(list, c.x + reach, c.z, 0, 1); }
        }
        /* button / keycard reader on both sides, right of the door */
        for (side = -1; side <= 1; side += 2) {
            GLuint lamp;
            V3 p;
            int from = door_side_room(d, (float)side), usable = door_usable(d, from, g_card, 0) || door_exit_ok(d, from, -1);
            k = side * (WALL_T + 0.045f);
            lamp = D->lock079 > 0 ? T_blue : (D->type == E_OPEN || D->type == E_DROP) ? T_green : usable ? T_green : T_red;
            if ((D->type == E_LOCK || D->type == E_EXIT) && !(g_flags & F_POWER)) lamp = T_dark;
            if (D->type == E_LOCK && !(g_flags & F_UNLOCKED)) lamp = T_red;
            if (D->vertical) p = v3(c.x + k, 1.25f, c.z + hw + 0.45f);
            else p = v3(c.x - hw - 0.45f, 1.25f, c.z + k);
            glPushMatrix();
            glTranslatef(p.x, p.y, p.z);
            glRotatef(D->vertical ? side * 90.0f : side > 0 ? 0 : 180.0f, 0, 1, 0);
            glCallList(reader_list);
            glColor3f(2.5f, 2.5f, 2.5f);
            slab(v3(-0.06f, 0.08f, 0.01f), v3(0.06f, 0.125f, 0.038f), lamp);
            glPopMatrix();
        }
    }
    glColor3f(1, 1, 1);
}

/* glass in the observation windows, drawn last so what is behind it shows through */
void window_draw_all(V3 eye) {
    int d;
    (void)eye;
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glBegin(GL_QUADS);
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        float hw = D->width / 2, y0 = D->sill, y1 = D->height, s0, s1;
        V3 c = D->pos;
        int k;
        if (D->type != E_WINDOW) continue;
        if (vmark[D->a] != vframe && vmark[D->b] != vframe) continue;
        #define PANE(u0, u1, ya, yb) do { if (D->vertical) { glVertex3f(c.x, ya, c.z + (u0)); glVertex3f(c.x, ya, c.z + (u1)); glVertex3f(c.x, yb, c.z + (u1)); glVertex3f(c.x, yb, c.z + (u0)); } \
                                     else { glVertex3f(c.x + (u0), ya, c.z); glVertex3f(c.x + (u1), ya, c.z); glVertex3f(c.x + (u1), yb, c.z); glVertex3f(c.x + (u0), yb, c.z); } } while (0)
        glColor4f(0.55f, 0.7f, 0.75f, 0.14f);
        PANE(-hw, hw, y0, y1);
        glColor4f(0.8f, 0.9f, 0.95f, 0.07f);   /* two faint streaks so the pane reads as glass */
        for (k = 0; k < 2; k++) {
            s0 = -hw + (k ? 0.62f : 0.3f); s1 = s0 + (k ? 0.08f : 0.22f);
            if (D->vertical) { glVertex3f(c.x, y0, c.z + s0); glVertex3f(c.x, y0, c.z + s1); glVertex3f(c.x, y1, c.z + s1 + 0.45f); glVertex3f(c.x, y1, c.z + s0 + 0.45f); }
            else { glVertex3f(c.x + s0, y0, c.z); glVertex3f(c.x + s1, y0, c.z); glVertex3f(c.x + s1 + 0.45f, y1, c.z); glVertex3f(c.x + s0 + 0.45f, y1, c.z); }
        }
        #undef PANE
    }
    glEnd();
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
    glColor4f(1, 1, 1, 1);
}

static void sign_line(const char *t, float y, float sc, float k, const float *ink, float *amb) {
    float w = text_width(t, sc);
    if (t[0]) draw_text((92.4f - w) / 2, y, sc, t, ink[0] * amb[0] * k, ink[1] * amb[1] * k, ink[2] * amb[2] * k, 1);
}
void sign_draw_all(V3 eye, float r, float g, float b) {
    int i;
    float amb[3];
    amb[0] = r; amb[1] = g; amb[2] = b;
    glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (i = 0; i < nsigns; i++) {
        Sign *S = &signs[i];
        V3 to = vsub(eye, S->o);
        float m[16], sc = 1.1f / 92.4f;
        if (vmark[S->room] != vframe || vdot(to, to) > 14 * 14 || vdot(to, S->n) <= 0) continue;
        m[0] = S->u.x * sc; m[1] = S->u.y * sc; m[2] = S->u.z * sc; m[3] = 0;
        m[4] = 0; m[5] = -sc; m[6] = 0; m[7] = 0;
        m[8] = S->n.x; m[9] = S->n.y; m[10] = S->n.z; m[11] = 0;
        m[12] = S->o.x; m[13] = S->o.y; m[14] = S->o.z; m[15] = 1;
        glPushMatrix(); glMultMatrixf(m);
        if (S->l3[0]) {
            if (S->l2[0]) { sign_line(S->l1, 6, 1, 1, sign_ink[S->style], amb); sign_line(S->l2, 17, 1, 1, sign_ink[S->style], amb); }
            else sign_line(S->l1, 11, 1, 1, sign_ink[S->style], amb);
            sign_line(S->l3, 31, 0.8f, 0.8f, sign_ink[S->style], amb);
        } else if (S->l2[0]) { sign_line(S->l1, 10, 1, 1, sign_ink[S->style], amb); sign_line(S->l2, 23, 1, 1, sign_ink[S->style], amb); }
        else sign_line(S->l1, 17, 1, 1, sign_ink[S->style], amb);
        glPopMatrix();
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_LIGHTING);
}

/* ---------------- building the world ---------------- */
void world_build(void) {
    int i;
    nsigns = 0;
    load_world_textures();
    nrooms = MAP_ROOMS; ndoors = MAP_EDGES; nwalls = 0;
    map_exit_rooms[0] = map_exits[0]; map_exit_rooms[1] = map_exits[1];
    for (i = 0; i < nrooms; i++) {
        const MapRoom *m = &map_rooms[i];
        Room *R = &rooms[i];
        memset(R, 0, sizeof *R);
        R->x0 = m->x * CELL + WALL_T; R->x1 = (m->x + m->w) * CELL - WALL_T;
        R->z0 = m->y * CELL + WALL_T; R->z1 = (m->y + m->h) * CELL - WALL_T;
        R->sector = m->id[0];
        R->corridor = strstr(m->name, "Hallway") != NULL || strstr(m->name, "Corridor") != NULL || strstr(m->name, "Junction") != NULL;
        if (m->x + m->w > map_grid_w) map_grid_w = m->x + m->w;
        if (m->y + m->h > map_grid_h) map_grid_h = m->y + m->h;
    }
    for (i = 0; i < ndoors; i++) {
        const MapEdge *e = &map_edges[i];
        Door *D = &doors[i];
        memset(D, 0, sizeof *D);
        D->a = e->a; D->b = e->b; D->type = e->type; D->vertical = e->vertical;
        D->pos = v3(e->px * CELL, 0, e->py * CELL);
        D->heavy = e->type != E_OPEN || rooms[e->a].sector != rooms[e->b].sector ||
                   (rooms[e->a].sector == 'H' && rooms[e->b].sector == 'H' && (i & 1));
        D->level = e->level;
        D->width = D->heavy ? 2.4f : 1.5f; D->height = D->heavy ? 3.0f : 2.4f;
        if (e->type == E_WINDOW) { D->width = 3.4f; D->height = 2.6f; D->sill = 1.0f; D->heavy = 0; }
        if (e->type == E_HALL) {
            /* the whole shared stretch of wall is open */
            const MapRoom *ma = &map_rooms[e->a], *mb = &map_rooms[e->b];
            float lo, hi;
            if (e->vertical) { lo = (float)(ma->y > mb->y ? ma->y : mb->y); hi = (float)(ma->y + ma->h < mb->y + mb->h ? ma->y + ma->h : mb->y + mb->h); }
            else { lo = (float)(ma->x > mb->x ? ma->x : mb->x); hi = (float)(ma->x + ma->w < mb->x + mb->w ? ma->x + ma->w : mb->x + mb->w); }
            D->width = (hi - lo) * CELL - 2 * WALL_T; D->height = WALL_H; D->heavy = 0; D->open = D->target = 1;
        }
        if (rooms[e->a].ndoors < 12) rooms[e->a].doors[rooms[e->a].ndoors++] = i;
        if (rooms[e->b].ndoors < 12) rooms[e->b].doors[rooms[e->b].ndoors++] = i;
    }
    for (i = 0; i < nrooms; i++) build_room(i);
    leaf_list[0] = build_leaf(0);
    leaf_list[1] = build_leaf(1);
    reader_list = build_reader();
    build_grids();
}

int room_at(V3 p) {
    int cx = (int)floorf(p.x / CELL), cz = (int)floorf(p.z / CELL), i;
    if (cx < 0 || cz < 0 || cx >= wg_w || cz >= wg_h) return -1;
    i = cell_room[cz * wg_w + cx];
    if (i >= 0 && p.x >= rooms[i].x0 - 0.01f && p.x <= rooms[i].x1 + 0.01f && p.z >= rooms[i].z0 - 0.01f && p.z <= rooms[i].z1 + 0.01f) return i;
    return -1;
}

/* ---------------- doors ---------------- */
int door_usable(int d, int from, int card, int is_player) {
    Door *D = &doors[d];
    (void)is_player;
    if (D->type == E_WINDOW) return 0;
    if (D->broken) return 1;
    if (D->lock079 > 0 || D->script_lock) return 0;
    switch (D->type) {
    case E_OPEN: return 1;
    case E_KEY: return card >= D->level;
    case E_LOCK: return (g_flags & F_UNLOCKED) && (g_flags & F_POWER) && card >= D->level;
    case E_SEAL: return !(g_flags & F_POWER);
    case E_EXIT: return (g_flags & F_POWER) && card >= D->level;
    case E_DROP: return from == D->a || from < 0;
    case E_HALL: return 1;
    }
    return 0;
}
const char *door_reason(int d, int card) {
    Door *D = &doors[d];
    static char b[96];
    if (D->script_lock) return "Locked. It's controlled from the observation booth.";
    if (D->lock079 > 0) return "The door will not respond. Something is overriding it.";
    switch (D->type) {
    case E_KEY: sprintf(b, card ? "Your Level %d card is not enough. Level %d required." : "A keycard is required (Level %d).", card ? card : D->level, D->level); return b;
    case E_LOCK:
        if (!(g_flags & F_UNLOCKED)) return "CHECKPOINT LOCKDOWN. Lift it from Containment Controls.";
        if (!(g_flags & F_POWER)) return "The checkpoint motors are dead. Main power is down - restart the Generator.";
        sprintf(b, "Level %d keycard required.", D->level); return b;
    case E_SEAL: return "Sealed. The checkpoint locked down when power came back.";
    case E_EXIT:
        if (!(g_flags & F_POWER)) return "The gate is dead. It needs main power.";
        sprintf(b, "Access denied. The gate needs a Level %d keycard.", D->level); return b;
    case E_DROP: return "One-way door. It only opens from the other side.";
    }
    return "Locked.";
}

void doors_update(float dt) {
    int d;
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        float sp = D->heavy ? 0.7f : 1.4f;
        if (D->type == E_HALL) { D->open = D->target = 1; D->lock079 = 0; continue; }
        if (D->type == E_WINDOW) { D->open = D->target = 0; continue; }
        if (D->lock079 > 0) D->lock079 -= dt;
        if (D->type == E_SEAL && (g_flags & F_POWER) && !D->broken) D->target = 0;
        if (D->autoclose > 0) { D->autoclose -= dt; if (D->autoclose <= 0) D->target = 0; }
        if (D->broken) D->target = 1;
        if (D->open < D->target) { D->open += dt * sp; if (D->open > D->target) D->open = D->target; }
        if (D->open > D->target) { D->open -= dt * sp; if (D->open < D->target) D->open = D->target; }
    }
}

static int door_box(int d, Box2 *b) {
    Door *D = &doors[d];
    float hw = D->width / 2;
    if (D->open > 0.75f || D->type == E_WINDOW || D->type == E_HALL) return 0;
    if (D->vertical) { b->x0 = D->pos.x - 0.12f; b->x1 = D->pos.x + 0.12f; b->z0 = D->pos.z - hw; b->z1 = D->pos.z + hw; }
    else { b->x0 = D->pos.x - hw; b->x1 = D->pos.x + hw; b->z0 = D->pos.z - 0.12f; b->z1 = D->pos.z + 0.12f; }
    return 1;
}

static int push_out(V3 *p, float r, const Box2 *b) {
    float cx = clampf(p->x, b->x0, b->x1), cz = clampf(p->z, b->z0, b->z1);
    float dx = p->x - cx, dz = p->z - cz, d2 = dx*dx + dz*dz;
    if (d2 >= r * r) return 0;
    if (d2 > 1e-8f) { float d = sqrtf(d2); p->x = cx + dx / d * r; p->z = cz + dz / d * r; }
    else {   /* centre inside: push along smallest axis */
        float l = p->x - b->x0, rr = b->x1 - p->x, t = p->z - b->z0, bt = b->z1 - p->z, m = l;
        if (rr < m) m = rr;
        if (t < m) m = t;
        if (bt < m) m = bt;
        if (m == l) p->x = b->x0 - r; else if (m == rr) p->x = b->x1 + r; else if (m == t) p->z = b->z0 - r; else p->z = b->z1 + r;
    }
    return 1;
}

int collide_move(V3 *p, float r, int ignore_doors) {
    int it, i, hit = 0;
    Box2 b;
    for (it = 0; it < 2; it++) {
        int cx = wg_cell(p->x, wg_w), cz = wg_cell(p->z, wg_h), k;
        for (k = wg_start[cz * wg_w + cx]; k < wg_start[cz * wg_w + cx + 1]; k++) {
            const Box2 *w = &walls[wg_list[k]];
            if (p->x + r < w->x0 || p->x - r > w->x1 || p->z + r < w->z0 || p->z - r > w->z1) continue;
            hit |= push_out(p, r, w);
        }
        if (!ignore_doors)
            for (i = 0; i < ndoors; i++) {
                if (fabsf(doors[i].pos.x - p->x) > 3 || fabsf(doors[i].pos.z - p->z) > 3) continue;
                if (door_box(i, &b)) hit |= push_out(p, r, &b);
            }
    }
    return hit;
}

static int seg_box(V3 a, V3 b, const Box2 *bx) {
    float t0 = 0, t1 = 1, d[2] = {b.x - a.x, b.z - a.z}, p0[2] = {a.x, a.z}, lo[2] = {bx->x0, bx->z0}, hi[2] = {bx->x1, bx->z1};
    int k;
    for (k = 0; k < 2; k++) {
        if (fabsf(d[k]) < 1e-7f) { if (p0[k] < lo[k] || p0[k] > hi[k]) return 0; }
        else {
            float ta = (lo[k] - p0[k]) / d[k], tb = (hi[k] - p0[k]) / d[k];
            if (ta > tb) { float t = ta; ta = tb; tb = t; }
            if (ta > t0) t0 = ta;
            if (tb < t1) t1 = tb;
            if (t0 > t1) return 0;
        }
    }
    return 1;
}

int line_clear(V3 a, V3 b) {
    int i;
    float mnx = a.x < b.x ? a.x : b.x, mxx = a.x > b.x ? a.x : b.x, mnz = a.z < b.z ? a.z : b.z, mxz = a.z > b.z ? a.z : b.z;
    Box2 bx;
    static int stamp[MAX_WALLS], cur;
    int x, z, x0 = wg_cell(mnx, wg_w), x1 = wg_cell(mxx, wg_w), z0 = wg_cell(mnz, wg_h), z1 = wg_cell(mxz, wg_h);
    cur++;
    for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
        int k;
        for (k = wg_start[z * wg_w + x]; k < wg_start[z * wg_w + x + 1]; k++) {
            const Box2 *w = &walls[wg_list[k]];
            if (stamp[wg_list[k]] == cur) continue;
            stamp[wg_list[k]] = cur;
            if (w->glass) continue;
            if (w->x1 < mnx || w->x0 > mxx || w->z1 < mnz || w->z0 > mxz) continue;
            if (w->x1 - w->x0 < 1.2f && w->z1 - w->z0 < 1.2f) continue;   /* small props don't block sight */
            if (seg_box(a, b, w)) return 0;
        }
    }
    for (i = 0; i < ndoors; i++) if (door_box(i, &bx) && doors[i].open < 0.4f) {
        if (bx.x1 < mnx || bx.x0 > mxx || bx.z1 < mnz || bx.z0 > mxz) continue;
        if (seg_box(a, b, &bx)) return 0;
    }
    return 1;
}

/* BFS over rooms. npc_kind: 0 human/MTF (flags), 1 173 (plain doors), 2 049 (plain + ID), 3 animals (only open doors), 4 096 (all) */
static int can_pass(int d, int from, int card, int kind) {
    Door *D = &doors[d];
    if (D->type == E_WINDOW) return 0;
    if (D->type == E_HALL) return 1;
    if (D->broken || D->open > 0.75f) return D->type != E_DROP || from == D->a || D->open > 0.75f;
    if (D->type == E_EXIT) return 0;   /* only the player opens a gate */
    if (D->script_lock && kind != 4) return 0;
    switch (kind) {
    case 0: return door_usable(d, from, card, 0);
    case 1: return (D->type == E_OPEN || (D->type == E_DROP && from == D->a)) && D->lock079 <= 0;
    case 2: return (D->type == E_OPEN || (D->type == E_KEY && D->level <= 3) || (D->type == E_DROP && from == D->a)) && D->lock079 <= 0;
    case 3: return 0;
    case 4: return D->type != E_DROP || from == D->a;
    }
    return 0;
}

int find_path_next(int from, int to, int flags, int kind, V3 *wp, int *door_out) {
    /* flags: keycard level for humans */
    static int prev[MAP_ROOMS], pdoor[MAP_ROOMS], queue[MAP_ROOMS];
    int qh = 0, qt = 0, i, r;
    if (from < 0 || to < 0) return 0;
    if (from == to) return 0;
    for (i = 0; i < nrooms; i++) prev[i] = -2;
    prev[from] = -1; queue[qt++] = from;
    while (qh < qt) {
        int a = queue[qh++];
        if (a == to) break;
        for (i = 0; i < rooms[a].ndoors; i++) {
            int d = rooms[a].doors[i], b = doors[d].a == a ? doors[d].b : doors[d].a;
            if (prev[b] != -2 || !can_pass(d, a, flags, kind)) continue;
            prev[b] = a; pdoor[b] = d; queue[qt++] = b;
        }
    }
    if (prev[to] == -2) return 0;
    if (!wp) return 1;
    r = to;
    while (prev[r] != from) r = prev[r];
    *door_out = pdoor[r];
    {
        Door *D = &doors[pdoor[r]];
        V3 c = room_center(r), dir = vsub(c, D->pos);
        if (D->vertical) dir = v3(dir.x > 0 ? 1.0f : -1.0f, 0, 0); else dir = v3(0, 0, dir.z > 0 ? 1.0f : -1.0f);
        *wp = vadd(D->pos, vmul(dir, -0.9f));     /* approach point, this side */
        wp->y = 0;
    }
    return 1;
}

int room_reachable(int from, int to, int card) {
    int d;
    if (from < 0 || to < 0) return 0;
    if (from == to) return 1;
    return find_path_next(from, to, card, 0, NULL, &d);
}


/* ---------------- the player's own way through ----------------
   Keycards let you in. A keycard room can always be left by the exit button on
   its inside face; a checkpoint only lets you back the way you came, so going
   forward through one (or through a gate) still takes the card. */
int door_side_room(int d, float side) {
    const Door *D = &doors[d];
    V3 a = room_center(D->a);
    return ((D->vertical ? a.x - D->pos.x : a.z - D->pos.z) < 0) == (side < 0) ? D->a : D->b;
}

static int is_checkpoint(int r) { return !strncmp(map_rooms[r].name, "Checkpoint", 10); }
static int door_other(int d, int from) { return doors[d].a == from ? doors[d].b : doors[d].a; }

/* the room behind you in a checkpoint; if unknown, the side nearer where you started */
static int checkpoint_back(int chk, int came_from) {
    int i, best = -1;
    for (i = 0; i < rooms[chk].ndoors; i++) {
        int o = door_other(rooms[chk].doors[i], chk);
        if (o == came_from) return o;
        if (best < 0 || map_rooms[o].y > map_rooms[best].y) best = o;
    }
    return best;
}

static int has_exit_button(int d, int from, int came_from) {
    const Door *D = &doors[d];
    int i;
    if (from < 0 || (from != D->a && from != D->b) || D->script_lock || rooms[from].corridor) return 0;
    if (is_checkpoint(from)) return (D->type == E_KEY || D->type == E_LOCK) && door_other(d, from) == checkpoint_back(from, came_from);
    if (D->type != E_KEY) return 0;
    if (rooms[door_other(d, from)].corridor) return 1;
    for (i = 0; i < rooms[from].ndoors; i++) {   /* a room with no door onto a hallway may be left any way */
        int e = rooms[from].doors[i];
        if (doors[e].type != E_WINDOW && rooms[door_other(e, from)].corridor) return 0;
    }
    return 1;
}
int door_exit_ok(int d, int from, int came_from) { return doors[d].lock079 <= 0 && has_exit_button(d, from, came_from); }

/* SCP-079's locks wear off, so they are ignored; a door standing open counts
   (callers ask again every frame, so it stops counting when it shuts) */
static unsigned char reach_mark[MAP_ROOMS];
void reach_flood(int from, int card, int came_from) {
    static int queue[MAP_ROOMS];
    int qh = 0, qt = 0, i;
    memset(reach_mark, 0, sizeof reach_mark);
    if (from < 0) return;
    reach_mark[from] = 1; queue[qt++] = from;
    while (qh < qt) {
        int a = queue[qh++];
        for (i = 0; i < rooms[a].ndoors; i++) {
            int d = rooms[a].doors[i], b = door_other(d, a), ok = 0;
            const Door *D = &doors[d];
            if (reach_mark[b] || D->type == E_WINDOW) continue;
            if (D->type == E_HALL || D->broken || D->open > 0.75f) ok = 1;
            else if (!D->script_lock) switch (D->type) {
                case E_OPEN: ok = 1; break;
                case E_KEY: ok = card >= D->level; break;
                case E_LOCK: ok = (g_flags & F_UNLOCKED) && (g_flags & F_POWER) && card >= D->level; break;
                case E_SEAL: ok = !(g_flags & F_POWER); break;
                case E_DROP: ok = a == D->a; break;
            }
            if (!ok && has_exit_button(d, a, a == from ? came_from : -1)) ok = a == from || !is_checkpoint(a);
            if (ok) { reach_mark[b] = 1; queue[qt++] = b; }
        }
    }
}
int reach_has(int room) { return room >= 0 && reach_mark[room]; }
