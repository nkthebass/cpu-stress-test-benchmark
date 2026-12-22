/* SCP-106's pocket dimension: a small maze of its own, far outside the site map. Included by game.c.
   Four ways lead out of the middle. Two end in a black pool: one is a way out, one is not (a ventilation fan can be
   heard at the good one). One crosses a void on narrow ledges to a pool that always works. In the last one something
   sits on a throne and wants you on your knees. */
#define PDX 1000.0f
#define PDC 2.5f
#define PDH 5.0f
#define PDN 27
/* 25 columns; # wall, . floor, _ void, = ledge over the void, A B C pools, T the throne */
static const char *pdmap[PDN] = {
    "#########################",
    "###########.A.###########",
    "###########...###########",
    "############.############",
    "############.############",
    "############.############",
    "############.############",
    "############.############",
    "############.############",
    "#......##.......#########",
    "#......##.#...#.#########",
    "#......##.......#####...#",
    "#.T...................B.#",
    "#......##.......#####...#",
    "#......##.#...#.#########",
    "#......##.......#########",
    "############.############",
    "############.############",
    "######______=______######",
    "######______====___######",
    "######_________=___######",
    "######___=======___######",
    "######___=_________######",
    "######___=_________######",
    "########...##############",
    "########.C.##############",
    "#########################",
};
static GLuint pd_list;
static int pd_good;             /* which of pools A and B lets you go */
static float pd_time, pd_106_cd, pd_kneel, pd_throne, pd_fall;
static int pd_fan = -1, pd_drone = -1;
static char pd_cell(int cx, int cz) { return cx < 0 || cz < 0 || cx >= 25 || cz >= PDN ? '#' : pdmap[cz][cx]; }
static V3 pd_at(float cx, float cz) { return v3(PDX + (cx + 0.5f) * PDC, 0, PDX + (cz + 0.5f) * PDC); }
static V3 pd_mark(char c) { int x, z; for (z = 0; z < PDN; z++) for (x = 0; x < 25; x++) if (pdmap[z][x] == c) return pd_at((float)x, (float)z); return pd_at(12, 12); }
static void pd_collide(V3 *p, float r) {
    int cx = (int)floorf((p->x - PDX) / PDC), cz = (int)floorf((p->z - PDX) / PDC), i, j;
    for (j = cz - 1; j <= cz + 1; j++) for (i = cx - 1; i <= cx + 1; i++) {
        float x0, x1, z0, z1, qx, qz, dx, dz, d;
        char c = pd_cell(i, j);
        if (c != '#' && c != 'T') continue;
        x0 = PDX + i * PDC; x1 = x0 + PDC; z0 = PDX + j * PDC; z1 = z0 + PDC;
        qx = clampf(p->x, x0, x1); qz = clampf(p->z, z0, z1);
        dx = p->x - qx; dz = p->z - qz; d = sqrtf(dx * dx + dz * dz);
        if (d >= r) continue;
        if (d > 1e-4f) { p->x = qx + dx / d * r; p->z = qz + dz / d * r; }
        else {   /* inside: out by the nearest side */
            float a = p->x - x0, b = x1 - p->x, e = p->z - z0, f = z1 - p->z;
            if (a < b && a < e && a < f) p->x = x0 - r; else if (b < e && b < f) p->x = x1 + r; else if (e < f) p->z = z0 - r; else p->z = z1 + r;
        }
    }
}
#define LEDGE 0.62f
/* is there something to stand on? */
static int pd_floor(V3 p) {
    float fx = (p.x - PDX) / PDC, fz = (p.z - PDX) / PDC;
    int cx = (int)floorf(fx), cz = (int)floorf(fz), k;
    float ux = (fx - cx - 0.5f) * PDC, uz = (fz - cz - 0.5f) * PDC;
    char c = pd_cell(cx, cz);
    static const int dir[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    if (c == '_') return 0;
    if (c != '=') return 1;
    if (fabsf(ux) < LEDGE && fabsf(uz) < LEDGE) return 1;
    for (k = 0; k < 4; k++) {
        char o = pd_cell(cx + dir[k][0], cz + dir[k][1]);
        if (o == '_' || o == '#') continue;
        if (dir[k][0] ? ux * dir[k][0] > 0 && fabsf(uz) < LEDGE : uz * dir[k][1] > 0 && fabsf(ux) < LEDGE) return 1;
    }
    return 0;
}

static void pd_enter(void) {
    V3 g;
    pd_on = 1; pd_time = 0; pd_106_cd = 9; pd_kneel = pd_throne = pd_fall = 0;
    pd_good = rand() & 1;
    P.pos = pd_at(12, 12); P.room = -1; P.yaw = (rand() & 3) * PI / 2 + 0.4f; P.pitch = 0; P.vel = v3(0, 0, 0); P.pd_timer = 0;
    P.menu = 0; show_map = 0; n106->alive = 0; screen_fade = 1;
    snd_stop_all(); amb_voice = alarm_voice = s096_voice = s106_voice = tesla_voice = -1;
    { int i; for (i = 0; i < nnpc; i++) npc[i].voice = -1; }
    g = pd_mark(pd_good ? 'B' : 'A'); g.y = 1.5f;
    pd_fan = snd_play_at(S("amb_vent"), g, 1.0f, 34, 1);
    pd_drone = snd_play(S("pd_rumble"), 0.5f, 0, 1);
    say("[everything is wet, and rotten, and very quiet]", 4);
}
static void pd_leave(void) {
    snd_stop_all(); s106_voice = -1; pd_fan = pd_drone = -1;
    pd_on = 0; n106->alive = 0; P.pos.y = 0;
    pocket_exit(pd_from >= 0 ? pd_from : map_start_room);
    last_room = -1; screen_fade = 1; P.vel = v3(0, 0, 0);
    snd_play(S("pd_exit"), 0.9f, 0, 0);
    amb_voice = snd_play(S("amb_vent"), 0.25f, 0, 1);
    s106_cd = (300 + frand() * 240) * diff_rate[difficulty];
    if (femur_t > 0) s106_cd = 1e9f;
    autosave_want = 1;
    message("You claw your way out of the dark... somewhere else in the site.");
}
/* back to the middle, and worse for it */
static void pd_reset(float dmg, const char *what) {
    snd_play(S("pd_impact"), 0.9f, 0, 0);
    P.pos = pd_at(12, 12); P.pos.y = 0; P.vel = v3(0, 0, 0); P.yaw += PI * 0.7f; pd_fall = 0; pd_kneel = pd_throne = 0;
    screen_fade = 1; n106->alive = 0; pd_106_cd = 7;
    if (s106_voice >= 0) { snd_stop(s106_voice); s106_voice = -1; }
    hurt(dmg, "You rotted away in SCP-106's pocket dimension.");
    if (state == ST_PLAY) say(what, 4);
}
static void pd_update(float dt) {
    V3 a = pd_mark('A'), b = pd_mark('B'), c = pd_mark('C'), th = pd_mark('T');
    float y = P.pos.y;
    pd_time += dt;
    P.pos.y = 0;
    if (pd_fall <= 0) player_walk(dt);
    P.pos.y = y;
    if (g_keys_hit['F']) { P.flashlight = !P.flashlight; snd_play(S("lightswitch"), 0.6f, 0, 0); }
    if (g_keys_hit['H']) use_medicine();
    if (showdoc >= 0) showdoc = -1;
    /* it eats at you the whole time */
    P.hp -= 0.45f * diff_dmg[difficulty] * dt;
    if (P.hp <= 0) { kill_player("You rotted away in SCP-106's pocket dimension."); return; }
    /* the void */
    if (pd_fall <= 0 && !pd_floor(P.pos)) { pd_fall = 0.01f; snd_play(S("pd_screech"), 0.7f, 0, 0); }
    if (pd_fall > 0) {
        pd_fall += dt; P.pos.y -= pd_fall * 9 * dt;
        if (pd_fall > 1.3f) { pd_reset(18, "[you fall for a long time, and land where you started]"); return; }
    }
    /* the pools */
    if (dist2d(P.pos, c) < 0.95f || dist2d(P.pos, pd_good ? b : a) < 0.95f) { pd_leave(); return; }
    if (dist2d(P.pos, pd_good ? a : b) < 0.95f) { pd_reset(15, "[it lets you drop, and pick yourself up in the same place]"); return; }
    /* the throne */
    if (P.pos.x < PDX + 7 * PDC) {
        if (pd_throne <= 0) { snd_play(S("pd_voices"), 0.8f, 0, 0); say("[a voice, inside your skull:]  KNEEL.", 5); }
        pd_throne += dt;
        if (P.crouched) pd_kneel += dt; else pd_kneel = clampf(pd_kneel - dt * 2, 0, 99);
        if (pd_kneel > 3.5f) { say("[it is satisfied, for now]", 3); pd_leave(); return; }
        if (pd_throne > 11) { P.shake = 1; snd_play(S("pd_screech"), 0.9f, 0, 0); pd_reset(28, "[you should have knelt]"); return; }
    } else if (pd_throne > 0) { pd_throne = 0; pd_kneel = 0; }
    (void)th;
    /* the old man walks his own halls */
    if (!n106->alive) {
        pd_106_cd -= dt;
        if (pd_106_cd <= 0 && pd_throne <= 0) {
            float an = P.yaw + PI + (frand() - 0.5f) * 1.6f;   /* behind you, usually */
            n106->alive = 1; n106->state = 2; n106->timer = 0; n106->anim = 0;
            n106->pos = vadd(v3(P.pos.x, 0, P.pos.z), v3(sinf(an) * 9, 0, -cosf(an) * 9));
            snd_play(S("s106_laugh"), 0.8f, 0, 0);
            s106_voice = snd_play_at(S("s106_breath"), n106->pos, 1, 22, 1);
        }
    } else {
        V3 d = vsub(P.pos, n106->pos);
        float l;
        d.y = 0; l = vlen(d);
        n106->anim += dt; n106->timer += dt;
        n106->yaw = atan2f(d.x, -d.z);
        if (l > 0.1f) n106->pos = vadd(n106->pos, vmul(d, (difficulty == 2 ? 1.7f : 1.4f) * dt / l));
        snd_set_pos(s106_voice, n106->pos);
        if (l < 0.85f && pd_fall <= 0) { snd_play(S("s106_corrode1"), 1, 0, 0); pd_reset(22, "[it drags you back to the middle]"); return; }
        if (n106->timer > 40 || pd_throne > 0) { n106->alive = 0; pd_106_cd = 8; snd_stop(s106_voice); s106_voice = -1; }
    }
}

/* ---------------- drawing ---------------- */
static float pd_noise(float x, float z) { float s = sinf(x * 12.9898f + z * 78.233f) * 43758.547f; return s - floorf(s); }
static float pd_blot(float x, float z) {   /* smooth blotches of rot */
    return 0.5f + 0.25f * sinf(x * 1.7f + 1.3f * sinf(z * 0.9f)) + 0.25f * sinf(z * 2.1f + 1.1f * sinf(x * 1.3f));
}
static void pd_v(V3 p, V3 n, float u, float v, float k) {
    float b = pd_blot(p.x + p.y * 0.8f, p.z - p.y * 0.6f), g = k * (0.55f + 0.85f * b);
    glColor3f(clampf(g * (0.95f + 0.2f * b), 0, 1), clampf(g * (0.78f + 0.08f * b), 0, 1), clampf(g * 0.50f, 0, 1));
    glNormal3f(n.x, n.y, n.z); glTexCoord2f(u, v); glVertex3f(p.x, p.y, p.z);
}
/* a wall or floor patch cut into small squares so the flashlight falls on it properly */
static void pd_patch(V3 o, V3 du, V3 dv, V3 n, int nu, int nv, float k0, float k1, float tu, float tv) {
    int i, j;
    for (j = 0; j < nv; j++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (i = 0; i <= nu; i++) {
            float u = (float)i / nu, v0 = (float)j / nv, v1 = (float)(j + 1) / nv;
            pd_v(vadd(o, vadd(vmul(du, u), vmul(dv, v1))), n, u * tu, v1 * tv, k0 + (k1 - k0) * v1);
            pd_v(vadd(o, vadd(vmul(du, u), vmul(dv, v0))), n, u * tu, v0 * tv, k0 + (k1 - k0) * v0);
        }
        glEnd();
    }
}
static void pd_box(V3 lo, V3 hi, float k) {
    float x = hi.x - lo.x, y = hi.y - lo.y, z = hi.z - lo.z;
    pd_patch(v3(lo.x, lo.y, hi.z), v3(x, 0, 0), v3(0, y, 0), v3(0, 0, 1), 1, 2, k * 0.5f, k, x, y);
    pd_patch(v3(hi.x, lo.y, lo.z), v3(-x, 0, 0), v3(0, y, 0), v3(0, 0, -1), 1, 2, k * 0.5f, k, x, y);
    pd_patch(v3(hi.x, lo.y, hi.z), v3(0, 0, -z), v3(0, y, 0), v3(1, 0, 0), 1, 2, k * 0.5f, k, z, y);
    pd_patch(v3(lo.x, lo.y, lo.z), v3(0, 0, z), v3(0, y, 0), v3(-1, 0, 0), 1, 2, k * 0.5f, k, z, y);
    pd_patch(v3(lo.x, hi.y, hi.z), v3(x, 0, 0), v3(0, 0, -z), v3(0, 1, 0), 1, 1, k, k, x, z);
}
static void pd_build(void) {
    int x, z, k;
    GLuint wall = tex_load("bc_stone", 2), floor_t = tex_load("bc_lead", 2);
    pd_list = glGenLists(1);
    glNewList(pd_list, GL_COMPILE);
    glBindTexture(GL_TEXTURE_2D, floor_t);
    for (z = 0; z < PDN; z++) for (x = 0; x < 25; x++) {
        char c = pd_cell(x, z);
        float x0 = PDX + x * PDC, z0 = PDX + z * PDC;
        if (c == '#' || c == '_' || c == '=') continue;
        pd_patch(v3(x0, 0, z0 + PDC), v3(PDC, 0, 0), v3(0, 0, -PDC), v3(0, 1, 0), 3, 3, 1.5f, 1.5f, 1, 1);
    }
    for (z = 0; z < PDN; z++) for (x = 0; x < 25; x++) if (pd_cell(x, z) == '=') {   /* ledges */
        V3 c = pd_at((float)x, (float)z);
        float h = PDC / 2;
        pd_box(v3(c.x - LEDGE, -0.35f, c.z - LEDGE), v3(c.x + LEDGE, 0, c.z + LEDGE), 0.95f);
        #define SOLIDC(q) ((q) != '_' && (q) != '#')
        if (SOLIDC(pd_cell(x + 1, z))) pd_box(v3(c.x + LEDGE, -0.35f, c.z - LEDGE), v3(c.x + h, 0, c.z + LEDGE), 0.9f);
        if (SOLIDC(pd_cell(x - 1, z))) pd_box(v3(c.x - h, -0.35f, c.z - LEDGE), v3(c.x - LEDGE, 0, c.z + LEDGE), 0.9f);
        if (SOLIDC(pd_cell(x, z + 1))) pd_box(v3(c.x - LEDGE, -0.35f, c.z + LEDGE), v3(c.x + LEDGE, 0, c.z + h), 0.9f);
        if (SOLIDC(pd_cell(x, z - 1))) pd_box(v3(c.x - LEDGE, -0.35f, c.z - h), v3(c.x + LEDGE, 0, c.z - LEDGE), 0.9f);
    }
    glBindTexture(GL_TEXTURE_2D, wall);
    for (z = 0; z < PDN; z++) for (x = 0; x < 25; x++) {
        static const int dir[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        char c = pd_cell(x, z);
        float x0 = PDX + x * PDC, z0 = PDX + z * PDC, x1 = x0 + PDC, z1 = z0 + PDC, lo;
        if (c == '#') continue;
        lo = c == '_' || c == '=' ? -6.0f : 0;
        for (k = 0; k < 4; k++) {
            char o = pd_cell(x + dir[k][0], z + dir[k][1]);
            V3 a, du, n;
            if (o != '#') continue;
            if (k == 0) { a = v3(x0, 0, z0); du = v3(PDC, 0, 0); n = v3(0, 0, 1); }
            else if (k == 1) { a = v3(x1, 0, z1); du = v3(-PDC, 0, 0); n = v3(0, 0, -1); }
            else if (k == 2) { a = v3(x0, 0, z1); du = v3(0, 0, -PDC); n = v3(1, 0, 0); }
            else { a = v3(x1, 0, z0); du = v3(0, 0, PDC); n = v3(-1, 0, 0); }
            if (lo < 0) pd_patch(vadd(a, v3(0, lo, 0)), du, v3(0, -lo, 0), n, 2, 3, 0.0f, 0.55f, 1, 2);
            pd_patch(a, du, v3(0, PDH, 0), n, 3, 5, 0.85f, 0.03f, 1, 2);   /* fades into the dark overhead */
        }
        if ((c == '.' || c == '=') && pd_noise((float)x, (float)z) > 0.72f) {   /* roots hanging down */
            float hx = x0 + PDC * (0.25f + 0.5f * pd_noise((float)z, (float)x)), hz = z0 + PDC * 0.4f, len = 0.8f + 1.4f * pd_noise((float)x + 3, (float)z);
            pd_box(v3(hx - 0.05f, PDH - 1.4f - len, hz - 0.05f), v3(hx + 0.05f, PDH, hz + 0.05f), 0.45f);
        }
    }
    {   /* the throne */
        V3 t = pd_mark('T');
        pd_box(v3(t.x - 1.0f, 0, t.z - 1.0f), v3(t.x + 1.0f, 0.5f, t.z + 1.0f), 0.8f);
        pd_box(v3(t.x - 0.9f, 0.5f, t.z - 0.9f), v3(t.x - 0.4f, 3.4f, t.z + 0.9f), 0.7f);
        pd_box(v3(t.x - 0.4f, 0.5f, t.z - 0.9f), v3(t.x + 0.7f, 1.15f, t.z - 0.6f), 0.8f);
        pd_box(v3(t.x - 0.4f, 0.5f, t.z + 0.6f), v3(t.x + 0.7f, 1.15f, t.z + 0.9f), 0.8f);
        pd_box(v3(t.x - 0.85f, 3.4f, t.z - 0.9f), v3(t.x - 0.5f, 4.3f, t.z - 0.62f), 0.5f);
        pd_box(v3(t.x - 0.85f, 3.4f, t.z + 0.62f), v3(t.x - 0.5f, 4.3f, t.z + 0.9f), 0.5f);
    }
    glEndList();
}
