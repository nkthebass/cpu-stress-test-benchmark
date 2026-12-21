/* Rendering helpers for OpenGL 1.1: TGA textures, keyframed models,
   baked-light display lists and a bitmap font. */
#include "game.h"

GLuint tex_white;
float g_model_tint[3] = {1, 1, 1};

/* ---------------- textures ---------------- */
typedef struct { char name[40]; GLuint id; } TexEntry;
static TexEntry texcache[160];
static int ntex;

GLuint tex_load(const char *name, int mipmap) {
    char path[128];
    unsigned char *f, *p, *rgba;
    int size, w, h, bpp, i, topdown;
    GLuint id;
    for (i = 0; i < ntex; i++) if (strcmp(texcache[i].name, name) == 0) return texcache[i].id;
    f = NULL;
    if (!strncmp(name, "bc_", 3)) {   /* a higher-resolution version, if there is one */
        sprintf(path, "textures/hd_%s.tga", name + 3);
        f = (unsigned char *)plat_read_file(path, &size);
        if (f && mipmap) mipmap = 1;  /* smooth filtering for those */
    }
    if (!f) {
        sprintf(path, "textures/%s.tga", name);
        f = (unsigned char *)plat_read_file(path, &size);
    }
    if (!f) return tex_white;
    w = f[12] | (f[13] << 8); h = f[14] | (f[15] << 8); bpp = f[16] / 8; topdown = (f[17] & 0x20) != 0;
    p = f + 18 + f[0];
    rgba = (unsigned char *)malloc(w * h * 4);
    if (f[2] == 10) {   /* RLE */
        int n = 0;
        while (n < w * h) {
            int c = *p++, cnt = (c & 127) + 1, k;
            if (c & 128) { for (k = 0; k < cnt && n < w*h; k++, n++) { rgba[n*4]=p[2]; rgba[n*4+1]=p[1]; rgba[n*4+2]=p[0]; rgba[n*4+3]=bpp==4?p[3]:255; } p += bpp; }
            else for (k = 0; k < cnt && n < w*h; k++, n++, p += bpp) { rgba[n*4]=p[2]; rgba[n*4+1]=p[1]; rgba[n*4+2]=p[0]; rgba[n*4+3]=bpp==4?p[3]:255; }
        }
    } else {
        for (i = 0; i < w * h; i++, p += bpp) { rgba[i*4]=p[2]; rgba[i*4+1]=p[1]; rgba[i*4+2]=p[0]; rgba[i*4+3]=bpp==4?p[3]:255; }
    }
    if (topdown) {   /* flip to bottom-up */
        int y; unsigned char *row = (unsigned char *)malloc(w * 4);
        for (y = 0; y < h / 2; y++) {
            memcpy(row, rgba + y*w*4, w*4); memcpy(rgba + y*w*4, rgba + (h-1-y)*w*4, w*4); memcpy(rgba + (h-1-y)*w*4, row, w*4);
        }
        free(row);
    }
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (mipmap) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmap == 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mipmap == 2 ? GL_NEAREST : GL_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    free(rgba); free(f);
    if (ntex < 160) { strncpy(texcache[ntex].name, name, 39); texcache[ntex++].id = id; }
    return id;
}

/* ---------------- models ---------------- */
static int rd_i(unsigned char **p) { int v; memcpy(&v, *p, 4); *p += 4; return v; }
static float rd_f(unsigned char **p) { float v; memcpy(&v, *p, 4); *p += 4; return v; }

