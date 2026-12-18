/* Black Circuit 3D - first-person front end. See bc_fp.h. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "bc_fp.h"

#define C_TEXT BC_RGB(237, 240, 228)
#define C_MUTED BC_RGB(150, 164, 152)
#define C_DIM BC_RGB(78, 88, 82)
#define C_EDGE BC_RGB(74, 90, 82)
#define C_PANEL BC_RGB(27, 34, 31)
#define C_BG BC_RGB(16, 20, 18)
#define C_PAD BC_RGB(20, 26, 23)
#define C_GREEN BC_RGB(170, 220, 160)
#define C_ORANGE BC_RGB(240, 180, 119)
#define C_RED BC_RGB(255, 110, 90)
#define C_FOCUS BC_RGB(255, 214, 90)
#define C_CYAN BC_RGB(120, 210, 220)
#define C_SHADOW BC_RGB(8, 10, 8)

#define WALK_SPEED 3.0f  /* m/s */
#define RUN_SPEED 5.2f
#define AIM_SPEED 1.8f
#define STYLUS_TURN 0.0095f /* radians per pixel */
#define FIRE_RATE 14.f      /* P90: rounds a second */
#define RELOAD_TIME 2.1f
#define HITS_PER_POINT 3    /* bullets to take one point of a target's health in the simulation */
#define BLINK_TIME 6.5f     /* seconds between blinks near SCP-173 */
#define BLINK_SHUT .26f

static const char *const ZONE[BC_ZONES] = {"LIGHT CONTAINMENT", "HEAVY CONTAINMENT", "ENTRANCE ZONE"};

static void say(bc_fp *g, const char *text) {
    snprintf(g->message, sizeof g->message, "%s", text);
    g->messageMs = 2600;
}

static float frand(bc_fp *g) {
    g->rng = g->rng * 1664525u + 1013904223u;
    return (g->rng >> 8) / 16777216.f;
}

void bc_fp_init(bc_fp *g, bc_vertex *pool, int poolSize, uint32_t seed) {
    int p, start = BC_ROLE[BC_ROLE_GUARD].start;
    memset(g, 0, sizeof *g);
    g->seed = seed;
    g->rng = seed * 2654435761u + 1;
    g->pool = pool;
    g->poolSize = poolSize;
    bc_init(&g->sim, seed);
    p = bc_join(&g->sim, BC_ROLE_GUARD);
    if (p >= 0) start = g->sim.unit[p].room;
    bc_site_build(&g->site, &g->sim, (1 << BC_ZONES) - 1, pool, poolSize);
    bc_walker_place(&g->walker, &g->site, start);
    bc_life_reset(&g->life);
    g->door = -1;
    g->mapPick = -1;
    g->bannerRoom = start;
    g->mode = BC_FP_TITLE;
    g->hp = 100;
    g->mag = BC_FP_MAG;
    g->reserve = BC_FP_RESERVE;
    g->zoom = 1;
    g->blink = 1;
    g->tanHalfX = BC_FP_TAN_HALF_Y * 400.f / 240.f;
    g->incidentIn = BC_FP_OPENING + frand(g) * 20;
    g->lastEvent = g->sim.eventNumber;
}

float bc_fp_tan_half_y(const bc_fp *g) { return BC_FP_TAN_HALF_Y * g->zoom; }

static void clamp_pitch(bc_walker *w) {
    if (w->pitch > 1.15f) w->pitch = 1.15f;
    if (w->pitch < -1.15f) w->pitch = -1.15f;
}

/* Pause map geometry: cells of the 9 x 8 grid, drawn and tapped alike. */
#define MAP_X 25
#define MAP_Y 20
#define MAP_W 30
#define MAP_H 24

static int map_room_at(int px, int py) {
    int r;
    for (r = 0; r < BC_ROOMS; r++) {
        int x = MAP_X + BC_ROOM[r].x * MAP_W, y = MAP_Y + BC_ROOM[r].y * MAP_H;
        if (px >= x && px < x + MAP_W && py >= y && py < y + MAP_H) return r;
    }
    return -1;
}

/* ------------------------------------------------------------------ the guard */
static void die(bc_fp *g, const char *cause) {
    if (g->dead) return;
    g->dead = 1;
    g->deadMs = 0;
    g->hp = 0;
    snprintf(g->cause, sizeof g->cause, "%s", cause);
    bc_player_die(&g->sim, "was killed on duty");
}

static void damage(bc_fp *g, float amount, const char *cause) {
    if (g->dead) return;
    g->hp -= amount;
    g->hurt = .45f;
    g->safeFor = 0;
    if (g->hp <= 0) die(g, cause);
}

static float dist_to(const bc_walker *w, const bc_body *b) {
    float dx = b->x - w->x, dz = b->z - w->z;
    return sqrtf(dx * dx + dz * dz);
}

/* Can a body at (x, z) see the player (no wall or shut door between)? */
static int clear_line(const bc_fp *g, float x, float z) {
    float dx = g->walker.x - x, dz = g->walker.z - z, d = sqrtf(dx * dx + dz * dz);
    return bc_site_ray(&g->site, x, z, dx, dz, d) >= d - .15f;
}

