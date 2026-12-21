/* The Blackwater floor plan turned into a 3D facility: rooms on a 9 m grid,
   doors in shared walls, baked lighting, props, collision and pathing. */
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
V3 room_random_point(int r, float m) {
    return v3(rooms[r].x0 + m + frand() * (rooms[r].x1 - rooms[r].x0 - 2*m), 0,
              rooms[r].z0 + m + frand() * (rooms[r].z1 - rooms[r].z0 - 2*m));
}
static int name_has(int r, const char *s) { return strstr(map_rooms[r].name, s) != NULL; }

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
              T_lead, T_rubber, T_amber, T_hazard, T_panel, T_light, T_desk, T_document, T_sheet, T_grate, T_toxic,
              T_monitor, T_door, T_heavydoor, T_red, T_green, T_blue, T_tan, T_olive, T_gun, T_sign[13], T_signb[5], T_face079;
static void load_world_textures(void) {
    int i; char n[16];
    T_wall = tex_load("bc_wall", 2); T_stone = tex_load("bc_stone", 2); T_wallblue = tex_load("bc_wallblue", 2);
    T_wallwarm = tex_load("bc_wallwarm", 2); T_wallpale = tex_load("bc_wallpale", 2); T_floor = tex_load("bc_floor", 2);
    T_ceiling = tex_load("bc_ceiling", 2); T_dark = tex_load("bc_dark", 2); T_steel = tex_load("bc_steel", 2);
    T_edge = tex_load("bc_edge", 2); T_lead = tex_load("bc_lead", 2); T_rubber = tex_load("bc_rubber", 2);
    T_amber = tex_load("bc_amber", 2); T_hazard = tex_load("bc_hazard", 2); T_panel = tex_load("bc_panel", 2);
    T_light = tex_load("bc_light", 2); T_desk = tex_load("bc_desk", 2); T_document = tex_load("bc_document", 2);
    T_sheet = tex_load("bc_sheet", 2); T_grate = tex_load("bc_grate", 2); T_toxic = tex_load("bc_toxic", 2);
    T_monitor = tex_load("bc_monitor", 2); T_door = tex_load("bc_door", 2); T_heavydoor = tex_load("bc_heavydoor", 2);
    T_red = tex_load("bc_red", 2); T_green = tex_load("bc_green", 2); T_blue = tex_load("bc_blue", 2);
    T_tan = tex_load("bc_tan", 2); T_olive = tex_load("bc_olive", 2); T_gun = tex_load("bc_gun", 2);
    T_face079 = tex_load("bc_face079", 2);
    for (i = 0; i < 13; i++) { sprintf(n, "bc_sign%d", i); T_sign[i] = tex_load(n, 2); }
    for (i = 0; i < 5; i++) { sprintf(n, "bc_signb%d", i); T_signb[i] = tex_load(n, 2); }
}

