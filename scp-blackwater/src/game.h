/* Blackwater: Site 09 - shared declarations.
   Targets Windows XP (Win32 + OpenGL 1.1 + waveOut). */
#ifndef GAME_H
#define GAME_H
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#include <GL/glu.h>

#define PI 3.14159265f
#define DEG (180.0f/PI)

typedef struct { float x, y, z; } V3;
static inline V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 vadd(V3 a, V3 b) { return v3(a.x+b.x, a.y+b.y, a.z+b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x-b.x, a.y-b.y, a.z-b.z); }
static inline V3 vmul(V3 a, float s) { return v3(a.x*s, a.y*s, a.z*s); }
static inline float vdot(V3 a, V3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static inline float vlen(V3 a) { return sqrtf(vdot(a, a)); }
static inline V3 vnorm(V3 a) { float l = vlen(a); return l > 1e-6f ? vmul(a, 1.0f/l) : a; }
static inline V3 vcross(V3 a, V3 b) { return v3(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x); }
static inline float dist2d(V3 a, V3 b) { float dx = a.x-b.x, dz = a.z-b.z; return sqrtf(dx*dx+dz*dz); }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float frand(void) { return (float)rand() / (float)RAND_MAX; }
static inline float angdiff(float a, float b) { float d = fmodf(a - b + PI*3, PI*2) - PI; return d; }

/* ---------------- platform (main_win32.c) ---------------- */
extern int   g_win_w, g_win_h;
extern int   g_keys[256], g_keys_hit[256];
extern int   g_mouse_dx, g_mouse_dy, g_mouse_l, g_mouse_l_hit, g_mouse_r;
extern int   g_mouse_captured;
extern int   g_quit;
extern int   g_lowdetail;   /* -low: smaller window, no grain or mood vignette */
extern char  g_datadir[260];
void  plat_set_mouse_capture(int on);
void  plat_toggle_fullscreen(void);
void *plat_read_file(const char *path, int *size);
void  plat_lock_audio(int lock);

/* ---------------- audio (audio.c) ---------------- */
typedef struct { short *data; int len; void *stream; } Sound;   /* stream: music, decoded as it plays */
#define MAX_SOUNDS 256
int   snd_load(const char *name);            /* name without extension, returns id or 0 */
int   snd_find(const char *name);
int   snd_play(int id, float vol, float pan, int loop);      /* 2D, returns voice handle */
int   snd_play_at(int id, V3 pos, float vol, float range, int loop);
void  snd_set_pos(int voice, V3 pos);
void  snd_set_vol(int voice, float vol);
void  snd_stop(int voice);
int   snd_playing(int voice);
void  snd_stop_all(void);
void  snd_freeze(int on, int keep);
void  snd_listener(V3 pos, float yaw);
void  snd_update(void);
void  snd_mix(short *out, int frames);       /* stereo 22050 */
extern float snd_master;

/* ---------------- render (render.c) ---------------- */
typedef struct {
    int nverts, nidx, nsub, nclips;
    float *uv; unsigned short *idx;
    struct { GLuint tex; int start, count; float col[4]; int alpha; } sub[8];
    struct { char name[16]; int nframes, loop; float fps; short *frames; } clip[8];
    float *pos, *nrm;   /* scratch */
} Model;
GLuint tex_load(const char *name, int mipmap);
Model *model_load(const char *name);
int    model_clip(Model *m, const char *name);
float  model_clip_len(Model *m, int clip);
void   model_draw(Model *m, int clip, float t, float bright);
void   draw_text(float x, float y, float scale, const char *s, float r, float g, float b, float a);
float  text_width(const char *s, float scale);
void   draw_rect(float x, float y, float w, float h, float r, float g, float b, float a);
void   begin_2d(void);
void   end_2d(void);
extern GLuint tex_white;
extern float g_model_tint[3];

#define WALL_H 3.6f
/* geometry builder used for rooms and props (display lists) */
typedef struct { V3 p; float r, g, b, hx, hz; } GeoLamp;   /* colour includes power; hx/hz: fitting half size */
typedef float (*GeoOcclusion)(V3 p, V3 n);                  /* 0 fully occluded .. 1 open */
enum { GEO_PX = 1, GEO_NX = 2, GEO_PY = 4, GEO_NY = 8, GEO_PZ = 16, GEO_NZ = 32 };
void geo_lighting(const GeoLamp *lamps, int n, float amb_r, float amb_g, float amb_b, GeoOcclusion occ);
void geo_begin(void);
void geo_tint(float r, float g, float b);   /* multiplies the light of the following lit geometry */
void geo_uv_offset(float u, float v);       /* for the next geo_quad only */
void geo_poly(const V3 *p4, const float *uv8, GLuint tex, float bright);
void geo_emit(const V3 *p4, GLuint tex, float r, float g, float b);
void geo_quad(V3 a, V3 b, V3 c, V3 d, GLuint tex, float tu, float tv, float bright);
void geo_box(V3 lo, V3 hi, GLuint tex, float tscale, float bright);
void geo_box_faces(V3 lo, V3 hi, GLuint tex, float tscale, float bright, int skip);
void geo_shadow(float x0, float z0, float x1, float z1, float y, float spread, float alpha, int core);
GLuint geo_end(void);           /* returns display list */
GLuint geo_end_shadows(void);   /* display list of the contact shadows, or 0 */
int geo_last_tris(void);

/* ---------------- world (world.c) ---------------- */
#define CELL 4.5f
#define WALL_T 0.25f
typedef struct { const char *id, *name; int x, y, w, h, token; } MapRoom;
typedef struct { int a, b, type, vertical; float px, py; int level; } MapEdge;
/* E_KEY: keycard >= level. E_LOCK: Checkpoint B (lockdown lifted, main power, keycard).
   E_EXIT: gates (main power, keycard). E_HALL: open corridor joint. E_WINDOW: glass. */
enum { E_OPEN, E_KEY, E_LOCK, E_SEAL, E_EXIT, E_DROP, E_HALL, E_WINDOW };
enum { F_POWER = 4, F_UNLOCKED = 8 };   /* main power on; Heavy Containment lockdown lifted */

typedef struct { float x0, z0, x1, z1; int glass; } Box2;
typedef struct {
    int a, b, type, vertical;
    V3 pos;               /* centre of doorway on floor */
    float width, height;
    float open, target;   /* 0 closed 1 open */
    float lock079;        /* seconds locked by SCP-079 */
    int broken;           /* SCP-096 tore it open */
    float autoclose;
    int heavy;
    int level;            /* keycard level for E_KEY / E_LOCK / E_EXIT */
    int script_lock;      /* held shut by the story */
    float sill;           /* windows: bottom of the glass */
} Door;
typedef struct {
    float x0, z0, x1, z1;      /* interior bounds */
    char sector;
    GLuint list, shadows;
    int tris;                  /* triangles in list + shadows */
    int visited;
    int ndoors, doors[12];
    V3 lights[16]; int nlights;
    int corridor;              /* hallway tile: no props, drawn thin on the map */
} Room;

extern Room  rooms[];
extern Door  doors[];
extern int   nrooms, ndoors;
extern Box2  walls[];
extern int   nwalls;
extern int   g_flags;
extern int   g_card;              /* the player's keycard level, for reader lamps */
extern int   map_start_room, map_exit_rooms[2];
extern const MapRoom *map_room_def(int i);
extern int map_grid_w, map_grid_h;
void  world_build(void);
int   room_at(V3 p);
int   door_usable(int d, int from_room, int card, int is_player);
const char *door_reason(int d, int card);
int   collide_move(V3 *p, float radius, int ignore_doors);
int   line_clear(V3 a, V3 b);        /* 2D line of sight through walls & closed doors */
int   find_path_next(int from, int to, int card, int npc_kind, V3 *waypoint, int *door_out);
int   room_reachable(int from, int to, int card);
int   door_side_room(int d, float side);             /* the room on the negative / positive side of a door */
int   door_exit_ok(int d, int from, int came_from);  /* a shut door with an exit button on this side */
void  reach_flood(int from, int card, int came_from); /* where the player can get to with this card */
int   reach_has(int room);
void  world_draw(V3 eye, float yaw);
int   room_visible(int r);
void  doors_update(float dt);
void  door_draw_all(V3 eye);
void  window_draw_all(V3 eye);
void  sign_draw_all(V3 eye, float r, float g, float b);   /* door sign lettering, lit by the ambient colour */
int   room_by_id(const char *id);
V3    room_center(int r);
V3    room_random_point(int r, float margin);

/* ---------------- game (game.c) ---------------- */
void game_init(void);
void game_frame(float dt);
void game_focus_lost(void);          /* another window took over: pause */
extern const char *g_test_script;
#endif