/* One round: hitscan along the sights, with spread, stopped by walls and shut doors. */
static void shoot(bc_fp *g) {
    const bc_walker *w = &g->walker;
    float spread = g->aiming ? .006f : .028f + (w->speed > .5f ? .02f : 0);
    float yaw = w->yaw + (frand(g) - .5f) * 2 * spread, pitch = w->pitch + (frand(g) - .5f) * 2 * spread;
    float hx = sinf(yaw), hz = -cosf(yaw), slope = tanf(pitch), wall, best = 1e9f;
    int i, target = -1;
    wall = bc_site_ray(&g->site, w->x, w->z, hx, hz, 40);
    for (i = 0; i < BC_MAX_UNITS + BC_SCPS; i++) {
        const bc_body *b = i < BC_MAX_UNITS ? &g->life.unit[i] : &g->life.scp[i - BC_MAX_UNITS];
        float ox, oz, along, perp, y, radius, height;
        if (!b->on || b->at < 0 || !g->seen[b->at]) continue;
        if (i < BC_MAX_UNITS && !bc_life_hostile_unit(&g->sim, i)) continue;
        radius = b->model == BC_MODEL_HOUND ? .6f : .38f;
        height = b->model == BC_MODEL_HOUND ? 1.25f : b->model == BC_MODEL_SCP173 ? 2.1f : 1.85f;
        ox = b->x - w->x;
        oz = b->z - w->z;
        along = ox * hx + oz * hz;
        perp = fabsf(ox * hz - oz * hx);
        if (along < .2f || along > wall || along > best || perp > radius) continue;
        y = BC_EYE_HEIGHT + slope * along;
        if (y < 0 || y > height) continue;
        best = along;
        target = i;
    }
    if (target < 0) return;
    g->hitMark = .14f;
    if (target < BC_MAX_UNITS) {
        bc_body *b = &g->life.unit[target];
        if (++b->hits >= HITS_PER_POINT) {
            b->hits = 0;
            if (bc_shoot_unit(&g->sim, target, 1)) { g->kills++; say(g, "TARGET DOWN"); }
        }
    } else {
        int scp = target - BC_MAX_UNITS;
        bc_body *b = &g->life.scp[scp];
        if (scp == BC_S049 || scp == BC_S939) {
            if (++b->hits >= HITS_PER_POINT) {
                b->hits = 0;
                if (bc_shoot_scp(&g->sim, scp, 1)) say(g, scp == BC_S049 ? "SCP-049 IS DOWN" : "SCP-939 IS DOWN");
            }
        } else if (g->messageMs <= 0) {
            say(g, scp == BC_S173 ? "BULLETS DO NOTHING TO SCP-173: KEEP LOOKING AT IT" : "BULLETS DO NOTHING TO SCP-106: RUN");
        }
    }
}

static void gun(bc_fp *g, const bc_fp_input *in, float dt) {
    g->aiming = (in->held & BC_KEY_L) != 0 && g->reloadLeft <= 0;
    g->zoom += ((g->aiming ? .62f : 1.f) - g->zoom) * (dt * 12 > 1 ? 1 : dt * 12);
    if (g->fireCd > 0) g->fireCd -= dt;
    if (g->recoil > 0) g->recoil -= dt * 6;
    if (g->recoil < 0) g->recoil = 0;
    if (g->flash > 0) g->flash -= dt;
    if (g->hitMark > 0) g->hitMark -= dt;
    if (g->reloadLeft > 0) {
        g->reloadLeft -= dt;
        if (g->reloadLeft <= 0) {
            int take = BC_FP_MAG - g->mag;
            if (take > g->reserve) take = g->reserve;
            g->mag += take;
            g->reserve -= take;
            g->reloadLeft = 0;
        }
        return;
    }
    if ((in->down & BC_KEY_Y) && g->mag < BC_FP_MAG) {
        if (g->reserve > 0) g->reloadLeft = RELOAD_TIME;
        else say(g, "NO SPARE MAGAZINES: RESTOCK AT THE SECURITY OFFICE");
        return;
    }
    if (in->held & BC_KEY_R) {
        if (g->mag <= 0) {
            if (in->down & BC_KEY_R) {
                if (g->reserve > 0) g->reloadLeft = RELOAD_TIME;
                else say(g, "EMPTY");
            }
            return;
        }
        while (g->fireCd <= 0 && g->mag > 0) {
            g->fireCd += 1 / FIRE_RATE;
            g->mag--;
            g->recoil += .22f;
            if (g->recoil > 1) g->recoil = 1;
            g->flash = .05f;
            g->walker.pitch += g->aiming ? .0025f : .005f; /* kick */
            shoot(g);
        }
    } else if (g->fireCd < 0) {
        g->fireCd = 0;
    }
}

/* SCP-173: it moves only while nobody looks. Near it you blink every few seconds. */
static void statue(bc_fp *g, float dt) {
    bc_body *b = &g->life.scp[BC_S173];
    float d;
    int watched = 0;
    g->threat173 = 0;
    if (g->eyesShut > 0) g->eyesShut -= dt;
    if (!b->on || b->at < 0 || g->dead) { g->life.frozen173 = 0; g->blink = 1; return; }
    d = dist_to(&g->walker, b);
    g->threat173 = g->seen[b->at] && d < 26;
    if (g->threat173) {
        g->blink -= dt / BLINK_TIME;
        if (g->blink <= 0) { g->blink = 1; g->eyesShut = BLINK_SHUT; }
    } else {
        g->blink = 1;
    }
    if (g->eyesShut <= 0 && g->seen[b->at] && d < BC_FOG_FAR + 4 && bc_in_view(&g->walker, b->x, b->z, .35f, g->tanHalfX * .92f))
        watched = clear_line(g, b->x, b->z);
    g->life.frozen173 = watched;
    if (!watched && d < .95f) die(g, "SCP-173 snapped your neck while you weren't looking.");
}