/* ---------------- props ---------------- */
static int prop_room = -1;
/* true if a box would stand in front of one of the current room's doors */
static int in_doorway(V3 lo, V3 hi) {
    Room *R;
    int k;
    if (prop_room < 0) return 0;
    R = &rooms[prop_room];
    for (k = 0; k < R->ndoors; k++) {
        Door *D = &doors[R->doors[k]];
        float hw = D->width / 2 + 0.45f, dep = 1.7f;
        float x0, x1, z0, z1;
        if (D->vertical) { x0 = D->pos.x - dep; x1 = D->pos.x + dep; z0 = D->pos.z - hw; z1 = D->pos.z + hw; }
        else { x0 = D->pos.x - hw; x1 = D->pos.x + hw; z0 = D->pos.z - dep; z1 = D->pos.z + dep; }
        if (hi.x > x0 && lo.x < x1 && hi.z > z0 && lo.z < z1) return 1;
    }
    return 0;
}
static int prop(V3 lo, V3 hi, GLuint t, float ts, float br, int solid) {
    if (in_doorway(lo, hi)) return 0;
    geo_box(lo, hi, t, ts, br);
    if (solid) add_wall(lo.x, lo.z, hi.x, hi.z);
    return 1;
}
/* table top on four legs */
static int table(V3 lo, V3 hi, GLuint top) {
    float y = hi.y - 0.06f, i = 0.06f, l = 0.06f;
    if (in_doorway(lo, hi)) return 0;
    geo_box(v3(lo.x, y, lo.z), hi, top, 1, 1);
    geo_box(v3(lo.x + i, 0, lo.z + i), v3(lo.x + i + l, y, lo.z + i + l), T_steel, 1, 1);
    geo_box(v3(hi.x - i - l, 0, lo.z + i), v3(hi.x - i, y, lo.z + i + l), T_steel, 1, 1);
    geo_box(v3(lo.x + i, 0, hi.z - i - l), v3(lo.x + i + l, y, hi.z - i), T_steel, 1, 1);
    geo_box(v3(hi.x - i - l, 0, hi.z - i - l), v3(hi.x - i, y, hi.z - i), T_steel, 1, 1);
    add_wall(lo.x, lo.z, hi.x, hi.z);
    return 1;
}
/* desk with a monitor facing direction (0=-z 1=+x 2=+z 3=-x) */
static void desk(float x, float z, int face) {
    float w = (face & 1) ? 0.7f : 1.6f, d = (face & 1) ? 1.6f : 0.7f;
    if (!table(v3(x - w/2, 0, z - d/2), v3(x + w/2, 0.78f, z + d/2), T_desk)) return;
    {   /* monitor */
        float mx = x, mz = z;
        V3 lo = v3(mx - 0.25f, 0.78f, mz - 0.2f), hi = v3(mx + 0.25f, 1.15f, mz + 0.2f);
        if (face & 1) { lo = v3(mx - 0.2f, 0.78f, mz - 0.25f); hi = v3(mx + 0.2f, 1.15f, mz + 0.25f); }
        geo_box(lo, hi, T_dark, 1, 1);
        if (face == 0) geo_quad(v3(lo.x+0.03f,0.82f,lo.z-0.01f), v3(hi.x-0.03f,0.82f,lo.z-0.01f), v3(hi.x-0.03f,1.11f,lo.z-0.01f), v3(lo.x+0.03f,1.11f,lo.z-0.01f), T_monitor, 0, 0, 1.6f);
        if (face == 2) geo_quad(v3(hi.x-0.03f,0.82f,hi.z+0.01f), v3(lo.x+0.03f,0.82f,hi.z+0.01f), v3(lo.x+0.03f,1.11f,hi.z+0.01f), v3(hi.x-0.03f,1.11f,hi.z+0.01f), T_monitor, 0, 0, 1.6f);
        if (face == 1) geo_quad(v3(hi.x+0.01f,0.82f,hi.z-0.03f), v3(hi.x+0.01f,0.82f,lo.z+0.03f), v3(hi.x+0.01f,1.11f,lo.z+0.03f), v3(hi.x+0.01f,1.11f,hi.z-0.03f), T_monitor, 0, 0, 1.6f);
        if (face == 3) geo_quad(v3(lo.x-0.01f,0.82f,lo.z+0.03f), v3(lo.x-0.01f,0.82f,hi.z-0.03f), v3(lo.x-0.01f,1.11f,hi.z-0.03f), v3(lo.x-0.01f,1.11f,lo.z+0.03f), T_monitor, 0, 0, 1.6f);
    }
    geo_quad(v3(x-0.2f,0.785f,z+0.1f), v3(x+0.1f,0.785f,z+0.12f), v3(x+0.12f,0.785f,z-0.1f), v3(x-0.18f,0.785f,z-0.12f), T_document, 0, 0, 1);
}
static void bed(float x, float z, int along_x) {
    float w = along_x ? 2.0f : 0.9f, d = along_x ? 0.9f : 2.0f;
    if (!prop(v3(x - w/2, 0, z - d/2), v3(x + w/2, 0.35f, z + d/2), T_steel, 1, 1, 1)) return;
    geo_box(v3(x - w/2 + 0.04f, 0.35f, z - d/2 + 0.04f), v3(x + w/2 - 0.04f, 0.52f, z + d/2 - 0.04f), T_sheet, 1, 1);
}
static void lockers(float x0, float z0, float x1, float z1) {
    float u = 0.9f, a;
    if (x1 - x0 > z1 - z0) { for (a = x0; a + 0.3f < x1; a += u) prop(v3(a, 0, z0), v3(a + u - 0.04f < x1 ? a + u - 0.04f : x1, 2.0f, z1), T_panel, 0.5f, 1, 1); }
    else { for (a = z0; a + 0.3f < z1; a += u) prop(v3(x0, 0, a), v3(x1, 2.0f, a + u - 0.04f < z1 ? a + u - 0.04f : z1), T_panel, 0.5f, 1, 1); }
}
/* long counter along a wall, in sections */
static void counter(float x0, float z0, float x1, float z1, float h, GLuint t) {
    float u = 1.2f, a;
    for (a = x0; a + 0.3f < x1; a += u) prop(v3(a, 0, z0), v3(a + u < x1 ? a + u : x1, h, z1), t, 1, 1, 1);
}
static void crate(float x, float z, float s) {
    prop(v3(x - s/2, 0, z - s/2), v3(x + s/2, s, z + s/2), T_tan, s, 1, 1);
}
static void machine(float x0, float z0, float x1, float z1, float h) {
    if (!prop(v3(x0, 0, z0), v3(x1, h, z1), T_dark, 1, 1, 1)) return;
    geo_box(v3(x0 - 0.02f, h * 0.55f, z0 - 0.02f), v3(x1 + 0.02f, h * 0.62f, z1 + 0.02f), T_hazard, 0.5f, 1);
    geo_box(v3((x0+x1)/2 - 0.1f, h, (z0+z1)/2 - 0.1f), v3((x0+x1)/2 + 0.1f, h + 0.08f, (z0+z1)/2 + 0.1f), T_amber, 1, -1);
}
static void pipes(int r) {
    Room *R = &rooms[r];
    float z;
    for (z = R->z0 + 0.4f; z < R->z0 + 1.3f; z += 0.45f)
        geo_box(v3(R->x0, WALL_H - 0.5f, z), v3(R->x1, WALL_H - 0.25f, z + 0.25f), T_steel, 1, 1);
}

