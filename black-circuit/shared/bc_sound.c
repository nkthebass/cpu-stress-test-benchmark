#include <math.h>
#include <string.h>
#include "bc_sound.h"
#include "../core/bc_core.h"

enum { WAVE_SINE, WAVE_SQUARE, WAVE_SAW, WAVE_TRIANGLE };

/* One oscillator: exponential pitch and volume ramps, like the Web Audio cue. */
static void tone(int16_t *out, int max, int rate, int wave, float freq, float end, float at, float length, float volume) {
    int start = (int)(at * rate), count = (int)(length * rate), i;
    float phase = 0;
    for (i = 0; i < count && start + i < max; i++) {
        float t = (float)i / count;
        float f = freq * powf(end / freq, t);
        float g = volume * powf(.001f / volume, t);
        float v, mixed;
        phase += f / rate;
        phase -= floorf(phase);
        switch (wave) {
        case WAVE_SQUARE: v = phase < .5f ? 1.f : -1.f; break;
        case WAVE_SAW: v = phase * 2 - 1; break;
        case WAVE_TRIANGLE: v = phase < .5f ? phase * 4 - 1 : 3 - phase * 4; break;
        default: v = sinf(phase * 6.2831853f); break;
        }
        mixed = out[start + i] + v * g * 3.2f * 32767;
        out[start + i] = (int16_t)(mixed > 32767 ? 32767 : mixed < -32768 ? -32768 : mixed);
    }
}

int bc_sound_render(int cue, int16_t *out, int max, int rate) {
    int i, length = 0;
    float seconds = 0;
    switch (cue) {
    case BC_CUE_KNOCK: seconds = 2 * .42f + .1f; break;
    case BC_CUE_MIMIC: seconds = 4 * .07f + .07f; break;
    case BC_CUE_NONE: return 0;
    default: seconds = .19f; break;
    }
    length = (int)(seconds * rate);
    if (length > max) length = max;
    memset(out, 0, (size_t)length * sizeof *out);
    switch (cue) {
    case BC_CUE_KNOCK:
        for (i = 0; i < 3; i++) tone(out, length, rate, WAVE_SQUARE, 90, 60, i * .42f, .09f, .1f);
        break;
    case BC_CUE_MIMIC:
        for (i = 0; i < 5; i++) tone(out, length, rate, WAVE_SAW, 180.f + (i * 73) % 90, 140, i * .07f, .06f, .04f);
        break;
    case BC_CUE_CLICK: tone(out, length, rate, WAVE_SINE, 260, 260 * .65f, 0, .18f, .07f); break;
    case BC_CUE_TESLA: tone(out, length, rate, WAVE_SAW, 79, 79 * .65f, 0, .18f, .07f); break;
    case BC_CUE_ALARM: tone(out, length, rate, WAVE_TRIANGLE, 137, 137 * .65f, 0, .18f, .07f); break;
    case BC_CUE_SUCCESS: tone(out, length, rate, WAVE_SINE, 410, 410 * 1.5f, 0, .18f, .07f); break;
    default: break;
    }
    return length;
}