/* Hostiles in reach hurt the player. */
static void threats(bc_fp *g, float dt) {
    int i;
    for (i = 0; i < BC_MAX_UNITS && !g->dead; i++) {
        bc_body *b = &g->life.unit[i];
        const bc_unit *u = &g->sim.unit[i];
        float d;
        if (!b->on || !b->chasing) continue;
        if (b->cd > 0) b->cd -= dt;
        if (b->cd > 0) continue;
        d = dist_to(&g->walker, b);
        if (u->type == BC_U_CI || u->type == BC_U_DCLASS) { /* rioters have pistols */
            float chance;
            if (d > 22 || !clear_line(g, b->x, b->z)) continue;
            b->cd = (u->type == BC_U_CI ? .55f : 1.0f) + frand(g) * .6f;
            chance = (u->type == BC_U_CI ? .38f : .24f) * (g->walker.speed > 3.5f ? .6f : 1) * (d > 12 ? .6f : 1);
            if (frand(g) < chance) damage(g, u->type == BC_U_CI ? 9 : 7, u->type == BC_U_CI ? "Shot by the Chaos Insurgency." : "Shot by a rioting D-Class.");
        } else if (d < 1.35f) {
            b->cd = 1.0f;
            damage(g, 13, u->goal == 35 ? "Killed by the host of SCP-035." : "Torn apart by an SCP-008 instance.");
        }
    }
    {
        const bc_body *b049 = &g->life.scp[BC_S049], *b939 = &g->life.scp[BC_S939], *b106 = &g->life.scp[BC_S106];
        if (b049->on && b049->chasing && dist_to(&g->walker, b049) < 1.1f) die(g, "SCP-049 'cured' you.");
        if (b939->on && b939->chasing && dist_to(&g->walker, b939) < 1.5f) {
            bc_body *b = &g->life.scp[BC_S939];
            if ((b->cd -= dt) <= 0) { b->cd = 1.1f; damage(g, 28, "Mauled by SCP-939."); }
        }
        if (b106->on && b106->chasing && dist_to(&g->walker, b106) < 1.05f) {
            bc_body *b = &g->life.scp[BC_S106];
            if ((b->cd -= dt) <= 0) { b->cd = 1.4f; damage(g, 34, "Dragged into the pocket dimension by SCP-106."); }
        }
    }
}

static int threats_on_site(const bc_fp *g);

/* Doorways from one room to another (99 if none). */
static int hops_between(const bc_state *s, int from, int to) {
    int h;
    for (h = 0; from != to && h < 20; h++) {
        from = bc_next_hop(s, from, to);
        if (from < 0) return 99;
    }
    return from == to ? h : 99;
}

/* Something happens: at the start of a shift, Chaos scouts at the gate nearest the player; after
   that a riot, a raid or a breach, every two to three and a half minutes the site is quiet. */
static void pace(bc_fp *g, float dt) {
    static const int breachable[] = {BC_S173, BC_S049, BC_S939, BC_S106, BC_S173, BC_S049, BC_S939, BC_S008};
    int ok = 0, tries;
    g->incidentIn -= threats_on_site(g) > 1 ? dt * .25f : dt; /* slower while trouble is already loose */
    if (g->incidentIn > 0) return;
    if (g->incidents == 0) {
        int gate = hops_between(&g->sim, g->walker.room, BC_R_GATEA) <= hops_between(&g->sim, g->walker.room, BC_R_GATEB)
                       ? BC_R_GATEA : BC_R_GATEB;
        ok = bc_incident(&g->sim, BC_INC_RAID, gate, 2);
    }
    for (tries = 0; !ok && tries < 8; tries++) {
        float pick = frand(g);
        if (pick < .3f) ok = bc_incident(&g->sim, BC_INC_RIOT, 0, 0);
        else if (pick < .6f) ok = bc_incident(&g->sim, BC_INC_RAID, -1, 0);
        else ok = bc_incident(&g->sim, BC_INC_BREACH, breachable[(int)(frand(g) * 8) & 7], 0);
    }
    g->incidents++;
    g->incidentIn = BC_FP_INCIDENT_GAP + frand(g) * 90;
}

/* Alarms on the site's radio show on the top screen too. */
static void alarms(bc_fp *g) {
    const bc_event *e = bc_event_at(&g->sim, 0);
    if (g->sim.eventNumber == g->lastEvent) return;
    g->lastEvent = g->sim.eventNumber;
    if (e && (e->tone == BC_TONE_ALERT || e->tone == BC_TONE_CI) && e->cue == BC_CUE_ALARM) { say(g, e->message); g->messageMs = 4500; }
}

static void radio(bc_fp *g) {
    char buf[64];
    if (g->radioCd > 0) { say(g, "RADIO: BACKUP IS ALREADY ON THE WAY"); return; }
    if (bc_order(&g->sim, BC_O_RESPOND, g->walker.room, 0)) {
        snprintf(buf, sizeof buf, "RADIO: GUARDS RESPONDING TO %s", BC_ROOM[g->walker.room].name);
        say(g, buf);
        g->radioCd = 30;
    } else {
        say(g, "RADIO: NO GUARDS FREE");
    }
}

static void look(bc_fp *g, const bc_fp_input *in, float dt) {
    bc_walker *w = &g->walker;
    float k = g->aiming ? .55f : 1.f;
    if (in->touching && in->ty >= BC_FP_LOOK_TOP && in->ty < BC_FP_LOOK_BOTTOM) {
        if (g->dragging) {
            w->yaw += (in->tx - g->lastTx) * STYLUS_TURN * k;
            w->pitch -= (in->ty - g->lastTy) * STYLUS_TURN * k;
        }
        g->dragging = 1;
        g->lastTx = in->tx;
        g->lastTy = in->ty;
    } else {
        g->dragging = 0;
    }
    w->yaw += in->lookX * k;
    w->pitch -= in->lookY * k;
    if (in->held & BC_KEY_LEFT) w->yaw -= 2.2f * k * dt;
    if (in->held & BC_KEY_RIGHT) w->yaw += 2.2f * k * dt;
    if (in->held & BC_KEY_UP) w->pitch += 1.4f * k * dt;
    if (in->held & BC_KEY_DOWN) w->pitch -= 1.4f * k * dt;
    clamp_pitch(w);
    if (w->yaw > 3.14159265f) w->yaw -= 6.2831853f;
    if (w->yaw < -3.14159265f) w->yaw += 6.2831853f;
}