static void room_props(int r) {
    Room *R = &rooms[r];
    float cx = (R->x0 + R->x1) / 2, cz = (R->z0 + R->z1) / 2, w = R->x1 - R->x0;
    const char *n = map_rooms[r].name;
    char s = R->sector;
    if (R->corridor) return;
    prop_room = r;
    if (!strncmp(n, "Cell ", 5)) {
        bed(R->x0 + 0.7f, R->z1 - 1.3f, 0);
        prop(v3(R->x1 - 0.7f, 0, R->z1 - 0.7f), v3(R->x1 - 0.15f, 0.45f, R->z1 - 0.15f), T_sheet, 1, 1, 1);
    } else if (strstr(n, "914")) {
        /* SCP-914 is drawn by the game; this is its footprint: intake booth, works, output booth */
        add_wall(cx - 6.0f, R->z0, cx - 2.6f, R->z0 + 3.0f);
        add_wall(cx - 2.3f, R->z0, cx + 2.3f, R->z0 + 1.8f);
        add_wall(cx + 2.6f, R->z0, cx + 6.0f, R->z0 + 3.0f);
    } else if ((strstr(n, "SCP-") && !strstr(n, "Filtration")) || strstr(n, "Observation") || strstr(n, "Checkpoint")) {
        /* chambers are kept bare */
    } else if (strstr(n, "Cell") || strstr(n, "Holding")) {
        bed(R->x0 + 1.2f, R->z0 + 1.5f, 0); bed(R->x0 + 2.6f, R->z0 + 1.5f, 0); bed(R->x1 - 1.2f, R->z0 + 1.5f, 0);
        prop(v3(R->x1 - 1.0f, 0, R->z1 - 1.0f), v3(R->x1 - 0.3f, 0.45f, R->z1 - 0.3f), T_sheet, 1, 1, 1);
    } else if (strstr(n, "Mess") || strstr(n, "Day room") || strstr(n, "Briefing")) {
        float x;
        for (x = R->x0 + 2.5f; x < R->x1 - 1.5f; x += 3.5f) {
            table(v3(x - 1.2f, 0, cz - 1.4f), v3(x + 1.2f, 0.78f, cz - 0.6f), T_desk);
            table(v3(x - 1.2f, 0, cz + 0.6f), v3(x + 1.2f, 0.78f, cz + 1.4f), T_desk);
        }
    } else if (strstr(n, "Kitchen") || strstr(n, "Pantry") || strstr(n, "Stores")) {
        counter(R->x0 + 0.1f, R->z0 + 0.1f, R->x1 - 1.6f, R->z0 + 0.8f, 0.9f, T_steel);
        crate(R->x1 - 1.0f, R->z1 - 1.0f, 1.0f); crate(R->x1 - 1.0f, R->z1 - 2.2f, 0.8f);
    } else if (strstr(n, "desk") || strstr(n, "Booking") || strstr(n, "Reception") || strstr(n, "Offices") ||
               strstr(n, "Records") || strstr(n, "Dispatch") || strstr(n, "Director") || strstr(n, "Controls") ||
               strstr(n, "Duty") || strstr(n, "Security") || strstr(n, "Gatehouse") || strstr(n, "Screening") || strstr(n, "Ticket")) {
        desk(cx - 1.5f, R->z0 + 1.5f, 2); desk(cx + 1.5f, R->z0 + 1.5f, 2);
        if (w > 10) { desk(cx - 5.5f, R->z0 + 1.5f, 2); desk(cx + 5.5f, R->z0 + 1.5f, 2); }
        lockers(R->x1 - 0.6f, R->z1 - 3.0f, R->x1 - 0.05f, R->z1 - 0.8f);
    } else if (strstr(n, "Lockers") || strstr(n, "Linen") || strstr(n, "Tool crib") || strstr(n, "Mail")) {
        lockers(R->x0 + 0.05f, R->z0 + 0.8f, R->x0 + 0.6f, R->z1 - 0.8f);
        lockers(R->x1 - 0.6f, R->z0 + 0.8f, R->x1 - 0.05f, R->z1 - 0.8f);
    } else if (strstr(n, "Infirmary") || strstr(n, "Clinic") || strstr(n, "Triage") || strstr(n, "First aid")) {
        bed(R->x0 + 1.0f, R->z0 + 2.0f, 0); bed(R->x0 + 2.6f, R->z0 + 2.0f, 0); bed(R->x1 - 1.0f, R->z0 + 2.0f, 0);
        prop(v3(R->x1 - 0.7f, 0, R->z1 - 2.5f), v3(R->x1 - 0.05f, 1.8f, R->z1 - 0.8f), T_wallpale, 1, 1, 1);
    } else if (strstr(n, "Armory")) {
        float z;
        for (z = R->z0 + 1.0f; z < R->z1 - 1.0f; z += 1.6f) {
            if (prop(v3(R->x0 + 0.05f, 0, z), v3(R->x0 + 0.55f, 1.9f, z + 1.2f), T_dark, 1, 1, 1))
            geo_box(v3(R->x0 + 0.56f, 0.9f, z + 0.1f), v3(R->x0 + 0.62f, 1.6f, z + 1.1f), T_gun, 1, 1);
        }
    } else if (s == 'P') {
        if (strstr(n, "Generator") || strstr(n, "Turbine") || strstr(n, "Boilers") || strstr(n, "Exciter"))
            machine(cx - 1.6f, cz - 1.2f, cx + 1.6f, cz + 1.2f, 2.4f);
        else if (strstr(n, "Capacitor")) { float x; for (x = R->x0 + 1.5f; x < R->x1 - 1; x += 2.5f) machine(x - 0.6f, R->z0 + 0.2f, x + 0.6f, R->z0 + 1.0f, 2.0f); }
        else if (strstr(n, "Switches") || strstr(n, "Metering")) { lockers(R->x0 + 0.05f, R->z0 + 1, R->x0 + 0.5f, R->z1 - 1); lockers(R->x1 - 0.5f, R->z0 + 1, R->x1 - 0.05f, R->z1 - 1); }
        else if (strstr(n, "Cistern") || strstr(n, "Cooling") || strstr(n, "Filters"))
            prop(v3(cx - 1.4f, 0, cz - 1.4f), v3(cx + 1.4f, 2.6f, cz + 1.4f), T_steel, 1, 1, 1);
        pipes(r);
    } else if (s == 'S') {
        if (strstr(n, "Conveyor")) prop(v3(R->x0 + 1, 0, cz - 0.6f), v3(R->x1 - 1, 0.8f, cz + 0.6f), T_rubber, 1, 1, 1);
        else if (strstr(n, "Motor")) { prop(v3(cx - 2.5f, 0, cz - 1.1f), v3(cx + 2.5f, 1.7f, cz + 1.1f), T_olive, 1, 1, 1); }
        else { crate(R->x0 + 1.2f, R->z0 + 1.2f, 1.2f); crate(R->x0 + 2.5f, R->z0 + 1.0f, 0.9f); crate(R->x1 - 1.3f, R->z1 - 1.3f, 1.3f); }
    } else if (strstr(n, "Showers") || strstr(n, "Washdown") || strstr(n, "Sluice")) {
        geo_quad(v3(R->x0 + 1, 0.01f, R->z1 - 1), v3(R->x1 - 1, 0.01f, R->z1 - 1), v3(R->x1 - 1, 0.01f, R->z0 + 1), v3(R->x0 + 1, 0.01f, R->z0 + 1), T_grate, 1, 1, 1);
    } else if (strstr(n, "Filtration")) {
        float x;  /* SCP-008 tanks */
        for (x = R->x0 + 1.5f; x < R->x1 - 1; x += 2.2f) {
            if (prop(v3(x - 0.7f, 0, R->z0 + 0.4f), v3(x + 0.7f, 2.4f, R->z0 + 1.8f), T_toxic, 1, 1.2f, 1))
            geo_box(v3(x - 0.75f, 2.4f, R->z0 + 0.35f), v3(x + 0.75f, 2.6f, R->z0 + 1.85f), T_steel, 1, 1);
        }
    } else if (strstr(n, "Cold storage") || strstr(n, "Specimens") || strstr(n, "Deep archive")) {
        lockers(R->x0 + 0.05f, R->z0 + 0.5f, R->x0 + 0.7f, R->z1 - 0.5f);
        lockers(R->x1 - 0.7f, R->z0 + 0.5f, R->x1 - 0.05f, R->z1 - 0.5f);
    } else if (strstr(n, "Genetics") || strstr(n, "Lab") || strstr(n, "Wet lab") || strstr(n, "Scan")) {
        counter(R->x0 + 0.1f, R->z0 + 0.1f, R->x1 - 0.1f, R->z0 + 0.8f, 0.9f, T_wallpale);
        desk(cx, cz + 1.0f, 0);
    } else if (strstr(n, "Rail")) {
        /* platform edge and tracks */
        prop(v3(R->x0, 0, R->z0), v3(R->x1, 0.02f, R->z0 + 3.2f), T_grate, 1, 1, 1);
        geo_box(v3(R->x0, 0, R->z0 + 3.2f), v3(R->x1, 0.03f, R->z0 + 3.6f), T_hazard, 0.5f, 1);
    }
    prop_room = -1;
}

