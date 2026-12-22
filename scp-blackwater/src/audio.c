/* Software mixer: mono 22050 Hz sounds, 32 voices, stereo output.
   Positional voices get distance attenuation and panning each frame. */
#include "game.h"
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "../third_party/stb_vorbis.c"

static Sound sounds[MAX_SOUNDS];
static char  snames[MAX_SOUNDS][32];
static int   nsounds = 1;     /* id 0 = none */
float snd_master = 0.9f;

#define VOICES 32
typedef struct {
    int snd, pos, loop, active, positional, serial;
    float vol, pan, base, range, lv, rv;
    V3 at;
} Voice;
static Voice voices[VOICES];
static int serial_counter = 1;
static V3 lis_pos; static float lis_yaw;

int snd_find(const char *name) {
    int i;
    for (i = 1; i < nsounds; i++) if (strcmp(snames[i], name) == 0) return i;
    return 0;
}

int snd_load(const char *name) {
    char path[128];
    int size, ch, rate, n;
    short *out;
    void *buf;
    int id = snd_find(name);
    if (id) return id;
    if (nsounds >= MAX_SOUNDS) return 0;
    sprintf(path, "sfx/%s.ogg", name);
    buf = plat_read_file(path, &size);
    if (!buf) return 0;
    if (!strncmp(name, "m_", 2) || !strcmp(name, "femur") || !strcmp(name, "pd_voices")) {   /* music stays compressed: quicker to load and far less memory */
        stb_vorbis *v = stb_vorbis_open_memory((unsigned char *)buf, size, NULL, NULL);
        if (!v) { free(buf); return 0; }
        sounds[nsounds].stream = v; sounds[nsounds].data = NULL; sounds[nsounds].len = 0;
        strncpy(snames[nsounds], name, 31);
        return nsounds++;   /* buf stays: the decoder reads from it */
    }
    n = stb_vorbis_decode_memory((unsigned char *)buf, size, &ch, &rate, &out);
    free(buf);
    if (n <= 0) return 0;
    if (ch > 1) {   /* downmix */
        int i; for (i = 0; i < n; i++) out[i] = (short)((out[i*ch] + out[i*ch+1]) / 2);
    }
    sounds[nsounds].data = out; sounds[nsounds].len = n;
    strncpy(snames[nsounds], name, 31);
    return nsounds++;
}

static int alloc_voice(void) {
    int i, best = 0; float bv = 1e9f;
    for (i = 0; i < VOICES; i++) if (!voices[i].active) return i;
    for (i = 0; i < VOICES; i++) if (!voices[i].loop && voices[i].vol < bv) { bv = voices[i].vol; best = i; }
    return best;
}

static void spatial(Voice *v) {
    if (v->positional) {
        float d = vlen(vsub(v->at, lis_pos));
        float a = clampf(1.0f - d / v->range, 0, 1);
        float ang, s;
        V3 dir;
        a = a * a;
        dir = vsub(v->at, lis_pos);
        ang = atan2f(dir.x, -dir.z) - lis_yaw;
        s = sinf(ang);
        v->vol = v->base * a;
        v->pan = d < 0.5f ? 0 : s * 0.8f;
    }
    v->lv = v->vol * (v->pan > 0 ? 1 - v->pan : 1);
    v->rv = v->vol * (v->pan < 0 ? 1 + v->pan : 1);
}

static int start(int id, float vol, float pan, int loop, int positional, V3 at, float range) {
    int i;
    Voice *v;
    if (id <= 0 || id >= nsounds) return -1;
    plat_lock_audio(1);
    if (sounds[id].stream) {   /* one decoder, so one voice at a time */
        for (i = 0; i < VOICES; i++) if (voices[i].active && voices[i].snd == id) voices[i].active = 0;
        stb_vorbis_seek_start((stb_vorbis *)sounds[id].stream);
    }
    i = alloc_voice(); v = &voices[i];
    memset(v, 0, sizeof *v);
    v->snd = id; v->loop = loop; v->active = 1; v->base = vol; v->vol = vol; v->pan = pan;
    v->positional = positional; v->at = at; v->range = range > 0 ? range : 20;
    v->serial = serial_counter++ & 0xffff;
    spatial(v);
    plat_lock_audio(0);
    return i | (v->serial << 8);
}
int snd_play(int id, float vol, float pan, int loop) { return start(id, vol, pan, loop, 0, v3(0,0,0), 0); }
int snd_play_at(int id, V3 pos, float vol, float range, int loop) { return start(id, vol, 0, loop, 1, pos, range); }