static void play(bc_fp *g, const bc_fp_input *in, float dt) {
    bc_walker *w = &g->walker;
    int before = w->room, p;
    float speed = g->aiming ? AIM_SPEED : (in->held & BC_KEY_B) ? RUN_SPEED : WALK_SPEED, mx = in->moveX, my = in->moveY, len;
    if (g->dead) {
        g->deadMs += (int)(dt * 1000);
        if (g->deadMs > 1200 && (in->down & (BC_KEY_A | BC_KEY_START))) {
            uint32_t seed = g->seed * 1103515245u + 12345u;
            bc_fp_init(g, g->pool, g->poolSize, seed);
            g->mode = BC_FP_PLAY;
            g->bannerMs = 2500;
        }
        return;
    }
    look(g, in, dt);
    /* move */
    len = sqrtf(mx * mx + my * my);
    if (len > 1) { mx /= len; my /= len; }
    if (len > .05f) bc_walker_move(w, &g->site, my * speed * dt, mx * speed * dt);
    else w->speed = 0;
    /* SCP-173 is solid */
    {
        const bc_body *b = &g->life.scp[BC_S173];
        if (b->on) {
            float dx = w->x - b->x, dz = w->z - b->z, d = sqrtf(dx * dx + dz * dz);
            if (d < .7f && d > 1e-3f) { w->x = b->x + dx / d * .7f; w->z = b->z + dz / d * .7f; }
        }
    }
    if (w->room != before) {
        p = bc_player(&g->sim);
        if (p >= 0 && !bc_player_move(&g->sim, w->room)) g->sim.unit[p].room = (uint8_t)w->room; /* keep them together */
        g->bannerRoom = w->room;
        g->bannerMs = 2500;
        if ((w->room == BC_R_SECURITY || w->room == BC_R_BARRACKS) && g->reserve < BC_FP_RESERVE) {
            g->reserve = BC_FP_RESERVE;
            say(g, "AMMUNITION RESTOCKED");
        }
    }
    /* doors */
    g->door = bc_walker_door(w, &g->site);
    if ((in->down & BC_KEY_A) && g->door >= 0) {
        const bc_door *d = &g->site.door[g->door];
        if (d->sealed) say(g, "SEALED");
        else if (!bc_door_toggle(&g->site, &g->sim, g->door)) say(g, "LOCKED: CHECKPOINT LOCKDOWN");
    }
    bc_site_update(&g->site, &g->sim, dt);
    gun(g, in, dt);
    if (in->down & BC_KEY_X) radio(g);
    if (g->radioCd > 0) g->radioCd -= dt;
    /* the site keeps running: one tick every BC_FP_TICK_MS */
    g->tickMs += (int)(dt * 1000);
    while (g->tickMs >= BC_FP_TICK_MS) {
        g->tickMs -= BC_FP_TICK_MS;
        if (g->sim.status == BC_DAY_OVER) bc_order(&g->sim, BC_O_NEXTDAY, 0, 0);
        bc_tick(&g->sim);
    }
    pace(g, dt);
    alarms(g);
    statue(g, dt);
    bc_life_update(&g->life, &g->site, &g->sim, w, !g->dead, g->seen, dt);
    threats(g, dt);
    /* hurt: a red flash, then the guard gets their breath back */
    if (g->hurt > 0) g->hurt -= dt;
    g->safeFor += dt;
    if (g->safeFor > 6 && g->hp < 100) { g->hp += 5 * dt; if (g->hp > 100) g->hp = 100; }
    /* the simulation can end things too: SCP-008, a tesla gate, the site lost */
    if (!g->dead && bc_player(&g->sim) < 0) {
        const bc_event *e = bc_event_at(&g->sim, 0);
        die(g, e ? e->message : "You died.");
    }
    if (!g->dead && (g->sim.status == BC_LOST || g->sim.status == BC_WON)) {
        die(g, g->sim.reason[0] ? g->sim.reason : "The site is lost.");
    }
    if (in->down & BC_KEY_SELECT) g->stats ^= 1;
    if (in->down & BC_KEY_START) { g->mode = BC_FP_MAP; g->mapPick = -1; }
    /* the MAP button on the bottom screen */
    if (in->touchDown && in->ty >= BC_FP_LOOK_BOTTOM && in->tx >= 250) { g->mode = BC_FP_MAP; g->mapPick = -1; }
}

void bc_fp_update(bc_fp *g, const bc_fp_input *in, int elapsedMs) {
    float dt = (elapsedMs > 100 ? 100 : elapsedMs < 0 ? 0 : elapsedMs) / 1000.f;
    g->frames++;
    g->fpsMs += elapsedMs;
    if (g->fpsMs >= 1000) { g->fps = g->frames * 1000 / g->fpsMs; g->frames = 0; g->fpsMs = 0; }
    if (g->bannerMs > 0) g->bannerMs -= elapsedMs;
    if (g->messageMs > 0) g->messageMs -= elapsedMs;
    g->clockMs += elapsedMs;
    switch (g->mode) {
    case BC_FP_TITLE:
        if ((in->down & (BC_KEY_A | BC_KEY_START)) || in->touchDown) { g->mode = BC_FP_PLAY; g->bannerMs = 2500; g->dragging = 0; }
        break;
    case BC_FP_PLAY:
        play(g, in, dt);
        break;
    case BC_FP_MAP: /* paused */
        if (in->down & (BC_KEY_START | BC_KEY_B)) { g->mode = BC_FP_PLAY; g->dragging = 0; }
        else if (in->touchDown) {
            if (in->ty >= 214 && in->tx >= 230) { g->mode = BC_FP_PLAY; g->dragging = 0; }
            else g->mapPick = map_room_at(in->tx, in->ty);
        }
        break;
    }
}

