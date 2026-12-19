/* Black Circuit 3D (3DS) - sound through ndsp. See sound.c. */
#ifndef BC_3DS_SOUND_H
#define BC_3DS_SOUND_H

#include "../../shared/fp/bc_sfx.h"

int sound_init(void);   /* 0: no DSP firmware (sdmc:/3ds/dspfirm.cdc), the game runs silent */
void sound_play(const bc_sfx_play *queue, int count);
void sound_exit(void);

#endif
