/*
 * Black Circuit 3D - first-person front end shared by the 3DS build and the PC
 * preview: the simulation clock, walking, doors, the top-screen overlay, the
 * bottom-screen look pad and status strip, and the pause map.
 *
 * Steps 3 and 4 of docs/3DS_FIRST_PERSON_PLAN.md: the whole site to walk, the
 * simulation's people and loose SCPs walking it (bc_life), and the guard's
 * P90: R fires, L aims, Y reloads, X radios for backup (or the MTF on a loose
 * SCP). Milestone 1 adds the sound queue, fights in view, bodies that stay,
 * the 3D gun (bc_gun) and the MTF hunt.
 */
#ifndef BC_FP_H
#define BC_FP_H

#include "../bc_app.h"
#include "bc_life.h"
#include "bc_gun.h"
#include "bc_sfx.h"

enum { BC_FP_TITLE = 0, BC_FP_PLAY, BC_FP_MAP };

typedef struct {
    float moveX, moveY;   /* -1..1: strafe right, walk forward (Circle Pad, WASD) */
    float lookX, lookY;   /* extra turn this frame in radians (mouse on PC); the stylus is read from touch */
    unsigned down, held;  /* BC_KEY_* */
    int touchDown, touching, tx, ty; /* bottom screen, 320 x 240 */
} bc_fp_input;

#define BC_FP_LOOK_TOP 22   /* bottom screen: status strip above, look pad below */
#define BC_FP_LOOK_BOTTOM 206

typedef struct {
    int mode;
    bc_state sim;
    bc_site site;
    bc_walker walker;
    int tickMs, clockMs;
    int door;              /* door in reach, or -1 */
    int bannerRoom, bannerMs;
    char message[64];
    int messageMs;
    int lastTx, lastTy, dragging;
    int stats, fps, frames, fpsMs, drawn;
    int mapPick;           /* room tapped on the pause map, or -1 */
    float stepCycle;
    /* the living site */
    bc_life life;
    uint8_t seen[BC_ROOMS]; /* rooms in sight at the last view */
    float tanHalfX;        /* last view's */
    uint32_t seed, rng;
    bc_vertex *pool;
    int poolSize;
    /* the guard */
    float hp;              /* 0-100 */
    int dead;              /* 1: died (or the site was lost); A starts a new shift */
    int deadMs;
    char cause[96];
    float hurt, safeFor;   /* red flash; seconds since the last hit */
    int mag, reserve;      /* P90: 50-round magazine */
    float fireCd, reloadLeft, recoil, flash, hitMark, zoom;
    int aiming, kills;
    float blink, eyesShut; /* SCP-173: the blink meter (1 full) and the time the eyes are shut */
    int threat173;
    float radioCd;
    /* pacing: the site's own odds are tuned for a director's day, so the first-person game adds incidents */
    float incidentIn;      /* seconds to the next one */
    int incidents, lastEvent;
    /* sound: what to start this frame (the platform plays it), and pacing for repeats */
    bc_sfx_play sounds[BC_SFX_QUEUE];
    int soundCount;
    float stepDist, ambientIn, stoneCd, hurtCd, voiceCd[BC_SCPS];
    uint8_t doorWas[BC_WALK_DOORS];
    uint8_t scpWas[BC_SCPS];  /* state last frame: news of a recontainment */
    int huntScp;           /* SCP the player called the MTF on, or -1 */
    int mtfSpotted;        /* the MTF called out SCP-173 on this hunt */
    int recallTriesWas;    /* SCP-106 Recall Protocol broadcasts heard so far (each plays the lure on the PA) */
    int alertWas;          /* the site's alert level at the last frame (BC_ALERT_*) */
} bc_fp;

void bc_fp_init(bc_fp *g, bc_vertex *pool, int poolSize, uint32_t seed);
void bc_fp_update(bc_fp *g, const bc_fp_input *in, int elapsedMs);
/* Draw list and camera for the top screen (aspect: width / height). Draw with bc_fp_tan_half_y(). */
int bc_fp_view(bc_fp *g, bc_draw *out, int max, bc_camera *cam, float aspect);
float bc_fp_tan_half_y(const bc_fp *g); /* narrower while aiming down the sights */
/* Top overlay (400 x 240, 0 = transparent) and the bottom screen (320 x 240). */
void bc_fp_draw_overlay(bc_fp *g, bc_canvas *top);
void bc_fp_draw_bottom(bc_fp *g, bc_canvas *bottom);

#define BC_FP_TAN_HALF_Y 0.5774f /* 60 degree vertical field of view */
#define BC_FP_MAX_BODIES 8        /* people drawn at once, nearest first (about 300 triangles each) */
#define BC_FP_MAX_DRAWS 160       /* room tiles, doors and up to ten five-part bodies */
#define BC_FP_POOL 72000          /* site vertices: the whole facility needs about 57,000 */
#define BC_FP_OPENING 45.f       /* seconds into a shift before the first incident (plus up to 20) */
#define BC_FP_INCIDENT_GAP 120.f /* seconds between incidents while things are quiet (plus up to 90) */
#define BC_FP_MAG 50
#define BC_FP_RESERVE 200

#endif