int bc_fp_view(bc_fp *g, bc_draw *out, int max, bc_camera *cam, float aspect) {
    float tanHalfX = bc_fp_tan_half_y(g) * aspect;
    int n = bc_site_view(&g->site, &g->walker, tanHalfX, out, max, g->seen), i;
    n = bc_life_view(&g->life, &g->site, &g->sim, &g->walker, g->seen, tanHalfX, out, n, max, BC_FP_MAX_BODIES);
    g->tanHalfX = tanHalfX;
    bc_walker_camera(&g->walker, cam);
    if (g->dead) cam->eye[1] = .35f; /* on the floor */
    g->drawn = 0;
    for (i = 0; i < n; i++) g->drawn += out[i].triangles;
    return n;
}

/* ------------------------------------------------------------------ drawing */
static void centered(bc_canvas *c, int y, const char *text, uint16_t color, int scale) {
    int w = bc_text_width(text, scale), x = (c->w - w) / 2;
    bc_text(c, x + 1, y + 1, text, C_SHADOW, scale);
    bc_text(c, x, y, text, color, scale);
}

static void shadow_text(bc_canvas *c, int x, int y, const char *text, uint16_t color) {
    bc_text(c, x + 1, y + 1, text, C_SHADOW, 1);
    bc_text(c, x, y, text, color, 1);
}

/* The P90 seen from behind the shooter's right shoulder: a bullpup that narrows toward the
   sights, its see-through magazine lying along the top. Aiming brings it to the middle. */
static void draw_gun(bc_fp *g, bc_canvas *c) {
    const uint16_t body = BC_RGB(44, 48, 50), side = BC_RGB(30, 33, 35), lit = BC_RGB(70, 76, 78), edge = BC_RGB(14, 16, 17);
    const uint16_t mag = BC_RGB(150, 140, 98), magDark = BC_RGB(104, 94, 60), round = BC_RGB(196, 160, 72);
    float aim = (1 - g->zoom) / .38f; /* 0 hip .. 1 aimed */
    int bob, kick = (int)(g->recoil * 9), y, top, cx, topW, botW, lean, k;
    if (aim < 0) aim = 0;
    if (aim > 1) aim = 1;
    bob = (int)(sinf(g->walker.bob) * 3 * (1 - aim));
    cx = (int)(292 + (200 - 292) * aim) + bob;
    top = (int)(166 + (178 - 166) * aim) + kick + (g->reloadLeft > 0 ? 44 : 0);
    topW = (int)(44 - 6 * aim);
    botW = (int)(150 - 44 * aim);
    lean = (int)((1 - aim) * 30); /* from the hip it slants in toward the sights */
    for (y = top; y < c->h; y++) {
        float t = (float)(y - top) / (c->h - top);
        int w = (int)(topW + (botW - topW) * t), x0 = cx - w / 2 + (int)(lean * t), face = (int)(w * .62f);
        bc_fill(c, x0 - 1, y, w + 2, 1, edge);
        bc_fill(c, x0, y, face, 1, body);           /* top face */
        bc_fill(c, x0 + face, y, w - face, 1, side); /* right side, in shade */
        bc_fill(c, x0, y, 2, 1, lit);               /* the near edge catches the light */
        if (y - top < 3) bc_fill(c, x0, y, face, 1, lit);
    }
    /* the thumb-hole grip, low on the right */
    {
        int gy = top + (c->h - top) * 5 / 8, gx = cx + (int)(lean * .62f) + topW / 2 + 6;
        if (gy < c->h - 6) {
            bc_fill(c, gx, gy, 18 - (int)(8 * aim), 14, edge);
            bc_fill(c, gx + 2, gy + 2, 14 - (int)(8 * aim), 10, C_SHADOW);
        }
    }
    /* the magazine: see-through, rounds showing */
    {
        int mx = cx - topW / 2 + 5, mw = topW - 10, my = top - 7;
        bc_fill(c, mx - 1, my - 1, mw + 2, 8, edge);
        bc_fill(c, mx, my, mw, 6, mag);
        bc_fill(c, mx, my + 4, mw, 2, magDark);
        for (k = 2; k < mw - 2; k += 4) bc_fill(c, mx + k, my + 1, 2, 3, round);
    }
    /* muzzle and the sight */
    bc_fill(c, cx - topW / 2 - 9 + (int)(aim * 6), top - 3, 10, 5, edge);
    bc_fill(c, cx - 5, top - 16, 10, 9, edge);
    bc_fill(c, cx - 4, top - 15, 8, 7, side);
    bc_fill(c, cx - 2, top - 13, 4, 3, aim > .9f ? C_RED : BC_RGB(60, 90, 70));
    /* muzzle flash */
    if (g->flash > 0) {
        int fx = cx - topW / 2 - 12 + (int)(aim * 6), fy = top - 1;
        bc_fill(c, fx - 7, fy - 3, 14, 6, C_FOCUS);
        bc_fill(c, fx - 3, fy - 7, 6, 14, C_FOCUS);
        bc_fill(c, fx - 2, fy - 2, 4, 4, C_TEXT);
    }
}

