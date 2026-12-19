/*
 * Black Circuit 3D - the living site: the simulation's people and loose SCPs
 * as posed models that walk the halls (step 3 of docs/3DS_FIRST_PERSON_PLAN.md).
 *
 * The simulation (core/) says which room everyone is in, one tick every few
 * seconds. Here each of them gets a body with a position in metres that walks
 * through the doorways to keep up, opens doors on the way, and stands at a spot
 * of its own once there. Hostiles that share a room with the player chase them
 * instead; the front end (bc_fp.c) decides who hurts whom.
 */
#ifndef BC_LIFE_H
#define BC_LIFE_H

#include "bc_walk.h"

typedef struct {
    uint8_t on;          /* has a body in the world */
    uint8_t model;       /* BC_MODEL_* */
    uint8_t chasing;     /* going for the player */
    int8_t at;           /* tile it stands in, or -1 */
    float x, z, yaw;
    float phase, speed;  /* walk cycle; metres a second this frame */
    float cd;            /* front end: attack cooldown, seconds */
    uint8_t hits;        /* front end: bullets taken since the last point of damage */
    /* front end: a firefight. The body stands its ground facing (aimX, aimZ) and fires in bursts. */
    uint8_t fighting, burst;
    float aimX, aimZ, gunCd, flash;
} bc_body;

/* The dead stay where they fell (the newest BC_LIFE_CORPSES of them). */
#define BC_LIFE_CORPSES 24
typedef struct {
    uint8_t on, model;
    float x, z, yaw;
} bc_corpse;

typedef struct {
    bc_body unit[BC_MAX_UNITS];
    bc_body scp[BC_SCPS];
    int frozen173;       /* set by the front end: SCP-173 is being looked at */
    float time;
    bc_corpse corpse[BC_LIFE_CORPSES];
    int nextCorpse;
    /* who fell during the last update (the front end plays the sound) */
    int fell;
    float fellX[8], fellZ[8];
} bc_life;

void bc_life_reset(bc_life *l);
/* Move every body toward where the simulation has it. seen: the rooms in sight (bc_site_view). */
void bc_life_update(bc_life *l, bc_site *site, const bc_state *s, const bc_walker *player, int playerAlive,
                    const uint8_t *seen, float dt);
/* Append the bodies in sight to a draw list (at most maxBodies, nearest first). Returns the new count. */
int bc_life_view(const bc_life *l, const bc_site *site, const bc_state *s, const bc_walker *w, const uint8_t *seen, float tanHalfX,
                 bc_draw *out, int n, int max, int maxBodies);
/* A muzzle flash placed by `place` (metres; it points along local +z). front: draw over everything (the player's gun). */
int bc_life_flash(bc_draw *out, int n, int max, const bc_mat34 *place, int front);
/* Is this body something the player may shoot (CI, instance, rioter; 049 and 939 while up)? */
int bc_life_hostile_unit(const bc_state *s, int unit);
int bc_life_scp_loose(const bc_state *s, int scp);   /* breached and has a body: 173, 049, 106, 939 */

#endif