Model *model_load(const char *name) {
    char path[128];
    unsigned char *f, *p;
    int size, i;
    Model *m;
    sprintf(path, "models/%s.bwm", name);
    f = (unsigned char *)plat_read_file(path, &size);
    if (!f || memcmp(f, "BWM1", 4) != 0) return NULL;
    p = f + 4;
    m = (Model *)calloc(1, sizeof(Model));
    m->nverts = rd_i(&p); m->nidx = rd_i(&p); m->nsub = rd_i(&p); m->nclips = rd_i(&p); rd_i(&p);
    m->uv = (float *)malloc(m->nverts * 8); memcpy(m->uv, p, m->nverts * 8); p += m->nverts * 8;
    m->idx = (unsigned short *)malloc(m->nidx * 2); memcpy(m->idx, p, m->nidx * 2); p += m->nidx * 2;
    for (i = 0; i < m->nsub && i < 8; i++) {
        char tn[33];
        memcpy(tn, p, 32); tn[32] = 0; p += 32;
        m->sub[i].start = rd_i(&p); m->sub[i].count = rd_i(&p);
        m->sub[i].col[0] = rd_f(&p); m->sub[i].col[1] = rd_f(&p); m->sub[i].col[2] = rd_f(&p); m->sub[i].col[3] = rd_f(&p);
        m->sub[i].tex = tn[0] ? tex_load(tn, 1) : tex_white;
    }
    for (i = 0; i < m->nclips && i < 8; i++) {
        int bytes;
        memcpy(m->clip[i].name, p, 16); p += 16;
        m->clip[i].nframes = rd_i(&p); m->clip[i].loop = rd_i(&p); m->clip[i].fps = rd_f(&p);
        bytes = m->clip[i].nframes * m->nverts * 10;
        m->clip[i].frames = (short *)malloc(bytes); memcpy(m->clip[i].frames, p, bytes); p += bytes;
    }
    m->pos = (float *)malloc(m->nverts * 12);
    m->nrm = (float *)malloc(m->nverts * 12);
    free(f);
    return m;
}

int model_clip(Model *m, const char *name) {
    int i;
    for (i = 0; i < m->nclips; i++) if (strcmp(m->clip[i].name, name) == 0) return i;
    return 0;
}
float model_clip_len(Model *m, int c) { return m->clip[c].nframes / m->clip[c].fps; }

void model_draw(Model *m, int clip, float t, float bright) {
    int i, f0, f1, n;
    float fr, a, b;
    const short *A, *B;
    if (!m) return;
    if (clip >= m->nclips) clip = 0;
    n = m->clip[clip].nframes;
    fr = t * m->clip[clip].fps;
    if (m->clip[clip].loop) { fr = fmodf(fr, (float)n); if (fr < 0) fr += n; f0 = (int)fr; f1 = (f0 + 1) % n; }
    else { if (fr > n - 1) fr = (float)(n - 1); if (fr < 0) fr = 0; f0 = (int)fr; f1 = f0 + 1 < n ? f0 + 1 : f0; }
    b = fr - f0; a = 1 - b;
    A = m->clip[clip].frames + f0 * m->nverts * 5;
    B = m->clip[clip].frames + f1 * m->nverts * 5;
    for (i = 0; i < m->nverts; i++, A += 5, B += 5) {
        const signed char *na = (const signed char *)(A + 3), *nb = (const signed char *)(B + 3);
        m->pos[i*3]   = (A[0]*a + B[0]*b) * (1.0f/8000);
        m->pos[i*3+1] = (A[1]*a + B[1]*b) * (1.0f/8000);
        m->pos[i*3+2] = (A[2]*a + B[2]*b) * (1.0f/8000);
        m->nrm[i*3]   = (na[0]*a + nb[0]*b) * (1.0f/127);
        m->nrm[i*3+1] = (na[1]*a + nb[1]*b) * (1.0f/127);
        m->nrm[i*3+2] = (na[2]*a + nb[2]*b) * (1.0f/127);
    }
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_NORMAL_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, m->pos);
    glNormalPointer(GL_FLOAT, 0, m->nrm);
    glTexCoordPointer(2, GL_FLOAT, 0, m->uv);
    glEnable(GL_NORMALIZE);
    for (i = 0; i < m->nsub; i++) {
        glBindTexture(GL_TEXTURE_2D, m->sub[i].tex);
        glColor3f(m->sub[i].col[0] * bright * g_model_tint[0], m->sub[i].col[1] * bright * g_model_tint[1], m->sub[i].col[2] * bright * g_model_tint[2]);
        glDrawElements(GL_TRIANGLES, m->sub[i].count, GL_UNSIGNED_SHORT, m->idx + m->sub[i].start);
    }
    glDisable(GL_NORMALIZE);
    glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
}