static void bar(bc_canvas *c, int x, int y, int w, int h, float frac, uint16_t col) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    bc_fill(c, x - 1, y - 1, w + 2, h + 2, C_SHADOW);
    bc_fill(c, x, y, w, h, C_PANEL);
    bc_fill(c, x, y, (int)(w * frac), h, col);
}

void bc_fp_draw_overlay(bc_fp *g, bc_canvas *top) {
    char buf[80], clock[6];
    int i, cx = top->w / 2, cy = top->h / 2;
    for (i = 0; i < top->h; i++) memset(top->px + i * top->stride, 0, top->w * 2);
    if (g->mode == BC_FP_TITLE) {
        bc_fill(top, 0, 62, top->w, 116, C_BG);
        centered(top, 74, "BLACK CIRCUIT 3D", C_TEXT, 3);
        centered(top, 108, "SITE-19  SECURITY SHIFT", C_GREEN, 1);
        centered(top, 122, "Walk the site. Hold the line. Keep your eyes on 173.", C_MUTED, 1);
        centered(top, 136, "R fire  L aim  Y reload  X radio for backup", C_MUTED, 1);
        centered(top, 158, (g->clockMs / 500) % 2 ? "PRESS START OR TAP" : "", C_FOCUS, 1);
        return;
    }
    if (g->mode == BC_FP_MAP) {
        bc_fill(top, 0, 96, top->w, 48, C_BG);
        centered(top, 104, "PAUSED", C_TEXT, 2);
        centered(top, 126, "START or B to go back", C_MUTED, 1);
        return;
    }
    if (g->dead) {
        bc_fill(top, 0, 80, top->w, 84, C_BG);
        centered(top, 90, g->sim.status == BC_LOST ? "SITE LOST" : "YOU DIED", C_RED, 3);
        centered(top, 122, g->cause, C_TEXT, 1);
        snprintf(buf, sizeof buf, "Day %d  -  %d hostiles down", g->sim.day, g->kills);
        centered(top, 136, buf, C_MUTED, 1);
        centered(top, 150, g->deadMs > 1200 ? "A: NEW SHIFT (a fresh site)" : "", C_FOCUS, 1);
        return;
    }
    if (g->eyesShut > 0) { /* blinking: everything goes dark (colour 0 is see-through, so not quite black) */
        bc_fill(top, 0, 0, top->w, top->h, BC_RGB(4, 4, 4));
        return;
    }
    draw_gun(g, top);
    /* crosshair: four ticks that spread while firing from the hip; a dot when aiming */
    if (g->zoom > .8f) {
        int gap = 4 + (int)(g->recoil * 6) + (g->walker.speed > .5f ? 3 : 0);
        bc_fill(top, cx - gap - 4, cy, 4, 1, C_TEXT);
        bc_fill(top, cx + gap + 1, cy, 4, 1, C_TEXT);
        bc_fill(top, cx, cy - gap - 4, 1, 4, C_TEXT);
        bc_fill(top, cx, cy + gap + 1, 1, 4, C_TEXT);
    }
    bc_fill(top, cx, cy, 1, 1, g->zoom > .8f ? C_TEXT : C_RED);
    if (g->hitMark > 0)
        for (i = 3; i < 7; i++) {
            bc_fill(top, cx - i, cy - i, 1, 1, C_TEXT); bc_fill(top, cx + i, cy - i, 1, 1, C_TEXT);
            bc_fill(top, cx - i, cy + i, 1, 1, C_TEXT); bc_fill(top, cx + i, cy + i, 1, 1, C_TEXT);
        }
    /* hurt: red edges */
    if (g->hurt > 0) {
        bc_fill(top, 0, 0, top->w, 4, C_RED); bc_fill(top, 0, top->h - 4, top->w, 4, C_RED);
        bc_fill(top, 0, 0, 4, top->h, C_RED); bc_fill(top, top->w - 4, 0, 4, top->h, C_RED);
    }
    /* entering a room */
    if (g->bannerMs > 0 && g->bannerRoom >= 0) {
        centered(top, 24, BC_ROOM[g->bannerRoom].name, C_TEXT, 2);
        centered(top, 44, ZONE[BC_ROOM[g->bannerRoom].zone], C_MUTED, 1);
    }
    /* SCP-173 near: the blink meter */
    if (g->threat173) {
        centered(top, 60, g->life.frozen173 ? "SCP-173: KEEP LOOKING" : "SCP-173 IS MOVING", g->life.frozen173 ? C_ORANGE : C_RED, 1);
        bar(top, cx - 50, 72, 100, 4, g->blink, C_CYAN);
    }
    /* door prompt, then messages */
    if (g->messageMs > 0) {
        centered(top, 160, g->message, C_ORANGE, 1);
    } else if (g->door >= 0) {
        const bc_door *d = &g->site.door[g->door];
        if (d->sealed) centered(top, 160, "SEALED", C_RED, 1);
        else if (bc_door_locked(&g->site, &g->sim, g->door)) centered(top, 160, "LOCKED", C_RED, 1);
        else centered(top, 160, d->target ? "A  CLOSE DOOR" : "A  OPEN DOOR", C_TEXT, 1);
    }
    bc_clock(g->sim.tick, clock);
    snprintf(buf, sizeof buf, "DAY %d  %s", g->sim.day, clock);
    shadow_text(top, 6, 6, buf, C_MUTED);
    /* health and ammunition */
    bar(top, 8, top->h - 14, 90, 6, g->hp / 100.f, g->hp > 35 ? C_GREEN : C_RED);
    snprintf(buf, sizeof buf, "%d", (int)(g->hp + .5f));
    shadow_text(top, 104, top->h - 16, buf, g->hp > 35 ? C_TEXT : C_RED);
    if (g->reloadLeft > 0) snprintf(buf, sizeof buf, "RELOADING");
    else snprintf(buf, sizeof buf, "%d / %d", g->mag, g->reserve);
    bc_text(top, top->w - 8 - bc_text_width(buf, 2) + 1, top->h - 24 + 1, buf, C_SHADOW, 2);
    bc_text(top, top->w - 8 - bc_text_width(buf, 2), top->h - 24, buf, g->mag == 0 && g->reloadLeft <= 0 ? C_RED : C_TEXT, 2);
    if (g->stats) {
        snprintf(buf, sizeof buf, "%d FPS  %d TRIS  POOL %d", g->fps, g->drawn, g->site.poolUsed);
        shadow_text(top, 6, 18, buf, C_FOCUS);
    }
}