static Voice *get(int h) {
    Voice *v;
    if (h < 0) return NULL;
    v = &voices[h & 0xff];
    if (!v->active || v->serial != ((h >> 8) & 0xffff)) return NULL;
    return v;
}
void snd_set_pos(int h, V3 p) { Voice *v = get(h); if (v) v->at = p; }
void snd_set_vol(int h, float vol) { Voice *v = get(h); if (v) { v->base = vol; if (!v->positional) v->vol = vol; } }
void snd_stop(int h) { Voice *v; plat_lock_audio(1); v = get(h); if (v) v->active = 0; plat_lock_audio(0); }
int  snd_playing(int h) { return get(h) != NULL; }
void snd_stop_all(void) { int i; plat_lock_audio(1); for (i = 0; i < VOICES; i++) voices[i].active = 0; plat_lock_audio(0); }
void snd_listener(V3 pos, float yaw) { lis_pos = pos; lis_yaw = yaw; }

void snd_update(void) {
    int i;
    plat_lock_audio(1);
    for (i = 0; i < VOICES; i++) if (voices[i].active) spatial(&voices[i]);
    plat_lock_audio(0);
}

int snd_debug_active(char *buf) {
    int k, n = 0; buf[0] = 0;
    for (k = 0; k < VOICES; k++) if (voices[k].active) { n++; sprintf(buf + strlen(buf), "[%s v%.2f p%d/%d] ", snames[voices[k].snd], voices[k].vol, voices[k].pos, sounds[voices[k].snd].len); if (strlen(buf) > 900) break; }
    return n;
}
static int frozen, frozen_keep = -1;   /* while paused: only the kept voice (if any) goes on, the rest wait where they are */
void snd_freeze(int on, int keep) { frozen = on; frozen_keep = keep; }
void snd_mix(short *out, int frames) {
    static int acc[4096 * 2];
    int i, k;
    memset(acc, 0, frames * 2 * sizeof(int));
    for (k = 0; k < VOICES; k++) {
        Voice *v = &voices[k];
        Sound *s;
        int lv, rv;
        if (!v->active || (frozen && (frozen_keep < 0 || k != (frozen_keep & 0xff)))) continue;
        s = &sounds[v->snd];
        lv = (int)(v->lv * snd_master * 256); rv = (int)(v->rv * snd_master * 256);
        if (s->stream) {
            static short tmp[4096];
            int got = 0, tries = 0;
            while (got < frames) {
                int n = stb_vorbis_get_samples_short_interleaved((stb_vorbis *)s->stream, 1, tmp + got, frames - got);
                if (n > 0) { got += n; tries = 0; continue; }
                if (!v->loop || tries++) { v->active = 0; break; }
                stb_vorbis_seek_start((stb_vorbis *)s->stream);
            }
            for (i = 0; i < got; i++) { acc[i*2] += (tmp[i] * lv) >> 8; acc[i*2+1] += (tmp[i] * rv) >> 8; }
            continue;
        }
        for (i = 0; i < frames; i++) {
            int smp;
            if (v->pos >= s->len) {
                if (v->loop) v->pos = 0; else { v->active = 0; break; }
            }
            smp = s->data[v->pos++];
            acc[i*2] += (smp * lv) >> 8;
            acc[i*2+1] += (smp * rv) >> 8;
        }
    }
    for (i = 0; i < frames * 2; i++) {
        int s = acc[i];
        out[i] = (short)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
    }
}