/* ---------------- room shell ---------------- */
typedef struct { float s0, s1, h, sill; int heavy; } Gap;

/* draw a wall segment on side: 0=north(z0) 1=south(z1) 2=west(x0) 3=east(x1) from s0..s1 along the wall, y0..y1 */
/* Texture contract: a wall texture is 2.25 m wide and WALL_H tall (bottom row = floor),
   floor and ceiling textures are 2.25 m square; all are aligned to world coordinates. */
#define WALL_TU 2.25f
#define FLAT_TU 2.25f
static void wall_seg(Room *R, int side, float s0, float s1, float y0, float y1, GLuint t, float br) {
    if (s1 - s0 < 0.001f || y1 - y0 < 0.001f) return;
    geo_uv_offset((side == 0 || side == 3 ? s0 : -s1) / WALL_TU, y0 / WALL_H);
    switch (side) {
    case 0: geo_quad(v3(s0, y0, R->z0), v3(s1, y0, R->z0), v3(s1, y1, R->z0), v3(s0, y1, R->z0), t, WALL_TU, WALL_H, br); break;
    case 1: geo_quad(v3(s1, y0, R->z1), v3(s0, y0, R->z1), v3(s0, y1, R->z1), v3(s1, y1, R->z1), t, WALL_TU, WALL_H, br); break;
    case 2: geo_quad(v3(R->x0, y0, s1), v3(R->x0, y0, s0), v3(R->x0, y1, s0), v3(R->x0, y1, s1), t, WALL_TU, WALL_H, br); break;
    case 3: geo_quad(v3(R->x1, y0, s0), v3(R->x1, y0, s1), v3(R->x1, y1, s1), v3(R->x1, y1, s0), t, WALL_TU, WALL_H, br); break;
    }
}
static V3 side_point(Room *R, int side, float s, float y, float inset) {
    switch (side) {
    case 0: return v3(s, y, R->z0 + inset);
    case 1: return v3(s, y, R->z1 - inset);
    case 2: return v3(R->x0 + inset, y, s);
    default: return v3(R->x1 - inset, y, s);
    }
}
/* box hugging a wall: s0..s1 along the wall, y0..y1, protruding 0..depth into the room */
static void wall_box(Room *R, int side, float s0, float s1, float y0, float y1, float depth, GLuint t, float br) {
    V3 a = side_point(R, side, s0, y0, -0.02f), b = side_point(R, side, s1, y1, depth);
    V3 lo = v3(a.x < b.x ? a.x : b.x, y0, a.z < b.z ? a.z : b.z), hi = v3(a.x > b.x ? a.x : b.x, y1, a.z > b.z ? a.z : b.z);
    geo_box(lo, hi, t, 0.6f, br);
}