/* Threats on the map: hostiles and loose SCPs in each room. */
static int room_threat(const bc_fp *g, int room) {
    int n = bc_hostiles_at(&g->sim, room), i;
    for (i = 0; i < BC_SCPS; i++)
        if (bc_life_scp_loose(&g->sim, i) && g->sim.scp[i].room == room) n++;
    return n;
}

static int threats_on_site(const bc_fp *g) {
    int r, n = 0;
    for (r = 0; r < BC_ROOMS; r++) n += room_threat(g, r);
    return n;
}

/* The nearest trouble, for the task line. */
static void task_line(const bc_fp *g, char *buf, int size) {
    int r, best = -1, bestHops = 99;
    for (r = 0; r < BC_ROOMS; r++) {
        int h, from = g->walker.room;
        if (!room_threat(g, r)) continue;
        for (h = 0; from != r && h < 12; h++) {
            from = bc_next_hop(&g->sim, from, r);
            if (from < 0) { h = 99; break; }
        }
        if (h < bestHops) { bestHops = h; best = r; }
    }
    if (best < 0) snprintf(buf, size, "ALL QUIET: patrol the site");
    else if (best == g->walker.room) snprintf(buf, size, "CONTACT HERE: %d hostile", room_threat(g, best));
    else snprintf(buf, size, "THREAT: %s (%d rooms away)", BC_ROOM[best].name, bestHops);
}

/* Small map of the grid: rooms, links, doors, the player. cell: pixels per tile. */
static void draw_map(bc_fp *g, bc_canvas *c, int ox, int oy, int cell, int cellH, int gap, int big) {
    const bc_state *s = &g->sim;
    int r, i;
    for (r = 0; r < BC_ROOMS; r++) {
        int x = ox + BC_ROOM[r].x * cell, y = oy + BC_ROOM[r].y * cellH, built = g->site.tile[r].built;
        for (i = 0; i < s->linkCount[r]; i++) {
            int o = s->links[r][i];
            if (o < r) continue;
            {
                int x2 = ox + BC_ROOM[o].x * cell, y2 = oy + BC_ROOM[o].y * cellH, mx = (x + x2) / 2, my = (y + y2) / 2;
                uint16_t col = built && g->site.tile[o].built ? C_EDGE : C_DIM;
                if (x2 != x) bc_fill(c, (x < x2 ? x : x2) + cell / 2, my + cellH / 2 - 1, cell, 2, col);
                else bc_fill(c, mx + cell / 2 - 1, (y < y2 ? y : y2) + cellH / 2, 2, cellH, col);
            }
        }
        bc_fill(c, x + gap, y + gap, cell - gap * 2, cellH - gap * 2, !built ? C_SHADOW : r == g->walker.room ? C_SHADOW : C_PANEL);
        bc_frame(c, x + gap, y + gap, cell - gap * 2, cellH - gap * 2, !built ? C_DIM : r == g->mapPick ? C_FOCUS : C_EDGE, 1);
        if (big && built) {
            const char *name = BC_ROOM[r].name[0] == 'S' && BC_ROOM[r].name[1] == 'C' ? BC_ROOM[r].name + 4 : BC_ROOM[r].name;
            char code[4] = {0, 0, 0, 0};
            for (i = 0; i < 3 && name[i] && name[i] != ' '; i++) code[i] = name[i]; /* short label: "173", "LCZ", "D-C" */
            bc_text(c, x + gap + 3, y + gap + 3, code, r == g->walker.room ? C_FOCUS : C_MUTED, 1);
        }
    }
    /* trouble: a red mark in each room with hostiles or a loose SCP */
    for (r = 0; r < BC_ROOMS; r++)
        if (room_threat(g, r)) {
            int x = ox + BC_ROOM[r].x * cell, y = oy + BC_ROOM[r].y * cellH, sz = big ? 6 : 3;
            bc_fill(c, x + cell - gap - sz - 1, y + gap + 1, sz, sz, C_RED);
        }
    /* doors */
    for (i = 0; i < g->site.doorCount; i++) {
        const bc_door *d = &g->site.door[i];
        int x = ox + (int)(d->x / BC_TILE_SIZE * cell) - 1, y = oy + (int)(d->z / BC_TILE_SIZE * cellH) - 1;
        uint16_t col = d->sealed ? C_RED : bc_door_locked(&g->site, s, i) ? C_ORANGE : d->open > .5f ? C_GREEN : C_MUTED;
        bc_fill(c, x, y, 3, 3, col);
    }
    /* the player: a dot and a short line where they look */
    {
        float px = ox + g->walker.x / BC_TILE_SIZE * cell, py = oy + g->walker.z / BC_TILE_SIZE * cellH;
        int k;
        for (k = 1; k <= (big ? 8 : 5); k++)
            bc_fill(c, (int)(px + sinf(g->walker.yaw) * k), (int)(py - cosf(g->walker.yaw) * k), 1, 1, C_FOCUS);
        bc_fill(c, (int)px - 1, (int)py - 1, 3, 3, C_FOCUS);
    }
}

