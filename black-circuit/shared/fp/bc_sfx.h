/*
 * Black Circuit 3D - sound effects. The front end (bc_fp.c) queues what to
 * play each frame (bc_fp.sounds); each platform plays the queue: ndsp on the
 * 3DS, Web Audio in the PC preview.
 *
 * The sounds are from SCP - Containment Breach (CC BY-SA 3.0), converted by
 * tools/import_sounds.py to 16 kHz mono 16-bit PCM
 * (shared/fp/generated/bc_sfx_data.c). Keep this list in step with that tool.
 */
#ifndef BC_SFX_H
#define BC_SFX_H

#include <stdint.h>

#define BC_SFX_RATE 16000

enum {
    BC_SFX_GUN = 0, BC_SFX_GUN_FAR, BC_SFX_HIT, BC_SFX_MISS, BC_SFX_EMPTY, BC_SFX_MAG_OUT, BC_SFX_MAG_IN,
    BC_SFX_STEP1, BC_SFX_STEP2, BC_SFX_STEP3, BC_SFX_STEP4,
    BC_SFX_DOOR_OPEN, BC_SFX_DOOR_CLOSE, BC_SFX_DOOR_LOCKED,
    BC_SFX_STONE, BC_SFX_SNAP, BC_SFX_HURT1, BC_SFX_HURT2, BC_SFX_HURT3, BC_SFX_FALL,
    BC_SFX_ALARM, BC_SFX_RADIO, BC_SFX_MTF_SPOTTED, BC_SFX_MTF_CONTAINED, BC_SFX_MTF_SEARCHING,
    BC_SFX_S049, BC_SFX_S939, BC_SFX_S939_ATTACK, BC_SFX_S106, BC_SFX_SLASH,
    BC_SFX_AMB1, BC_SFX_AMB2, BC_SFX_AMB3, BC_SFX_AMB4, BC_SFX_AMB5, BC_SFX_AMB6,
    BC_SFX_RECALL, BC_SFX_MAGNET, /* SCP-106 Recall Protocol: the lure on the PA, the chamber sealing */
    BC_SFX_PA, BC_SFX_SIREN,      /* alert levels: the PA chime; the siren for red */
    BC_SFX_COUNT
};

typedef struct {
    const int16_t *pcm;
    int frames;
} bc_sound;
extern const bc_sound BC_SFX[BC_SFX_COUNT];

/* One sound to start this frame. */
typedef struct {
    uint8_t id;
    float volume;  /* 0-1 */
    float pan;     /* -1 left .. 1 right */
} bc_sfx_play;

#define BC_SFX_QUEUE 16

#endif