/* door signs: a blank panel in the display list, the words drawn live on top */
typedef struct { V3 o, u, n; char l1[16], l2[16], l3[12]; int style; } Sign;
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
        if (vdot(to, to) > 14 * 14 || vdot(to, S->n) <= 0) continue;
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

static void build_room(int r) {
    Room *R = &rooms[r];
    char s = R->sector;
    GLuint tw = T_wall, tf = T_floor, tc = T_ceiling;
    float tr = 1, tg = 1, tb = 1, base = 0.28f;
    int side, i;
    V3 L[16]; int nl = 0;
    float x, z;

    switch (s) {
    case 'L': tw = T_wallwarm; tr = 1.0f; tg = 0.93f; tb = 0.82f; break;
    case 'H': tw = T_wall; tr = 0.85f; tg = 0.92f; tb = 1.0f; base = 0.22f; break;
    case 'R': tw = T_wallpale; tr = 0.98f; tg = 1.0f; tb = 1.0f; base = 0.32f; break;
    case 'E': tw = T_wallblue; tr = 0.92f; tg = 0.97f; tb = 1.0f; break;
    case 'P': tw = T_panel; tf = T_grate; tr = 1.0f; tg = 0.88f; tb = 0.7f; base = 0.18f; break;
    case 'S': tw = T_stone; tr = 0.97f; tg = 0.95f; tb = 0.88f; break;
    case 'C': tw = T_wall; tr = 0.9f; tg = 0.96f; tb = 0.96f; base = 0.2f; break;
    }
    if (name_has(r, "Pressure")) { tw = T_lead; tf = T_dark; }
    if (name_has(r, "Showers") || name_has(r, "Washdown") || name_has(r, "Clinic") || name_has(r, "Infirmary")) tw = T_wallpale;
    if (name_has(r, "Vault")) tw = T_steel;

    for (x = R->x0 + 2.25f; x < R->x1; x += 4.5f)
        for (z = R->z0 + 2.25f; z < R->z1; z += 4.5f)
            if (nl < 16) L[nl++] = v3(x, WALL_H - 0.3f, z);
    memcpy(R->lights, L, sizeof L); R->nlights = nl;
    geo_set_lights(L, nl, base, tr, tg, tb);
    geo_begin();

    /* floor & ceiling */
    geo_uv_offset(R->x0 / FLAT_TU, -R->z1 / FLAT_TU);
    geo_quad(v3(R->x0, 0, R->z1), v3(R->x1, 0, R->z1), v3(R->x1, 0, R->z0), v3(R->x0, 0, R->z0), tf, FLAT_TU, FLAT_TU, 1);
    geo_uv_offset(R->x0 / FLAT_TU, R->z0 / FLAT_TU);
    geo_quad(v3(R->x0, WALL_H, R->z0), v3(R->x1, WALL_H, R->z0), v3(R->x1, WALL_H, R->z1), v3(R->x0, WALL_H, R->z1), tc, FLAT_TU, FLAT_TU, 1);
    for (i = 0; i < nl; i++)   /* light panels */
        geo_quad(v3(L[i].x - 0.6f, WALL_H - 0.02f, L[i].z - 0.3f), v3(L[i].x + 0.6f, WALL_H - 0.02f, L[i].z - 0.3f),
                 v3(L[i].x + 0.6f, WALL_H - 0.02f, L[i].z + 0.3f), v3(L[i].x - 0.6f, WALL_H - 0.02f, L[i].z + 0.3f), T_light, 0, 0, -1.0f);

    for (side = 0; side < 4; side++) {
        Gap g[8]; int ng = 0, k, j;
        float lo = (side < 2) ? R->x0 : R->z0, hi = (side < 2) ? R->x1 : R->z1, cur;
        for (k = 0; k < R->ndoors; k++) {
            Door *D = &doors[R->doors[k]];
            int ds;
            float c;
            if (D->vertical) { ds = fabsf(D->pos.x - R->x0) < 0.5f ? 2 : fabsf(D->pos.x - R->x1) < 0.5f ? 3 : -1; c = D->pos.z; }
            else { ds = fabsf(D->pos.z - R->z0) < 0.5f ? 0 : fabsf(D->pos.z - R->z1) < 0.5f ? 1 : -1; c = D->pos.x; }
            if (ds != side || ng >= 8) continue;
            g[ng].s0 = c - D->width / 2; g[ng].s1 = c + D->width / 2; g[ng].h = D->height; g[ng].heavy = D->heavy; g[ng].sill = 0; ng++;
            if (D->type == E_HALL) { g[ng - 1].heavy = -1; continue; }
            if (D->type == E_WINDOW) {
                float a = c - D->width/2, b = c + D->width/2, sl = D->sill, tp = D->height;
                g[ng - 1].heavy = -2; g[ng - 1].sill = sl;
                wall_box(R, side, a - 0.12f, a, sl, tp, 0.06f, T_steel, 1);
                wall_box(R, side, b, b + 0.12f, sl, tp, 0.06f, T_steel, 1);
                wall_box(R, side, a - 0.12f, b + 0.12f, sl - 0.1f, sl, 0.14f, T_steel, 1);
                wall_box(R, side, a - 0.12f, b + 0.12f, tp, tp + 0.1f, 0.06f, T_steel, 1);
                continue;
            }
            /* frame and sign, on this room's side */
            wall_box(R, side, c - D->width/2 - 0.18f, c - D->width/2, 0, D->height + 0.15f, 0.08f, D->heavy ? T_hazard : T_steel, 1);
            wall_box(R, side, c + D->width/2, c + D->width/2 + 0.18f, 0, D->height + 0.15f, 0.08f, D->heavy ? T_hazard : T_steel, 1);
            wall_box(R, side, c - D->width/2 - 0.18f, c + D->width/2 + 0.18f, D->height, D->height + 0.15f, 0.08f, D->heavy ? T_hazard : T_steel, 1);
            {
                int other = D->a == r ? D->b : D->a, sg = sign_for(other, R->doors[k]);
                float sw = 0.55f;
                float sy = D->height + 0.76f > WALL_H - 0.04f ? WALL_H - 0.04f - 0.54f : D->height + 0.22f;
                V3 p0 = side_point(R, side, c - sw, sy, 0.03f), p1 = side_point(R, side, c + sw, sy, 0.03f);
                V3 p2 = side_point(R, side, c + sw, sy + 0.54f, 0.03f), p3 = side_point(R, side, c - sw, sy + 0.54f, 0.03f);
                GLuint tx = T_sign[sg];
                if (sg != 5 && nsigns < MAX_SIGNS) {
                    Sign *S = &signs[nsigns++];
                    sign_words(S, other, R->doors[k]);
                    tx = T_signb[S->style];
                    if (side == 0 || side == 3) { S->u = vnorm(vsub(p1, p0)); S->o = p3; }
                    else { S->u = vnorm(vsub(p0, p1)); S->o = p2; }
                    S->n = vnorm(vcross(S->u, v3(0, 1, 0)));
                    S->o = vadd(S->o, vmul(S->n, 0.006f));
                }
                if (side == 0 || side == 3) geo_quad(p0, p1, p2, p3, tx, 0, 0, 1.3f);
                else geo_quad(p1, p0, p3, p2, tx, 0, 0, 1.3f);
            }
        }
        for (k = 0; k < ng; k++) for (j = k + 1; j < ng; j++) if (g[j].s0 < g[k].s0) { Gap t = g[k]; g[k] = g[j]; g[j] = t; }
        cur = lo;
        for (k = 0; k < ng; k++) {
            wall_seg(R, side, cur, g[k].s0, 0, WALL_H, tw, 1);
            wall_seg(R, side, g[k].s0, g[k].s1, g[k].h, WALL_H, tw, 1);
            if (g[k].sill > 0) wall_seg(R, side, g[k].s0, g[k].s1, 0, g[k].sill, tw, 1);
            cur = g[k].s1;
        }
        wall_seg(R, side, cur, hi, 0, WALL_H, tw, 1);
        /* skirting */
        cur = lo;
        for (k = 0; k <= ng; k++) {
            float e;
            if (k < ng && g[k].heavy == -2) continue;   /* skirting runs on under a window */
            e = k < ng ? g[k].s0 - (g[k].heavy < 0 ? 0 : 0.18f) : hi;
            if (e > cur) wall_box(R, side, cur, e, 0, 0.14f, 0.03f, T_dark, 1);
            if (k < ng) cur = g[k].s1 + (g[k].heavy < 0 ? 0 : 0.18f);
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
    for (i = 0; i < R->ndoors; i++) {
        Door *D = &doors[R->doors[i]];
        float hw = D->width / 2, t = WALL_T, H = WALL_H;
        V3 c = D->pos;
        if (D->type != E_HALL || D->a != r) continue;
        if (D->vertical) {
            geo_quad(v3(c.x - t, 0.0f, c.z + hw), v3(c.x + t, 0.0f, c.z + hw), v3(c.x + t, 0.0f, c.z - hw), v3(c.x - t, 0.0f, c.z - hw), tf, 1.5f, 1.5f, 1);
            geo_quad(v3(c.x - t, H, c.z - hw), v3(c.x + t, H, c.z - hw), v3(c.x + t, H, c.z + hw), v3(c.x - t, H, c.z + hw), tc, 1.5f, 1.5f, 1);
            geo_quad(v3(c.x - t, 0, c.z - hw), v3(c.x + t, 0, c.z - hw), v3(c.x + t, H, c.z - hw), v3(c.x - t, H, c.z - hw), tw, 2.25f, 1.8f, 1);
            geo_quad(v3(c.x + t, 0, c.z + hw), v3(c.x - t, 0, c.z + hw), v3(c.x - t, H, c.z + hw), v3(c.x + t, H, c.z + hw), tw, 2.25f, 1.8f, 1);
        } else {
            geo_quad(v3(c.x - hw, 0.0f, c.z + t), v3(c.x + hw, 0.0f, c.z + t), v3(c.x + hw, 0.0f, c.z - t), v3(c.x - hw, 0.0f, c.z - t), tf, 1.5f, 1.5f, 1);
            geo_quad(v3(c.x - hw, H, c.z - t), v3(c.x + hw, H, c.z - t), v3(c.x + hw, H, c.z + t), v3(c.x - hw, H, c.z + t), tc, 1.5f, 1.5f, 1);
            geo_quad(v3(c.x - hw, 0, c.z + t), v3(c.x - hw, 0, c.z - t), v3(c.x - hw, H, c.z - t), v3(c.x - hw, H, c.z + t), tw, 2.25f, 1.8f, 1);
            geo_quad(v3(c.x + hw, 0, c.z - t), v3(c.x + hw, 0, c.z + t), v3(c.x + hw, H, c.z + t), v3(c.x + hw, H, c.z - t), tw, 2.25f, 1.8f, 1);
        }
    }
    room_props(r);
    R->list = geo_end();
}

/* jambs, threshold and lintel underside inside the wall thickness */
static GLuint build_door_frames(void) {
    int d;
    V3 none[1] = {{0, 0, 0}};
    geo_set_lights(none, 0, 0.55f, 1, 1, 1);
    geo_begin();
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        float hw = D->width / 2, t = WALL_T;
        V3 c = D->pos;
        float y0 = D->type == E_WINDOW ? D->sill : 0.0f;
        if (D->type == E_HALL) continue;
        if (D->vertical) {
            geo_quad(v3(c.x - t, y0 + 0.005f, c.z + hw), v3(c.x + t, y0 + 0.005f, c.z + hw), v3(c.x + t, y0 + 0.005f, c.z - hw), v3(c.x - t, y0 + 0.005f, c.z - hw), T_steel, 1, 1, 1);
            geo_quad(v3(c.x - t, D->height, c.z - hw), v3(c.x + t, D->height, c.z - hw), v3(c.x + t, D->height, c.z + hw), v3(c.x - t, D->height, c.z + hw), T_steel, 1, 1, 1);
            geo_quad(v3(c.x - t, y0, c.z - hw), v3(c.x + t, y0, c.z - hw), v3(c.x + t, D->height, c.z - hw), v3(c.x - t, D->height, c.z - hw), T_steel, 1, 1, 1);
            geo_quad(v3(c.x + t, y0, c.z + hw), v3(c.x - t, y0, c.z + hw), v3(c.x - t, D->height, c.z + hw), v3(c.x + t, D->height, c.z + hw), T_steel, 1, 1, 1);
        } else {
            geo_quad(v3(c.x - hw, y0 + 0.005f, c.z + t), v3(c.x + hw, y0 + 0.005f, c.z + t), v3(c.x + hw, y0 + 0.005f, c.z - t), v3(c.x - hw, y0 + 0.005f, c.z - t), T_steel, 1, 1, 1);
            geo_quad(v3(c.x - hw, D->height, c.z - t), v3(c.x + hw, D->height, c.z - t), v3(c.x + hw, D->height, c.z + t), v3(c.x - hw, D->height, c.z + t), T_steel, 1, 1, 1);
            geo_quad(v3(c.x - hw, y0, c.z + t), v3(c.x - hw, y0, c.z - t), v3(c.x - hw, D->height, c.z - t), v3(c.x - hw, D->height, c.z + t), T_steel, 1, 1, 1);
            geo_quad(v3(c.x + hw, y0, c.z - t), v3(c.x + hw, y0, c.z + t), v3(c.x + hw, D->height, c.z + t), v3(c.x + hw, D->height, c.z - t), T_steel, 1, 1, 1);
        }
    }
    return geo_end();
}
static GLuint frames_list;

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
    frames_list = build_door_frames();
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

/* ---------------- drawing ---------------- */
void world_draw(V3 eye, float yaw) {
    int i;
    V3 fwd = v3(sinf(yaw), 0, -cosf(yaw));
    glColor3f(1, 1, 1);
    for (i = 0; i < nrooms; i++) {
        Room *R = &rooms[i];
        float cx = clampf(eye.x, R->x0, R->x1), cz = clampf(eye.z, R->z0, R->z1);
        float dx = cx - eye.x, dz = cz - eye.z, d = sqrtf(dx*dx + dz*dz);
        if (d > 34) continue;
        if (d > 2) {   /* behind the camera? test the four corners */
            int k, front = 0;
            for (k = 0; k < 4; k++) {
                V3 c = v3(k & 1 ? R->x1 : R->x0, 0, k & 2 ? R->z1 : R->z0);
                if (vdot(vsub(c, eye), fwd) > -2) front = 1;
            }
            if (!front) continue;
        }
        glCallList(R->list);
    }
    glCallList(frames_list);
}

static void slab(V3 lo, V3 hi, GLuint t) {
    /* immediate mode box with normals, used for moving doors */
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

void door_draw_all(V3 eye) {
    int d, side;
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        if (D->type == E_HALL || D->type == E_WINDOW) continue;
        if (fabsf(D->pos.x - eye.x) > 34 || fabsf(D->pos.z - eye.z) > 34) continue;
        float hw = D->width / 2, ov = 0.12f, off = D->open * (hw + 0.02f), th = 0.09f, k, top;
        V3 c = D->pos;
        GLuint t = D->heavy ? T_heavydoor : T_door;
        float lit = 0.6f;
        if (fabsf(c.x - rooms[0].x0) > 1e6f) continue;
        glColor3f(lit, lit, lit);
        if (!D->broken) {
            top = D->height + 0.1f;   /* runs up into the wall above the opening */
            if (D->vertical) {
                slab(v3(c.x - th, 0, c.z - hw - ov - off), v3(c.x + th, top, c.z + 0.01f - off), t);
                slab(v3(c.x - th + 0.005f, 0, c.z - 0.01f + off), v3(c.x + th - 0.005f, top, c.z + hw + ov + off), t);
            } else {
                slab(v3(c.x - hw - ov - off, 0, c.z - th), v3(c.x + 0.01f - off, top, c.z + th), t);
                slab(v3(c.x - 0.01f + off, 0, c.z - th + 0.005f), v3(c.x + hw + ov + off, top, c.z + th - 0.005f), t);
            }
        }
        /* button / keycard reader on both sides, right of the door */
        for (side = -1; side <= 1; side += 2) {
            GLuint lamp;
            V3 p;
            int usable = door_usable(d, side < 0 ? (D->vertical ? (c.x > rooms[D->a].x1 ? D->b : D->a) : D->a) : -1, g_card, 0);
            k = side * (WALL_T + 0.04f);
            lamp = D->lock079 > 0 ? T_blue : (D->type == E_OPEN || D->type == E_DROP) ? T_green : usable ? T_green : T_red;
            if ((D->type == E_LOCK || D->type == E_EXIT) && !(g_flags & F_POWER)) lamp = T_dark;
            if (D->type == E_LOCK && !(g_flags & F_UNLOCKED)) lamp = T_red;
            if (D->vertical) p = v3(c.x + k, 1.25f, c.z + hw + 0.45f);
            else p = v3(c.x - hw - 0.45f, 1.25f, c.z + k);
            glColor3f(0.7f, 0.7f, 0.7f);
            if (D->vertical) slab(v3(p.x - 0.05f, p.y - 0.15f, p.z - 0.1f), v3(p.x + 0.05f, p.y + 0.15f, p.z + 0.1f), T_dark);
            else slab(v3(p.x - 0.1f, p.y - 0.15f, p.z - 0.05f), v3(p.x + 0.1f, p.y + 0.15f, p.z + 0.05f), T_dark);
            glColor3f(2.5f, 2.5f, 2.5f);
            if (D->vertical) slab(v3(p.x - 0.06f, p.y + 0.06f, p.z - 0.04f), v3(p.x + 0.06f, p.y + 0.11f, p.z + 0.04f), lamp);
            else slab(v3(p.x - 0.04f, p.y + 0.06f, p.z - 0.06f), v3(p.x + 0.04f, p.y + 0.11f, p.z + 0.06f), lamp);
        }
    }
}

/* glass in the observation windows, drawn last so what is behind it shows through */
void window_draw_all(V3 eye) {
    int d;
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glColor4f(0.55f, 0.7f, 0.75f, 0.18f);
    glBegin(GL_QUADS);
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        float hw = D->width / 2, y0 = D->sill, y1 = D->height;
        V3 c = D->pos;
        if (D->type != E_WINDOW || fabsf(c.x - eye.x) > 34 || fabsf(c.z - eye.z) > 34) continue;
        if (D->vertical) { glVertex3f(c.x, y0, c.z - hw); glVertex3f(c.x, y0, c.z + hw); glVertex3f(c.x, y1, c.z + hw); glVertex3f(c.x, y1, c.z - hw); }
        else { glVertex3f(c.x - hw, y0, c.z); glVertex3f(c.x + hw, y0, c.z); glVertex3f(c.x + hw, y1, c.z); glVertex3f(c.x - hw, y1, c.z); }
    }
    glEnd();
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
}