void bc_fp_draw_bottom(bc_fp *g, bc_canvas *c) {
    char buf[80], clock[6];
    int x, y, i;
    bc_fill(c, 0, 0, c->w, c->h, C_BG);
    if (g->mode == BC_FP_TITLE) {
        static const char *const lines[] = {
            "CIRCLE PAD  walk (B: run)",
            "STYLUS      drag to look (D-Pad too)",
            "R           fire the P90",
            "L           aim down the sights",
            "Y           reload     X  radio backup",
            "A           open / close a door",
            "START       site map (pauses)",
        };
        bc_text(c, 16, 12, "CONTROLS", C_GREEN, 2);
        for (i = 0; i < 7; i++) bc_text(c, 16, 40 + i * 15, lines[i], C_TEXT, 1);
        bc_text(c, 16, 156, "You are a Site-19 security guard.", C_MUTED, 1);
        bc_text(c, 16, 170, "The site runs whether you watch or not:", C_MUTED, 1);
        bc_text(c, 16, 184, "breaches, riots, Chaos raids. Restock", C_MUTED, 1);
        bc_text(c, 16, 198, "ammunition at the Security office.", C_MUTED, 1);
        return;
    }
    if (g->mode == BC_FP_MAP) {
        bc_text(c, 6, 6, "SITE MAP  (paused)", C_TEXT, 1);
        draw_map(g, c, MAP_X, MAP_Y, MAP_W, MAP_H, 2, 1);
        if (g->mapPick >= 0) {
            int n = room_threat(g, g->mapPick);
            if (n) snprintf(buf, sizeof buf, "%s - %d threat%s", BC_ROOM[g->mapPick].name, n, n > 1 ? "s" : "");
            else snprintf(buf, sizeof buf, "%s - %d staff", BC_ROOM[g->mapPick].name, bc_humans_at(&g->sim, g->mapPick));
            bc_text(c, 6, 222, buf, C_FOCUS, 1);
        } else {
            bc_text(c, 6, 222, "Tap a room. Red: trouble", C_MUTED, 1);
        }
        bc_fill(c, 236, 214, 80, 22, C_PANEL);
        bc_frame(c, 236, 214, 80, 22, C_EDGE, 1);
        bc_text(c, 252, 222, "RESUME", C_TEXT, 1);
        return;
    }
    /* status strip */
    bc_clock(g->sim.tick, clock);
    snprintf(buf, sizeof buf, "DAY %d %s  HP %d  %s", g->sim.day, clock, (int)(g->hp + .5f), BC_ROOM[g->walker.room].name);
    bc_text(c, 6, 7, buf, g->hp > 35 ? C_TEXT : C_RED, 1);
    bc_fill(c, 0, BC_FP_LOOK_TOP - 1, c->w, 1, C_EDGE);
    /* look pad: a faint grid that drifts with the view */
    bc_fill(c, 0, BC_FP_LOOK_TOP, c->w, BC_FP_LOOK_BOTTOM - BC_FP_LOOK_TOP, C_PAD);
    {
        int shift = (int)(g->walker.yaw / STYLUS_TURN) % 32, vshift = (int)(-g->walker.pitch / STYLUS_TURN) % 32;
        for (x = -shift % 32; x < c->w; x += 32)
            if (x >= 0) bc_fill(c, x, BC_FP_LOOK_TOP, 1, BC_FP_LOOK_BOTTOM - BC_FP_LOOK_TOP, C_BG);
        for (y = BC_FP_LOOK_TOP + ((vshift % 32) + 32) % 32; y < BC_FP_LOOK_BOTTOM; y += 32) bc_fill(c, 0, y, c->w, 1, C_BG);
    }
    bc_text(c, 8, BC_FP_LOOK_TOP + 8, g->dragging ? "" : "DRAG TO LOOK", C_DIM, 1);
    /* minimap, top right of the pad */
    bc_fill(c, c->w - 84, BC_FP_LOOK_TOP + 6, 78, 70, C_BG);
    draw_map(g, c, c->w - 82, BC_FP_LOOK_TOP + 8, 8, 8, 1, 0);
    /* the site's radio: the newest events */
    for (i = 0; i < 4; i++) {
        const bc_event *e = bc_event_at(&g->sim, i);
        char line[44];
        int k;
        if (!e) break;
        for (k = 0; k < 43 && e->message[k]; k++) line[k] = e->message[k]; /* no %.43s in the web build's libc */
        line[k] = 0;
        bc_text(c, 6, BC_FP_LOOK_BOTTOM - 14 - i * 12, line, i == 0 ? C_MUTED : C_DIM, 1);
    }
    /* bottom strip: task and the MAP button */
    bc_fill(c, 0, BC_FP_LOOK_BOTTOM, c->w, 1, C_EDGE);
    task_line(g, buf, sizeof buf);
    bc_text(c, 6, BC_FP_LOOK_BOTTOM + 7, buf, buf[0] != 'A' ? C_ORANGE : C_MUTED, 1);
    snprintf(buf, sizeof buf, "%s%s", g->door >= 0 ? "A: door  " : "", g->radioCd > 0 ? "backup coming" : "X: radio backup");
    bc_text(c, 6, BC_FP_LOOK_BOTTOM + 19, buf, C_GREEN, 1);
    bc_fill(c, 252, BC_FP_LOOK_BOTTOM + 4, 64, 28, C_PANEL);
    bc_frame(c, 252, BC_FP_LOOK_BOTTOM + 4, 64, 28, C_EDGE, 1);
    bc_text(c, 273, BC_FP_LOOK_BOTTOM + 14, "MAP", C_TEXT, 1);
}
