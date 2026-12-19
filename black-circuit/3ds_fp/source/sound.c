/*
 * Black Circuit 3D (3DS) - plays the front end's sound queue with ndsp.
 *
 * ndsp needs the DSP firmware, sdmc:/3ds/dspfirm.cdc, which homebrew users dump
 * once with the DSP1 tool. Without it the game runs silent.
 */
#include <3ds.h>
#include <string.h>
#include "sound.h"

#define CHANNELS 16

static int16_t *pcm[BC_SFX_COUNT];
static ndspWaveBuf wave[CHANNELS];
static int ready, next;

int sound_init(void) {
    int i;
    if (R_FAILED(ndspInit())) return 0;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspSetOutputCount(1);
    for (i = 0; i < BC_SFX_COUNT; i++) {
        size_t size = (size_t)BC_SFX[i].frames * sizeof(int16_t);
        if (!size) continue;
        pcm[i] = linearAlloc(size);
        if (!pcm[i]) continue; /* that one stays silent */
        memcpy(pcm[i], BC_SFX[i].pcm, size);
        DSP_FlushDataCache(pcm[i], size);
    }
    for (i = 0; i < CHANNELS; i++) {
        ndspChnReset(i);
        ndspChnSetInterp(i, NDSP_INTERP_LINEAR);
        ndspChnSetRate(i, BC_SFX_RATE);
        ndspChnSetFormat(i, NDSP_FORMAT_MONO_PCM16);
        memset(&wave[i], 0, sizeof wave[i]);
        wave[i].status = NDSP_WBUF_DONE;
    }
    ready = 1;
    return 1;
}

/* A free channel, or else the one started longest ago (round robin). */
static int channel(void) {
    int i;
    for (i = 0; i < CHANNELS; i++) {
        int ch = (next + i) % CHANNELS;
        if (wave[ch].status == NDSP_WBUF_DONE || wave[ch].status == NDSP_WBUF_FREE) {
            next = (ch + 1) % CHANNELS;
            return ch;
        }
    }
    i = next;
    next = (next + 1) % CHANNELS;
    ndspChnWaveBufClear(i);
    return i;
}

void sound_play(const bc_sfx_play *queue, int count) {
    int i;
    if (!ready) return;
    for (i = 0; i < count; i++) {
        const bc_sfx_play *p = &queue[i];
        float mix[12];
        int ch;
        if (p->id >= BC_SFX_COUNT || !pcm[p->id]) continue;
        ch = channel();
        memset(mix, 0, sizeof mix);
        mix[0] = p->volume * (p->pan > 0 ? 1 - p->pan : 1); /* front left */
        mix[1] = p->volume * (p->pan < 0 ? 1 + p->pan : 1); /* front right */
        ndspChnSetMix(ch, mix);
        memset(&wave[ch], 0, sizeof wave[ch]);
        wave[ch].data_vaddr = pcm[p->id];
        wave[ch].nsamples = (u32)BC_SFX[p->id].frames;
        ndspChnWaveBufAdd(ch, &wave[ch]);
    }
}

void sound_exit(void) {
    int i;
    if (!ready) return;
    for (i = 0; i < CHANNELS; i++) ndspChnReset(i);
    ndspExit();
    for (i = 0; i < BC_SFX_COUNT; i++)
        if (pcm[i]) linearFree(pcm[i]);
    ready = 0;
}