/* ---------------- 2D ---------------- */
static GLuint font_tex;
void begin_2d(void) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, g_win_w, g_win_h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
void end_2d(void) {
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND);
}
void draw_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glBindTexture(GL_TEXTURE_2D, tex_white);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}
float text_width(const char *s, float scale) { return (float)strlen(s) * 6 * scale; }
void draw_text(float x, float y, float scale, const char *s, float r, float g, float b, float a) {
    float cw = 6 * scale, ch = 9 * scale, x0 = x;
    if (!font_tex) font_tex = tex_load("font", 0);
    glBindTexture(GL_TEXTURE_2D, font_tex);
    glBegin(GL_QUADS);
    for (; *s; s++) {
        int c = (unsigned char)*s, col, row;
        float u0, v0, u1, v1;
        if (c == '\n') { y += ch * 1.25f; x = x0; continue; }
        if (c < 32 || c > 126) c = '?';
        c -= 32; col = c % 19; row = c / 19;
        /* each glyph cell is 24x36 px in a 512x256 sheet (top-left origin, stored bottom-up) */
        u0 = col * 24 / 512.0f; u1 = (col * 24 + 24) / 512.0f;
        v0 = 1 - row * 36 / 256.0f; v1 = 1 - (row * 36 + 36) / 256.0f;
        glColor4f(0, 0, 0, a * 0.7f);
        glTexCoord2f(u0, v0); glVertex2f(x + 1, y + 1); glTexCoord2f(u1, v0); glVertex2f(x + cw + 1, y + 1);
        glTexCoord2f(u1, v1); glVertex2f(x + cw + 1, y + ch + 1); glTexCoord2f(u0, v1); glVertex2f(x + 1, y + ch + 1);
        glColor4f(r, g, b, a);
        glTexCoord2f(u0, v0); glVertex2f(x, y); glTexCoord2f(u1, v0); glVertex2f(x + cw, y);
        glTexCoord2f(u1, v1); glVertex2f(x + cw, y + ch); glTexCoord2f(u0, v1); glVertex2f(x, y + ch);
        x += cw;
    }
    glEnd();
}

/* ---------------- baked geometry ---------------- */
typedef struct { float x, y, z, nx, ny, nz, u, v, r, g, b; } GV;
#define GEO_BUCKETS 48
static struct { GLuint tex; GV *v; int n, cap; } bucket[GEO_BUCKETS];
static int nbuckets;
static V3 glights[16]; static int nglights;
static float gbase, gr = 1, gg = 1, gb = 1;
static float guo, gvo;   /* texture offset of the next quad's first corner, in repeats */
void geo_uv_offset(float u, float v) { guo = u; gvo = v; }

void geo_set_lights(const V3 *l, int n, float base, float r, float g, float b) {
    nglights = n > 16 ? 16 : n; memcpy(glights, l, nglights * sizeof(V3));
    gbase = base; gr = r; gg = g; gb = b;
}
void geo_begin(void) { int i; for (i = 0; i < nbuckets; i++) bucket[i].n = 0; nbuckets = 0; }

static void light_at(V3 p, V3 n, float bright, float *out) {
    float s = gbase;
    int i;
    if (bright < 0) { out[0] = out[1] = out[2] = -bright; return; }
    for (i = 0; i < nglights; i++) {
        V3 d = vsub(glights[i], p);
        float l2 = vdot(d, d), l = sqrtf(l2) + 1e-4f, ndl = vdot(n, d) / l;
        if (ndl > 0) s += ndl * 1.25f / (1.0f + 0.11f * l2);
    }
    s *= bright;
    out[0] = clampf(s * gr, 0, 1.2f); out[1] = clampf(s * gg, 0, 1.2f); out[2] = clampf(s * gb, 0, 1.2f);
}

static void push(int bi, V3 p, V3 n, float u, float v, float bright) {
    GV *g;
    float c[3];
    if (bucket[bi].n >= bucket[bi].cap) {
        bucket[bi].cap = bucket[bi].cap ? bucket[bi].cap * 2 : 1024;
        bucket[bi].v = (GV *)realloc(bucket[bi].v, bucket[bi].cap * sizeof(GV));
    }
    light_at(p, n, bright, c);
    g = &bucket[bi].v[bucket[bi].n++];
    g->x = p.x; g->y = p.y; g->z = p.z; g->nx = n.x; g->ny = n.y; g->nz = n.z; g->u = u; g->v = v;
    g->r = c[0]; g->g = c[1]; g->b = c[2];
}

