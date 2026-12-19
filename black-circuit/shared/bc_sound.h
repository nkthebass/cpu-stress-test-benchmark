/* Sound cues, synthesized to 16-bit mono PCM. Matches cue() in the HTML build. */
#ifndef BC_SOUND_H
#define BC_SOUND_H

#include <stdint.h>

/* Longest cue in samples at the given rate. */
#define BC_SOUND_MAX_SECONDS 1.0f

/* Writes cue (BC_CUE_*) at rate Hz into out (at most max samples). Returns the sample count. */
int bc_sound_render(int cue, int16_t *out, int max, int rate);

#endif