/* quad a,b,c,d counter-clockwise seen from the front. Texture repeats every tu/tv metres
   (tu<=0: stretch once). Subdivided so per-vertex lighting (flashlight) looks smooth. */
void geo_quad(V3 a, V3 b, V3 c, V3 d, GLuint tex, float tu, float tv, float bright) {
    int bi, i, j, nu, nv;
    V3 eu = vsub(b, a), ev = vsub(d, a), n;
    float lu = vlen(eu), lv = vlen(ev);
    n = v3(eu.y*ev.z - eu.z*ev.y, eu.z*ev.x - eu.x*ev.z, eu.x*ev.y - eu.y*ev.x);
    n = vnorm(n);
    for (bi = 0; bi < nbuckets; bi++) if (bucket[bi].tex == tex) break;
    if (bi == nbuckets) { if (nbuckets >= GEO_BUCKETS) return; bucket[bi].tex = tex; bucket[bi].n = 0; nbuckets++; }
    nu = (int)(lu / 1.6f) + 1; nv = (int)(lv / 1.6f) + 1;
    if (nu > 12) nu = 12;
    if (nv > 12) nv = 12;
    if (bright < 0) nu = nv = 1;
    for (i = 0; i < nu; i++) for (j = 0; j < nv; j++) {
        float s0 = (float)i / nu, s1 = (float)(i + 1) / nu, t0 = (float)j / nv, t1 = (float)(j + 1) / nv;
        V3 p00 = vadd(a, vadd(vmul(eu, s0), vmul(ev, t0)));
        V3 p10 = vadd(a, vadd(vmul(eu, s1), vmul(ev, t0)));
        V3 p11 = vadd(a, vadd(vmul(eu, s1), vmul(ev, t1)));
        V3 p01 = vadd(a, vadd(vmul(eu, s0), vmul(ev, t1)));
        float U0 = guo + (tu > 0 ? s0 * lu / tu : s0), U1 = guo + (tu > 0 ? s1 * lu / tu : s1);
        float V0 = gvo + (tv > 0 ? t0 * lv / tv : t0), V1 = gvo + (tv > 0 ? t1 * lv / tv : t1);
        push(bi, p00, n, U0, V0, bright); push(bi, p10, n, U1, V0, bright); push(bi, p11, n, U1, V1, bright);
        push(bi, p00, n, U0, V0, bright); push(bi, p11, n, U1, V1, bright); push(bi, p01, n, U0, V1, bright);
    }
    (void)c;
    guo = gvo = 0;
}

void geo_box(V3 lo, V3 hi, GLuint tex, float ts, float bright) {
    V3 p[8];
    int i;
    for (i = 0; i < 8; i++) p[i] = v3(i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z);
    geo_quad(p[4], p[5], p[7], p[6], tex, ts, ts, bright);   /* +z */
    geo_quad(p[1], p[0], p[2], p[3], tex, ts, ts, bright);   /* -z */
    geo_quad(p[5], p[1], p[3], p[7], tex, ts, ts, bright);   /* +x */
    geo_quad(p[0], p[4], p[6], p[2], tex, ts, ts, bright);   /* -x */
    geo_quad(p[6], p[7], p[3], p[2], tex, ts, ts, bright);   /* +y */
    if (lo.y > 0.01f) geo_quad(p[0], p[1], p[5], p[4], tex, ts, ts, bright); /* -y */
}

GLuint geo_end(void) {
    GLuint list = glGenLists(1);
    int bi, i;
    glNewList(list, GL_COMPILE);
    for (bi = 0; bi < nbuckets; bi++) {
        glBindTexture(GL_TEXTURE_2D, bucket[bi].tex);
        glBegin(GL_TRIANGLES);
        for (i = 0; i < bucket[bi].n; i++) {
            GV *g = &bucket[bi].v[i];
            glColor3f(g->r, g->g, g->b); glNormal3f(g->nx, g->ny, g->nz); glTexCoord2f(g->u, g->v); glVertex3f(g->x, g->y, g->z);
        }
        glEnd();
    }
    glEndList();
    return list;
}
