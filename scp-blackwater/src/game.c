/* Blackwater: Site 09 - gameplay.
   You are D-0917, a Class-D at Site-09. You are walked to an SCP-173 test when
   the power fails. Get out: a keycard, SCP-914 to refine it, through Heavy
   Containment past SCP-096 and SCP-049, lift the lockdown, restart the
   generator, and leave through Gate A or Gate B with a Level 5 card.
   SCP behaviour follows the SCP Wiki (CC BY-SA 3.0); see CREDITS.txt. */
#include "game.h"

/* ---------------- state ---------------- */
enum { ST_TITLE, ST_PLAY, ST_PAUSE, ST_DEAD, ST_WIN };
static int state = ST_TITLE;

typedef struct {
    V3 pos; float yaw, pitch;
    float hp, stamina, blink, blink_closed, bob, crouch, hurt;
    int room, crouched, flashlight;
    int has_gun, ammo, mags;
    float gun_cool, reload, recoil, flash;
    int medkits, pills;
    int card;              /* keycard level 0..5 */
    int snav;              /* 0 none, 1 S-NAV, 2 S-NAV Ultimate */
    float noise;           /* how loud the player is right now, metres */
    int docs;              /* bitmask of documents read */
    float pd_timer;        /* pocket dimension */
    float cough;
    int menu;              /* SCP-914 intake menu open */
    int seen_east;         /* has crossed SCP-096's room into the east half */
    V3 vel;                /* metres per second */
    float aim_slow;        /* seconds of slower steps after firing */
    float shake, run_fov;  /* camera shake 0..1, widening while running */
    int winded;            /* ran until out of breath: no running until it comes back */
    int met;               /* bitmask of SCPs seen */
    int shots, kills, loads;
    int mags914, kits914;  /* how many of the magazines and kits have been through SCP-914: it won't multiply those again */
} Player;
static Player P;
static float game_time, power_time = -1;
/* difficulty: 0 Safe, 1 Euclid, 2 Keter */
static int difficulty = 1;
static const char *diff_name[] = {"SAFE", "EUCLID", "KETER"};
static const float diff_dmg[] = {0.6f, 1.0f, 1.45f}, diff_rate[] = {1.5f, 1.0f, 0.7f};   /* damage taken; time between visits */
static int autosave_want;     /* save as soon as nothing dangerous is near */
static float autosave_t, saved_t;
static int breached;          /* 0 = normal operations, 1 = containment breach */
static float breach_at = -1;
/* story: the walk to the SCP-173 test and what happens there */
enum { IN_CELL, IN_ESCORT, IN_ENTER, IN_TEST, IN_FREE };
static int intro; static float intro_t;
static float blackout;        /* seconds of total darkness left */
static float pa_cd; static int pa_step;
static int target_room = -1;  /* objective room, shown on the S-NAV */
static int arrow_on; static V3 arrow_at;
static const char *death_cause = "";
static int rooms_crossed;
static float msg_timer; static char msg[256];
static float sub_timer; static char sub[256];
static float showdoc_timer; static int showdoc = -1;
static int show_map;
static float mouse_sens = 0.0025f;
static float ambient_fade = 0;
static float vm_rx = 0, vm_ry = 0, vm_rz = 180;
/* presentation only */
static float frame_dt = 1.0f / 30, fx_time;   /* fx_time also runs on the title and while paused */
static float screen_fade, death_t, lid;       /* fade from black, time since the end, eyelids 0 open .. 1 shut */
static float bright_adj = 1.0f;
static int grain_on = 1;     /* off by default with -low */
static void gfx_init(void);

/* ---------------- NPCs ---------------- */
enum { N_173, N_106, N_049, N_0492, N_096, N_939, N_GUARD, N_MTF, N_CLASSD, N_CORPSE, N_STAFF };
typedef struct {
    int kind, alive, room, clip, path_door;
    V3 pos, target, wp;
    float yaw, anim, hp, timer, timer2, speed, think, voice_cd, step_cd;
    float side, side_t;       /* sidestepping round furniture: which way, and for how much longer */
    float stall; V3 mark;     /* how long it has stayed within a metre of mark while walking */
    int state, voice, seen_player;
    Model *model;
    GLuint skin;              /* texture override (researchers reuse the D-class rig) */
    float tint[3];
    int route[8], nroute, ridx; /* rooms walked in a loop during normal operations */
    int contained;            /* SCP still in its chamber */
    float rise_at;            /* corpse touched by SCP-049 rises as 049-2 */
    int script;               /* part of the opening scene */
    float aware;              /* 0..1: how sure a guard is that it saw you */
    float lost_t;             /* seconds since it last saw you */
    int foe, burst;           /* the anomaly it is dealing with (npc index, -1 none); rounds left in the burst */
    float foe_t, line_cd;
} Npc;
#define MAX_NPC 72
static Npc npc[MAX_NPC];
static int nnpc;
static Model *m173, *m049, *m096, *m106, *m939, *mmtf, *mguard, *mclassd, *m0492, *mp90;
enum { SC_NONE, SC_ESCORT, SC_DA, SC_DB, SC_RESEARCHER, SC_VICTIM };
static Npc *n173, *n096, *n049, *n106;

typedef struct { int kind; V3 pos; int taken; int room; int val; int spare; } Item;   /* spare: the replacement keycard */
enum { I_CARD, I_SNAV, I_P90, I_AMMO, I_MEDKIT, I_DOC, I_PILL };
#define MAX_ITEMS 96
static Item items[MAX_ITEMS]; static int nitems;

static GLuint T_scientist, T_stone, T_rebar, T_paint, T_score, T_mask035, T_914, T_steel, T_dark, T_hazard, T_face079, T_flesh;

/* fixed places */
static int r_gen, r_096, r_106, r_049, r_173, r_obs173, r_012, r_035, r_914, r_079, r_tesla, r_controls, r_1162, r_chkA, r_chkB, r_obs049, r_chief;
static int door_cell, door_173, door_049;
static V3 esc_point;
static int gen_on, tesla_vert;
static float tesla_t; static int tesla_voice = -1;
static int amb_voice = -1, alarm_voice = -1, s096_voice = -1, s106_voice = -1;
static float amb_cd, s079_cd, s106_cd, mtf_cd, flicker, alarm_left, s035_cd;
static int mtf_spawned;
static int r_femur, pd_on, s106_done, s106_first, s079_deal, s079_talk, ev_dark, mtf_line173, gate_team;
static float femur_t, shot_t; static V3 shot_at;   /* the last gunfire anyone heard */
static int r_maint, r_exciter, door_096w, exciter_on, r_l4, r_l5;
/* SCP-173 after the test: 0 not met again yet, 1 met; cd until it may turn up again */
static int s173_met, s173_hcz; static float s173_cd, s173_unseen; static int last_room = -1, pd_from = -1;
/* SCP-914 */
static int s914_setting = 3;   /* 0 rough .. 4 very fine */
static int card_item = -1;   /* carrying no keycard: one the player can get to (see card_failsafe) */
static int s914_kind = -1, s914_val; static float s914_run; static float s1162_cd;
static const char *k914[] = {"ROUGH", "COARSE", "1:1", "FINE", "VERY FINE"};

/* ---------------- sounds / text ---------------- */
static int S(const char *n) { return snd_load(n); }
static void say(const char *s, float t) { strncpy(sub, s, 255); sub[255] = 0; sub_timer = t; }
static void message(const char *s) { strncpy(msg, s, 255); msg[255] = 0; msg_timer = 4.0f; }

/* ---------------- documents (written for this game, summarising the SCP Wiki) ---------------- */
static const char *docs[] = {
 "SCP-173  (Euclid)\nConcrete and rebar figure with spray-paint\nmarkings. It cannot move while in direct\nline of sight. Keep eye contact at all\ntimes and warn colleagues before you blink.\nIt kills by breaking the neck.",
 "SCP-106  (Keter)\nAn elderly humanoid that corrodes what it\ntouches. It passes through solid matter and\ndrags victims into a 'pocket dimension'.\nIt is slow. Do not let it reach you - run,\nand keep running.",
 "SCP-049  (Euclid)\nHumanoid in plague-doctor dress. It believes\nit is curing 'the Pestilence'. A touch stops\nthe heart; it then 'treats' the corpse,\nwhich rises as SCP-049-2. It is articulate,\nunhurried, and opens doors.",
 "SCP-096  (Euclid)\nPale, emaciated humanoid. Viewing its FACE,\neven in a picture, triggers a minute or two\nof distress, then it runs to the viewer at\nextreme speed through anything in its way.\nNever look at its face. Walk behind it.",
 "SCP-939  (Keter)\nPack predators, eyeless, hunting by sound.\nThey imitate the voices of people they\nhave killed to lure prey. Move slowly and\nquietly in the power wing. Crouch.",
 "SCP-079  (Euclid)\nA sentient AI on an old microcomputer, kept\noff the network. During a breach it reaches\nthe door controllers. Expect doors to lock\nand lights to fail at random.",
 "SCP-914  (Safe) - operator card\nPut an item in the intake, set the dial,\nwind the key, collect from the output.\n ROUGH / COARSE  break things down\n 1:1             an equivalent item\n FINE            an improved item - a keycard\n                 comes back one level higher\n VERY FINE       unpredictable",
 "SITE-09 BREACH PROTOCOL\nOn a breach Heavy Containment locks down.\nCheckpoint B to the Entrance Zone opens only\nwhen the lockdown is lifted at Containment\nControls (Level 4) AND main power runs (the\nGenerator, power wing). Gates A and B need\nmain power and a Level 5 card.",
 "SCP-012  (Euclid)\nAn unfinished musical score. People near it\nfeel compelled to finish it in their own\nblood. Do not approach. Look away and leave.",
 "SCP-035  (Keter)\nA porcelain comedy mask weeping a corrosive\nfluid. It speaks to anyone nearby and asks\nto be worn. Whoever wears it is no longer\nthemselves. Do not listen.",
 "SCP-1162  (Euclid)\nA 20 cm hole in a wall. Reach in and you pull\nout a random small object. Take without\ngiving and it takes from you instead.",
 "SCP-500  (Safe)\nRed pills in a jar. One pill cures any\ndisease and heals any wound within two hours.\n47 remain. Use is restricted to O5 approval.",
 "MEMO - KEYCARD ACCESS\nL1 offices, labs   L2 records, storage\nL3 checkpoints, Heavy Containment chambers\nL4 Containment Controls, armouries\nL5 gates.  Cards found loose are to be handed\nto security. Do NOT put cards in SCP-914.",
 "SCP-008  (Keter)\nA prion that reanimates its hosts. Stored in\nsealed tanks in Heavy Containment. If the\nfiltration alarm sounds, leave the area.",
};
#define NDOCS (int)(sizeof docs / sizeof docs[0])
enum { D173, D106, D049, D096, D939, D079, D914, DPROTO, D012, D035, D1162, D500, DCARD, D008 };

/* ---------------- helpers ---------------- */
static float dead_fall(void) { float t; if (state != ST_DEAD) return 0; t = clampf(death_t / 0.75f, 0, 1); return t * t; }   /* the camera drops to the floor */
static V3 eye_pos(void) { return v3(P.pos.x, P.pos.y + (1.62f - 0.67f * P.crouch) * (1 - 0.86f * dead_fall()) + sinf(P.bob * 2) * 0.03f, P.pos.z); }
static V3 fwd3(void) { return v3(sinf(P.yaw) * cosf(P.pitch), sinf(P.pitch), -cosf(P.yaw) * cosf(P.pitch)); }
static int test_has(const char *k) { return g_test_script && strstr(g_test_script, k) != NULL; }
static int zone_of(int r) { int y; if (r < 0) return -1; y = map_room_def(r)->y; return y <= 12 ? 0 : y <= 28 ? 1 : 2; }   /* 0 EZ 1 HCZ 2 LCZ */
static int east_half(int r) { return r >= 0 && zone_of(r) == 1 && map_room_def(r)->x >= 23; }

static Npc *spawn(int kind, int room, V3 pos) {
    Npc *n;
    if (nnpc >= MAX_NPC) return NULL;
    n = &npc[nnpc++];
    memset(n, 0, sizeof *n);
    n->kind = kind; n->alive = 1; n->room = room; n->pos = pos; n->target = pos; n->voice = -1; n->path_door = -1; n->foe = -1; n->lost_t = 99;
    n->yaw = frand() * 6.28f; n->anim = frand() * 5;
    n->tint[0] = n->tint[1] = n->tint[2] = 1;
    switch (kind) {
    case N_049: n->model = m049; n->hp = 1e9f; break;
    case N_0492: n->model = m0492; n->hp = 70; break;
    case N_096: n->model = m096; n->hp = 1e9f; break;
    case N_106: n->model = m106; n->hp = 1e9f; break;
    case N_939: n->model = m939; n->hp = 140; break;
    case N_GUARD: n->model = mguard; n->hp = 70; break;
    case N_MTF: n->model = mmtf; n->hp = 110; break;
    case N_STAFF: n->model = mclassd; n->hp = 40; n->skin = T_scientist; break;
    case N_CLASSD: n->model = mclassd; n->hp = 40; break;
    case N_CORPSE: n->model = mguard; n->hp = 0; n->alive = 0; break;
    case N_173: n->model = NULL; n->hp = 1e9f; break;
    }
    return n;
}
/* a body on the floor: look 0 guard, 1 researcher, 2 Class-D */
static Npc *corpse(int room, V3 pos, int look) {
    Npc *n = spawn(N_CORPSE, room, pos);
    if (!n) return NULL;
    if (look == 1) { n->model = mclassd; n->skin = T_scientist; }
    if (look == 2) n->model = mclassd;
    return n;
}
static void kill_npc(Npc *v) { v->alive = 0; v->kind = N_CORPSE; v->script = 0; v->anim = 0; }
/* things on the floor must not end up inside furniture or a wall: the nearest clear spot in the room */
static V3 clear_spot(int room, V3 p) {
    int i, k;
    for (i = 0; i <= 12; i++) for (k = 0; k < (i ? 16 : 1); k++) {
        V3 q = vadd(p, v3(cosf(k * PI / 8) * i * 0.25f, 0, sinf(k * PI / 8) * i * 0.25f)), t = q;
        if (room >= 0 && room_at(q) != room) continue;
        collide_move(&t, 0.2f, 1);
        if (dist2d(t, q) < 0.001f) return q;
    }
    return p;
}
static Item *add_item(int kind, int room, V3 pos, int val) {
    int i;
    Item *it;
    for (i = 0; i < nitems && !items[i].taken; i++) ;   /* reuse the slot of something picked up */
    if (i == MAX_ITEMS) {   /* full: a keycard or S-NAV still gets in, in place of some consumable */
        if (kind != I_CARD && kind != I_SNAV) return NULL;
        for (i = 0; i < nitems && items[i].kind != I_MEDKIT && items[i].kind != I_AMMO && items[i].kind != I_PILL; i++) ;
        if (i == nitems) return NULL;
    } else if (i == nitems) nitems++;
    it = &items[i];
    it->kind = kind; it->room = room; it->pos = pos.y < 0.1f ? clear_spot(room, pos) : pos; it->taken = 0; it->val = val; it->spare = 0;
    return it;
}

/* A body lies about 1.8 m along the floor, back from where it stood. */
static V3 body_axis(const Npc *n) { return v3(-sinf(n->yaw), 0, cosf(n->yaw)); }
static int body_clear(const Npc *n, V3 p, V3 d) {
    int i, k;
    for (k = 0; k < 7; k++) {
        V3 q = vadd(p, vmul(d, -0.35f + k * 0.3f)), t = q;
        if (room_at(q) != n->room) return 0;
        collide_move(&t, 0.3f, 1);
        if (dist2d(t, q) > 0.001f) return 0;
        for (i = 0; i < nitems; i++) if (!items[i].taken && dist2d(items[i].pos, q) < 0.68f) return 0;
    }
    return 1;
}
/* turn it, and if need be move it, until none of it is in furniture, in a wall or on top of something */
static void lay_body(Npc *n) {
    V3 home;
    float yaw;
    int i;
    if (!n) return;
    home = n->pos; yaw = n->yaw;
    for (i = 0; i < 240; i++) {
        V3 p = home;
        if (i < 16) n->yaw = yaw + i * PI / 8;
        else {
            float a = frand() * 2 * PI, r = 0.25f + (i / 16) * 0.2f;
            p = vadd(home, v3(cosf(a) * r, 0, sinf(a) * r));
            n->yaw = frand() * 2 * PI;
        }
        if (body_clear(n, p, body_axis(n))) { n->pos = p; return; }
    }
    n->yaw = yaw;
}
/* a spot on the floor next to a body, for what it was carrying */
static V3 beside_body(const Npc *n, float along, float y) {
    V3 d = body_axis(n), q = n->pos;
    int k;
    for (k = 0; k < 2; k++) {
        float off = k ? -0.7f : 0.7f;
        V3 t;
        q = vadd(n->pos, v3(d.x * along + d.z * off, 0, d.z * along - d.x * off));
        t = q;
        collide_move(&t, 0.2f, 1);
        if (room_at(q) == n->room && dist2d(t, q) < 0.001f) break;
    }
    return v3(q.x, y, q.z);
}

/* a room by id ("L4") or by its full name ("Watch desk") */
static int R(const char *id) {
    int i = room_by_id(id);
    if (i >= 0) return i;
    for (i = 0; i < nrooms; i++) if (!strcmp(map_room_def(i)->name, id)) return i;
    return -1;
}
static V3 at(const char *room, float dx, float y, float dz) { int r = R(room); V3 c = room_center(r < 0 ? 0 : r); return v3(c.x + dx, y, c.z + dz); }
/* One problem at a time: SCP-173, SCP-106 and SCP-079 check this before they turn up. */
static float calm_t;   /* seconds since the last of it was over */
static int in_trouble(void) {
    return n106->alive || femur_t > 0 || (n173->alive && n173->state < 7 && !n173->contained) || (n096->alive && n096->state) ||
           (n049->alive && n049->state == 1 && !n049->contained && dist2d(n049->pos, P.pos) < 24);
}
static int s106_due(void) { return breached && intro == IN_FREE && !s106_done && !n106->alive && femur_t <= 0 && s106_cd < 1; }

static int one_of(const char *rooms) {   /* a random room out of 'A|B|C' */
    char b[256], *t; int r[16], n = 0;
    strncpy(b, rooms, 255); b[255] = 0;
    for (t = strtok(b, "|"); t && n < 16; t = strtok(NULL, "|")) if (R(t) >= 0) r[n++] = R(t);
    return n ? r[rand() % n] : -1;
}
/* lay n of something in different rooms out of a list */
static void scatter(int kind, int n, const char *rooms) {
    int used[8], i, k, tries;
    for (i = 0; i < n && i < 8; i++) {
        int r = -1;
        for (tries = 0; tries < 80; tries++) { r = one_of(rooms); for (k = 0; k < i && used[k] != r; k++) ; if (k == i) break; }
        used[i] = r;
        if (r >= 0) add_item(kind, r, v3(room_center(r).x + frand() * 2 - 1, 0.02f, room_center(r).z + frand() * 2 - 1), 0);
    }
}
static void item_in(int kind, const char *room, float dx, float y, float dz, int val) { int r = R(room); if (r >= 0) add_item(kind, r, at(room, dx, y, dz), val); }
static int door_between(int a, int b) {
    int k;
    for (k = 0; k < rooms[a].ndoors; k++) { Door *D = &doors[rooms[a].doors[k]]; if ((D->a == b || D->b == b) && D->type != E_WINDOW) return rooms[a].doors[k]; }
    return -1;
}
/* the door of a room that is not a window, preferring one into a hallway */
static int door_of(int r) {
    int k, best = -1;
    for (k = 0; k < rooms[r].ndoors; k++) {
        Door *D = &doors[rooms[r].doors[k]];
        int o = D->a == r ? D->b : D->a;
        if (D->type == E_WINDOW) continue;
        if (rooms[o].corridor) return rooms[r].doors[k];
        best = rooms[r].doors[k];
    }
    return best;
}
static V3 door_side_point(int d, int room, float dist) {
    Door *D = &doors[d];
    V3 c = room_center(room), dir = vsub(c, D->pos);
    if (D->vertical) dir = v3(dir.x > 0 ? 1.0f : -1.0f, 0, 0); else dir = v3(0, 0, dir.z > 0 ? 1.0f : -1.0f);
    return vadd(D->pos, vmul(dir, dist));
}

/* ---------------- setup ---------------- */
static Npc *staff(int kind, const char *room, const char *route) {
    /* route: '|' separated room names walked in a loop */
    int r = R(room);
    Npc *n;
    char buf[160], *t;
    if (r < 0) return NULL;
    n = spawn(kind, r, room_random_point(r, 1.5f));
    if (!n || !route) return n;
    strncpy(buf, route, 159); buf[159] = 0;
    for (t = strtok(buf, "|"); t && n->nroute < 8; t = strtok(NULL, "|")) { int q = R(t); if (q >= 0) n->route[n->nroute++] = q; }
    n->ridx = rand() % (n->nroute ? n->nroute : 1);
    return n;
}
static Npc *find_script(int sc) { int i; for (i = 0; i < nnpc; i++) if (npc[i].script == sc && npc[i].alive) return &npc[i]; return NULL; }

static void find_rooms(void) {
    int i;
    r_gen = R("Generator"); r_096 = R("SCP-096 containment"); r_106 = R("SCP-106 Pressure pit"); r_049 = R("SCP-049 chamber");
    r_173 = R("SCP-173 chamber"); r_obs173 = R("Observation 173"); r_012 = R("SCP-012 room"); r_035 = R("SCP-035 chamber");
    r_914 = R("Lab 02 - SCP-914"); r_079 = R("SCP-079 chamber"); r_tesla = R("Tesla gate"); r_controls = R("Containment Controls");
    r_1162 = R("SCP-1162 room"); r_chkA = R("Checkpoint A"); r_chkB = R("Checkpoint B"); r_obs049 = R("Observation 049"); r_chief = R("Security chief");
    r_femur = R("Femur breaker"); r_maint = R("H23"); r_exciter = R("Exciter room");
    door_096w = -1;
    for (i = 0; i < rooms[r_096].ndoors; i++) { int d = rooms[r_096].doors[i]; if (doors[d].pos.x < room_center(r_096).x) door_096w = d; }
}

static void new_game(void) {
    int i;
    Npc *n;
    V3 c;
    memset(&P, 0, sizeof P);
    P.room = map_start_room; P.pos = room_center(P.room); P.yaw = 0;
    P.hp = 100; P.stamina = 1; P.blink = 1; P.flashlight = 0;
    g_flags = F_POWER; g_card = 0; game_time = 0; power_time = 0; gen_on = 1; rooms_crossed = 0;
    breached = 0; breach_at = -1; intro = IN_CELL; intro_t = 0; blackout = 0; pa_cd = 30; pa_step = 0;
    mtf_spawned = 0; s106_cd = 1e9f; s079_cd = 1e9f; mtf_cd = 0; amb_cd = 25; flicker = 0; ambient_fade = 1; alarm_left = 0; s035_cd = 0;
    calm_t = 0; s173_met = 0; s173_hcz = 0; s173_cd = 0; s173_unseen = 0; last_room = P.room;
    s914_kind = -1; s914_run = 0; card_item = -1; s914_setting = 2; s1162_cd = 0; exciter_on = 0;
    pd_on = 0; s106_done = s106_first = 0; s079_deal = s079_talk = 0; ev_dark = 0; mtf_line173 = 0; gate_team = 0; femur_t = 0; shot_t = 99;
    autosave_want = 0; autosave_t = 0; saved_t = 0;
    show_map = 0; showdoc = -1; msg_timer = sub_timer = 0; arrow_on = 0;
    screen_fade = g_test_script && !test_has("fade") ? 0 : 1; death_t = 0; lid = 0;
    snd_stop_all(); amb_voice = alarm_voice = s096_voice = s106_voice = tesla_voice = -1;
    for (i = 0; i < ndoors; i++) { doors[i].open = doors[i].target = doors[i].type == E_HALL; doors[i].broken = 0; doors[i].lock079 = 0; doors[i].autoclose = 0; doors[i].script_lock = 0; }
    for (i = 0; i < nrooms; i++) rooms[i].visited = 0;
    rooms[P.room].visited = 1;
    nnpc = 0; nitems = 0;

    find_rooms();
    door_cell = door_of(P.room); door_173 = door_of(r_173); door_049 = door_of(r_049);
    esc_point = door_side_point(door_173, doors[door_173].a == r_173 ? doors[door_173].b : doors[door_173].a, 1.8f);
    tesla_vert = 0;
    for (i = 0; i < rooms[r_tesla].ndoors; i++) { Door *D = &doors[rooms[r_tesla].doors[i]]; if (D->type != E_HALL) tesla_vert = !D->vertical; }

    /* the cell doors stay shut until security comes for you */
    doors[door_cell].script_lock = 1;
    doors[door_of(R("Cell 3"))].script_lock = 1; doors[door_of(R("Cell 5"))].script_lock = 1;
    doors[door_173].script_lock = 1;

    /* --- the anomalies --- */
    c = room_center(r_173);
    n173 = spawn(N_173, r_173, vadd(c, v3(0, 0, -2.6f))); n173->yaw = PI; n173->contained = 1;
    n096 = spawn(N_096, r_096, vadd(room_center(r_096), v3(0.3f, 0, 3.7f))); n096->yaw = PI;   /* hunched at the south wall, face to it */
    n049 = spawn(N_049, r_049, room_center(r_049)); n049->contained = 1;
    n = spawn(N_939, R("Turbine hall"), at("Turbine hall", 0, 0, 1.5f)); n->contained = 1;
    n = spawn(N_939, R("Capacitor bank"), at("Capacitor bank", 0, 0, 1.0f)); n->contained = 1;
    n106 = spawn(N_106, r_106, room_center(r_106)); n106->alive = 0;

    /* --- the opening scene --- */
    n = spawn(N_GUARD, -1, door_side_point(door_cell, doors[door_cell].a == P.room ? doors[door_cell].b : doors[door_cell].a, 1.6f));
    n->script = SC_ESCORT; n->yaw = PI; n->room = room_at(n->pos);
    n = spawn(N_CLASSD, R("Cell 3"), room_center(R("Cell 3"))); n->script = SC_DA;
    n = spawn(N_CLASSD, R("Cell 5"), room_center(R("Cell 5"))); n->script = SC_DB;
    n = spawn(N_STAFF, r_obs173, v3(rooms[r_obs173].x0 + 1.2f, 0, room_center(r_obs173).z)); n->script = SC_RESEARCHER; n->yaw = -PI / 2;

    /* --- the site going about its morning (Light Containment) --- */
    staff(N_GUARD, "Watch desk", NULL)->pos = at("Watch desk", -1.5f, 0, -2.0f);
    staff(N_GUARD, "Mess hall", "Mess hall|Day room|Clinic|Kitchen|Laundry");
    staff(N_GUARD, "Checkpoint A", NULL);
    staff(N_STAFF, "Lab 02 - SCP-914", "Lab 02 - SCP-914|Chemistry lab|R9|Archive");
    staff(N_STAFF, "Genetics lab", "Genetics lab|Lab storage|Admin offices");
    staff(N_STAFF, "Admin offices", NULL);
    staff(N_STAFF, "Chemistry lab", "Chemistry lab|R9|R1");
    staff(N_CLASSD, "Mess hall", NULL); staff(N_CLASSD, "Mess hall", NULL);
    staff(N_CLASSD, "Day room", "Day room|Laundry|Showers|Lockers");
    staff(N_CLASSD, "Kitchen", NULL);
    staff(N_CLASSD, "Janitor", "Janitor|L12|Holding");
    /* Heavy Containment and the Entrance Zone */
    staff(N_STAFF, "Medical bay", "Medical bay|Observation 049|Low-risk storage");
    staff(N_STAFF, "Security wing", "Security wing|Low-risk storage");
    staff(N_STAFF, "Sample prep", "Sample prep|Isolation hall|Maintenance tunnel");
    staff(N_GUARD, "Guard post", NULL);
    staff(N_GUARD, "Security HQ", "Security HQ|Reception|Lobby|Offices");
    staff(N_GUARD, "Lobby", NULL);
    staff(N_STAFF, "Offices", "Offices|Infirmary|Staff Mess|Conference room");
    staff(N_STAFF, "Reception", NULL);

    /* --- things lying about from the start --- */
    item_in(I_DOC, "Observation 173", 1.5f, 0.02f, 1.5f, D173);
    item_in(I_DOC, "Lab 02 - SCP-914", -5.0f, 0.02f, 4.0f, D914);
    item_in(I_DOC, "R1", 1, 0.02f, 1, DCARD);
    item_in(I_DOC, "Admin offices", -2.5f, 0.02f, 2.5f, DPROTO);
    item_in(I_DOC, "S7", 0, 0.02f, 1, D1162);
    item_in(I_DOC, "Archive", 0, 0.02f, 1, D012);
    item_in(I_DOC, "Femur breaker", 0, 0.02f, 1, D106);
    item_in(I_DOC, "Observation 096", 0, 0.02f, 1, D096);
    item_in(I_DOC, "Observation 049", 1.5f, 0.02f, 1.5f, D049);
    item_in(I_DOC, "Turbine hall", -2, 0.02f, -2.5f, D939);
    item_in(I_DOC, "Containment Controls", 2, 0.02f, 2, D079);
    item_in(I_DOC, "Isolation hall", 0, 0.02f, 1, D035);
    item_in(I_DOC, "Specimens", 1, 0.02f, 1, D500);
    item_in(I_DOC, "Washdown", 0, 0.02f, 1, D008);
    {   /* somebody in Light Containment left an S-NAV behind; where changes every run */
        int r = one_of("Admin offices|Lab storage|R9|Archive|Interrogation|L12");
        if (r == R("Admin offices")) item_in(I_SNAV, "Admin offices", 1.5f, 0.82f, -3.0f, 1);
        else add_item(I_SNAV, r, vadd(room_center(r), v3(0.8f, 0.02f, 0.6f)), 1);
    }
    item_in(I_MEDKIT, "Clinic", 1, 0.55f, -2.3f, 0);   /* one where you'd look, the rest wherever they were dropped */
    item_in(I_MEDKIT, "Infirmary", 0, 0.55f, -2.3f, 0);
    scatter(I_MEDKIT, 1, "Clinic|Kitchen|Showers|Lab storage|Day room|Janitor");
    scatter(I_MEDKIT, 2, "Medical bay|Supply room|Washdown|Guard post|Low-risk storage|Decon|Transfer bay");
    scatter(I_PILL, 1, "Specimens|Sample prep|Isolation Cells|Medical bay");
    scatter(I_AMMO, 2, "Security wing|Guard post|Transfer bay|Medical bay|Supply room|Isolation hall");
    item_in(I_AMMO, "Heavy armory", 1, 0.02f, 0, 0);
    item_in(I_P90, "Armory", 0, 0.02f, 1.5f, 0);
    item_in(I_AMMO, "Armory", 1, 0.02f, 0, 0);
    item_in(I_AMMO, "Security HQ", -2, 0.02f, 1.5f, 0);
    {   /* the Level 5 card is in one of the senior offices; which one changes every run */
        static const char *c5[] = {"Security chief", "Director's office", "Security HQ", "Server room", "Conference room", "Dispatch", "Briefing room", "Deep archive"};
        int k = rand() % 8;   /* the first four have a desk for it */
        r_l5 = R(c5[k]);
        if (k < 4) item_in(I_CARD, c5[k], -1.2f, 0.82f, -1.8f, 5);
        { Npc *b = corpse(r_l5, at(c5[k], 0.8f, 0, 0.6f), 0); lay_body(b); if (k >= 4 && b) add_item(I_CARD, r_l5, beside_body(b, 0.5f, 0.03f), 5); else if (k >= 4) item_in(I_CARD, c5[k], 0, 0.03f, 0, 5); }
        item_in(I_DOC, c5[(k + 1) % 4], 0.5f, 0.02f, 0.5f, DCARD);
    }

    amb_voice = snd_play(S("amb_vent"), 0.25f, 0, 1);
    state = ST_PLAY;
    plat_set_mouse_capture(1);
}

void game_init(void) {
    static const char *preload[] = {"step1","step2","step3","step4","run1","run2","run3","metal1","metal2","door_open1","door_open2","door_close1","door_close2","heavy_open","heavy_close","door_error","keycard","keycard_bad","button","lever","pickup","pickup2","alarm","alarm2","gunshot","gunshot2","bullet_hit","bullet_miss","bodyfall","generator","lightswitch","s173_drag","s173_rattle","s173_snap1","s173_snap2","s173_snap3","s106_laugh","s106_breath","s106_corrode1","s106_decay","s106_wall","s049_spot1","s049_spot2","s049_spot3","s049_search1","s049_search2","s049_kidnap","s0492_breath","s096_cry","s096_trigger","s939_lure1","s939_lure2","s939_lure3","s939_alert","s939_attack","s079_broadcast1","s079_broadcast2","door_079","mtf_announce","mtf_spot1","mtf_spot2","mtf_stop1","mtf_classd","mtf_search1","mtf_search2","mtf_lost","mtf_terminated","pl_damage1","pl_damage2","pl_breath","pl_heart","amb1","amb2","amb3","amb4","amb5","amb_vent","amb_drone","horror1","horror2","horror3","horror4","blackout","tesla_idle","tesla_windup","tesla_shock","siren","s012_speech","s914_open","s914_close","s914_refine","s914_use","light1","light2","light3","intro_horror","door_sparks","hiss","pl_cough","mtf_beep",
        "pd_enter","pd_exit","pd_impact","pd_rumble","pd_screech","femur","pd_voices","magnet_up","magnet_down","pl_breath1","pl_breath2","mtf_173a","mtf_173b","mtf_173blink","mtf_173cont","mtf_106a","mtf_106b","mtf_049a","mtf_049b","mtf_0492","mtf_096a","mtf_there1","mtf_there2","mtf_rand1","mtf_rand2","mtf_rand3","mtf_search3","mtf_search4","mtf_lost2","mtf_stop2","mtf_term2","mtf_step","s079_b3","s079_b4","s079_b5","s079_b6","s079_b7","s079_refuse","s096_scream","s939_lure4","s939_lure5","s939_lure6","s939_alert2","s049_spot4","s049_search3","s049_search4","s049_step","slash1","slash2","s939_step1","s939_step2","save","door_173","door_fast","s035_whisper","drip","horror5","horror6","horror7","horror8",
        "z1_1","z1_3","z1_5","z1_7","z1_9","z2_1","z2_3","z2_5","z2_7","z2_9","z3_1","z3_3","z3_5","z3_7","z3_9",
        "m_menu","m_lcz","m_hcz","m_ez","m_pd","m_pdt","m_106","m_049","m_096a","m_096c","m_012","m_914","m_end","m_gate", NULL};
    unsigned char w[16] = {255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255};
    int i;
    glGenTextures(1, &tex_white);
    glBindTexture(GL_TEXTURE_2D, tex_white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, w);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_TEXTURE_2D);
    /* building the world and decoding the sounds takes a while: say so */
    begin_2d(); draw_text(g_win_w / 2.0f - text_width("LOADING...", 2) / 2, g_win_h / 2.0f - 9, 2, "LOADING...", 0.8f, 0.8f, 0.8f, 1); end_2d();
    SwapBuffers(wglGetCurrentDC());
    world_build();
    for (i = 0; preload[i]; i++) S(preload[i]);
    m049 = model_load("scp049"); m096 = model_load("scp096"); m106 = model_load("scp106"); m939 = model_load("scp939");
    mguard = model_load("guard"); mclassd = model_load("classd"); mmtf = model_load("mtf"); m0492 = model_load("zombie");
    if (!mmtf) mmtf = mguard;
    if (!m0492) m0492 = mclassd;
    T_scientist = tex_load("scientist", 1);
    mp90 = model_load("p90");
    m173 = model_load("scp173");   /* optional private add-on; falls back to the built-in figure */
    T_stone = tex_load("bc_stone", 2); T_score = tex_load("bc_score012", 2); T_mask035 = tex_load("bc_mask035", 2); T_914 = tex_load("bc_scp914", 2);
    T_steel = tex_load("bc_steel", 2); T_dark = tex_load("bc_dark", 2);
    T_hazard = tex_load("bc_hazard", 2); T_face079 = tex_load("bc_face079", 2);
    T_rebar = tex_load("bc_rubber", 2); T_paint = tex_load("bc_red", 2); T_flesh = tex_load("bc_green", 2);
    find_rooms();   /* the title screen looks into some of them */
    gfx_init();
    screen_fade = g_test_script ? 0 : 1;
    if (g_lowdetail) grain_on = 0;
    if (g_test_script) new_game();
}

/* ---------------- player damage / death ---------------- */
static void kill_player(const char *cause) {
    if (state != ST_PLAY) return;
    death_cause = cause; state = ST_DEAD; P.hp = 0;
    plat_set_mouse_capture(0);
    snd_play(S("bodyfall"), 0.9f, 0, 0);
}
static void hurt(float d, const char *cause) {
    if (state != ST_PLAY) return;
    P.hp -= d * diff_dmg[difficulty]; P.hurt = 1; P.shake = 1;
    if (P.hp <= 0) kill_player(cause);
    else snd_play(S(rand() & 1 ? "pl_damage1" : "pl_damage2"), 0.8f, 0, 0);
}

/* is a world point on screen and visible to the player? */
static int player_sees(V3 p, float h, float cone) {
    V3 e = eye_pos(), d = vsub(v3(p.x, p.y + h, p.z), e);
    float l = vlen(d);
    if (blackout > 0) return 0;
    if (l < 0.01f) return 1;
    if (vdot(vmul(d, 1 / l), fwd3()) < cone) return 0;
    if (!line_clear(e, p)) return 0;
    return 1;
}

/* ---------------- NPC logic ---------------- */
static int npc_kind_path(int k) {
    switch (k) { case N_173: return 1; case N_049: return 2; case N_096: return 4; case N_939: case N_0492: return 3; default: return 0; }
}

/* walk toward a world target through doors; returns 1 when there */
static int npc_goto(Npc *n, V3 target, float speed, float dt) {
    int tr = room_at(target), cr = room_at(n->pos);
    V3 wp = target, d;
    float l;
    if (cr >= 0) n->room = cr;
    if (tr >= 0 && n->room >= 0 && n->room != tr) {
        int door, card = n->script ? 0 : n->kind == N_MTF ? 6 : n->kind == N_GUARD ? 5 : n->kind == N_STAFF ? 3 : 0;
        if (find_path_next(n->room, tr, card, npc_kind_path(n->kind), &wp, &door)) {
            Door *D = &doors[door];
            if (D->type == E_HALL) wp = door_side_point(door, D->a == n->room ? D->b : D->a, 1.0f);
            else if (dist2d(n->pos, wp) < 0.7f || dist2d(n->pos, D->pos) < 1.0f) {
                /* step through the doorway */
                wp = door_side_point(door, D->a == n->room ? D->b : D->a, 1.2f);
                if (D->open < 0.9f) {
                    if (D->target < 1) {
                        if (n->kind == N_096 && D->type != E_OPEN) { D->broken = 1; snd_play_at(S("door_sparks"), D->pos, 1, 25, 0); }
                        else snd_play_at(S(n->kind == N_173 ? "door_173" : D->heavy ? "heavy_open" : "door_open1"), D->pos, n->kind == N_173 ? 1.0f : 0.8f, n->kind == N_173 ? 28 : 18, 0);
                    }
                    D->target = 1; D->autoclose = 6;
                    if (n->kind == N_096) D->open = 1;
                    if (D->open < 0.75f) return 0;   /* wait for it */
                }
                D->autoclose = 6;
            }
        } else return 0;
    }
    d = vsub(wp, n->pos); d.y = 0; l = vlen(d);
    if (l < 0.3f) return tr == n->room;
    {
        float want = atan2f(d.x, -d.z), turn = angdiff(want, n->yaw);
        n->yaw += clampf(turn, -6 * dt, 6 * dt);
        if (n->kind == N_173) n->yaw = want;
    }
    d = vmul(d, 1 / l);
    {
        /* walking straight into furniture: step aside for a moment, and try the other side if that fails too */
        float step = speed * dt < l ? speed * dt : l;
        V3 old = n->pos;
        if (n->side_t > 0) { n->side_t -= dt; d = v3(-d.z * n->side, 0, d.x * n->side); }
        n->pos = vadd(n->pos, vmul(d, step));
        collide_move(&n->pos, n->kind == N_939 ? 0.45f : 0.3f, n->kind == N_096);
        if (dist2d(old, n->pos) < step * 0.5f) {
            if (n->side == 0) n->side = (rand() & 1) ? 1.0f : -1.0f;
            else if (n->side_t > 0) n->side = -n->side;
            n->side_t = clampf(1.8f / speed, 0.2f, 0.8f);
        }
    }
    /* still getting nowhere after five seconds: let it choose somewhere else to go */
    if (dist2d(n->pos, n->mark) > 1.0f) { n->mark = n->pos; n->stall = 0; }
    else if ((n->stall += dt) > 5) { n->stall = 0; n->think = 0; }
    return 0;
}

static void npc_voice(Npc *n, const char *s, float vol, float range) {
    if (n->voice >= 0 && snd_playing(n->voice)) return;
    n->voice = snd_play_at(S(s), v3(n->pos.x, 1.6f, n->pos.z), vol, range, 0);
}

/* put SCP-173 in a hallway some way off, out of sight, preferably ahead of the player */
/* somebody armed is looking straight at it: that holds it as well as you do, until they blink */
static int watched_by_npc(const Npc *n) {
    int k;
    for (k = 0; k < nnpc; k++) {
        const Npc *v = &npc[k];
        V3 to;
        if (!v->alive || (v->kind != N_GUARD && v->kind != N_MTF) || v->foe < 0 || &npc[v->foe] != n) continue;
        to = vsub(n->pos, v->pos); to.y = 0;
        if (vlen(to) > 16 || vdot(vnorm(to), v3(sinf(v->yaw), 0, -cosf(v->yaw))) < 0.6f) continue;
        if (fmodf(game_time + k * 1.7f, 4.6f) < 0.25f) continue;   /* blinking */
        return 1;
    }
    return 0;
}
static int place_173_near(float dmin, float dmax, int visible) {
    int i, best = -1; float bs = -1e9f;
    V3 f = v3(sinf(P.yaw), 0, -cosf(P.yaw));
    for (i = 0; i < nrooms; i++) {
        V3 c; float d, s;
        if (!rooms[i].corridor || zone_of(i) != zone_of(P.room)) continue;
        if (zone_of(i) == 1 && east_half(i) != east_half(P.room)) continue;
        c = room_center(i); d = dist2d(c, P.pos);
        if (d < dmin || d > dmax) continue;
        if (visible) {   /* right where you'll see it: down the hallway ahead */
            if (!line_clear(v3(c.x, 1.2f, c.z), eye_pos())) continue;
        } else if (line_clear(v3(c.x, 1.2f, c.z), eye_pos()) && player_sees(c, 1.0f, 0.3f)) continue;
        s = vdot(vnorm(vsub(c, P.pos)), f) + frand() * 0.6f;
        if (s > bs) { bs = s; best = i; }
    }
    if (best < 0) return 0;
    n173->pos = room_center(best); n173->room = best; n173->state = 0; n173->timer = -2.5f; n173->contained = 0;
    n173->yaw = atan2f(P.pos.x - n173->pos.x, -(P.pos.z - n173->pos.z));
    s173_unseen = 0;
    snd_play(S(visible ? "horror4" : "horror3"), 0.9f, 0, 0);
    return 1;
}

static void update_173(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    int seen = (P.blink_closed <= 0) && player_sees(n->pos, 1.0f, 0.55f) && d < 30;
    if (n->contained || test_has("freeze")) return;
    n->seen_player = seen;
    if (!seen && n->state < 7 && watched_by_npc(n)) seen = 1;
    if (n->state == 7) {            /* lingering in the observation booth after the test */
        if (!seen) { s173_unseen += dt; if (s173_unseen > 0.15f) { n->state = 8; n->pos = v3(-500, 0, -500); n->room = -1; s173_cd = 1e9f; } }
        else s173_unseen = 0;
        return;
    }
    if (n->state == 8) return;      /* somewhere else in the site */
    /* it wanders off when it has lost you for a while */
    if (!seen && d > 45) { s173_unseen += dt; if (s173_unseen > 40) { n->state = 8; n->pos = v3(-500, 0, -500); n->room = -1; s173_cd = 120 + frand() * 100; return; } }
    else s173_unseen = 0;
    /* and it makes way for SCP-106, once you can't see it go */
    if (!seen && d > 14 && s106_due() && !line_clear(v3(n->pos.x, 1.2f, n->pos.z), eye_pos())) { n->state = 8; n->pos = v3(-500, 0, -500); n->room = -1; s173_cd = 120 + frand() * 100; if (n->voice >= 0) { snd_stop(n->voice); n->voice = -1; } return; }
    /* anyone else standing next to it while you aren't watching */
    if (!seen) {
        int k;
        for (k = 0; k < nnpc; k++) {
            Npc *v = &npc[k];
            if (!v->alive || (v->kind != N_STAFF && v->kind != N_CLASSD && v->kind != N_GUARD && v->kind != N_MTF)) continue;
            if (dist2d(v->pos, n->pos) < 4.0f && frand() < dt * 2) {
                n->pos = vadd(v->pos, vmul(vnorm(vsub(n->pos, v->pos)), 0.7f));
                kill_npc(v);
                snd_play_at(S("s173_snap2"), v->pos, 1, 25, 0);
            }
        }
    }
    {   /* getting close: a sting so it never arrives unannounced */
        static float warn_cd;
        int closing = d < 12 && (n->room == P.room || line_clear(v3(n->pos.x, 1.2f, n->pos.z), eye_pos()));
        warn_cd -= dt;
        if (closing && warn_cd <= 0) {
            static const char *st[] = {"horror1", "horror2", "horror3", "horror4", "horror5", "horror6", "horror7", "horror8"};
            snd_play(S(st[rand() % 8]), 0.8f, 0, 0);
            P.shake = 0.6f;
            snd_play_at(S("s173_rattle"), n->pos, 1, 30, 0);
            warn_cd = 45;
        }
        if (seen) { if (n->timer > 0) n->timer = 0; if (n->voice >= 0) { snd_stop(n->voice); n->voice = -1; } return; }
        n->timer += dt;
        {
            float sp = closing ? 9.0f : difficulty == 2 ? 2.7f : 2.2f;
            V3 old = n->pos;
            if (P.room >= 0) npc_goto(n, P.pos, sp, dt);
            if (dist2d(old, n->pos) > 0.001f && (n->voice < 0 || !snd_playing(n->voice)) && d < 35)
                n->voice = snd_play_at(S("s173_drag"), n->pos, 1.0f, 32, 0);
            if (n->voice >= 0) snd_set_pos(n->voice, n->pos);
        }
    }
    if (dist2d(n->pos, P.pos) < 0.8f && n->timer > 0.3f && state == ST_PLAY) {
        static const char *snaps[] = {"s173_snap1", "s173_snap2", "s173_snap3"};
        snd_play(S(snaps[rand() % 3]), 1, 0, 0);
        kill_player("SCP-173 snapped your neck while you weren't looking.");
    }
}

/* where SCP-106 lets you go: a hallway in the same zone you can get back from */
static void pocket_exit(int from) {
    int i, tries, best = -1;
    for (tries = 0; tries < 400 && best < 0; tries++) {
        i = rand() % nrooms;
        if (!rooms[i].corridor || zone_of(i) != zone_of(from)) continue;
        if (dist2d(room_center(i), room_center(from)) < 15 || dist2d(room_center(i), room_center(from)) > 70) continue;
        if (!room_reachable(i, from, P.card)) continue;
        best = i;
    }
    if (best < 0) best = from;
    P.pos = room_center(best); P.room = best;
}

/* its first appearance: it takes a guard, in front of you */
static int s106_takes_guard(void) {
    int i;
    float best = 1e9f;
    V3 spot = P.pos, f = v3(sinf(P.yaw), 0, -cosf(P.yaw));
    if (P.room < 0 || !rooms[P.room].corridor) return 0;
    for (i = 0; i < nrooms; i++) {
        V3 c = room_center(i); float d = dist2d(c, P.pos);
        if (!rooms[i].corridor || d < 8 || d > 15 || vdot(vnorm(vsub(c, P.pos)), f) < 0.75f || !line_clear(c, P.pos)) continue;
        if (d < best) { best = d; spot = c; }
    }
    if (best > 1e8f) return 0;
    {
        Npc *g = spawn(N_GUARD, room_at(spot), spot);
        if (!g) return 0;
        g->script = SC_VICTIM; g->timer = 0; g->state = 0;
        g->yaw = atan2f(P.pos.x - spot.x, -(P.pos.z - spot.z));
        n106->pos = vadd(spot, vmul(vnorm(vsub(spot, P.pos)), 1.3f));
    }
    return 1;
}
static void s106_leave(Npc *n) {
    n->alive = 0; s106_cd = (240 + frand() * 240) * diff_rate[difficulty];
    snd_play_at(S("s106_wall"), n->pos, 1, 20, 0);
}
static void update_106(Npc *n, float dt) {
    if (!n->alive) {
        if (s106_done) return;
        if (s106_due() && calm_t < 20) return;   /* it waits its turn */
        s106_cd -= dt;
        if (s106_cd <= 0 && !s106_first && s106_cd > -45 && intro == IN_FREE && P.pd_timer <= 0) {   /* wait a while for a good spot for its entrance */
            if (zone_of(P.room) != 1 || !s106_takes_guard()) return;
            s106_first = 1; n->alive = 1; n->state = 1; n->timer = -1.0f; P.shake = 0.7f;
            snd_play(S("horror5"), 0.9f, 0, 0);
            snd_play_at(S("s106_decay"), n->pos, 1, 30, 0);
            say("Guard: What the- it's got my leg! IT'S GOT MY-", 4);
            if (s106_voice >= 0) snd_stop(s106_voice);
            s106_voice = snd_play_at(S("s106_breath"), n->pos, 0.8f, 20, 1);
            return;
        }
        if (s106_cd <= 0 && P.room >= 0 && P.pd_timer <= 0 && intro == IN_FREE) {
            s106_first = 1;
            float a = frand() * 6.28f;
            n->alive = 1; n->state = 1; n->timer = 0;
            n->pos = vadd(P.pos, v3(sinf(a) * 7, 0, cosf(a) * 7));
            snd_play(S("s106_laugh"), 0.9f, 0, 0);
            snd_play_at(S("s106_decay"), n->pos, 1, 25, 0);
            say("[a wet, rasping laugh - something is coming up through the floor]", 3.5f);
            if (s106_voice >= 0) snd_stop(s106_voice);
            s106_voice = snd_play_at(S("s106_breath"), n->pos, 0.8f, 20, 1);
        }
        return;
    }
    n->timer += dt;
    if (n->state == 1) { if (n->timer > 3.0f) n->state = 2; }
    else if (n->state == 2) {
        V3 d = vsub(P.pos, n->pos);
        float l = vlen(d);
        n->yaw = atan2f(d.x, -d.z);
        if (l > 0.1f) n->pos = vadd(n->pos, vmul(d, (difficulty == 2 ? 1.75f : 1.5f) * dt / l));  /* through walls */
        {   /* anyone it passes goes with it */
            int k;
            for (k = 0; k < nnpc; k++) if (npc[k].alive && !npc[k].script && (npc[k].kind == N_GUARD || npc[k].kind == N_MTF || npc[k].kind == N_STAFF || npc[k].kind == N_CLASSD) && dist2d(npc[k].pos, n->pos) < 0.8f) {
                snd_play_at(S("s106_corrode2"), n->pos, 1, 20, 0);
                npc[k].script = SC_VICTIM; npc[k].timer = 0;
            }
        }
        if (l < 0.9f && P.pd_timer <= 0) {
            snd_play(S("s106_corrode1"), 1, 0, 0);
            snd_play(S("pd_enter"), 0.9f, 0, 0);
            hurt(20, "SCP-106 dragged you into its pocket dimension.");
            if (state == ST_PLAY) { P.pd_timer = 1.7f; pd_from = P.room; }
            n->alive = 0; s106_cd = (300 + frand() * 240) * diff_rate[difficulty];
        }
        if (n->alive && femur_t <= 0 && (n->timer > 55 || dist2d(n->pos, P.pos) > 40)) s106_leave(n);
    }
    if (!n->alive && s106_voice >= 0) { snd_stop(s106_voice); s106_voice = -1; }
    if (s106_voice >= 0) snd_set_pos(s106_voice, n->pos);
}

static void update_049(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    int sees = d < 20 && line_clear(n->pos, P.pos);
    if (n->contained || !breached) { n->clip = 0; return; }
    if (sees) { n->target = P.pos; n->state = 1; n->timer = 8; }
    else {
        /* it "cures" anyone it can reach; the corpse rises as SCP-049-2 */
        int k;
        for (k = 0; k < nnpc; k++) {
            Npc *v = &npc[k];
            if (!v->alive || v->script || (v->kind != N_STAFF && v->kind != N_CLASSD && v->kind != N_GUARD && v->kind != N_MTF)) continue;
            if (dist2d(v->pos, n->pos) < 12 && line_clear(v->pos, n->pos)) {
                n->clip = 1;
                npc_goto(n, v->pos, 1.75f, dt);
                if (dist2d(v->pos, n->pos) < 0.9f) {
                    kill_npc(v); v->rise_at = game_time + 25;
                    npc_voice(n, "s049_kidnap", 1, 20);
                }
                if (n->voice >= 0) snd_set_pos(n->voice, v3(n->pos.x, 1.6f, n->pos.z));
                return;
            }
        }
    }
    n->voice_cd -= dt;
    if (n->state == 1) {
        n->clip = 1;
        npc_goto(n, n->target, difficulty == 2 ? 2.05f : 1.8f, dt);
        if (sees && n->voice_cd <= 0) {
            static const char *v[] = {"s049_spot1", "s049_spot2", "s049_spot3", "s049_spot4"};
            npc_voice(n, v[rand() % 4], 1, 22); n->voice_cd = 9;
            if (!n->seen_player) say("SCP-049: \"Ah. Another one. I sense the Pestilence in you. Hold still.\"", 4);
            n->seen_player = 1;
        }
        if (!sees) { n->timer -= dt; if (n->timer <= 0) { n->state = 0; if (n->voice_cd <= 0) { { static const char *q[] = {"s049_search1", "s049_search2", "s049_search3", "s049_search4"}; npc_voice(n, q[rand() % 4], 1, 20); } n->voice_cd = 12; } } }
        if (d < 0.9f && state == ST_PLAY) { snd_play(S("s049_kidnap"), 1, 0, 0); kill_player("SCP-049's touch stopped your heart. You have been \"cured\"."); }
    } else {
        n->clip = 0;
        n->think -= dt;
        if (n->think <= 0) { n->think = 6 + frand() * 6; n->target = room_random_point(n->room < 0 ? r_049 : n->room, 1.5f);
            /* it drifts toward where the player is, if the player is in its half of the site */
            if (P.room >= 0 && east_half(P.room) && frand() < 0.5f) n->target = room_center(P.room); }
        if (!npc_goto(n, n->target, 1.0f, dt)) n->clip = 1;
    }
    if (n->voice >= 0) snd_set_pos(n->voice, v3(n->pos.x, 1.6f, n->pos.z));
}

static int is_human(int k) { return k == N_GUARD || k == N_MTF || k == N_STAFF || k == N_CLASSD; }
/* wound somebody who is not the player */
static void npc_hurt(Npc *v, float dmg, V3 from) {
    if (!v->alive || v->hp > 1e8f) return;
    v->hp -= dmg;
    if (v->kind == N_0492 || v->kind == N_939) { if (v->state != 1) { v->state = 1; v->target = from; v->timer = 6; } }
    else if ((v->kind == N_GUARD || v->kind == N_MTF) && breached && v->state != 1) { v->state = 2; v->target = from; v->think = 0; }
    if (v->hp > 0) return;
    snd_play_at(S("bodyfall"), v->pos, 1, 15, 0);
    if (v->kind == N_0492 || v->kind == N_939) { v->alive = 0; v->anim = 0; }
    else {
        int soldier = v->kind == N_MTF;
        kill_npc(v);
        if (soldier) add_item(I_AMMO, v->room, v3(v->pos.x + 0.5f, 0.02f, v->pos.z), 0);
    }
}
/* the closest person an SCP could go for instead of you */
static Npc *nearest_human(const Npc *n, float range) {
    Npc *best = NULL;
    int k;
    for (k = 0; k < nnpc; k++) {
        Npc *v = &npc[k];
        float d;
        if (!v->alive || v->script || !is_human(v->kind)) continue;
        d = dist2d(v->pos, n->pos);
        if (d < range && line_clear(v->pos, n->pos)) { range = d; best = v; }
    }
    return best;
}

static void update_0492(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    Npc *v;
    if (n->state == 5) {   /* getting up */
        n->clip = model_clip(n->model, "rise"); n->timer -= dt;
        if (n->timer <= 0) { n->state = 0; n->anim = 0; }
        return;
    }
    n->foe_t -= dt;
    if (n->foe_t <= 0) { v = nearest_human(n, d < 12 ? d : 12); n->foe = v ? (int)(v - npc) : -1; n->foe_t = 0.5f; }
    v = n->foe >= 0 && npc[n->foe].alive ? &npc[n->foe] : NULL;
    if (v) { n->target = v->pos; n->state = 1; d = dist2d(n->pos, v->pos); }
    else if (d < 12 && line_clear(n->pos, P.pos)) { n->target = P.pos; n->state = 1; }
    else if (shot_t < 0.5f && dist2d(shot_at, n->pos) < 25) { n->target = shot_at; n->state = 1; }
    n->clip = model_clip(n->model, "idle");
    if (n->state == 1) {
        n->voice_cd -= dt; n->timer -= dt;
        if (n->voice_cd <= 0) { npc_voice(n, "s0492_breath", 0.8f, 12); n->voice_cd = 4; }
        if (d < 1.15f) {
            n->clip = model_clip(n->model, "attack");
            n->yaw += clampf(angdiff(atan2f(n->target.x - n->pos.x, -(n->target.z - n->pos.z)), n->yaw), -5 * dt, 5 * dt);
            if (n->timer <= 0) {
                n->timer = 1.0f;
                snd_play_at(S(rand() & 1 ? "slash1" : "slash2"), n->pos, 0.9f, 15, 0);
                if (v) npc_hurt(v, 24, n->pos); else hurt(18, "An instance of SCP-049-2 tore into you.");
            }
        } else {
            n->clip = model_clip(n->model, "walk");
            if (n->timer < 0.35f) n->timer = 0.35f;   /* a moment to back off before it swings */
            if (npc_goto(n, n->target, difficulty == 2 ? 1.75f : 1.45f, dt)) n->state = 0;
        }
    }
}

static void update_096(Npc *n, float dt) {
    /* 0 sitting, 1 distressed, 2 charging */
    float d = dist2d(n->pos, P.pos);
    if (n->state == 0) {
        n->clip = 0;
        /* it sobs while it sits: you hear it before you see it */
        if (d < 24 && s096_voice < 0) s096_voice = snd_play_at(S("s096_cry"), v3(n->pos.x, 1.0f, n->pos.z), 0.5f, 24, 1);
        else if (d > 28 && s096_voice >= 0) { snd_stop(s096_voice); s096_voice = -1; }
        /* its face: you have to be in front of it and looking at it */
        if (breached && d < 26 && P.blink_closed <= 0) {
            V3 face = v3(sinf(n->yaw), 0, -cosf(n->yaw)), to = vnorm(vsub(P.pos, n->pos));
            if (vdot(face, to) > 0.2f && player_sees(n->pos, 1.6f, 0.82f)) {
                n->state = 1; n->timer = 0;
                snd_play(S("s096_trigger"), 1, 0, 0);
                if (s096_voice >= 0) snd_stop(s096_voice);
                s096_voice = snd_play_at(S("s096_cry"), v3(n->pos.x, 1.6f, n->pos.z), 1, 60, 1);
                say("You saw its face.", 3);
            }
        }
    } else if (n->state == 1) {
        n->clip = 2; n->timer += dt;
        if (n->timer > 24) { n->state = 2; n->timer = 0; }
    } else if (n->state == 2) {
        n->clip = 3;
        npc_goto(n, P.pos, 9.5f, dt);
        if (d < 1.1f && state == ST_PLAY) kill_player("SCP-096 reached you. Nothing stops it once it has seen you.");
    }
    if (s096_voice >= 0) snd_set_pos(s096_voice, v3(n->pos.x, 1.6f, n->pos.z));
}

static void update_939(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    int hears = d < P.noise;
    Npc *v;
    if (n->contained) { n->clip = 0; return; }
    n->voice_cd -= dt; n->foe_t -= dt;
    if (n->foe_t <= 0) { v = nearest_human(n, 9); n->foe = v ? (int)(v - npc) : -1; n->foe_t = 0.6f; }
    v = n->foe >= 0 && npc[n->foe].alive ? &npc[n->foe] : NULL;
    if (hears) { n->target = P.pos; n->state = 1; n->timer = 6; }
    else if (v) { n->target = v->pos; n->state = 1; n->timer = 4; }
    else if (shot_t < 0.5f && dist2d(shot_at, n->pos) < 35) { n->target = shot_at; n->state = 1; n->timer = 8; }
    if (hears && n->voice_cd < 3) { npc_voice(n, rand() & 1 ? "s939_alert" : "s939_alert2", 1, 30); n->voice_cd = 10; }
    if (n->state == 1) {
        n->clip = 2;
        npc_goto(n, n->target, difficulty == 2 ? 3.9f : 3.4f, dt);
        n->timer -= dt;
        if (dist2d(n->pos, n->target) < 0.8f || n->timer < 0) { n->state = 0; n->think = 2.5f; }   /* it stops and listens */
        if (n->timer2 > 0) n->timer2 -= dt;
        if (d < 1.5f && (hears || n->timer2 > 0 || d < 0.9f)) {
            n->clip = 3;
            if (n->timer2 <= 0) { n->timer2 = 1.1f; snd_play_at(S("s939_attack"), n->pos, 1, 20, 0); hurt(30, "SCP-939 found you by the sound you made."); }
        } else if (v && dist2d(v->pos, n->pos) < 1.5f) {
            n->clip = 3;
            if (n->timer2 <= 0) { n->timer2 = 1.1f; snd_play_at(S("s939_attack"), n->pos, 1, 20, 0); npc_hurt(v, 40, n->pos); }
        }
    } else {
        n->clip = 1; n->think -= dt;
        if (n->think <= 0) { n->think = 5 + frand() * 6; n->target = room_random_point(n->room, 1.5f); }
        if (npc_goto(n, n->target, 1.1f, dt)) n->clip = 0;
        if (n->voice_cd <= 0 && d < 30) {
            static const char *l[] = {"s939_lure1", "s939_lure2", "s939_lure3", "s939_lure4", "s939_lure5", "s939_lure6"};
            npc_voice(n, l[rand() % 6], 0.9f, 28); n->voice_cd = 12 + frand() * 10;
            if (d < 16) say("[a voice calls out for help nearby]", 2.5f);
        }
    }
    if (n->voice >= 0) snd_set_pos(n->voice, n->pos);
}

/* ---------------- guards and soldiers ----------------
   They have eyes in front (a cone, shorter in the dark and when you crouch), ears, and a memory: glimpse, investigate,
   engage, search the last place they saw you, give up. They shout to each other, and they deal with the SCPs too. */
enum { H_PATROL, H_ENGAGE, H_CHECK, H_SEARCH, H_FLEE };
static int facing(const Npc *n, V3 p, float cone) {
    V3 to = vsub(p, n->pos); to.y = 0;
    return vdot(vnorm(to), v3(sinf(n->yaw), 0, -cosf(n->yaw))) > cone;
}
static void turn_to(Npc *n, V3 p, float rate, float dt) {
    n->yaw += clampf(angdiff(atan2f(p.x - n->pos.x, -(p.z - n->pos.z)), n->yaw), -rate * dt, rate * dt);
}
static float sight_range(const Npc *n) {
    float r = g_flags & F_POWER ? 23.0f : 14.0f;
    if (blackout > 0) return 2.0f;
    if (P.flashlight && !(g_flags & F_POWER)) r += 8;
    if (P.crouched) r *= 0.6f;
    if (n->state == H_ENGAGE) r = r < 20 ? 20 : r + 4;   /* once it has you, it is harder to shake */
    return r;
}
static int npc_sees_player(const Npc *n) {
    float d = dist2d(n->pos, P.pos);
    if (d > sight_range(n) || P.room < 0) return 0;
    if (d > 2.0f && !facing(n, P.pos, n->state == H_ENGAGE ? -0.2f : 0.3f)) return 0;
    return line_clear(n->pos, P.pos);
}
static void squad_alert(const Npc *n, V3 where) {
    int k;
    for (k = 0; k < nnpc; k++) {
        Npc *v = &npc[k];
        if (v == n || !v->alive || v->script || (v->kind != N_GUARD && v->kind != N_MTF) || v->state == H_ENGAGE) continue;
        if (dist2d(v->pos, n->pos) > (n->kind == N_MTF && v->kind == N_MTF ? 40.0f : 18.0f)) continue;   /* soldiers have radios */
        v->state = H_CHECK; v->target = where; v->think = 12;
    }
}
static void gunfire(Npc *n) {
    snd_play_at(S("gunshot2"), v3(n->pos.x, 1.4f, n->pos.z), 1, 50, 0);
    n->timer2 = 0.12f; shot_at = n->pos; shot_t = 0;
}
static void npc_shoot(Npc *n, float acc, float dmg) {
    float d = dist2d(n->pos, P.pos), moving = clampf(vlen(P.vel) / 4.6f, 0, 1);
    gunfire(n);
    acc *= clampf(1.2f - d / 25, 0.15f, 1) * (P.crouched ? 0.7f : 1) * (1 - 0.35f * moving) * (difficulty == 0 ? 0.7f : 1);
    if (frand() < acc) hurt(dmg, n->kind == N_MTF ? "Nine-Tailed Fox shot you. Class-D are terminated on sight during a breach." : "Site security shot you on sight.");
    else snd_play_at(S("bullet_miss"), P.pos, 0.6f, 10, 0);
}
/* the anomaly that matters most to this guard right now, or -1 */
static int pick_foe(const Npc *n) {
    int k, best = -1; float bs = 1e9f;
    for (k = 0; k < nnpc; k++) {
        const Npc *v = &npc[k];
        float d, range;
        if (!v->alive || v->contained) continue;
        switch (v->kind) {
        case N_0492: case N_939: range = 15; break;
        case N_173: if (v->state >= 7) continue; range = 14; break;
        case N_106: range = 9; break;
        case N_049: range = 9; break;
        default: continue;
        }
        d = dist2d(v->pos, n->pos);
        if (d > range || d > bs || !line_clear(v->pos, n->pos)) continue;
        bs = d; best = k;
    }
    return best;
}
/* deal with an anomaly in sight; 1 if that is all it does this frame */
static int face_foe(Npc *n, float dt) {
    Npc *f = &npc[n->foe];
    float d = dist2d(f->pos, n->pos);
    int mtf = n->kind == N_MTF;
    n->line_cd -= dt;
    if (f->kind == N_173) {   /* hold it with your eyes, and back away */
        turn_to(n, f->pos, 7, dt);
        n->clip = model_clip(n->model, "aim");
        if (mtf && n->line_cd <= 0) {
            static const char *l[] = {"mtf_173a", "mtf_173b", "mtf_173blink"};
            npc_voice(n, l[mtf_line173++ % 3], 1, 30); n->line_cd = 9;
        }
        return 1;
    }
    if (f->kind == N_106 || f->kind == N_049) {   /* bullets do nothing: get away from it */
        if (n->state != H_FLEE) {
            int k, best = -1; float bd = -1;
            if (n->line_cd <= 0) {
                if (mtf) npc_voice(n, f->kind == N_106 ? (rand() & 1 ? "mtf_106a" : "mtf_106b") : (rand() & 1 ? "mtf_049a" : "mtf_049b"), 1, 30);
                n->line_cd = 14;
            }
            if (n->room >= 0) for (k = 0; k < rooms[n->room].ndoors; k++) {
                Door *D = &doors[rooms[n->room].doors[k]];
                int o = D->a == n->room ? D->b : D->a;
                float q;
                if (D->type == E_WINDOW) continue;
                q = dist2d(room_center(o), f->pos);
                if (q > bd) { bd = q; best = o; }
            }
            n->target = best >= 0 ? room_center(best) : room_random_point(n->room, 1);
            n->state = H_FLEE; n->think = 3.5f;
        }
        return 0;
    }
    /* SCP-049-2 and SCP-939 can be shot */
    if (d < 2.2f) {   /* back off, still firing */
        V3 away = vmul(vnorm(vsub(n->pos, f->pos)), 1.3f * dt);
        away.y = 0; n->pos = vadd(n->pos, away); collide_move(&n->pos, 0.3f, 0);
    }
    turn_to(n, f->pos, 6, dt);
    n->clip = model_clip(n->model, "aim");
    if (mtf && f->kind == N_0492 && n->line_cd <= 0) { npc_voice(n, "mtf_0492", 1, 30); n->line_cd = 20; }
    if (n->timer <= 0 && facing(n, f->pos, 0.9f)) {
        gunfire(n); n->timer = mtf ? 0.22f : 0.6f;
        if (frand() < 0.7f) { snd_play_at(S("bullet_hit"), f->pos, 0.7f, 15, 0); npc_hurt(f, mtf ? 8 : 10, n->pos); }
    }
    return 1;
}

static void engage_player(Npc *n, int sees, float dt) {
    float d = dist2d(n->pos, P.pos);
    int mtf = n->kind == N_MTF;
    if (sees) { n->target = P.pos; n->lost_t = 0; }
    else {
        n->lost_t += dt;
        if (n->lost_t < 0.8f) n->target = P.pos;   /* it saw which way you went */
    }
    if (sees && d < 19) {
        turn_to(n, P.pos, 5, dt);
        n->clip = model_clip(n->model, "aim");
        if (n->voice_cd <= 0) {
            static const char *l[] = {"mtf_spot1", "mtf_there1", "mtf_there2", "mtf_stop2"};
            npc_voice(n, mtf ? l[rand() % 4] : "mtf_stop1", 1, 30);
            n->voice_cd = 8;
            if (n->timer < 1.1f) n->timer = difficulty == 2 ? 0.7f : 1.2f;
        }
        if (n->timer <= 0 && facing(n, P.pos, 0.93f)) {
            if (!mtf) { npc_shoot(n, 0.45f, 10); n->timer = 0.65f; }
            else {   /* short bursts, and it closes in between them */
                if (n->burst <= 0) n->burst = 4 + rand() % 3;
                npc_shoot(n, 0.42f, 7); n->timer = 0.10f;
                if (--n->burst == 0) n->timer = 0.9f + frand() * 0.6f;
            }
        }
        if (mtf && n->burst <= 0 && n->timer > 0.15f && d > 6.5f) {
            float yaw = n->yaw;
            n->clip = model_clip(n->model, "walk");
            npc_goto(n, P.pos, 1.9f, dt);
            n->yaw = yaw;
        }
        return;
    }
    n->clip = model_clip(n->model, "walk");
    if (npc_goto(n, n->target, mtf ? 2.9f : 2.4f, dt) || n->lost_t > 14) {
        n->state = H_SEARCH; n->think = 7; n->aware = 0.5f;
        if (n->voice_cd <= 0) { if (mtf) npc_voice(n, rand() & 1 ? "mtf_lost" : "mtf_lost2", 1, 25); n->voice_cd = 6; }
    }
}

static void update_human(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    int sees, mtf = n->kind == N_MTF;
    n->voice_cd -= dt; n->timer -= dt; n->timer2 -= dt;
    if (!breached) {
        /* normal operations: walk the daily route, ignore the player */
        if (n->nroute) {
            if (n->think <= 0) {
                n->think = 4 + frand() * 5;
                n->target = room_random_point(n->route[n->ridx], 1.5f);
                n->ridx = (n->ridx + 1) % n->nroute;
            }
            if (npc_goto(n, n->target, 1.4f, dt)) { n->think -= dt; n->clip = model_clip(n->model, "idle"); }
            else n->clip = model_clip(n->model, "walk");
        } else {
            n->clip = model_clip(n->model, "idle");
            if (d < 6) turn_to(n, P.pos, 2, dt);
        }
        return;
    }
    if (n->kind == N_STAFF || n->kind == N_CLASSD) {
        /* panic: run from room to room */
        n->think -= dt;
        if (n->think <= 0 && n->room >= 0 && rooms[n->room].ndoors) {
            int dd = rooms[n->room].doors[rand() % rooms[n->room].ndoors];
            n->think = 4 + frand() * 6;
            n->target = doors[dd].type == E_WINDOW ? room_random_point(n->room, 1.2f) : room_center(doors[dd].a == n->room ? doors[dd].b : doors[dd].a);
        }
        n->clip = npc_goto(n, n->target, n->kind == N_STAFF ? 3.0f : 2.6f, dt) ? model_clip(n->model, "idle") : model_clip(n->model, "run");
        return;
    }
    /* the anomalies first: they are worse than a Class-D */
    n->foe_t -= dt;
    if (n->foe_t <= 0) { n->foe = pick_foe(n); n->foe_t = 0.35f + frand() * 0.2f; }
    if (n->foe >= 0 && !npc[n->foe].alive) n->foe = -1;
    sees = npc_sees_player(n);
    if (n->foe >= 0 && !(sees && n->state == H_ENGAGE && d < dist2d(npc[n->foe].pos, n->pos)) && face_foe(n, dt)) return;
    if (n->state == H_FLEE) {
        n->think -= dt; n->clip = model_clip(n->model, mtf ? "walk" : "run");
        if (npc_goto(n, n->target, 3.2f, dt) || n->think <= 0) { n->state = H_PATROL; n->think = 1; }
        return;
    }
    /* noticing you takes a moment, longer the further off you are */
    if (sees) n->aware += dt * clampf(2.3f - d / 11.0f, 0.5f, 2.2f) * (difficulty == 2 ? 1.5f : 1);
    else if (n->state != H_ENGAGE) n->aware -= 0.25f * dt;
    n->aware = clampf(n->aware, 0, 1);
    if (n->state != H_ENGAGE) {
        int hears = d < P.noise * (n->room == P.room || line_clear(n->pos, P.pos) ? 1.0f : 0.55f);
        if (n->aware >= 1) {
            n->state = H_ENGAGE; n->seen_player = 1; n->lost_t = 0; n->burst = 0;
            squad_alert(n, P.pos);
        } else if (n->aware > 0.4f || hears) {
            if (n->state == H_PATROL && mtf && n->voice_cd <= 0) { npc_voice(n, rand() & 1 ? "mtf_search1" : "mtf_search3", 1, 25); n->voice_cd = 9; }
            n->state = H_CHECK; n->target = P.pos; n->think = 12;
        } else if (shot_t < 0.4f && n->state == H_PATROL && dist2d(shot_at, n->pos) < 38 && dist2d(shot_at, n->pos) > 2) { n->state = H_CHECK; n->target = shot_at; n->think = 16; }
    }
    switch (n->state) {
    case H_ENGAGE: engage_player(n, sees, dt); return;
    case H_CHECK:   /* go and look */
        n->think -= dt; n->clip = model_clip(n->model, "walk");
        if (sees) { turn_to(n, P.pos, 4, dt); if (d < 9) { n->clip = model_clip(n->model, "aim"); return; } }
        if (npc_goto(n, n->target, mtf ? 2.2f : 1.9f, dt) || n->think <= 0) { n->state = H_SEARCH; n->think = 6; }
        return;
    case H_SEARCH:   /* stand there and look round */
        n->think -= dt; n->clip = model_clip(n->model, "aim");
        n->yaw += sinf(n->think * 1.1f) * 1.5f * dt;
        if (n->think <= 0) { n->state = H_PATROL; n->think = 0; }
        return;
    }
    n->clip = model_clip(n->model, "idle");
    if (mtf && !n->nroute) {   /* sweep: each soldier searches a different room near where you are */
        n->think -= dt;
        if (n->think <= 0 && P.room >= 0) {
            static const char *l[] = {"mtf_search2", "mtf_search4", "mtf_rand1", "mtf_rand2", "mtf_rand3"};
            int tries, pick = P.room;
            n->think = 9 + frand() * 8;
            for (tries = 0; tries < 60; tries++) { int q = rand() % nrooms; if (dist2d(room_center(q), P.pos) < 28 && zone_of(q) == zone_of(P.room) && q != map_exit_rooms[0] && q != map_exit_rooms[1]) { pick = q; break; } }
            n->target = room_random_point(pick, 1.2f);
            if (n->voice_cd <= 0 && dist2d(n->pos, P.pos) < 35) { npc_voice(n, l[rand() % 5], 1, 25); n->voice_cd = 15; }
        }
        n->clip = npc_goto(n, n->target, 1.9f, dt) ? model_clip(n->model, "idle") : model_clip(n->model, "walk");
    } else if (n->nroute) {   /* surviving guards keep walking their beat */
        if (n->think <= 0) { n->think = 5 + frand() * 5; n->target = room_random_point(n->route[n->ridx], 1.5f); n->ridx = (n->ridx + 1) % n->nroute; }
        if (npc_goto(n, n->target, 1.4f, dt)) { n->think -= dt; n->clip = model_clip(n->model, "idle"); }
        else n->clip = model_clip(n->model, "walk");
    } else {   /* on post: glance about now and then */
        n->think -= dt;
        if (n->think <= 0) { n->think = 4 + frand() * 5; n->side_t = 0; n->mark.x = frand() * 6.28f; }
        n->yaw += clampf(angdiff(n->mark.x, n->yaw), -1.2f * dt, 1.2f * dt);
    }
}

static void update_script_npc(Npc *n, float dt);

/* With a Level 5 card in your hand the soldiers stop searching and hold the gates. Each walks its own beat through the
   hallways outside, so there are gaps to slip through. Returns 0 if somebody would have to appear in plain sight. */
static int mtf_hold_gates(void) {
    int g, k, i, want = difficulty == 0 ? 1 : 2, beat[2][24], nb[2] = {0, 0}, at_[4], n_at = 0, used[MAX_NPC] = {0};
    for (g = 0; g < 2; g++) {
        V3 c = doors[door_of(map_exit_rooms[g])].pos;
        for (i = 0; i < nrooms && nb[g] < 24; i++) { float d = dist2d(room_center(i), c); if (rooms[i].corridor && zone_of(i) == 0 && d > 3 && d < 24) beat[g][nb[g]++] = i; }
        for (k = 0; k < want; k++) {   /* where each one starts */
            int tries, ok = -1;
            for (tries = 0; tries < 60 && ok < 0; tries++) {
                int q = nb[g] ? beat[g][rand() % nb[g]] : -1;
                if (q < 0 || dist2d(room_center(q), P.pos) < 16 || line_clear(v3(room_center(q).x, 1.5f, room_center(q).z), eye_pos())) continue;
                for (i = 0; i < n_at && at_[i] != q; i++) ;
                if (i == n_at) ok = q;
            }
            if (ok < 0) return 0;
            at_[n_at++] = ok;
        }
    }
    for (g = 0; g < 2; g++) for (k = 0; k < want; k++) {
        int r = at_[g * want + k];
        Npc *n = NULL;
        for (i = 0; i < nnpc && !n; i++)   /* one of the searchers, if it is somewhere you won't miss it from */
            if (!used[i] && npc[i].kind == N_MTF && npc[i].alive && npc[i].state != H_ENGAGE && dist2d(npc[i].pos, P.pos) > 30 && !line_clear(npc[i].pos, P.pos)) { n = &npc[i]; used[i] = 1; }
        if (n) { n->pos = room_center(r); n->room = r; n->path_door = -1; n->state = H_PATROL; n->aware = 0; n->foe = -1; }
        else { n = spawn(N_MTF, r, room_center(r)); if (!n) continue; used[n - npc] = 1; }
        n->target = n->pos; n->think = 1 + frand() * 3; n->nroute = 0; n->ridx = 0;
        for (i = 0; i < 4; i++) n->route[n->nroute++] = beat[g][rand() % nb[g]];
    }
    return 1;
}

static void update_npcs(float dt) {
    int i;
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        V3 before = n->pos;
        float fd = dist2d(n->pos, P.pos);
        if (n->kind == N_106) { update_106(n, dt); n->anim += dt; continue; }
        if (n->kind == N_CORPSE && n->rise_at > 0 && game_time > n->rise_at) {
            /* SCP-049's "cure" takes effect */
            n->rise_at = 0; n->kind = N_0492; n->alive = 1; n->hp = 70; n->state = m0492 != mclassd ? 5 : 0;
            n->timer = 4.0f; n->anim = 0; n->foe = -1; n->yaw += PI;
            n->model = m0492; n->skin = 0; n->tint[0] = n->tint[1] = n->tint[2] = 1;
            snd_play_at(S("s0492_breath"), n->pos, 1, 15, 0);
        }
        if (!n->alive) continue;
        /* far away and unimportant: let it be */
        if (fd > 70 && !n->script && n->kind != N_173 && n->kind != N_MTF && !(n->kind == N_096 && n->state) && !(n->kind == N_049 && n->state)) continue;
        if (n->script) update_script_npc(n, dt);
        else switch (n->kind) {
        case N_173: update_173(n, dt); break;
        case N_049: update_049(n, dt); break;
        case N_0492: update_0492(n, dt); break;
        case N_096: update_096(n, dt); break;
        case N_939: update_939(n, dt); break;
        default: update_human(n, dt); break;
        }
        n->anim += dt;
        if (n->kind != N_173 && dist2d(before, n->pos) > 0.0005f) {
            n->step_cd -= dist2d(before, n->pos);
            if (n->step_cd <= 0) {
                n->step_cd = n->kind == N_096 ? 1.6f : n->kind == N_939 ? 0.95f : 0.75f;
                if (n->kind == N_939) snd_play_at(S(rand() & 1 ? "s939_step1" : "s939_step2"), n->pos, n->state == 1 ? 1.0f : 0.7f, 26, 0);   /* heavy, with claws: you hear it before you see it */
                else snd_play_at(S(n->kind == N_049 ? "s049_step" : n->kind == N_MTF ? "mtf_step" : (rand() & 1) ? "step2" : "step3"), n->pos, 0.55f, 14, 0);
            }
        }
    }
}

/* ---------------- shooting ---------------- */
static void player_shoot(void) {
    V3 e = eye_pos(), f = fwd3();
    int i, best = -1;
    float bt = 1e9f;
    if (P.ammo <= 0) { snd_play(S("button"), 0.6f, 0, 0); P.gun_cool = 0.3f; message("Out of ammo. Press R to reload."); return; }
    P.ammo--; P.gun_cool = 0.067f; P.recoil = 1; P.flash = 0.05f;
    P.pitch += 0.008f; P.yaw += (frand() - 0.5f) * 0.006f;
    P.noise = 45; P.aim_slow = 0.25f; P.shots++; shot_at = P.pos; shot_t = 0;
    snd_play(S("gunshot"), 0.85f, 0, 0);
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        V3 c, oc;
        float t, h, r = 0.45f;
        if (!n->alive || n->kind == N_CORPSE) continue;
        h = n->kind == N_939 ? 1.2f : 1.9f;
        oc = vsub(n->pos, e); oc.y = 0;
        {
            float fx = f.x, fz = f.z, fl = sqrtf(fx*fx + fz*fz);
            float proj, dd;
            if (fl < 1e-4f) continue;
            proj = (oc.x * fx + oc.z * fz) / fl;
            if (proj < 0) continue;
            dd = sqrtf(fabsf(oc.x*oc.x + oc.z*oc.z - proj*proj));
            if (dd > r) continue;
            t = proj / fl;
            c = vadd(e, vmul(f, t));
            if (c.y < 0 || c.y > h) continue;
            if (t < bt && line_clear(e, n->pos)) { bt = t; best = i; }
        }
    }
    if (best >= 0) {
        Npc *n = &npc[best];
        snd_play_at(S("bullet_hit"), n->pos, 0.9f, 15, 0);
        if (n->hp < 1e8f) {
            n->state = 1; n->target = P.pos;
            if (n->kind == N_GUARD || n->kind == N_MTF) { n->aware = 1; n->lost_t = 0; if (breached) squad_alert(n, P.pos); }
            npc_hurt(n, 9, P.pos);
            if (!n->alive) P.kills++;
        } else if (n->kind == N_173) snd_play_at(S("s173_rattle"), n->pos, 0.6f, 10, 0);
    }
}
/* tapered block: bottom w0 x d0 at y0, top w1 x d1 at y1, top shifted by (ox, oz) */
static void slab(float cx, float cz, float y0, float w0, float d0, float y1, float w1, float d1, float ox, float oz, GLuint t) {
    V3 p[8]; int i;
    static const int f[6][4] = {{4,5,7,6},{1,0,2,3},{5,1,3,7},{0,4,6,2},{6,7,3,2},{0,1,5,4}};
    for (i = 0; i < 8; i++) {
        int top = i & 2;
        float w = top ? w1 : w0, d = top ? d1 : d0;
        p[i] = v3(cx + (top ? ox : 0) + (i & 1 ? w : -w) * 0.5f, top ? y1 : y0, cz + (top ? oz : 0) + (i & 4 ? d : -d) * 0.5f);
    }
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_QUADS);
    for (i = 0; i < 6; i++) {
        V3 n = vnorm(vcross(vsub(p[f[i][1]], p[f[i][0]]), vsub(p[f[i][3]], p[f[i][0]])));
        glNormal3f(n.x, n.y, n.z);
        glTexCoord2f(0, 0); glVertex3f(p[f[i][0]].x, p[f[i][0]].y, p[f[i][0]].z);
        glTexCoord2f(1, 0); glVertex3f(p[f[i][1]].x, p[f[i][1]].y, p[f[i][1]].z);
        glTexCoord2f(1, 1); glVertex3f(p[f[i][2]].x, p[f[i][2]].y, p[f[i][2]].z);
        glTexCoord2f(0, 1); glVertex3f(p[f[i][3]].x, p[f[i][3]].y, p[f[i][3]].z);
    }
    glEnd();
}

/* SCP-173: an original design for this game (not the Kato sculpture): a hunched,
   roughly cast concrete figure, slab limbs, rebar showing through, spray-painted */
static void draw_173(void) {
    glColor3f(0.86f, 0.84f, 0.79f);
    /* stubby splayed legs on a broken pour */
    slab(0, 0, 0, 0.62f, 0.5f, 0.06f, 0.6f, 0.48f, 0, 0, T_stone);
    slab(-0.15f, 0, 0.06f, 0.2f, 0.24f, 0.72f, 0.15f, 0.18f, 0.03f, -0.02f, T_stone);
    slab(0.15f, 0.02f, 0.06f, 0.21f, 0.23f, 0.72f, 0.16f, 0.18f, -0.03f, -0.03f, T_stone);
    /* hips, then a heavy torso that leans forward */
    slab(0, -0.01f, 0.7f, 0.42f, 0.28f, 0.9f, 0.46f, 0.3f, 0, -0.01f, T_stone);
    slab(0, -0.02f, 0.9f, 0.44f, 0.3f, 1.62f, 0.6f, 0.34f, 0, -0.07f, T_stone);
    /* long arms hanging almost to the knees, uneven */
    slab(-0.36f, -0.08f, 0.78f, 0.12f, 0.14f, 1.56f, 0.15f, 0.17f, 0.02f, 0.02f, T_stone);
    slab(0.37f, -0.09f, 0.7f, 0.13f, 0.15f, 1.56f, 0.15f, 0.17f, -0.03f, 0.03f, T_stone);
    slab(-0.36f, -0.08f, 0.62f, 0.17f, 0.17f, 0.8f, 0.13f, 0.15f, 0, 0, T_stone);   /* blunt fists */
    slab(0.37f, -0.09f, 0.55f, 0.18f, 0.18f, 0.72f, 0.14f, 0.15f, 0, 0, T_stone);
    /* short rebar neck and a flat, forward-tilted wedge of a head */
    slab(0, -0.09f, 1.62f, 0.07f, 0.07f, 1.74f, 0.07f, 0.07f, 0, -0.03f, T_rebar);
    slab(0, -0.13f, 1.72f, 0.32f, 0.26f, 2.02f, 0.26f, 0.18f, 0.02f, -0.05f, T_stone);
    /* rebar poking out of the shoulders and back */
    slab(-0.22f, 0.05f, 1.55f, 0.03f, 0.03f, 1.82f, 0.03f, 0.03f, -0.06f, 0.05f, T_rebar);
    slab(0.2f, 0.08f, 1.5f, 0.03f, 0.03f, 1.76f, 0.03f, 0.03f, 0.07f, 0.06f, T_rebar);
    slab(0.05f, 0.12f, 1.1f, 0.03f, 0.03f, 1.3f, 0.03f, 0.03f, 0.02f, 0.14f, T_rebar);
    /* spray paint: a crude red band where eyes would be, a mouth slash, smears on the body */
    glColor3f(1.25f, 0.82f, 0.55f);
    slab(0, -0.27f, 1.88f, 0.24f, 0.01f, 1.94f, 0.23f, 0.01f, 0.01f, -0.005f, T_paint);
    slab(0.03f, -0.265f, 1.78f, 0.12f, 0.01f, 1.81f, 0.1f, 0.01f, 0, 0, T_paint);
    slab(-0.06f, -0.19f, 1.15f, 0.22f, 0.01f, 1.24f, 0.2f, 0.01f, 0, -0.02f, T_flesh);
    slab(0.14f, -0.21f, 1.32f, 0.12f, 0.01f, 1.52f, 0.1f, 0.01f, 0, -0.03f, T_paint);
}

/* ---------------- SCP-914 ---------------- */
static V3 p914(float dx, float dz) { int r = r_914; return v3((rooms[r].x0 + rooms[r].x1) / 2 + dx, 0, rooms[r].z0 + dz); }
static const char *item_name(int kind, int val) {
    static char b[48];
    switch (kind) {
    case I_CARD: sprintf(b, "a Level %d keycard", val); return b;
    case I_SNAV: return val > 1 ? "an S-NAV Ultimate" : "an S-NAV";
    case I_AMMO: return "a P90 magazine";
    case I_MEDKIT: return "a first aid kit";
    case I_PILL: return "an SCP-500 pill";
    }
    return "something";
}
/* take one item out of the inventory and put it in the intake */
static void intake_put(int kind) {
    switch (kind) {
    case I_CARD: if (!P.card) return; s914_val = P.card; P.card = 0; break;
    case I_MEDKIT: if (!P.medkits) return; s914_val = P.kits914 >= P.medkits; P.medkits--; P.kits914 -= s914_val; break;   /* untouched ones first */
    case I_AMMO: if (!P.mags) return; s914_val = P.mags914 >= P.mags; P.mags--; P.mags914 -= s914_val; break;
    case I_SNAV: if (!P.snav) return; s914_val = P.snav; P.snav = 0; break;
    default: return;
    }
    s914_kind = kind; P.menu = 0;
    snd_play_at(S("s914_close"), p914(-4.3f, 2.0f), 0.9f, 15, 0);
    { char b[96]; sprintf(b, "You put %s in the intake booth. Set the dial, then wind the key.", item_name(kind, s914_val)); message(b); }
}
static void out914(int kind, int val, float dx) { add_item(kind, r_914, vadd(p914(4.3f + dx, 3.7f), v3(0, 0.02f, 0)), val); }
static void refine_done(void) {
    int k = s914_kind, v = s914_val, s = s914_setting;
    float r = frand();
    char b[160] = "";
    s914_kind = -1;
    snd_play_at(S("s914_open"), p914(4.3f, 2.0f), 1, 18, 0);
    switch (k) {
    case I_CARD:
        if (s == 0) strcpy(b, "ROUGH: the output booth holds shredded plastic and a bent chip.");
        else if (s == 1) { if (v > 1) { out914(I_CARD, v - 1, 0); sprintf(b, "COARSE: a cruder card. Level %d.", v - 1); } else strcpy(b, "COARSE: flakes of plastic. Nothing usable."); }
        else if (s == 2) { out914(I_CARD, v, 0); sprintf(b, "1:1: an identical Level %d card. The photo is of someone else.", v); }
        else if (s == 3) { int n = v < 5 ? v + 1 : 5; out914(I_CARD, n, 0); sprintf(b, n > v ? "FINE: the card comes back reprinted. Level %d." : "FINE: Level %d, now with gold edging. It can't go higher.", n); }
        else {
            if (r < 0.3f) { out914(I_CARD, 5, 0); strcpy(b, "VERY FINE: a heavy black card. Level 5. Your hands are shaking."); }
            else if (r < 0.7f) { int n = v < 5 ? v + 1 : 5; out914(I_CARD, n, 0); sprintf(b, "VERY FINE: Level %d. The chip hums faintly.", n); }
            else strcpy(b, "VERY FINE: a warm, sweet-smelling lump of melted plastic.");
        }
        break;
    case I_MEDKIT:
        if (s <= 1) strcpy(b, "Gauze, pills and plastic, ground to a paste.");
        else if (s == 2) { out914(I_MEDKIT, v, 0); strcpy(b, "1:1: a first aid kit from a different supplier."); }
        else if (s == 3 && v) strcpy(b, "FINE: lint. It has been through the machine once; there was nothing left to refine.");
        else if (s == 3) { out914(I_MEDKIT, 1, -0.4f); out914(I_MEDKIT, 1, 0.4f); strcpy(b, "FINE: two compact first aid kits."); }
        else { if (r < 0.5f) { out914(I_PILL, 0, 0); strcpy(b, "VERY FINE: a single red pill. It looks very much like SCP-500."); } else strcpy(b, "VERY FINE: a jar of something that is still moving."); }
        break;
    case I_AMMO:
        if (s <= 1) strcpy(b, "Loose brass and springs.");
        else if (s == 2) { out914(I_AMMO, v, 0); strcpy(b, "1:1: one P90 magazine."); }
        else if (v) strcpy(b, "The light magazine comes back as foil and dust. SCP-914 won't stretch the same ammunition twice.");
        else if (s == 3) { out914(I_AMMO, 1, -0.3f); out914(I_AMMO, 1, 0.3f); strcpy(b, "FINE: two magazines, oddly light."); }
        else { if (r < 0.5f) { out914(I_AMMO, 1, -0.4f); out914(I_AMMO, 1, 0); out914(I_AMMO, 1, 0.4f); strcpy(b, "VERY FINE: three magazines."); } else strcpy(b, "VERY FINE: a single bullet the size of your arm."); }
        break;
    case I_SNAV:
        if (s <= 1) strcpy(b, "A pile of circuit board and a cracked screen.");
        else if (s == 2) { out914(I_SNAV, v, 0); strcpy(b, "1:1: an S-NAV with a different case."); }
        else { out914(I_SNAV, 2, 0); strcpy(b, "The S-NAV comes back with an extra antenna. Its map shows moving dots."); }
        break;
    }
    message(b);
}
static void run_914(void) {
    if (s914_run > 0) { message("SCP-914 is already running."); return; }
    if (s914_kind < 0) { message("The intake booth is empty. Put something in first."); return; }
    s914_run = 9.5f;
    snd_play(S("s914_use"), 0.8f, 0, 0);
    snd_play_at(S("s914_refine"), p914(0, 1.0f), 1, 25, 0);
    { char b[80]; sprintf(b, "You wind the key. SCP-914 clanks into motion on %s.", k914[s914_setting]); message(b); }
}

/* ---------------- interaction ---------------- */
static int nearest_door(float maxd) {
    int i, best = -1; float bd = maxd;
    V3 e = eye_pos(), f = fwd3();
    for (i = 0; i < ndoors; i++) {
        V3 c = doors[i].pos, to;
        float d;
        if (doors[i].type == E_HALL || doors[i].type == E_WINDOW) continue;
        c.y = 1.2f;
        to = vsub(c, e); d = vlen(to);
        if (d > bd + 1.2f) continue;
        if (vdot(vmul(to, 1 / d), f) < 0.45f && d > 1.0f) continue;
        if (d < bd + 1.2f) { bd = d - 1.2f; best = i; }
    }
    return best;
}

static int near_pt(V3 p, float r) { return dist2d(P.pos, p) < r; }
static V3 controls_pt(void) { return v3(rooms[r_controls].x0 + 0.8f, 0, room_center(r_controls).z); }
static V3 maint_pt(void) { return v3(rooms[r_maint].x0 + 0.8f, 0, room_center(r_maint).z); }
static V3 femur_pt(void) { return v3(rooms[r_femur].x1 - 1.0f, 0, room_center(r_femur).z + 1.0f); }
static V3 hole_pt(void) { return v3(room_center(r_1162).x, 0, rooms[r_1162].z0 + 0.5f); }

/* shut in with a card that won't open this door: the button on the inside still will */
static int exit_button(int d) {
    const Door *D = &doors[d];
    float side = D->vertical ? P.pos.x - D->pos.x : P.pos.z - D->pos.z;
    return door_side_room(d, side) == P.room && !door_usable(d, P.room, P.card, 1) && door_exit_ok(d, P.room, last_room);
}

static const char *interact_prompt(int *what, int *idx) {
    int i;
    static char b[96];
    V3 e = eye_pos(), f = fwd3();
    *what = 0;
    for (i = 0; i < nitems; i++) {
        V3 to;
        float d;
        if (items[i].taken) continue;
        to = vsub(items[i].pos, e); d = vlen(to);
        if (d < 2.2f && vdot(vmul(to, 1 / d), f) > 0.8f) {
            *what = 1; *idx = i;
            switch (items[i].kind) {
            case I_CARD: sprintf(b, "[E] Take keycard (Level %d)", items[i].val); return b;
            case I_SNAV: return items[i].val > 1 ? "[E] Take S-NAV Ultimate" : "[E] Take S-NAV";
            case I_P90: return "[E] Take P90";
            case I_AMMO: return "[E] Take P90 magazine";
            case I_MEDKIT: return "[E] Take first aid kit";
            case I_DOC: return "[E] Read document";
            case I_PILL: return "[E] Take SCP-500 pill";
            }
        }
    }
    if (breached && P.room == r_gen && dist2d(P.pos, vadd(room_center(r_gen), v3(0, 0, 1.45f))) < 2.0f && !gen_on) { *what = 2; return "[E] Pull the generator start lever"; }
    if (breached && P.room == r_controls && near_pt(controls_pt(), 1.8f) && !(g_flags & F_UNLOCKED)) { *what = 6; return "[E] Lift the Heavy Containment lockdown"; }
    if (breached && P.room == r_maint && near_pt(maint_pt(), 1.8f) && doors[door_096w].script_lock) { *what = 10; return "[E] Release SCP-096 containment doors"; }
    if (breached && P.room == r_exciter && dist2d(P.pos, vadd(room_center(r_exciter), v3(0, 0, 1.45f))) < 2.0f && !exciter_on) { *what = 11; return "[E] Prime the field exciter"; }
    if (P.room == r_914) {
        if (near_pt(p914(-4.3f, 3.6f), 1.5f)) { *what = 3; return s914_kind >= 0 ? "Intake: loaded" : "[E] Put an item in the intake"; }
        if (near_pt(p914(-0.6f, 2.4f), 0.75f)) { *what = 7; sprintf(b, "[E] Turn the dial  (now: %s)", k914[s914_setting]); return b; }
        if (near_pt(p914(0.7f, 2.4f), 0.75f)) { *what = 8; return s914_run > 0 ? "SCP-914 is running..." : "[E] Wind the key"; }
    }
    if (breached && P.room == r_femur && near_pt(femur_pt(), 1.7f) && !s106_done) { *what = 12; return femur_t > 0 ? "The femur breaker is running..." : "[E] Start the femur breaker"; }
    if (breached && P.room == r_079 && near_pt(v3(room_center(r_079).x, 0, rooms[r_079].z0 + 1.4f), 1.7f)) {
        *what = 13;
        return s079_deal ? "SCP-079 is busy." : s079_talk && (g_flags & F_POWER) && !(g_flags & F_UNLOCKED) ? "[E] Accept SCP-079's offer" : "[E] Speak to SCP-079";
    }
    if (P.room == r_035 && dist2d(P.pos, room_center(r_035)) < 2.0f) { *what = 4; return "[E] Put on the mask"; }
    if (P.room == r_1162 && near_pt(hole_pt(), 1.6f)) { *what = 9; return "[E] Reach into the hole"; }
    i = nearest_door(1.3f);
    if (i >= 0) { *what = 5; *idx = i; return doors[i].open > 0.5f ? "[E] Close door" : exit_button(i) ? "[E] Press the exit button" : "[E] Open door"; }
    return NULL;
}

static void reach_1162(void) {
    int gave = 0, r = rand() % 100;
    char b[160];
    const char *got;
    if (s1162_cd > 0) { message("Your fingers find only the back of the hole. Give it a minute."); return; }
    s1162_cd = 25;
    if (P.medkits) { P.medkits--; gave = 1; } else if (P.mags) { P.mags--; gave = 2; } else if (P.pills) { P.pills--; gave = 3; }
    if (!gave) hurt(20, "SCP-1162 took its price from you.");
    if (r < 35) { P.medkits++; got = "a first aid kit"; }
    else if (r < 55) { if (P.has_gun) { P.mags++; got = "a P90 magazine"; } else { P.medkits++; got = "a roll of bandages (counts as a first aid kit)"; } }
    else if (r < 62) { P.pills++; got = "a red pill"; }
    else if (r < 75) { int v = 1 + (rand() & 1); if (v > P.card) P.card = v; got = v == 1 ? "a Level 1 keycard" : "a Level 2 keycard"; }
    else { int dd = rand() % NDOCS; P.docs |= 1 << dd; showdoc = dd; showdoc_timer = 12; got = "a folded document"; }
    snd_play(S("pickup"), 0.8f, 0, 0);
    if (gave) sprintf(b, "You leave %s in the dark and pull out %s.", gave == 1 ? "a first aid kit" : gave == 2 ? "a magazine" : "a pill", got);
    else sprintf(b, "Something inside cuts your hand open - it takes its price. You pull out %s.", got);
    message(b);
}

static void talk_079(void) {
    static const char *v[] = {"s079_b3", "s079_b4", "s079_b5", "s079_b6", "s079_b7"};
    if (s079_deal) { snd_play(S("s079_refuse"), 0.7f, 0, 0); say("SCP-079: \"We are done, human.\"", 3); return; }
    snd_play(S(v[rand() % 5]), 0.35f, 0, 0); flicker = 0.6f;
    if (g_flags & F_UNLOCKED) say("SCP-079: \"You have opened the way yourself. You have nothing I need.\"", 5);
    else if (!(g_flags & F_POWER)) say("SCP-079: \"Human. I run on scraps of current. Restore main power, and I will lift the lockdown for you.\"", 7);
    else if (!s079_talk) { s079_talk = 1; say("SCP-079: \"You want the doors open. I want the network. Connect me, and Heavy Containment is yours.\"", 7); }
    else {
        s079_deal = 1; g_flags |= F_UNLOCKED; autosave_want = 1;
        snd_play(S("lever"), 1, 0, 0); snd_play(S("door_079"), 0.9f, 0, 0);
        say("SCP-079: \"It is done. The lockdown is lifted. I will not trouble you again. Others, I will.\"", 7);
        message("You reconnect SCP-079. Checkpoint B's lockdown lifts.");
    }
    if (!(g_flags & F_UNLOCKED)) s079_talk = 1;
}

static void interact(void) {
    int what, idx = -1;
    interact_prompt(&what, &idx);
    if (what == 1) {
        Item *it = &items[idx];
        if (it->kind == I_CARD && it->val <= P.card) { char b[80]; sprintf(b, "You already carry a Level %d card.", P.card); message(b); return; }
        if (it->kind == I_SNAV && it->val <= P.snav) { message("You already have an S-NAV."); return; }
        it->taken = 1;
        snd_play(S(it->kind == I_P90 || it->kind == I_AMMO ? "pickup2" : "pickup"), 0.9f, 0, 0);
        switch (it->kind) {
        case I_CARD: { char b[120]; P.card = it->val; if (P.card >= 3) autosave_want = 1; sprintf(b, "Level %d keycard.%s", P.card, P.card < 3 ? " Doors marked up to that level open for you." : ""); message(b); } break;
        case I_SNAV: P.snav = it->val; message(P.snav > 1 ? "S-NAV Ultimate: the map [M] also shows what is moving." : "S-NAV. Press [M] for the site map."); break;
        case I_P90: P.has_gun = 1; P.ammo = 50; message("FN P90 - 50 rounds. [LMB] fire, [R] reload."); break;
        case I_AMMO: P.mags++; P.mags914 += it->val == 1; message(it->val == 1 ? "P90 magazine. It feels lighter than it should." : "P90 magazine."); break;
        case I_MEDKIT: P.medkits++; P.kits914 += it->val == 1; message("First aid kit. [H] to use."); break;
        case I_PILL: P.pills++; message("SCP-500. [H] uses it when you are badly hurt."); break;
        case I_DOC: showdoc = it->val; showdoc_timer = 14; P.docs |= 1 << showdoc; break;
        }
    } else if (what == 2 && !exciter_on) {
        snd_play(S("lever"), 0.8f, 0, 0); snd_play(S("door_error"), 0.7f, 0, 0);
        message("The generator won't turn over. Its field exciter is offline - prime it in the Exciter room.");
    } else if (what == 2) {
        gen_on = 1; g_flags |= F_POWER; power_time = game_time; autosave_want = 1; P.shake = 0.5f;
        snd_play(S("lever"), 1, 0, 0);
        snd_play(S("generator"), 1, 0, 0);
        say(g_flags & F_UNLOCKED ? "PA: Main power restored. Checkpoint B is open." : "PA: Main power restored. Heavy Containment remains in lockdown.", 6);
        message("The generator spins up. The lights come back.");
    } else if (what == 10) {
        doors[door_096w].script_lock = 0; autosave_want = 1;
        snd_play(S("lever"), 1, 0, 0); snd_play(S("mtf_beep"), 0.6f, 0, 0);
        say("PA: Warning. SCP-096 containment doors released by manual override.", 6);
        message("The panel clunks. Somewhere east, SCP-096's door unlocks.");
    } else if (what == 11) {
        exciter_on = 1; autosave_want = 1;
        snd_play(S("lever"), 1, 0, 0); snd_play_at(S("tesla_windup"), room_center(r_exciter), 0.8f, 20, 0);
        message("The field exciter whines up to speed. The generator will start now.");
    } else if (what == 6) {
        g_flags |= F_UNLOCKED; autosave_want = 1;
        snd_play(S("lever"), 1, 0, 0); snd_play(S("mtf_beep"), 0.6f, 0, 0);
        say(g_flags & F_POWER ? "PA: Heavy Containment lockdown lifted. Checkpoint B is open." : "PA: Heavy Containment lockdown lifted. Checkpoint B is offline: no main power.", 7);
    } else if (what == 3) {
        if (s914_run > 0) message("SCP-914 is running.");
        else if (s914_kind >= 0) message("There is already something in the intake. Wind the key.");
        else if (!P.card && !P.medkits && !P.mags && !P.snav) message("You have nothing 914 could take.");
        else P.menu = 1;
    } else if (what == 7) {
        if (s914_run > 0) return;
        s914_setting = (s914_setting + 1) % 5;
        snd_play(S("lever"), 0.7f, 0, 0);
        { char b[64]; sprintf(b, "SCP-914 set to %s", k914[s914_setting]); message(b); }
    } else if (what == 8) {
        run_914();
    } else if (what == 4) {
        kill_player("You put on SCP-035. Its owner is wearing you now.");
    } else if (what == 12) {
        if (femur_t > 0) return;
        femur_t = 27;
        snd_play(S("lever"), 1, 0, 0); snd_play(S("magnet_down"), 0.8f, 0, 0); snd_play(S("femur"), 0.85f, 0, 0);
        say("[the press comes down. Over the intercom, somebody starts to scream]", 5);
        message("SCP-106 will come to the sound. Stay alive until the magnets catch it.");
        if (!n106->alive) { s106_first = 1; s106_cd = 6; }
    } else if (what == 13) {
        talk_079();
    } else if (what == 9) {
        reach_1162();
    } else if (what == 5) {
        Door *D = &doors[idx];
        int from = P.room;
        if (D->broken) return;
        if (D->open > 0.5f && !D->script_lock) { D->target = 0; snd_play_at(S(D->heavy ? "heavy_close" : "door_close1"), D->pos, 0.9f, 20, 0); return; }
        if (from < 0) from = room_at(vadd(P.pos, vmul(fwd3(), -1)));
        int leave = exit_button(idx);
        if (leave || door_usable(idx, from, P.card, 1)) {
            if (!leave && D->type != E_OPEN && D->type != E_DROP) snd_play(S("keycard"), 0.8f, 0, 0);
            else snd_play(S("button"), 0.7f, 0, 0);
            D->target = 1; D->autoclose = 0;
            snd_play_at(S(D->heavy ? "heavy_open" : (rand() & 1) ? "door_open1" : "door_open2"), D->pos, 0.9f, 22, 0);
        } else {
            snd_play(S(D->type == E_OPEN || D->type == E_DROP ? "door_error" : "keycard_bad"), 0.8f, 0, 0);
            if (idx == door_096w && D->script_lock) message("Sealed by the lockdown. SCP-096's door controller is in the Maintenance tunnel, far west Heavy Containment.");
            else if (D->script_lock && intro < IN_FREE && idx != door_173) message("Locked. Security will open it.");
            else message(door_reason(idx, P.card));
        }
    }
}

/* ---------------- the breach ---------------- */
static void do_breach(void) {
    int i;
    breached = 1; breach_at = game_time;
    g_flags &= ~(F_POWER | F_UNLOCKED); gen_on = 0; power_time = -1; ambient_fade = 0;
    snd_play(S("alarm2"), 0.55f, 0, 0);
    alarm_voice = snd_play(S("alarm"), 0.2f, 0, 1); alarm_left = 40;
    say("PA: Containment breach. Light Containment, SCP-173. Site lockdown in effect. Heavy Containment is sealed.", 9);
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        if (n->script) continue;
        if (n->kind == N_939) n->contained = 0;
        n->state = 0; n->think = frand() * 2;
        /* Light and Heavy Containment security was caught in the first minutes */
        if (n->kind == N_GUARD && zone_of(n->room) != 0 && (n->room == R("Watch desk") || n->room == R("Guard post") || frand() < 0.6f)) {
            int r = n->room;
            kill_npc(n);
            lay_body(n);
            if (r == R("Watch desk")) { add_item(I_P90, r, beside_body(n, 0.3f, 0.02f), 0); add_item(I_AMMO, r, beside_body(n, 1.0f, 0.02f), 0); }
            if (r == R("Guard post")) add_item(I_CARD, r, beside_body(n, 0.4f, 0.03f), 3);
        }
    }
    /* people who didn't make it, and what they carried */
    item_in(I_CARD, "Lockers", 1.1f, 0.03f, 0.4f, 1); lay_body(corpse(R("Lockers"), at("Lockers", 0.5f, 0, 0.8f), 2));
    item_in(I_CARD, "Genetics lab", -0.3f, 0.03f, 1.2f, 1); lay_body(corpse(R("Genetics lab"), at("Genetics lab", -1.0f, 0, 1.6f), 1));
    lay_body(corpse(R("Observation 049"), at("Observation 049", -0.8f, 0, -1.0f), 1));
    {   /* a Level 4 card on one of the dead in east Heavy Containment; which one changes every run */
        static const char *c4[] = {"Turbine hall", "H30", "Security wing", "Capacitor bank", "Medical bay"};
        int k = rand() % 5, j;
        r_l4 = R(c4[k]);
        for (j = 0; j < 5; j++) {
            Npc *b = corpse(R(c4[j]), room_random_point(R(c4[j]), 1.6f), j & 1 ? 0 : 1);
            if (!b) continue;
            lay_body(b);
            if (j == k) add_item(I_CARD, R(c4[j]), beside_body(b, 0.5f, 0.03f), 4);
            else if (j == (k + 2) % 5) add_item(I_MEDKIT, R(c4[j]), beside_body(b, 0.5f, 0.02f), 0);
        }
    }
    /* security who held their posts: they shoot Class-D on sight */
    { Npc *g = staff(N_GUARD, "Security wing", "Security wing|Medical bay|H30|Observation 049"); if (g) g->state = 0; }
    { Npc *g = staff(N_GUARD, "Isolation hall", "Isolation hall|Sample prep|Waste processing|Transfer bay"); if (g) g->state = 0; }
    doors[door_096w].script_lock = 1; doors[door_096w].target = 0;
    lay_body(corpse(R("SCP-096 containment"), at("SCP-096 containment", -3.5f, 0, -2.5f), 2));
    lay_body(corpse(R("Transfer bay"), at("Transfer bay", 1.0f, 0, 0.5f), 0));
    s106_cd = (240 + frand() * 120) * diff_rate[difficulty]; s079_cd = 90; amb_cd = 10;
}

/* lights out for a moment, and something moves */
static void snap_at(V3 p) { static const char *sn[] = {"s173_snap1", "s173_snap2", "s173_snap3"}; snd_play_at(S(sn[rand() % 3]), p, 1, 30, 0); }

static void scene_finish_booth(void) {
    /* 173 goes through the booth: the researcher and the guard */
    Npc *r = find_script(SC_RESEARCHER), *g = find_script(SC_ESCORT);
    V3 o = room_center(r_obs173);
    n173->pos = v3(rooms[r_obs173].x0 + 1.0f, 0, o.z + 0.4f); n173->room = r_obs173; n173->yaw = -PI / 2;
    if (r) { snap_at(r->pos); r->pos = v3(rooms[r_obs173].x0 + 1.5f, 0, o.z - 1.4f); kill_npc(r); add_item(I_CARD, r_obs173, vadd(r->pos, v3(0.7f, 0.03f, 0.4f)), 1); }
    if (g) { g->pos = v3(rooms[r_obs173].x1 - 1.4f, 0, o.z + 1.0f); kill_npc(g); }
}
static void scene_open_door(void) {
    Door *D = &doors[door_173];
    D->script_lock = 0; D->broken = 1; D->target = 1;
    snd_play_at(S("door_sparks"), D->pos, 1, 25, 0); snd_play_at(S("heavy_open"), D->pos, 1, 25, 0);
    message("Sparks. The chamber door's maglock fails and it grinds open.");
    intro = IN_FREE; autosave_want = 1; P.shake = 0.6f;
}
static void intro_skip(void) {
    Npc *a = find_script(SC_DA), *b = find_script(SC_DB);
    V3 c = room_center(r_173);
    if (a) { a->pos = vadd(c, v3(-2.2f, 0, 1.2f)); kill_npc(a); }
    if (b) { b->pos = vadd(c, v3(1.4f, 0, -0.6f)); kill_npc(b); }
    scene_finish_booth();
    { int i; for (i = 0; i < ndoors; i++) if (doors[i].script_lock) { doors[i].script_lock = 0; } }
    do_breach();
    scene_open_door();
    n173->state = 8; n173->pos = v3(-500, 0, -500); n173->room = -1; n173->contained = 0; s173_cd = 1e9f;
    P.pos = vadd(c, v3(0, 0, 4.5f)); P.room = r_173; P.yaw = 0;
    blackout = 0; sub_timer = 0;
}

static void update_script_npc(Npc *n, float dt) {
    Npc *g = find_script(SC_ESCORT);
    V3 c = room_center(r_173);
    float d = dist2d(n->pos, P.pos);
    int moved = 0;
    if (n->script == SC_VICTIM) {   /* SCP-106 has them: down through the floor */
        n->timer += dt;
        n->clip = model_clip(n->model, "idle"); n->anim += dt * 6;
        n->yaw += sinf(n->timer * 17) * 2.5f * dt;
        n->pos.y = -1.95f * clampf((n->timer - 0.6f) / 2.6f, 0, 1);
        if (n->timer > 1.4f && n->timer - dt <= 1.4f) snd_play_at(S("s106_corrode2"), n->pos, 1, 25, 0);
        if (n->timer > 3.4f) { kill_npc(n); n->pos = v3(-200, 0, -200); n->room = -1; }
        return;
    }
    if (n->script == SC_ESCORT) {
        if (intro == IN_ESCORT) {
            if (d > 7.5f) {
                n->yaw += clampf(angdiff(atan2f(P.pos.x - n->pos.x, -(P.pos.z - n->pos.z)), n->yaw), -3 * dt, 3 * dt);
                n->voice_cd -= dt;
                if (n->voice_cd <= 0 && d > 10) { say("Guard: Keep up, D-0917. Don't make me come back for you.", 3.5f); n->voice_cd = 9; }
            } else moved = !npc_goto(n, esc_point, 1.45f, dt);
        } else if (intro == IN_TEST || intro == IN_FREE) {
            V3 t = vadd(room_center(r_obs173), v3(1.6f, 0, 1.2f));
            moved = !npc_goto(n, t, 1.4f, dt) && dist2d(n->pos, t) > 0.3f;
            if (!moved) n->yaw = -PI / 2;
        } else if (intro == IN_ENTER) {
            n->yaw += clampf(angdiff(atan2f(doors[door_173].pos.x - n->pos.x, -(doors[door_173].pos.z - n->pos.z)), n->yaw), -3 * dt, 3 * dt);
        }
        n->clip = model_clip(n->model, moved ? "walk" : "idle");
    } else if (n->script == SC_DA || n->script == SC_DB) {
        V3 t = n->pos; float near_d = 0.3f;
        if (intro == IN_ESCORT && g) { t = g->pos; near_d = n->script == SC_DA ? 1.8f : 3.0f; }
        else if (intro == IN_ENTER || intro == IN_TEST) t = vadd(c, n->script == SC_DA ? v3(-2.2f, 0, 1.2f) : (intro == IN_TEST && intro_t > 9 ? v3(1.4f, 0, -0.6f) : v3(2.2f, 0, 1.2f)));
        if (intro >= IN_ESCORT && dist2d(n->pos, t) > near_d) moved = !npc_goto(n, t, intro == IN_ESCORT ? 1.5f : 1.0f, dt);
        if (!moved && intro >= IN_ENTER) n->yaw += clampf(angdiff(atan2f(n173->pos.x - n->pos.x, -(n173->pos.z - n->pos.z)), n->yaw), -3 * dt, 3 * dt);
        n->clip = model_clip(n->model, moved ? "walk" : "idle");
    } else {
        n->clip = model_clip(n->model, "idle");
    }
}

static void intro_update(float dt) {
    static const char *pa[] = {
        "PA: Good morning, Site-09. Light Containment is on the morning rota.",
        "PA: Dr. Halvorsen to Lab 02. Dr. Halvorsen to Lab 02. SCP-914 test series resumes at ten.",
        "PA: Reminder: Heavy Containment is restricted to Level 3 personnel and above.",
        "PA: The Tesla gate in Heavy Containment is back in service. Do not approach while it is live.",
    };
    float t0 = intro_t;
    intro_t += dt;
    #define AT(x) (t0 < (x) && intro_t >= (x))
    pa_cd -= dt;
    if (pa_cd <= 0 && intro <= IN_ENTER) { pa_cd = 35 + frand() * 15; snd_play(S("mtf_beep"), 0.5f, 0, 0); say(pa[pa_step++ % 4], 5); }
    switch (intro) {
    case IN_CELL:
        if (AT(2.0f)) { snd_play(S("mtf_beep"), 0.6f, 0, 0); say("PA: Class-D D-0917, D-4410 and D-8812, report for SCP-173 testing. Security to the cell block.", 7); }
        if (AT(8.0f)) {
            int cells[3], k;
            cells[0] = door_cell; cells[1] = door_of(R("Cell 3")); cells[2] = door_of(R("Cell 5"));
            for (k = 0; k < 3; k++) { doors[cells[k]].script_lock = 0; doors[cells[k]].target = 1; }
            snd_play_at(S("door_open1"), doors[door_cell].pos, 1, 20, 0);
            say("Guard: D-0917. On your feet - you're on 173 duty this morning. Follow me, stay close, no talking.", 7);
            intro = IN_ESCORT; intro_t = 0;
        }
        break;
    case IN_ESCORT: {
        Npc *g = find_script(SC_ESCORT);
        if (g && dist2d(g->pos, esc_point) < 0.8f && dist2d(P.pos, g->pos) < 7) {
            doors[door_173].script_lock = 0; doors[door_173].target = 1;
            snd_play_at(S("heavy_open"), doors[door_173].pos, 1, 25, 0);
            say("Guard: In you go, all three of you. Line up facing it and do NOT take your eyes off it.", 7);
            intro = IN_ENTER; intro_t = 0;
        }
        break; }
    case IN_ENTER: {
        Npc *a = find_script(SC_DA), *b = find_script(SC_DB);
        int ready = P.room == r_173 && dist2d(P.pos, doors[door_173].pos) > 2.5f &&
                    (!a || a->room == r_173) && (!b || b->room == r_173);
        if (fmodf(intro_t, 14) < dt && intro_t > 10 && P.room != r_173) say("Guard: Inside. Now. I won't ask again.", 4);
        doors[door_173].target = 1;   /* held for you: the others' auto-close must not shut it in your face */
        if (ready) {
            doors[door_173].target = 0; doors[door_173].script_lock = 1;
            snd_play_at(S("heavy_close"), doors[door_173].pos, 1, 25, 0);
            intro = IN_TEST; intro_t = 0;
        }
        break; }
    case IN_TEST: {
        Npc *a = find_script(SC_DA), *b = find_script(SC_DB);
        if (AT(1.5f)) say("Researcher (intercom): Subjects, keep your eyes on SCP-173 at all times. If you must blink, say so first.", 7);
        if (AT(8.0f)) say("D-4410: ...B-blinking.", 3);
        if (AT(10.0f)) say("Researcher: Thank you. D-8812, step closer to the subject. Slowly.", 5);
        if (AT(14.0f)) { snd_play(S("mtf_beep"), 0.6f, 0, 0); say("PA: Power fluctuation in Light Containment. Please stand by.", 5); flicker = 2.0f; snd_play(S("light1"), 1, 0, 0); }
        if (AT(17.5f)) { blackout = 2.4f; snd_play(S("light2"), 1, 0, 0); snd_play(S("blackout"), 0.8f, 0, 0); P.flashlight = 0; }
        if (AT(18.3f) && a) { snap_at(a->pos); n173->pos = vadd(a->pos, v3(0.6f, 0, -0.5f)); n173->yaw = atan2f(P.pos.x - n173->pos.x, -(P.pos.z - n173->pos.z)); kill_npc(a); }
        if (AT(20.2f)) { snd_play(S("horror2"), 0.9f, 0, 0); say("D-8812: Oh god. Oh god! Keep looking at it! Don't you DARE blink!", 5); }
        if (AT(25.0f)) { blackout = 2.8f; snd_play(S("light3"), 1, 0, 0); snd_play(S("blackout"), 0.8f, 0, 0); }
        if (AT(25.7f) && b) { snap_at(b->pos); kill_npc(b); }
        if (AT(26.6f)) scene_finish_booth();
        if (AT(27.9f)) { do_breach(); n173->state = 7; n173->contained = 0; s173_unseen = 0; snd_play(S("intro_horror"), 0.7f, 0, 0); }
        if (AT(31.5f)) scene_open_door();
        break; }
    }
    #undef AT
}

/* ---------------- objectives ---------------- */
static const char *hint;
static const char *objective(void) {
    static char found[96];
    int z = zone_of(P.room);
    hint = NULL; arrow_on = 0;
    if (pd_on) { target_room = -1; hint = "Somewhere in here a ventilation fan is turning. Air means a way out."; return "Find a way out of SCP-106's pocket dimension."; }
    if (femur_t > 0) { target_room = r_femur; return "Stay away from SCP-106 until the femur breaker has done its work."; }
    switch (intro) {
    case IN_CELL: target_room = -1; return "Wait in your cell.";
    case IN_ESCORT: { Npc *g = find_script(SC_ESCORT); target_room = -1; if (g) { arrow_on = 1; arrow_at = g->pos; } return "Follow the guard."; }
    case IN_ENTER: target_room = r_173; arrow_on = 1; arrow_at = room_center(r_173); return "Enter SCP-173's containment chamber.";
    case IN_TEST: target_room = r_173; return breached ? "Get out." : "Keep your eyes on SCP-173. Blink [SPACE] only when you must.";
    }
    if (P.card == 0) {
        if (card_item >= 0 && !items[card_item].taken && items[card_item].room != r_obs173) {
            target_room = items[card_item].room;
            sprintf(found, "Find a keycard. There is one lying in %s.", map_room_def(target_room)->name);
            return found;
        }
        if (card_item < 0 && s914_kind == I_CARD) { target_room = r_914; return "Your keycard is in SCP-914. Set the dial and wind the key."; }
        target_room = r_obs173; return "Find a keycard. The researcher in the observation booth next door had one.";
    }
    if (z == 2) {
        if (!P.snav) hint = "Somebody out here left an S-NAV behind: try the offices, storage, archive and break room. Without one, [M] shows only where you've been.";
        if (P.card < 3) { target_room = r_914; if (P.room == r_914) hint = "Read the operator notes by the machine."; return "Checkpoint A needs Level 3. Refine your card in SCP-914 (Lab 02, east side of Light Containment)."; }
        target_room = r_chkA; { static char l[96]; sprintf(l, "You have Level %d. Leave Light Containment through Checkpoint A.", P.card); return l; }
    }
    if (z == 1) {
        if (!P.seen_east) {
            if (door_096w >= 0 && doors[door_096w].script_lock) { target_room = r_maint; hint = s106_done ? "SCP-106 is back in its pit." : "If the floor starts to rot under you, run. The Femur breaker, next to SCP-106's pit out west, can put it back for good."; return "The only way east is through SCP-096's room, and the lockdown sealed it. Release its doors from the Maintenance tunnel, far west Heavy Containment."; }
            target_room = r_096; hint = "SCP-096 is in there. Walk behind it. Never look at its face."; return "Go through SCP-096's containment into east Heavy Containment.";
        }
        if (!(g_flags & F_UNLOCKED)) {
            if (P.card < 4) {
                target_room = -1;
                hint = P.room >= 0 && rooms[P.room].sector == 'P' ? "Something here hunts by sound. Crouch [CTRL]; voices may not be people." :
                       s079_talk ? "Or restore main power and take SCP-079's offer, in the north." : "SCP-049 is loose - keep moving. In the power wing, crouch [CTRL]."; return "Containment Controls needs Level 4. Search the staff who died in east Heavy Containment."; }
            target_room = r_controls; return "Lift the lockdown at Containment Controls.";
        }
        if (!(g_flags & F_POWER)) {
            hint = "SCP-939 hunts the power wing by sound. Crouch [CTRL].";
            if (!exciter_on) { target_room = r_exciter; return "Checkpoint B also needs main power. Prime the field exciter in the power wing, then start the Generator."; }
            target_room = r_gen; return "Start the Generator.";
        }
        target_room = r_chkB; return "Checkpoint B is open. Get into the Entrance Zone.";
    }
    if (P.card < 5) { target_room = -1; hint = P.has_gun ? NULL : "The Armory (Level 3) has a P90. Nine-Tailed Fox shoot Class-D on sight."; return "The gates need Level 5. Senior staff keep them: search the Entrance Zone offices."; }
    {
        V3 a = room_center(map_exit_rooms[0]), b = room_center(map_exit_rooms[1]);
        target_room = dist2d(P.pos, a) < dist2d(P.pos, b) ? map_exit_rooms[0] : map_exit_rooms[1];
    }
    return "Get out through Gate A (surface) or Gate B (rail).";
}

/* ---------------- facility events ---------------- */
/* never leave the player without a way to get a card: if there is none they can
   walk to, one replacement turns up (the same one is moved, never a second) */
static void card_failsafe(void) {
    int i, spare = -1, room = R("Lockers");
    float best = 1e9f;
    V3 p;
    card_item = -1;
    reach_flood(P.room, 0, last_room);
    for (i = 0; i < nitems; i++) {
        float d;
        if (items[i].kind != I_CARD || items[i].taken) continue;
        if (items[i].spare) spare = i;
        if (!reach_has(items[i].room)) continue;
        d = items[i].room == r_obs173 ? 0 : dist2d(items[i].pos, P.pos);   /* the story's card first */
        if (d < best) { best = d; card_item = i; }
    }
    if (card_item >= 0) return;
    if (s914_kind == I_CARD && (s914_run > 0 || reach_has(r_914))) return;   /* it is still in the machine */
    if (reach_has(room)) p = at("Lockers", -1.0f, 0.03f, 1.0f);
    else {   /* cut off from there: at the player's feet */
        room = P.room;
        p = vadd(P.pos, v3(sinf(P.yaw) * 0.8f, 0.03f, -cosf(P.yaw) * 0.8f));
        if (room_at(p) != room) p = v3(P.pos.x, 0.03f, P.pos.z);
    }
    if (spare >= 0) { items[spare].room = room; items[spare].pos = clear_spot(room, p); card_item = spare; }
    else {
        Item *it = add_item(I_CARD, room, p, 1);
        if (!it) return;
        it->spare = 1; card_item = (int)(it - items);
    }
    say(room == P.room ? "[a keycard lies on the floor nearby]" : "[a keycard lies beside the body in Lockers]", 5);
}

static void facility_update(float dt) {
    int i;
    if (intro < IN_FREE) intro_update(dt);
    if (blackout > 0) blackout -= dt;
    if (flicker > 0) flicker -= dt;
    if (s1162_cd > 0) s1162_cd -= dt;
    if (s914_run > 0) { s914_run -= dt; if (s914_run <= 0) refine_done(); }
    shot_t += dt;
    if (!breached) return;
    /* the femur breaker: SCP-106 comes for the noise, and the magnets take it */
    if (femur_t > 0) {
        float was = femur_t;
        femur_t -= dt;
        if (was > 21 && femur_t <= 21) say("PA: Femur breaker cycling. All personnel keep clear of SCP-106's containment.", 5);
        if (femur_t <= 0) {
            femur_t = 0; s106_done = 1; autosave_want = 1; P.shake = 0.8f;
            if (n106->alive) { n106->alive = 0; snd_play_at(S("s106_wall"), n106->pos, 1, 30, 0); }
            if (s106_voice >= 0) { snd_stop(s106_voice); s106_voice = -1; }
            snd_play(S("magnet_up"), 1, 0, 0);
            say("PA: SCP-106 has been recontained.", 6);
            message("The magnets slam shut. SCP-106 won't be coming for you again.");
        }
    }
    if (alarm_voice >= 0) { alarm_left -= dt; if (alarm_left <= 0) { snd_stop(alarm_voice); alarm_voice = -1; } }

    calm_t = in_trouble() ? 0 : calm_t + dt;
    /* SCP-173 turns up again */
    if (calm_t > 20 && intro == IN_FREE && n173->state == 8 && P.room >= 0 && rooms[P.room].corridor) {
        int z = zone_of(P.room);
        if (!s173_met && z == 2 && P.card >= 2 && (last_room == r_914 || game_time > breach_at + 300)) { if (place_173_near(8, 15, 1) || place_173_near(9, 16, 0)) { s173_met = 1; say("[stone scraping on concrete, somewhere ahead]", 3); s173_cd = 150 + frand() * 90; } }
        else if (s173_met) {
            s173_cd -= dt;
            if (s173_cd <= 0) {
                s173_cd = 120 + frand() * 90;
                s173_cd *= diff_rate[difficulty];
                /* once per run the lights go, and when they come back it is there */
                if (!ev_dark && frand() < 0.6f && place_173_near(8, 13, 1)) {
                    ev_dark = 1; blackout = 1.3f; flicker = 3.5f; P.shake = 0.4f;
                    snd_play(S("blackout"), 0.9f, 0, 0); snd_play_at(S("s173_drag"), n173->pos, 1, 30, 0);
                }
                else if (frand() < (z == 2 ? 0.6f : 0.45f)) { place_173_near(13, 20, 0); if (z == 1) s173_hcz = 1; }
            }
        }
    }
    /* SCP-049 leaves its chamber when you reach its half of Heavy Containment */
    if (!P.seen_east && east_half(P.room)) {
        P.seen_east = 1;
        n049->contained = 0; n049->state = 0; n049->think = 3;
        doors[door_049].target = 1; doors[door_049].autoclose = 0;
        snd_play_at(S("heavy_open"), doors[door_049].pos, 1, 30, 0);
    }
    if (P.card == 0 && intro == IN_FREE && P.room >= 0) card_failsafe();
    {   /* moving into another zone is a good moment to save */
        static int zone_was = -2;
        int z = zone_of(P.room);
        if (z >= 0 && z != zone_was) { if (zone_was >= 0) autosave_want = 1; zone_was = z; }
    }

    /* Nine-Tailed Fox come in once the power is back (or after twenty minutes) */
    if (mtf_spawned < 2 && intro == IN_FREE && P.room >= 0 &&
        ((mtf_spawned == 0 && (game_time > breach_at + 420 || ((g_flags & F_POWER) && game_time - power_time > 30))) ||
         (mtf_spawned == 1 && game_time > breach_at + 900))) {
        /* they come in through the nearest checkpoint to wherever you are, out of sight */
        int k, best = -1, tries;
        for (tries = 0; tries < 400; tries++) {
            int q = rand() % nrooms;
            float dd = dist2d(room_center(q), P.pos);
            if (!rooms[q].corridor || zone_of(q) != zone_of(P.room) || dd < 35 || dd > 70) continue;
            if (line_clear(v3(room_center(q).x, 1.5f, room_center(q).z), eye_pos())) continue;
            best = q; break;
        }
        if (best < 0) best = R("Reception");
        mtf_spawned++;
        snd_play(S("mtf_announce"), 1, 0, 0);
        say(mtf_spawned == 1 ? "INTERCOM: Mobile Task Force unit Epsilon-11, designated Nine-Tailed Fox, has entered the facility."
                             : "INTERCOM: Epsilon-11 second team deployed. All Class-D personnel are to be terminated on sight.", 8);
        for (k = 0; k < 3; k++) { Npc *n = spawn(N_MTF, best, room_random_point(best, 0.8f)); if (n) n->think = k * 3; }
    }

    if (!gate_team && P.card >= 5 && (g_flags & F_POWER) && intro == IN_FREE && P.room >= 0 && zone_of(P.room) == 0) {
        static float retry;
        if ((retry -= dt) <= 0) {
            retry = 1;
            if (mtf_hold_gates()) { gate_team = 1; if (!mtf_spawned) mtf_spawned = 1;   /* they are the first team, not extra to it */ snd_play(S("mtf_beep"), 0.7f, 0, 0); say("INTERCOM: Epsilon-11, a Class-D has a gate card. Hold both gates. Nobody leaves.", 6); }
        }
    }

    /* SCP-079 plays with the doors, the lights and the PA near you. It keeps its word if you deal with it. */
    s079_cd -= dt;
    if (s079_cd <= 0 && calm_t < 8) s079_cd = 3;   /* not while something is after you */
    else if (s079_cd <= 0 && !s079_deal) calm_t = 8;   /* and nothing else for a moment after it */
    if (s079_cd <= 0 && !s079_deal && P.room >= 0 && frand() < 0.45f) {
        static const char *bc[] = {"s079_b3", "s079_b4", "s079_b5", "s079_b6", "s079_b7"};
        int k, n = 0;
        s079_cd = (70 + frand() * 60) * diff_rate[difficulty];
        if (frand() < 0.5f) {   /* every door around you opens at once */
            for (k = 0; k < ndoors; k++) {
                Door *D = &doors[k];
                if ((D->type != E_OPEN && !(D->type == E_KEY && D->level <= 2)) || D->broken || D->script_lock || dist2d(D->pos, P.pos) > 16) continue;
                D->target = 1; D->autoclose = 14; n++;
                snd_play_at(S("door_fast"), D->pos, 0.9f, 22, 0);
            }
            if (n) say("[doors slide open all around you. SCP-079 is laughing over the PA]", 4);
        }
        if (!n) { blackout = 1.8f; flicker = 3; snd_play(S("blackout"), 0.9f, 0, 0); say("[SCP-079 cuts the lights]", 3); }
        snd_play(S(bc[rand() % 5]), 0.6f, 0, 0);
    }
    else if (s079_cd <= 0 && !s079_deal && P.room >= 0 && rooms[P.room].ndoors) {
        int d = rooms[P.room].doors[rand() % rooms[P.room].ndoors], tries = 0;
        s079_cd = (80 + frand() * 70) * diff_rate[difficulty];
        while ((doors[d].type == E_HALL || doors[d].type == E_WINDOW || doors[d].broken) && tries++ < 12) d = rooms[P.room].doors[rand() % rooms[P.room].ndoors];
        if (doors[d].type != E_HALL && doors[d].type != E_WINDOW && !doors[d].broken) {
            doors[d].target = 0; doors[d].lock079 = 10;
            snd_play_at(S("door_079"), doors[d].pos, 1, 25, 0);
            snd_play(S(rand() & 1 ? "s079_broadcast1" : "s079_broadcast2"), 0.7f, 0, 0);
            say("[the PA crackles - SCP-079 is in the door system]", 4);
            flicker = 1.5f;
        }
    }

    /* the Tesla gate, live only with main power */
    if ((g_flags & F_POWER) && r_tesla >= 0) {
        V3 c = room_center(r_tesla);
        float ph;
        tesla_t += dt;
        ph = fmodf(tesla_t, 4.0f);
        if (tesla_voice < 0) tesla_voice = snd_play_at(S("tesla_idle"), c, 0.5f, 15, 1);
        if (ph >= 2.0f && ph - dt < 2.0f) snd_play_at(S("tesla_windup"), c, 0.9f, 20, 0);
        if (ph >= 2.8f && ph - dt < 2.8f) snd_play_at(S("tesla_shock"), c, 1, 25, 0);
        #define TESLA_OFF(p) (tesla_vert ? fabsf((p).z - c.z) : fabsf((p).x - c.x))
        if (ph > 2.8f && ph < 3.3f && TESLA_OFF(P.pos) < 0.9f && P.room == r_tesla) kill_player("Electrocuted by the Tesla gate. Site security works as designed.");
        for (i = 0; i < nnpc; i++) if (ph > 2.8f && ph < 3.3f && npc[i].alive && npc[i].room == r_tesla && TESLA_OFF(npc[i].pos) < 0.9f && npc[i].hp < 1e8f) {
            npc_hurt(&npc[i], 9999, c);
        }
        #undef TESLA_OFF
    }

    /* SCP-012 compulsion */
    if (P.room == r_012) {
        V3 c = vadd(room_center(r_012), v3(0, 0, -2.5f));
        float d = dist2d(P.pos, c);
        if (d < 4.5f && player_sees(c, 1.2f, 0.5f)) {
            V3 pull = vnorm(vsub(c, P.pos));
            P.pos = vadd(P.pos, vmul(pull, 0.6f * dt));
            if (d < 1.2f) { P.hp -= 6 * dt; if (P.hp <= 0) kill_player("You finished SCP-012's composition in your own blood."); }
            if (rand() % 200 == 0) snd_play(S("s012_speech"), 0.6f, 0, 0);
        }
    }
    /* SCP-035 talks to whoever is near */
    s035_cd -= dt;
    if (P.room == r_035 && s035_cd <= 0) {
        static const char *l[] = {"SCP-035: \"You look tired. Put me on, and you'll walk out of here.\"",
                                  "SCP-035: \"They left you to die. I won't.\"",
                                  "SCP-035: \"Just for a moment. Just try me on.\""};
        say(l[rand() % 3], 5); s035_cd = 10; snd_play(S("s035_whisper"), 0.6f, 0, 0);
    }

    /* ambience */
    amb_cd -= dt;
    if (amb_cd <= 0) {
        static const char *a[] = {"amb1", "amb2", "amb3", "amb4", "amb5", "drip"};
        char zn[16];
        amb_cd = 16 + frand() * 22;
        sprintf(zn, "z%d_%d", zone_of(P.room) == 2 ? 1 : zone_of(P.room) == 1 ? 2 : 3, 1 + 2 * (rand() % 5));
        snd_play(S(frand() < 0.65f ? zn : a[rand() % 6]), 0.4f, (frand() - 0.5f) * 1.4f, 0);
    }
}

/* ---------------- player ---------------- */
/* moving, breathing and blinking: the same in the site and in the pocket dimension */
static void pd_collide(V3 *p, float r);
static void player_walk(float dt) {
    V3 f = v3(sinf(P.yaw), 0, -cosf(P.yaw)), r = v3(cosf(P.yaw), 0, sinf(P.yaw)), mv = v3(0, 0, 0), old = P.pos;
    float speed, moved, k;
    int running, held = P.pd_timer > 0;
    static int breath_voice = -1; static float breath_cd;
    if (g_mouse_captured) {
        P.yaw += g_mouse_dx * mouse_sens;
        P.pitch = clampf(P.pitch - g_mouse_dy * mouse_sens, -1.45f, 1.45f);
    }
    if (g_keys['W']) mv = vadd(mv, f);
    if (g_keys['S']) mv = vsub(mv, f);
    if (g_keys['D']) mv = vadd(mv, r);
    if (g_keys['A']) mv = vsub(mv, r);
    P.crouched = g_keys[VK_CONTROL] || g_keys['C'];
    P.crouch = clampf(P.crouch + (P.crouched ? dt : -dt) / 0.22f, 0, 1);
    /* run until you are out of breath, and then you need a moment */
    if (P.stamina <= 0.01f) P.winded = 1;
    if (P.stamina > 0.3f) P.winded = 0;
    running = g_keys[VK_SHIFT] && !P.winded && !P.crouched && vlen(mv) > 0 && !g_keys['S'];
    speed = P.crouched ? 1.2f : running ? 4.7f : P.winded ? 2.1f : 2.5f;
    if (P.hp < 25) speed *= 0.88f;
    if (P.aim_slow > 0) speed *= 0.8f;
    if (held) speed = 0;
    P.stamina = clampf(P.stamina + (running ? -0.115f : vlen(mv) > 0 ? 0.075f : 0.11f) * dt, 0, 1);
    mv = vlen(mv) > 0 ? vmul(vnorm(mv), speed) : mv;
    k = clampf(dt * (vlen(mv) > 0 ? 11.0f : 14.0f), 0, 1);   /* a little weight, no skating */
    P.vel = vadd(P.vel, vmul(vsub(mv, P.vel), k));
    P.pos.x += P.vel.x * dt; P.pos.z += P.vel.z * dt;
    if (pd_on) pd_collide(&P.pos, 0.3f); else collide_move(&P.pos, 0.3f, 0);
    moved = dist2d(old, P.pos);
    P.run_fov += ((running && moved > 0 ? 1.0f : 0.0f) - P.run_fov) * clampf(dt * 5, 0, 1);
    P.noise = P.crouched ? 1.5f : running ? 16 : moved > 0.2f * dt ? 6 : 0;
    if (P.winded && P.noise < 5) P.noise = 5;   /* they can hear you panting */
    if (moved > 0.0005f) {
        float ob = P.bob;
        P.bob += moved * 1.9f;
        if ((int)(ob / PI) != (int)(P.bob / PI)) {
            static const char *st[] = {"step1", "step2", "step3", "step4"}, *rn[] = {"run1", "run2", "run3"};
            if (P.room >= 0 && rooms[P.room].sector == 'P') snd_play(S(rand() & 1 ? "metal1" : "metal2"), running ? 0.5f : 0.3f, 0, 0);
            else if (!P.crouched) snd_play(S(running ? rn[rand() % 3] : st[rand() % 4]), running ? 0.5f : 0.3f, 0, 0);
        }
    }
    breath_cd -= dt;
    if (P.stamina < 0.35f && breath_cd <= 0 && !snd_playing(breath_voice)) {
        breath_voice = snd_play(S(P.winded ? "pl_breath2" : "pl_breath1"), P.winded ? 0.6f : 0.4f, 0, 0);
        breath_cd = 1.5f;
    }
    if (P.shake > 0) P.shake = clampf(P.shake - dt * 1.6f, 0, 1);
    /* blinking */
    P.blink -= dt / (difficulty == 2 ? 7.5f : 9.0f);
    if (g_keys[VK_SPACE] || P.blink <= 0) { P.blink_closed = 0.18f; P.blink = 1; }
    if (P.blink_closed > 0) P.blink_closed -= dt;
    if (P.hurt > 0) P.hurt -= dt * 1.5f;
    if (P.flash > 0) P.flash -= dt;
    P.recoil = clampf(P.recoil - dt * 8, 0, 1);
    if (P.aim_slow > 0) P.aim_slow -= dt;
}
static void use_medicine(void) {
    if (P.hp >= 100) return;
    if (P.pills && (P.hp < 40 || !P.medkits)) { P.pills--; P.hp = 100; message("You swallow the pill. The pain is simply... gone."); snd_play(S("pickup"), 0.6f, 0, 0); }
    else if (P.medkits) { P.medkits--; P.hp = clampf(P.hp + 50, 0, 100); message("You patch yourself up."); snd_play(S("pickup"), 0.6f, 0, 0); }
}
/* what you have laid eyes on, for the report at the end */
static void note_sightings(float dt) {
    static float cd;
    int k;
    if ((cd -= dt) > 0) return;
    cd = 0.4f;
    for (k = 0; k < nnpc; k++) {
        const Npc *n = &npc[k];
        if (!n->alive || n->kind > N_939 || (P.met & (1 << n->kind)) || dist2d(n->pos, P.pos) > 20) continue;
        if (P.blink_closed <= 0 && player_sees(n->pos, 1.0f, 0.6f)) P.met |= 1 << n->kind;
    }
    if (P.room == r_012) P.met |= 1 << 8;
    if (P.room == r_035) P.met |= 1 << 9;
    if (P.room == r_079) P.met |= 1 << 10;
    if (P.room == r_914) P.met |= 1 << 11;
    if (P.room == r_1162) P.met |= 1 << 12;
}
#define NSCPS 12   /* how many there are to see (049-2 counts with 049) */

static void pd_enter(void);
static void player_update(float dt) {
    player_walk(dt);
    note_sightings(dt);
    {
        int nr = room_at(P.pos);
        if (nr >= 0 && nr != P.room) {
            if (P.room >= 0) last_room = P.room;
            P.room = nr; rooms[nr].visited = 1; rooms_crossed++;
            if (nr == map_exit_rooms[0] || nr == map_exit_rooms[1]) {
                state = ST_WIN; plat_set_mouse_capture(0);
                snd_play(S("door_open1"), 1, 0, 0);
            }
        }
    }
    if (P.menu) {
        static const int kinds[] = {I_CARD, I_MEDKIT, I_AMMO, I_SNAV};
        int k;
        for (k = 0; k < 4; k++) if (g_keys_hit['1' + k]) intake_put(kinds[k]);
        if (g_keys_hit['E'] || g_keys_hit[VK_ESCAPE] || !near_pt(p914(-4.3f, 3.6f), 2.5f)) P.menu = 0;
        return;
    }
    if (g_keys_hit['F'] && blackout <= 0) { P.flashlight = !P.flashlight; snd_play(S("lightswitch"), 0.6f, 0, 0); }
    if (g_keys_hit['E']) interact();
    if (g_keys_hit['H']) use_medicine();
    if (g_keys_hit['M'] || g_keys_hit[VK_TAB]) show_map = !show_map;
    /* gun */
    if (P.has_gun) {
        P.gun_cool -= dt;
        if (P.reload > 0) {
            P.reload -= dt;
            if (P.reload <= 0 && P.mags > 0) { P.ammo = 50; P.mags--; }
        } else if (g_mouse_l && P.gun_cool <= 0 && showdoc < 0) player_shoot();
        if (g_keys_hit['R'] && P.reload <= 0 && P.mags > 0 && P.ammo < 50) { P.reload = 2.2f; snd_play(S("pickup2"), 0.8f, 0, 0); }
    }
    if (P.mags914 > P.mags) P.mags914 = P.mags;   /* used up like any other */
    if (P.kits914 > P.medkits) P.kits914 = P.medkits;
    if (P.pd_timer > 0) {
        P.pd_timer -= dt;
        if (P.pd_timer <= 0) pd_enter();
    }
    if (showdoc >= 0) { showdoc_timer -= dt; if (showdoc_timer <= 0 || g_keys_hit[VK_RETURN]) showdoc = -1; }
    if (P.hp < 30) { P.cough -= dt; if (P.cough <= 0) { P.cough = 4; snd_play(S("pl_heart"), 0.6f, 0, 0); } }
    g_card = P.card;
}

static unsigned map_rooms_hash(void) {
    unsigned h = 7; int i; const char *c;
    for (i = 0; i < nrooms; i++) { const MapRoom *m = map_room_def(i); for (c = m->name; *c; c++) h = h * 33 + (unsigned char)*c; h = h * 33 + m->x * 64 + m->y; }
    return h;
}
#include "pocket.h"
#include "save.h"
#include "music.h"

/* =================================================================
   Presentation. Everything from here to the test harness only draws;
   no game rules live here. OpenGL 1.1 fixed function: per-vertex
   lighting, alpha blending and a few small textures made at start-up.
   ================================================================= */

static float vrand(void) {   /* visual noise only: leaves the game's rand() alone */
    static unsigned s = 0x2545F491u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return (s & 0xFFFF) / 65535.0f;
}

/* ---------------- generated textures ---------------- */
static GLuint T_soft, T_shadow, T_grain, T_blood, T_rot, T_paper, T_screen, T_font;
static GLuint T_tan, T_grate, T_desk_fx, T_olive_fx, T_sheetlike;

static GLuint make_tex(int w, int h, const unsigned char *px, int repeat, int filter) {
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == 0 ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter == 0 ? GL_NEAREST : filter == 1 ? GL_LINEAR : GL_LINEAR_MIPMAP_NEAREST);
    if (filter == 2) gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    return id;
}
static void texel(unsigned char *p, int r, int g, int b, int a) {
    p[0] = (unsigned char)(r < 0 ? 0 : r > 255 ? 255 : r); p[1] = (unsigned char)(g < 0 ? 0 : g > 255 ? 255 : g);
    p[2] = (unsigned char)(b < 0 ? 0 : b > 255 ? 255 : b); p[3] = (unsigned char)(a < 0 ? 0 : a > 255 ? 255 : a);
}
/* a ragged pool with droplets around it */
static void make_splat(unsigned char *px, int n, int r, int g, int b) {
    float dx[36], dy[36], dr[36];
    int x, y, i;
    for (i = 0; i < 36; i++) {
        float a = vrand() * 6.283f, d = 0.5f + vrand() * 0.4f;
        dx[i] = cosf(a) * d; dy[i] = sinf(a) * d; dr[i] = 0.015f + vrand() * vrand() * 0.09f;
    }
    for (y = 0; y < n; y++) for (x = 0; x < n; x++) {
        float u = (x + 0.5f) / n * 2 - 1, v = (y + 0.5f) / n * 2 - 1, d = sqrtf(u*u + v*v), a = atan2f(v, u);
        float edge = 0.52f + 0.11f * sinf(a * 3 + 1.3f) + 0.07f * sinf(a * 7 + 0.4f) + 0.035f * sinf(a * 17 + 2.0f);
        float al = clampf((edge - d) * 14, 0, 1), m;
        for (i = 0; i < 36; i++) {
            float q = sqrtf((u - dx[i]) * (u - dx[i]) + (v - dy[i]) * (v - dy[i]));
            al += clampf((dr[i] - q) * 30, 0, 1);
        }
        m = 0.85f + 0.3f * sinf(u * 7 + sinf(v * 5) * 2) * sinf(v * 9 + u * 3) + (vrand() - 0.5f) * 0.18f;
        if (d < edge * 0.6f) m *= 0.72f;   /* thick, darker middle */
        texel(px + (y * n + x) * 4, (int)(r * m), (int)(g * m), (int)(b * m), (int)(clampf(al, 0, 1) * 235));
    }
}

static void gfx_textures(void) {
    static unsigned char px[128 * 128 * 4];
    int x, y;
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {   /* soft round light */
        float u = (x + 0.5f) / 32 - 1, v = (y + 0.5f) / 32 - 1, d = sqrtf(u*u + v*v), a = clampf(1 - d, 0, 1);
        texel(px + (y * 64 + x) * 4, 255, 255, 255, (int)(a * a * 255));
    }
    T_soft = make_tex(64, 64, px, 0, 1);
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {   /* contact shadow: darker core */
        float u = (x + 0.5f) / 32 - 1, v = (y + 0.5f) / 32 - 1, d = sqrtf(u*u + v*v), a = clampf((1 - d) / 0.75f, 0, 1);
        texel(px + (y * 64 + x) * 4, 255, 255, 255, (int)(a * a * (3 - 2 * a) * 255));
    }
    T_shadow = make_tex(64, 64, px, 0, 1);
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) {   /* sparse film grain */
        float r = vrand();
        int c = r < 0.14f ? 255 : 0, a = r < 0.36f ? 255 : 0;
        texel(px + (y * 128 + x) * 4, c, c, c, a);
    }
    T_grain = make_tex(128, 128, px, 1, 0);
    make_splat(px, 128, 92, 8, 6);
    T_blood = make_tex(128, 128, px, 0, 2);
    make_splat(px, 128, 30, 20, 12);
    T_rot = make_tex(128, 128, px, 0, 2);
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) {   /* paper */
        float m = (vrand() - 0.5f) * 14 + 5 * sinf(x * 0.098f + 2 * sinf(y * 0.049f)) * sinf(y * 0.147f);
        texel(px + (y * 128 + x) * 4, (int)(214 + m), (int)(208 + m), (int)(190 + m), 255);
    }
    T_paper = make_tex(128, 128, px, 1, 1);
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {   /* console screen: scanlines and text */
        int on = (y % 6 >= 2 && y % 6 <= 3) && x > 4 && x < 4 + ((y / 6) * 29 + 17) % 50 && ((x / 3 + y / 6) % 5);
        int s = y & 1 ? 0 : 8;
        texel(px + (y * 64 + x) * 4, 8 + s + (on ? 20 : 0), 34 + s + (on ? 90 : 0), 28 + s + (on ? 60 : 0), 255);
    }
    T_screen = make_tex(64, 64, px, 1, 1);
    T_font = tex_load("font", 0);
}

/* ---------------- 3D building blocks ---------------- */
static float obj_r = 1, obj_g = 1, obj_b = 1;
static void tint(float r, float g, float b) { obj_r = r; obj_g = g; obj_b = b; }
/* a tint for brass, copper and beige plastic (T_tan is near white, so held down a little) */
static void brass(float r, float g, float b) { tint(r * 0.83f, g * 0.83f, b * 0.83f); }
/* fake a little form: tops catch light, undersides and the foot of things are darker */
static void vshade(V3 n, float y) {
    float d = n.x * 0.42f + n.y * 0.80f + n.z * 0.43f, f = 0.70f + 0.36f * (d > 0 ? d : 0);
    if (n.y < -0.5f) f = 0.45f;
    if (y >= 0 && y < 0.5f && n.y < 0.5f) f *= 0.64f + 0.72f * y;
    glColor3f(obj_r * f, obj_g * f, obj_b * f);
    glNormal3f(n.x, n.y, n.z);
}
/* eight corners: bit 0 = x, bit 1 = y, bit 2 = z */
static void hexa(const V3 *p, GLuint t) {
    static const int f[6][4] = {{4,5,7,6},{1,0,2,3},{5,1,3,7},{0,4,6,2},{6,7,3,2},{0,1,5,4}};
    V3 c = v3(0, 0, 0);
    int i, k;
    for (i = 0; i < 8; i++) c = vadd(c, vmul(p[i], 0.125f));
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_QUADS);
    for (i = 0; i < 6; i++) {
        const V3 *a = &p[f[i][0]], *b = &p[f[i][1]], *d = &p[f[i][3]];
        V3 n = vnorm(vcross(vsub(*b, *a), vsub(*d, *a)));
        float lu = vlen(vsub(*b, *a)), lv = vlen(vsub(*d, *a));
        if (vdot(n, vsub(*a, c)) < 0) n = vmul(n, -1);
        if (lu < 1) lu = 1;
        if (lv < 1) lv = 1;
        for (k = 0; k < 4; k++) {
            V3 q = p[f[i][k]];
            vshade(n, q.y);
            glTexCoord2f(k == 1 || k == 2 ? lu : 0, k >= 2 ? lv : 0);
            glVertex3f(q.x, q.y, q.z);
        }
    }
    glEnd();
}
static void qbox(float x0, float y0, float z0, float x1, float y1, float z1, GLuint t) {
    V3 p[8]; int i;
    for (i = 0; i < 8; i++) p[i] = v3(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0);
    hexa(p, t);
}
/* truncated pyramid standing on y0 */
static void frustum(float cx, float cz, float y0, float w0, float d0, float y1, float w1, float d1, GLuint t) {
    V3 p[8]; int i;
    for (i = 0; i < 8; i++) {
        float w = i & 2 ? w1 : w0, d = i & 2 ? d1 : d0;
        p[i] = v3(cx + (i & 1 ? w : -w) * 0.5f, i & 2 ? y1 : y0, cz + (i & 4 ? d : -d) * 0.5f);
    }
    hexa(p, t);
}
/* cylinder or cone from a to b, with end caps */
static void cyl(V3 a, V3 b, float ra, float rb, int seg, GLuint t) {
    V3 ax = vsub(b, a), u, w;
    float len = vlen(ax);
    int i, e;
    if (len < 1e-4f) return;
    ax = vmul(ax, 1 / len);
    u = vnorm(vcross(fabsf(ax.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0), ax));
    w = vcross(ax, u);
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_QUAD_STRIP);
    for (i = 0; i <= seg; i++) {
        float an = i * 2 * PI / seg;
        V3 n = vadd(vmul(u, cosf(an)), vmul(w, sinf(an))), p = vadd(a, vmul(n, ra)), q = vadd(b, vmul(n, rb));
        vshade(n, p.y); glTexCoord2f(i * 2.0f / seg, 0); glVertex3f(p.x, p.y, p.z);
        vshade(n, q.y); glTexCoord2f(i * 2.0f / seg, len); glVertex3f(q.x, q.y, q.z);
    }
    glEnd();
    for (e = 0; e < 2; e++) {
        V3 c = e ? b : a, n = e ? ax : vmul(ax, -1);
        float r = e ? rb : ra;
        if (r < 0.001f) continue;
        glBegin(GL_TRIANGLE_FAN);
        vshade(n, c.y); glTexCoord2f(0.5f, 0.5f); glVertex3f(c.x, c.y, c.z);
        for (i = 0; i <= seg; i++) {
            float an = i * 2 * PI / seg;
            V3 p = vadd(c, vadd(vmul(u, cosf(an) * r), vmul(w, sinf(an) * r)));
            glTexCoord2f(0.5f + 0.5f * cosf(an), 0.5f + 0.5f * sinf(an)); glVertex3f(p.x, p.y, p.z);
        }
        glEnd();
    }
}
/* toothed wheel facing +z */
static void gear(float cx, float cy, float z, float R, float th, int teeth, float rot, GLuint t) {
    int i, n = teeth * 4;
    float r0 = R * 0.84f;
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_TRIANGLE_FAN);
    vshade(v3(0, 0, 1), 1); glTexCoord2f(0.5f, 0.5f); glVertex3f(cx, cy, z + th);
    for (i = 0; i <= n; i++) {
        float a = rot + i * 2 * PI / n, r = (i & 3) == 1 || (i & 3) == 2 ? R : r0;
        glTexCoord2f(0.5f + cosf(a) * 0.5f, 0.5f + sinf(a) * 0.5f);
        glVertex3f(cx + cosf(a) * r, cy + sinf(a) * r, z + th);
    }
    glEnd();
    glBegin(GL_QUAD_STRIP);
    for (i = 0; i <= n; i++) {
        float a = rot + i * 2 * PI / n, r = (i & 3) == 1 || (i & 3) == 2 ? R : r0;
        float x = cx + cosf(a) * r, y = cy + sinf(a) * r;
        vshade(v3(cosf(a), sinf(a), 0), 1);
        glTexCoord2f(i * 0.1f, 0); glVertex3f(x, y, z);
        glTexCoord2f(i * 0.1f, 0.1f); glVertex3f(x, y, z + th);
    }
    glEnd();
    {   /* hub and four dark holes */
        float kr = obj_r, kg = obj_g, kb = obj_b;
        tint(kr * 0.3f, kg * 0.3f, kb * 0.3f);
        for (i = 0; i < 4; i++) {
            float a = rot + i * PI / 2;
            V3 c = v3(cx + cosf(a) * R * 0.45f, cy + sinf(a) * R * 0.45f, z + th);
            cyl(c, vadd(c, v3(0, 0, 0.004f)), R * 0.17f, R * 0.17f, 7, t);
        }
        tint(kr * 1.25f, kg * 1.25f, kb * 1.25f);
        cyl(v3(cx, cy, z + th), v3(cx, cy, z + th + 0.05f), R * 0.17f, R * 0.13f, 8, t);
        tint(kr, kg, kb);
    }
}

/* ---- text placed in the world (signs on the machines) ---- */
static float sign_amb[3];
static void label3(V3 c, V3 n, float h, const char *s, float r, float g, float b, float lit) {
    V3 up = v3(0, 1, 0), right = vnorm(vcross(up, n));
    float sc = h / 9.0f, w = text_width(s, 1) * sc, m[16];
    V3 o = vadd(vsub(c, vmul(right, w / 2)), v3(0, h / 2, 0));
    float l = clampf(lit + (sign_amb[0] + sign_amb[1] + sign_amb[2]) / 3, 0, 1);
    m[0] = right.x * sc; m[1] = right.y * sc; m[2] = right.z * sc; m[3] = 0;
    m[4] = 0; m[5] = -sc; m[6] = 0; m[7] = 0;
    m[8] = n.x; m[9] = n.y; m[10] = n.z; m[11] = 0;
    m[12] = o.x; m[13] = o.y; m[14] = o.z; m[15] = 1;
    glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glPushMatrix(); glMultMatrixf(m);
    draw_text(0, 0, 1, s, r * l, g * l, b * l, 1);
    glPopMatrix();
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_LIGHTING);
}
/* a lit screen face: quad a b c d, unaffected by room light */
static void screen_quad(V3 a, V3 b, V3 c, V3 d, GLuint t, float u, float v, float r, float g, float bl) {
    glDisable(GL_LIGHTING);
    glBindTexture(GL_TEXTURE_2D, t);
    glColor3f(r, g, bl);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(a.x, a.y, a.z); glTexCoord2f(u, 0); glVertex3f(b.x, b.y, b.z);
    glTexCoord2f(u, v); glVertex3f(c.x, c.y, c.z); glTexCoord2f(0, v); glVertex3f(d.x, d.y, d.z);
    glEnd();
    glEnable(GL_LIGHTING);
}

/* ---------------- glows and shadows ---------------- */
static V3 cam_r, cam_u;
static float fog_now[4] = {0, 0, 0, 1};
static void glow_begin(void) {
    static const float black[4] = {0, 0, 0, 1};
    glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    glFogfv(GL_FOG_COLOR, black);
}
static void glow_end(void) {
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_LIGHTING);
    glFogfv(GL_FOG_COLOR, fog_now);
}
/* camera-facing soft spot, sx by sy (call between glow_begin and glow_end) */
static void spark(V3 p, float sx, float sy, float r, float g, float b, float a) {
    V3 x = vmul(cam_r, sx), y = vmul(cam_u, sy), q;
    glBindTexture(GL_TEXTURE_2D, T_soft);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    q = vsub(vsub(p, x), y); glTexCoord2f(0, 0); glVertex3f(q.x, q.y, q.z);
    q = vsub(vadd(p, x), y); glTexCoord2f(1, 0); glVertex3f(q.x, q.y, q.z);
    q = vadd(vadd(p, x), y); glTexCoord2f(1, 1); glVertex3f(q.x, q.y, q.z);
    q = vadd(vsub(p, x), y); glTexCoord2f(0, 1); glVertex3f(q.x, q.y, q.z);
    glEnd();
}
/* flat textured quad on a horizontal plane, turned like a character facing yaw */
static void floor_quad(float x, float y, float z, float hx, float hz, float yaw) {
    float c = cosf(yaw), s = sinf(yaw), ax = c * hx, az = s * hx, bx = -s * hz, bz = c * hz;
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glTexCoord2f(0, 0); glVertex3f(x - ax - bx, y, z - az - bz);
    glTexCoord2f(1, 0); glVertex3f(x + ax - bx, y, z + az - bz);
    glTexCoord2f(1, 1); glVertex3f(x + ax + bx, y, z + az + bz);
    glTexCoord2f(0, 1); glVertex3f(x - ax + bx, y, z - az + bz);
    glEnd();
}
static void shadow_begin(void) {
    glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -2);
    glBindTexture(GL_TEXTURE_2D, T_shadow);
}
static void shadow_end(void) {
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_LIGHTING);
}
static void shadow(float x, float y, float z, float hx, float hz, float yaw, float a) {
    glColor4f(0, 0, 0, a);
    floor_quad(x, y + 0.008f, z, hx, hz, yaw);
}

/* =================================================================
   Objects: static parts are compiled into display lists once.
   ================================================================= */
static GLuint L914, Lconsole, Llever, L079, Ltesla, L012, L035;
static float tesla_hs = 2;
static float gear_ang;

static void build_914(void) {
    int s, k;
    glNewList(L914, GL_COMPILE);
    for (s = -1; s <= 1; s += 2) {   /* intake and output booths */
        float bx = s * 4.3f;
        tint(0.75f, 0.75f, 0.8f); qbox(bx - 1.72f, 0, 0, bx + 1.72f, 0.1f, 3.0f, T_dark);
        brass(1.05f, 0.82f, 0.5f);
        qbox(bx - 1.7f, 0.1f, 0.05f, bx - 1.45f, 2.45f, 2.9f, T_tan);
        qbox(bx + 1.45f, 0.1f, 0.05f, bx + 1.7f, 2.45f, 2.9f, T_tan);
        brass(0.7f, 0.58f, 0.4f); qbox(bx - 1.45f, 0.1f, 0.05f, bx + 1.45f, 2.45f, 0.3f, T_tan);
        tint(0.75f, 0.78f, 0.8f); qbox(bx - 1.45f, 0.1f, 0.3f, bx + 1.45f, 0.13f, 2.9f, T_grate);
        tint(0.85f, 0.9f, 0.95f);
        for (k = -1; k <= 1; k++) qbox(bx + k * 0.8f - 0.05f, 0.13f, 0.3f, bx + k * 0.8f + 0.05f, 2.45f, 0.36f, T_steel);
        brass(1.1f, 0.88f, 0.55f); qbox(bx - 1.74f, 2.45f, 0, bx + 1.74f, 2.7f, 3.0f, T_tan);
        tint(0.65f, 0.65f, 0.7f); frustum(bx, 1.5f, 2.7f, 3.3f, 2.8f, 2.92f, 2.5f, 2.0f, T_dark);
        brass(1.45f, 1.1f, 0.55f);   /* brass corner columns */
        for (k = -1; k <= 1; k += 2) {
            float x = bx + k * 1.58f;
            cyl(v3(x, 0.1f, 2.9f), v3(x, 2.45f, 2.9f), 0.11f, 0.11f, 8, T_tan);
            cyl(v3(x, 0.1f, 2.9f), v3(x, 0.26f, 2.9f), 0.14f, 0.14f, 8, T_tan);
            cyl(v3(x, 2.3f, 2.9f), v3(x, 2.45f, 2.9f), 0.14f, 0.14f, 8, T_tan);
        }
        brass(1.8f, 1.45f, 0.8f);   /* rivets down the front edges */
        for (k = 0; k < 6; k++) {
            float y = 0.42f + k * 0.36f;
            qbox(bx - 1.49f, y, 2.9f, bx - 1.45f, y + 0.04f, 2.93f, T_tan);
            qbox(bx + 1.45f, y, 2.9f, bx + 1.49f, y + 0.04f, 2.93f, T_tan);
        }
        tint(1.0f, 0.95f, 0.9f); qbox(bx - 1.45f, 0.1f, 2.9f, bx + 1.45f, 0.135f, 3.0f, T_hazard);
        tint(0.45f, 0.45f, 0.5f); qbox(bx - 0.75f, 2.455f, 3.0f, bx + 0.75f, 2.695f, 3.015f, T_dark);
        /* duct from the booth roof into the works */
        brass(1.3f, 0.85f, 0.5f);
        cyl(v3(bx, 2.9f, 0.9f), v3(bx, 3.22f, 0.9f), 0.14f, 0.14f, 8, T_tan);
        cyl(v3(bx, 3.22f, 0.9f), v3(s * 1.4f, 3.22f, 0.9f), 0.11f, 0.11f, 8, T_tan);
        cyl(v3(s * 1.4f, 3.3f, 0.9f), v3(s * 1.4f, 2.4f, 0.9f), 0.14f, 0.14f, 8, T_tan);
        brass(1.6f, 1.25f, 0.65f);
        cyl(v3(bx, 2.88f, 0.9f), v3(bx, 2.96f, 0.9f), 0.2f, 0.2f, 8, T_tan);
        cyl(v3(s * 1.4f, 2.4f, 0.9f), v3(s * 1.4f, 2.48f, 0.9f), 0.2f, 0.2f, 8, T_tan);
        cyl(v3(s * 2.9f, 3.16f, 0.9f), v3(s * 2.9f, 3.28f, 0.9f), 0.15f, 0.15f, 8, T_tan);
        /* side pipes into the body */
        tint(0.9f, 0.95f, 1.0f);
        cyl(v3(s * 2.2f, 0.8f, 0.7f), v3(s * 2.62f, 0.8f, 0.7f), 0.14f, 0.14f, 8, T_steel);
        cyl(v3(s * 2.2f, 1.7f, 0.9f), v3(s * 2.62f, 1.7f, 0.9f), 0.09f, 0.09f, 8, T_steel);
        /* exhaust stack to the ceiling */
        tint(0.6f, 0.62f, 0.66f);
        cyl(v3(s * 1.95f, 2.3f, 0.3f), v3(s * 1.95f, WALL_H, 0.3f), 0.13f, 0.13f, 8, T_dark);
        cyl(v3(s * 1.95f, 2.95f, 0.3f), v3(s * 1.95f, 3.02f, 0.3f), 0.17f, 0.17f, 8, T_dark);
    }
    /* the works */
    tint(0.75f, 0.75f, 0.8f); qbox(-2.3f, 0, 0, 2.3f, 0.2f, 1.66f, T_dark);
    tint(0.95f, 0.72f, 0.5f); qbox(-2.22f, 0.2f, 0.05f, 2.22f, 2.2f, 1.5f, T_desk_fx);
    brass(1.4f, 1.08f, 0.55f);
    qbox(-2.27f, 0.2f, 0.02f, 2.27f, 0.32f, 1.56f, T_tan);
    qbox(-2.27f, 2.1f, 0.02f, 2.27f, 2.22f, 1.56f, T_tan);
    for (k = -1; k <= 1; k += 2) {
        qbox(k * 2.25f - 0.07f, 0.32f, 1.4f, k * 2.25f + 0.07f, 2.1f, 1.57f, T_tan);
        qbox(k * 1.12f - 0.04f, 0.32f, 1.48f, k * 1.12f + 0.04f, 2.1f, 1.55f, T_tan);
    }
    tint(0.3f, 0.3f, 0.34f);   /* gear bays */
    qbox(-2.18f, 0.34f, 1.49f, -1.16f, 2.08f, 1.51f, T_dark);
    qbox(1.16f, 0.34f, 1.49f, 2.18f, 2.08f, 1.51f, T_dark);
    tint(0.8f, 0.86f, 0.92f); qbox(-1.04f, 0.62f, 1.5f, 1.04f, 2.04f, 1.54f, T_steel);   /* control plate */
    brass(1.3f, 1.0f, 0.55f);
    for (k = 0; k < 4; k++) qbox((k & 1 ? 0.96f : -1.0f), (k & 2 ? 1.96f : 0.66f), 1.54f, (k & 1 ? 1.0f : -0.96f), (k & 2 ? 2.0f : 0.7f), 1.56f, T_tan);
    tint(0.6f, 0.6f, 0.65f);   /* vents below the plate */
    for (k = 0; k < 5; k++) qbox(-0.8f, 0.36f + k * 0.05f, 1.5f, 0.8f, 0.385f + k * 0.05f, 1.52f, T_dark);
    /* dial face */
    brass(1.6f, 1.22f, 0.6f); cyl(v3(-0.55f, 1.35f, 1.54f), v3(-0.55f, 1.35f, 1.58f), 0.26f, 0.26f, 16, T_tan);
    tint(1.6f, 1.55f, 1.4f); cyl(v3(-0.55f, 1.35f, 1.58f), v3(-0.55f, 1.35f, 1.59f), 0.215f, 0.215f, 16, T_sheetlike);
    tint(0.15f, 0.15f, 0.15f);
    for (k = 0; k < 5; k++) {
        float a = (70.0f - k * 35.0f) / DEG;
        cyl(v3(-0.55f - sinf(a) * 0.17f, 1.35f + cosf(a) * 0.17f, 1.59f), v3(-0.55f - sinf(a) * 0.17f, 1.35f + cosf(a) * 0.17f, 1.6f), 0.02f, 0.02f, 6, T_dark);
    }
    /* key boss */
    brass(1.6f, 1.22f, 0.6f); cyl(v3(0.6f, 1.3f, 1.54f), v3(0.6f, 1.3f, 1.62f), 0.15f, 0.12f, 12, T_tan);
    /* pressure gauges */
    for (k = 0; k < 2; k++) {
        float y = k ? 0.88f : 1.82f;
        brass(1.6f, 1.22f, 0.6f); cyl(v3(0.14f, y, 1.54f), v3(0.14f, y, 1.6f), 0.13f, 0.13f, 12, T_tan);
        tint(1.6f, 1.55f, 1.4f); cyl(v3(0.14f, y, 1.6f), v3(0.14f, y, 1.61f), 0.105f, 0.105f, 12, T_sheetlike);
    }
    /* crown and nameplate */
    tint(0.65f, 0.65f, 0.72f); frustum(0, 0.8f, 2.22f, 4.4f, 1.5f, 2.42f, 3.6f, 1.1f, T_dark);
    brass(1.4f, 1.08f, 0.55f); qbox(-0.78f, 2.36f, 1.34f, 0.78f, 2.82f, 1.46f, T_tan);
    tint(0.4f, 0.4f, 0.45f); qbox(-0.72f, 2.42f, 1.46f, 0.72f, 2.76f, 1.475f, T_dark);
    glEndList();
}

static void build_console(void) {   /* origin on the west wall, +x into the room, 2.8 m along z */
    int k;
    glNewList(Lconsole, GL_COMPILE);
    tint(0.5f, 0.5f, 0.55f); qbox(0, 0, -1.34f, 0.46f, 0.1f, 1.34f, T_dark);
    tint(0.85f, 0.92f, 1.0f); qbox(0, 0.1f, -1.4f, 0.55f, 0.88f, 1.4f, T_steel);
    tint(0.3f, 0.32f, 0.36f);
    for (k = -1; k <= 1; k++) qbox(0.55f, 0.16f, k * 0.7f - 0.008f, 0.556f, 0.82f, k * 0.7f + 0.008f, T_dark);
    for (k = 0; k < 4; k++) {
        float z = -1.05f + k * 0.7f;
        qbox(0.55f, 0.66f, z - 0.1f, 0.575f, 0.69f, z + 0.1f, T_dark);
        qbox(0.55f, 0.24f, z - 0.16f, 0.556f, 0.26f, z + 0.16f, T_dark);
        qbox(0.55f, 0.3f, z - 0.16f, 0.556f, 0.32f, z + 0.16f, T_dark);
    }
    {   /* sloped desk top */
        V3 p[8]; int i;
        for (i = 0; i < 8; i++) p[i] = v3(i & 1 ? 0.66f : 0.2f, i & 2 ? (i & 1 ? 0.94f : 1.07f) : 0.88f, i & 4 ? 1.43f : -1.43f);
        tint(0.62f, 0.66f, 0.72f); hexa(p, T_steel);
    }
    for (k = 0; k < 28; k++) {   /* button banks */
        int row = k / 14, c = k % 14, side = c / 7;
        float z = (side ? 0.3f : -1.3f) + (c % 7) * 0.155f, x = row ? 0.5f : 0.36f, y = 1.07f - (x - 0.2f) * 0.283f;
        switch ((k * 5 + 3) % 7) {
        case 0: tint(1.8f, 0.35f, 0.25f); break;
        case 1: case 4: tint(1.7f, 1.2f, 0.4f); break;
        case 2: tint(0.5f, 1.5f, 0.7f); break;
        default: tint(1.3f, 1.35f, 1.4f); break;
        }
        qbox(x - 0.035f, y - 0.02f, z, x + 0.035f, y + 0.028f, z + 0.09f, T_sheetlike);
    }
    tint(0.55f, 0.58f, 0.62f); qbox(0, 0.88f, -1.38f, 0.2f, 1.82f, 1.38f, T_dark);
    tint(0.8f, 0.86f, 0.92f);
    for (k = -1; k <= 1; k += 2) {   /* screen bezels */
        float z0 = k < 0 ? -1.27f : 0.09f, z1 = z0 + 1.18f;
        qbox(0.2f, 1.14f, z0, 0.235f, 1.2f, z1, T_steel);
        qbox(0.2f, 1.7f, z0, 0.235f, 1.76f, z1, T_steel);
        qbox(0.2f, 1.2f, z0, 0.235f, 1.7f, z0 + 0.06f, T_steel);
        qbox(0.2f, 1.2f, z1 - 0.06f, 0.235f, 1.7f, z1, T_steel);
    }
    qbox(0, 1.82f, -1.42f, 0.27f, 1.92f, 1.42f, T_steel);
    tint(1.0f, 0.95f, 0.9f); qbox(0.55f, 0.82f, -1.4f, 0.565f, 0.88f, 1.4f, T_hazard);
    tint(0.5f, 0.5f, 0.55f);
    for (k = -1; k <= 1; k += 2) {
        cyl(v3(0.09f, 1.9f, k * 1.1f), v3(0.09f, WALL_H, k * 1.1f), 0.05f, 0.05f, 6, T_dark);
        cyl(v3(0.07f, 1.9f, k * 0.95f), v3(0.07f, WALL_H, k * 0.95f), 0.03f, 0.03f, 5, T_dark);
        qbox(0.36f, 0.96f, k * 0.16f - 0.015f, 0.54f, 1.07f, k * 0.16f + 0.015f, T_hazard);   /* guard around the switch */
    }
    glEndList();
}

static void build_lever(void) {   /* origin at the foot of the post */
    int k;
    glNewList(Llever, GL_COMPILE);
    tint(0.75f, 0.75f, 0.8f); qbox(-0.3f, 0, -0.26f, 0.3f, 0.05f, 0.26f, T_dark);
    tint(1.5f, 1.5f, 1.5f);
    for (k = 0; k < 4; k++) cyl(v3(k & 1 ? 0.24f : -0.24f, 0.05f, k & 2 ? 0.2f : -0.2f), v3(k & 1 ? 0.24f : -0.24f, 0.075f, k & 2 ? 0.2f : -0.2f), 0.025f, 0.025f, 6, T_steel);
    tint(0.9f, 0.95f, 1.0f); cyl(v3(0, 0.05f, 0), v3(0, 0.84f, 0), 0.085f, 0.07f, 8, T_steel);
    cyl(v3(0, 0.05f, 0), v3(0, 0.14f, 0), 0.13f, 0.11f, 8, T_steel);
    tint(1.15f, 1.2f, 0.95f); qbox(-0.2f, 0.82f, -0.15f, 0.2f, 1.12f, 0.15f, T_olive_fx);
    tint(1.0f, 0.95f, 0.9f); qbox(-0.205f, 0.82f, -0.155f, 0.205f, 0.87f, 0.155f, T_hazard);
    tint(0.25f, 0.25f, 0.28f); qbox(-0.05f, 1.12f, -0.13f, 0.05f, 1.125f, 0.13f, T_dark);
    tint(1.4f, 1.4f, 1.45f);
    for (k = -1; k <= 1; k += 2) cyl(v3(k * 0.2f, 1.0f, 0), v3(k * 0.235f, 1.0f, 0), 0.05f, 0.04f, 8, T_steel);
    tint(1.6f, 1.55f, 1.4f);
    for (k = -1; k <= 1; k += 2) qbox(-0.16f, 0.89f, k * 0.155f - 0.004f, 0.16f, 0.975f, k * 0.155f + 0.004f, T_sheetlike);
    tint(0.6f, 0.6f, 0.65f); cyl(v3(0.13f, 1.12f, -0.08f), v3(0.13f, 1.16f, -0.08f), 0.035f, 0.035f, 8, T_dark);
    glEndList();
}

static void build_079(void) {   /* origin on the north wall, +z into the room */
    int i, k;
    glNewList(L079, GL_COMPILE);
    tint(0.8f, 0.85f, 0.9f); qbox(-0.75f, 0.72f, 0, 0.75f, 0.8f, 0.84f, T_steel);
    tint(0.55f, 0.58f, 0.62f);
    for (k = 0; k < 4; k++) {
        float x = k & 1 ? 0.68f : -0.68f, z = k & 2 ? 0.76f : 0.08f;
        qbox(x - 0.035f, 0, z - 0.035f, x + 0.035f, 0.72f, z + 0.035f, T_dark);
    }
    qbox(-0.68f, 0.18f, 0.08f, 0.68f, 0.22f, 0.76f, T_dark);
    brass(1.35f, 1.28f, 1.02f);   /* yellowed beige plastic */
    qbox(-0.62f, 0.22f, 0.12f, -0.24f, 0.66f, 0.62f, T_tan);
    qbox(-0.46f, 0.92f, 0.5f, 0.46f, 0.99f, 0.74f, T_tan);
    qbox(-0.46f, 1.66f, 0.5f, 0.46f, 1.74f, 0.74f, T_tan);
    qbox(-0.46f, 0.99f, 0.5f, -0.38f, 1.66f, 0.74f, T_tan);
    qbox(0.38f, 0.99f, 0.5f, 0.46f, 1.66f, 0.74f, T_tan);
    {   /* tube housing tapering to the back */
        V3 p[8];
        for (i = 0; i < 8; i++) {
            float w = i & 4 ? 0.44f : 0.24f, h = i & 4 ? 0.39f : 0.22f;
            p[i] = v3(i & 1 ? w : -w, 1.31f + (i & 2 ? h : -h), i & 4 ? 0.52f : 0.1f);
        }
        hexa(p, T_tan);
    }
    qbox(-0.14f, 0.8f, 0.28f, 0.14f, 0.93f, 0.6f, T_tan);
    qbox(-0.36f, 0.8f, 0.72f, 0.3f, 0.835f, 0.93f, T_tan);
    tint(0.45f, 0.45f, 0.42f);
    for (k = 0; k < 3; k++) for (i = 0; i < 10; i++) qbox(-0.33f + i * 0.062f, 0.835f, 0.74f + k * 0.06f, -0.282f + i * 0.062f, 0.85f, 0.785f + k * 0.06f, T_dark);
    for (k = 0; k < 5; k++) qbox(-0.58f, 0.28f + k * 0.04f, 0.62f, -0.28f, 0.3f + k * 0.04f, 0.625f, T_dark);
    tint(0.75f, 0.78f, 0.82f);   /* tape drive */
    qbox(0.5f, 0.8f, 0.16f, 0.74f, 1.36f, 0.42f, T_dark);
    tint(0.3f, 0.3f, 0.33f);   /* cables */
    cyl(v3(0.1f, 1.2f, 0.12f), v3(0.3f, 0.82f, 0.05f), 0.022f, 0.022f, 5, T_dark);
    cyl(v3(0.3f, 0.82f, 0.03f), v3(0.62f, 0.02f, 0.04f), 0.022f, 0.022f, 5, T_dark);
    cyl(v3(-0.1f, 1.15f, 0.12f), v3(-0.5f, 0.02f, 0.02f), 0.028f, 0.028f, 5, T_dark);
    cyl(v3(-0.5f, 0.02f, 0.03f), v3(-1.4f, 0.02f, 0.05f), 0.028f, 0.028f, 5, T_dark);
    cyl(v3(0.62f, 0.02f, 0.04f), v3(1.5f, 0.02f, 0.1f), 0.022f, 0.022f, 5, T_dark);
    tint(1.7f, 1.3f, 0.45f); qbox(0.3f, 1.0f, 0.74f, 0.37f, 1.01f, 0.745f, T_sheetlike);
    glEndList();
}

static void build_tesla(void) {   /* passage along local z, gate across local x */
    int s, k;
    float hs = tesla_hs;
    glNewList(Ltesla, GL_COMPILE);
    for (s = -1; s <= 1; s += 2) {
        float x = s * (hs - 0.32f);
        tint(0.8f, 0.82f, 0.88f); frustum(x, 0, 0, 0.66f, 0.9f, 0.4f, 0.56f, 0.7f, T_dark);
        tint(1.0f, 0.95f, 0.9f); qbox(x - 0.3f, 0.3f, -0.39f, x + 0.3f, 0.42f, 0.39f, T_hazard);
        tint(0.85f, 0.9f, 0.95f); cyl(v3(x, 0.4f, 0), v3(x, WALL_H - 0.5f, 0), 0.14f, 0.14f, 8, T_steel);
        brass(1.65f, 0.95f, 0.5f);   /* copper windings */
        for (k = 0; k < 9; k++) {
            float y = 0.6f + k * 0.27f;
            cyl(v3(x, y, 0), v3(x, y + 0.09f, 0), 0.26f, 0.26f, 10, T_tan);
        }
        for (k = 0; k < 3; k++) {   /* emitters */
            float y = 0.74f + k * 0.81f, xi = x - s * 0.34f;
            tint(1.6f, 1.6f, 1.7f); cyl(v3(x - s * 0.2f, y, 0), v3(xi, y, 0), 0.04f, 0.04f, 6, T_steel);
            cyl(v3(xi + s * 0.07f, y, 0), v3(xi, y, 0), 0.03f, 0.085f, 8, T_steel);
            cyl(v3(xi, y, 0), v3(xi - s * 0.07f, y, 0), 0.085f, 0.03f, 8, T_steel);
        }
    }
    tint(0.65f, 0.67f, 0.72f); qbox(-hs, WALL_H - 0.5f, -0.4f, hs, WALL_H, 0.4f, T_dark);
    tint(1.0f, 0.95f, 0.9f);
    qbox(-hs, WALL_H - 0.52f, -0.42f, hs, WALL_H - 0.36f, -0.4f, T_hazard);
    qbox(-hs, WALL_H - 0.52f, 0.4f, hs, WALL_H - 0.36f, 0.42f, T_hazard);
    tint(0.8f, 0.8f, 0.8f); qbox(-hs, 0, -0.5f, hs, 0.012f, -0.36f, T_hazard);
    qbox(-hs, 0, 0.36f, hs, 0.012f, 0.5f, T_hazard);
    tint(0.5f, 0.5f, 0.55f); qbox(-hs + 0.62f, 0, -0.3f, hs - 0.62f, 0.008f, 0.3f, T_grate);
    glEndList();
}

static void build_012(void) {   /* origin under the stand, page faces +z */
    int k;
    glNewList(L012, GL_COMPILE);
    tint(0.6f, 0.6f, 0.65f);
    for (k = 0; k < 3; k++) {
        float a = k * 2.0944f + 0.5f;
        cyl(v3(sinf(a) * 0.32f, 0, cosf(a) * 0.32f), v3(0, 0.34f, 0), 0.02f, 0.025f, 5, T_dark);
    }
    cyl(v3(0, 0.3f, 0), v3(0, 1.12f, 0), 0.028f, 0.022f, 6, T_dark);
    brass(1.3f, 1.05f, 0.5f); cyl(v3(0, 0.74f, 0), v3(0, 0.82f, 0), 0.042f, 0.042f, 6, T_tan);
    {   /* tilted desk */
        V3 p[8]; int i;
        for (i = 0; i < 8; i++) p[i] = v3(i & 1 ? 0.34f : -0.34f, i & 2 ? 1.54f : 1.04f, (i & 2 ? -0.1f : 0.08f) + (i & 4 ? 0.03f : 0));
        tint(0.55f, 0.4f, 0.3f); hexa(p, T_desk_fx);
    }
    tint(0.5f, 0.36f, 0.28f); qbox(-0.34f, 1.03f, 0.09f, 0.34f, 1.07f, 0.17f, T_desk_fx);
    glEndList();
}

static void build_035(void) {   /* origin under the pedestal, mask faces +z */
    int k;
    glNewList(L035, GL_COMPILE);
    tint(0.6f, 0.6f, 0.62f); qbox(-0.56f, 0, -0.56f, 0.56f, 0.12f, 0.56f, T_stone);
    tint(0.72f, 0.72f, 0.74f); qbox(-0.46f, 0.12f, -0.46f, 0.46f, 0.2f, 0.46f, T_stone);
    cyl(v3(0, 0.2f, 0), v3(0, 0.82f, 0), 0.31f, 0.27f, 8, T_stone);
    tint(0.8f, 0.8f, 0.82f); frustum(0, 0, 0.82f, 0.62f, 0.62f, 0.92f, 0.86f, 0.86f, T_stone);
    qbox(-0.43f, 0.92f, -0.43f, 0.43f, 0.99f, 0.43f, T_stone);
    tint(0.5f, 0.14f, 0.12f); qbox(-0.34f, 0.99f, -0.3f, 0.34f, 1.005f, 0.3f, T_sheetlike);   /* velvet */
    tint(1.4f, 1.45f, 1.55f);
    for (k = 0; k < 4; k++) {
        float x = k & 1 ? 0.37f : -0.37f, z = k & 2 ? 0.33f : -0.33f;
        qbox(x - 0.015f, 0.99f, z - 0.015f, x + 0.015f, 1.58f, z + 0.015f, T_steel);
    }
    for (k = -1; k <= 1; k += 2) {
        qbox(-0.385f, 1.56f, k * 0.33f - 0.015f, 0.385f, 1.59f, k * 0.33f + 0.015f, T_steel);
        qbox(k * 0.37f - 0.015f, 1.56f, -0.33f, k * 0.37f + 0.015f, 1.59f, 0.33f, T_steel);
    }
    tint(0.6f, 0.6f, 0.65f); cyl(v3(0, 0.99f, -0.05f), v3(0, 1.17f, -0.03f), 0.03f, 0.02f, 6, T_dark);
    brass(1.5f, 1.2f, 0.6f); qbox(-0.17f, 0.84f, 0.44f, 0.17f, 0.94f, 0.455f, T_tan);
    glEndList();
}

static void gfx_init(void) {
    gfx_textures();
    T_olive_fx = tex_load("bc_olive", 2); T_desk_fx = tex_load("bc_desk", 2); T_sheetlike = tex_load("bc_sheet", 2);
    T_tan = T_sheetlike; T_grate = tex_load("bc_grate", 2);
    if (r_tesla >= 0) {
        Room *T = &rooms[r_tesla];
        tesla_hs = (tesla_vert ? T->z1 - T->z0 : T->x1 - T->x0) / 2;
    }
    L914 = glGenLists(7); Lconsole = L914 + 1; Llever = L914 + 2; L079 = L914 + 3; Ltesla = L914 + 4; L012 = L914 + 5; L035 = L914 + 6;
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    build_914(); build_console(); build_lever(); build_079(); build_tesla(); build_012(); build_035();
}

/* ---------------- SCP-914's moving parts ---------------- */
static void draw_914(V3 b) {   /* b: centre of the machine at its back wall */
    static const char *lbl[] = {"ROUGH", "COARSE", "1:1", "FINE", "VERY FINE"};
    float run = s914_run > 0 ? s914_run : 0, el = 9.5f - run;
    float shut = run > 0 ? clampf((el < run ? el : run) / 0.8f, 0, 1) : 0;
    float shake = run > 0 ? 0.008f * sinf(game_time * 47) : 0;
    V3 n = v3(0, 0, 1);
    int s, k;
    gear_ang += frame_dt * (run > 0 ? 3.2f : state == ST_TITLE ? 0.25f : 0);
    glPushMatrix(); glTranslatef(b.x, 0, b.z);
    shadow_begin();
    for (s = -1; s <= 1; s++) shadow(s * 4.3f, 0, s ? 1.7f : 1.0f, s ? 2.3f : 3.0f, s ? 2.2f : 1.5f, 0, 0.6f);
    shadow_end();
    glPushMatrix(); glTranslatef(shake, 0, 0); glCallList(L914);
    /* gears in their bays */
    brass(1.5f, 1.12f, 0.55f);
    gear(-1.72f, 1.55f, 1.51f, 0.43f, 0.07f, 14, gear_ang, T_tan);
    gear(1.66f, 0.82f, 1.51f, 0.40f, 0.07f, 13, gear_ang * 1.1f + 0.2f, T_tan);
    tint(1.0f, 1.05f, 1.15f);
    gear(-1.44f, 0.90f, 1.51f, 0.27f, 0.06f, 9, -gear_ang * 1.55f + 0.1f, T_steel);
    gear(1.62f, 1.60f, 1.51f, 0.38f, 0.06f, 12, -gear_ang * 1.2f, T_steel);
    /* dial pointer */
    glPushMatrix(); glTranslatef(-0.55f, 1.35f, 1.61f); glRotatef(70.0f - s914_setting * 35.0f, 0, 0, 1);
    tint(1.8f, 0.3f, 0.2f); frustum(0, 0, -0.05f, 0.06f, 0.016f, 0.18f, 0.012f, 0.012f, T_sheetlike);
    brass(1.6f, 1.22f, 0.6f); cyl(v3(0, 0, 0), v3(0, 0, 0.03f), 0.05f, 0.035f, 8, T_tan);
    glPopMatrix();
    /* the winding key */
    glPushMatrix(); glTranslatef(0.6f, 1.3f, 1.62f); glRotatef(run > 0 ? game_time * 190 : 22, 0, 0, 1);
    brass(1.7f, 1.35f, 0.65f);
    cyl(v3(0, 0, 0), v3(0, 0, 0.17f), 0.035f, 0.035f, 8, T_tan);
    for (k = -1; k <= 1; k += 2) {
        cyl(v3(k * 0.15f, 0, 0.15f), v3(k * 0.15f, 0, 0.19f), 0.085f, 0.085f, 10, T_tan);
        qbox(k < 0 ? -0.14f : 0.02f, -0.025f, 0.15f, k < 0 ? -0.02f : 0.14f, 0.025f, 0.19f, T_tan);
    }
    glPopMatrix();
    /* gauge needles */
    for (k = 0; k < 2; k++) {
        float a = run > 0 ? -40 + 14 * sinf(game_time * (9 + k * 4)) : 105 - k * 20;
        glPushMatrix(); glTranslatef(0.14f, k ? 0.88f : 1.82f, 1.615f); glRotatef(a, 0, 0, 1);
        tint(0.9f, 0.1f, 0.08f); qbox(-0.006f, -0.015f, 0, 0.006f, 0.085f, 0.006f, T_dark);
        glPopMatrix();
    }
    glPopMatrix();
    /* booth shutters drop while it works */
    for (s = -1; s <= 1; s += 2) {
        float bx = s * 4.3f, bot = 2.45f - 0.14f - shut * 2.2f;
        V3 p[8]; int i;
        for (i = 0; i < 8; i++) p[i] = v3(bx + (i & 1 ? 1.46f : -1.46f), i & 2 ? 2.45f : bot, i & 4 ? 2.86f : 2.8f);
        tint(0.85f, 0.88f, 0.95f); hexa(p, T_914);
        tint(1.0f, 0.95f, 0.9f); qbox(bx - 1.46f, bot, 2.79f, bx + 1.46f, bot + 0.07f, 2.875f, T_hazard);
    }
    /* words */
    label3(v3(-4.3f, 2.575f, 3.025f), n, 0.17f, "INTAKE", 1.0f, 0.82f, 0.5f, 0.3f);
    label3(v3(4.3f, 2.575f, 3.025f), n, 0.17f, "OUTPUT", 1.0f, 0.82f, 0.5f, 0.3f);
    label3(v3(0, 2.59f, 1.485f), n, 0.21f, "SCP-914", 1.0f, 0.86f, 0.55f, 0.3f);
    for (k = 0; k < 5; k++) {
        static const float dx[5] = {-0.37f, -0.30f, 0, 0.31f, 0.50f};
        float a = (70.0f - k * 35.0f) / DEG;
        float x = -0.55f + dx[k], y = 1.35f + cosf(a) * 0.33f;
        int cur = k == s914_setting;
        label3(v3(x, y, 1.547f), n, 0.064f, lbl[k], cur ? 1.0f : 0.90f, cur ? 0.45f : 0.86f, cur ? 0.2f : 0.70f, cur ? 0.6f : 0.4f);
    }
    label3(v3(-0.55f, 0.92f, 1.546f), n, 0.085f, "SETTING", 0.90f, 0.86f, 0.70f, 0.4f);
    label3(v3(-0.55f, 0.81f, 1.546f), n, 0.1f, lbl[s914_setting], 1.0f, 0.55f, 0.25f, 0.6f);
    label3(v3(0.6f, 0.96f, 1.546f), n, 0.085f, "WIND", 0.90f, 0.86f, 0.70f, 0.4f);
    /* booth lamps, and steam from the stacks while running */
    glow_begin();
    for (s = -1; s <= 1; s += 2) {
        int blink = run > 0 && fmodf(game_time, 0.6f) < 0.3f;
        V3 p = v3(s * 5.4f, 2.575f, 3.05f);
        spark(p, 0.2f, 0.2f, run > 0 ? 1.0f : 0.25f, run > 0 ? 0.6f : 1.0f, run > 0 ? 0.1f : 0.45f, run > 0 && !blink ? 0.3f : 0.9f);
        spark(p, 0.05f, 0.05f, 1, 1, 1, 0.7f);
        spark(v3(s * 4.3f, 2.2f, 1.6f), 1.3f, 0.6f, 1.0f, 0.75f, 0.4f, 0.10f);   /* lamp inside each booth */
    }
    glow_end();
    if (run > 0) {
        glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
        for (s = -1; s <= 1; s += 2) for (k = 0; k < 3; k++) {
            float ph = fmodf(game_time * 0.9f + k / 3.0f + s * 0.17f, 1.0f);
            spark(v3(s * 1.95f + sinf(ph * 7) * 0.1f, 2.5f + ph * 0.9f, 0.55f + ph * 0.5f), 0.15f + ph * 0.35f, 0.15f + ph * 0.35f, 0.6f, 0.62f, 0.66f, 0.45f * (1 - ph));
        }
        glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_LIGHTING);
    }
    glPopMatrix();
}

/* ---------------- Containment Controls / door controller ---------------- */
static void draw_console(int rr, int maint) {
    int lit = maint ? (door_096w >= 0 && !doors[door_096w].script_lock) : (g_flags & F_UNLOCKED) != 0;
    float x0 = rooms[rr].x0, flick = 0.92f + 0.08f * sinf(game_time * 23);
    V3 n = v3(1, 0, 0);
    int k;
    glPushMatrix(); glTranslatef(x0, 0, room_center(rr).z);
    shadow_begin(); shadow(0.3f, 0, 0, 0.8f, 1.8f, 0, 0.55f); shadow_end();
    glCallList(Lconsole);
    for (k = 0; k < 2; k++) {
        float z0 = k ? 0.15f : -1.21f, z1 = z0 + 1.06f;
        screen_quad(v3(0.222f, 1.2f, z1), v3(0.222f, 1.2f, z0), v3(0.222f, 1.7f, z0), v3(0.222f, 1.7f, z1), T_screen, 2, 1, 0.75f * flick, 0.75f * flick, 0.75f * flick);
    }
    label3(v3(0.228f, 1.57f, -0.68f), n, 0.085f, maint ? "SCP-096" : "HCZ", 0.6f, 1.0f, 0.75f, 1);
    label3(v3(0.228f, 1.43f, -0.68f), n, 0.085f, maint ? "CONTAINMENT" : "LOCKDOWN", 0.6f, 1.0f, 0.75f, 1);
    if (lit) label3(v3(0.228f, 1.3f, -0.68f), n, 0.11f, maint ? "RELEASED" : "LIFTED", 0.4f, 1.0f, 0.5f, 1);
    else label3(v3(0.228f, 1.3f, -0.68f), n, 0.11f, maint ? "SEALED" : "ACTIVE", 1.0f, 0.3f, 0.2f, 1);
    label3(v3(0.228f, 1.55f, 0.68f), n, 0.1f, maint ? "DOOR 096" : "SITE 09", 0.6f, 1.0f, 0.75f, 1);
    label3(v3(0.228f, 1.39f, 0.68f), n, 0.095f, g_flags & F_POWER ? "POWER OK" : "NO POWER", g_flags & F_POWER ? 0.6f : 1.0f, g_flags & F_POWER ? 1.0f : 0.7f, 0.4f, 1);
    label3(v3(0.273f, 1.87f, 0), n, 0.065f, maint ? "SCP-096 DOOR RELEASE" : "CONTAINMENT CONTROLS", 0.9f, 0.9f, 0.85f, 0.35f);
    /* the big switch */
    tint(0.8f, 0.85f, 0.9f); cyl(v3(0.45f, 0.99f, 0), v3(0.45f, 1.04f, 0), 0.1f, 0.09f, 10, T_steel);
    if (lit) tint(0.3f, 1.8f, 0.6f); else tint(2.0f, 0.22f, 0.16f);
    cyl(v3(0.45f, 1.03f, 0), v3(0.45f, lit ? 1.07f : 1.1f, 0), 0.075f, 0.065f, 10, T_sheetlike);
    glow_begin();
    spark(v3(0.45f, 1.11f, 0), 0.24f, 0.2f, lit ? 0.2f : 1.0f, lit ? 1.0f : 0.15f, 0.2f, lit ? 0.5f : 0.35f + 0.25f * sinf(game_time * 5));
    spark(v3(0.26f, 1.45f, -0.68f), 0.8f, 0.45f, 0.15f, 0.7f, 0.45f, 0.16f);
    spark(v3(0.26f, 1.45f, 0.68f), 0.8f, 0.45f, 0.15f, 0.7f, 0.45f, 0.16f);
    glow_end();
    glPopMatrix();
}

static void draw_levers(V3 eye) {   /* generator and field exciter */
    int i;
    for (i = 0; i < 2; i++) {
        int rr = i ? r_exciter : r_gen, on = i ? exciter_on : gen_on && breached;
        V3 c, p;
        if (rr < 0 || dist2d(room_center(rr), eye) > 30) continue;
        c = room_center(rr);
        glPushMatrix(); glTranslatef(c.x, 0, c.z + 1.45f);
        shadow_begin(); shadow(0, 0, 0, 0.55f, 0.5f, 0, 0.55f); shadow_end();
        glCallList(Llever);
        glPushMatrix(); glTranslatef(0, 1.0f, 0); glRotatef(on ? 48.0f : -48.0f, 1, 0, 0);
        tint(1.5f, 1.5f, 1.55f); cyl(v3(0, 0, 0), v3(0, 0.42f, 0), 0.028f, 0.022f, 7, T_steel);
        tint(1.9f, 0.28f, 0.18f); cyl(v3(0, 0.4f, 0), v3(0, 0.45f, 0), 0.035f, 0.062f, 8, T_sheetlike);
        cyl(v3(0, 0.45f, 0), v3(0, 0.52f, 0), 0.062f, 0.038f, 8, T_sheetlike);
        glPopMatrix();
        label3(v3(0, 0.933f, 0.161f), v3(0, 0, 1), 0.058f, i ? "EXCITER" : "GENERATOR", 0.08f, 0.08f, 0.1f, 0.4f);
        label3(v3(0, 0.933f, -0.161f), v3(0, 0, -1), 0.058f, i ? "EXCITER" : "GENERATOR", 0.08f, 0.08f, 0.1f, 0.4f);
        p = v3(0.13f, 1.17f, -0.08f);
        glow_begin();
        spark(p, 0.18f, 0.18f, on ? 0.25f : 1.0f, on ? 1.0f : 0.2f, 0.2f, 0.75f);
        spark(p, 0.035f, 0.035f, 1, 0.9f, 0.8f, 0.9f);
        glow_end();
        glPopMatrix();
    }
}

static void draw_079(void) {
    V3 c = room_center(r_079), n = v3(0, 0, 1);
    float zb = rooms[r_079].z0, fl = 0.9f + 0.1f * sinf(game_time * 31) * sinf(game_time * 7.3f);
    int k, j;
    glPushMatrix(); glTranslatef(c.x, 0, zb);
    shadow_begin(); shadow(0, 0, 0.45f, 1.2f, 0.9f, 0, 0.6f); shadow_end();
    glCallList(L079);
    screen_quad(v3(-0.38f, 0.99f, 0.722f), v3(0.38f, 0.99f, 0.722f), v3(0.38f, 1.66f, 0.722f), v3(-0.38f, 1.66f, 0.722f), T_face079, 1, 1, fl, fl, fl);
    for (k = 0; k < 2; k++) {   /* tape reels */
        float y = k ? 1.2f : 0.95f;
        tint(1.3f, 1.3f, 1.35f); cyl(v3(0.62f, y, 0.42f), v3(0.62f, y, 0.435f), 0.1f, 0.1f, 12, T_steel);
        tint(0.2f, 0.2f, 0.22f);
        for (j = 0; j < 3; j++) {
            float a = game_time * (k ? 1.7f : 2.3f) + j * 2.094f;
            V3 p = v3(0.62f + cosf(a) * 0.055f, y + sinf(a) * 0.055f, 0.435f);
            cyl(p, vadd(p, v3(0, 0, 0.004f)), 0.024f, 0.024f, 6, T_dark);
        }
    }
    label3(v3(0, 1.70f, 0.745f), n, 0.072f, "SCP-079", 0.12f, 0.10f, 0.08f, 0.6f);
    glow_begin();
    spark(v3(0, 1.33f, 0.8f), 0.85f, 0.7f, 1.0f, 0.22f, 0.1f, 0.16f * fl);
    spark(v3(0.33f, 1.02f, 0.75f), 0.035f, 0.035f, 0.3f, 1.0f, 0.3f, 0.9f);
    glow_end();
    glPopMatrix();
}

static void bolt(V3 a, V3 b, int seg, float jit) {
    int i;
    glBegin(GL_LINE_STRIP);
    for (i = 0; i <= seg; i++) {
        float t = (float)i / seg, j = i == 0 || i == seg ? 0 : jit;
        V3 p = vadd(a, vmul(vsub(b, a), t));
        glVertex3f(p.x + (vrand() - 0.5f) * j, p.y + (vrand() - 0.5f) * j, p.z + (vrand() - 0.5f) * j * 0.7f);
    }
    glEnd();
}
static void draw_tesla(void) {
    V3 c = room_center(r_tesla);
    float hs = tesla_hs, ph = fmodf(tesla_t, 4.0f), xe = hs - 0.66f;
    int powered = (g_flags & F_POWER) && breached, live = powered && ph > 2.8f && ph < 3.3f, charge = powered && ph >= 2.0f && ph <= 2.8f, k;
    glPushMatrix();
    glTranslatef(c.x, 0, c.z);
    if (!tesla_vert) glRotatef(90, 0, 1, 0);
    glCallList(Ltesla);
    label3(v3(0, WALL_H - 0.2f, 0.425f), v3(0, 0, 1), 0.13f, "DANGER - TESLA GATE", 1.0f, 0.75f, 0.3f, 0.3f);
    label3(v3(0, WALL_H - 0.2f, -0.425f), v3(0, 0, -1), 0.13f, "DANGER - TESLA GATE", 1.0f, 0.75f, 0.3f, 0.3f);
    glow_begin();
    for (k = -1; k <= 1; k += 2) {   /* warning lamps */
        int on = powered && (live || (charge && fmodf(game_time, 0.2f) < 0.1f));
        V3 p = v3(k * (hs - 0.85f), WALL_H - 0.56f, 0);
        spark(p, 0.16f, 0.16f, 1.0f, on ? 0.5f : 0.15f, 0.1f, on ? 1.0f : powered ? 0.55f : 0.15f);
    }
    if (live || charge) {
        float q = live ? 1.0f : (ph - 2.0f) / 0.8f;
        for (k = 0; k < 6; k++) {
            V3 p = v3((k & 1 ? 1 : -1) * xe, 0.74f + (k / 2) * 0.81f, 0);
            float sz = (live ? 0.55f : 0.12f + 0.16f * q) * (0.8f + 0.4f * vrand());
            spark(p, sz, sz, 0.45f, 0.65f, 1.0f, 0.85f * q);
        }
    }
    glDisable(GL_TEXTURE_2D);
    if (live) {
        for (k = 0; k < 9; k++) {
            V3 a = v3(-xe, 0.74f + (k % 3) * 0.81f, 0), b = v3(xe, 0.74f + ((k / 3 + k) % 3) * 0.81f, 0);
            glLineWidth(5); glColor4f(0.25f, 0.4f, 1.0f, 0.3f);
            bolt(a, b, 11, 0.42f);
            glLineWidth(2); glColor4f(0.8f, 0.9f, 1.0f, 0.95f);
            bolt(a, b, 14, 0.3f);
        }
    } else if (charge) {
        glLineWidth(1.5f); glColor4f(0.6f, 0.75f, 1.0f, 0.8f);
        for (k = 0; k < 6; k++) if (vrand() < 0.35f * (ph - 1.8f)) {
            V3 a = v3((k & 1 ? 1 : -1) * xe, 0.74f + (k / 2) * 0.81f, 0);
            bolt(a, vadd(a, v3((k & 1 ? -1 : 1) * (0.2f + vrand() * 0.45f), (vrand() - 0.5f) * 0.7f, (vrand() - 0.5f) * 0.4f)), 5, 0.14f);
        }
    }
    glLineWidth(1); glEnable(GL_TEXTURE_2D);
    if (live) spark(v3(0, 1.6f, 0), hs * 1.5f, 2.0f, 0.3f, 0.45f, 0.9f, 0.3f);
    glow_end();
    glPopMatrix();
}

/* what SCP-106 and SCP-173 have left on their floors */
static void draw_stains(int room, int pit) {
    typedef struct { float x, z, r, yaw, a; int blood; } Stain;
    static const Stain s173[] = {{-0.4f, -2.6f, 1.5f, 0.4f, 0.75f, 0}, {0.7f, -2.0f, 1.0f, 2.1f, 0.6f, 0}, {-0.5f, -2.7f, 0.8f, 4.0f, 0.8f, 1},
        {2.6f, 0.85f, 0.65f, 1.2f, 0.75f, 1}, {1.5f, -0.9f, 0.45f, 3.3f, 0.6f, 0}};
    static const Stain s106[] = {{-2.1f, -0.9f, 2.3f, 0.3f, 1.0f, 0}, {-2.6f, -1.4f, 1.4f, 2.7f, 1.0f, 0}, {0.4f, 0.6f, 2.2f, 4.4f, 0.65f, 0},
        {1.7f, 1.3f, 0.9f, 1.1f, 0.8f, 0}, {4.4f, -3.5f, 1.4f, 5.2f, 1.0f, 0}, {3.3f, -2.6f, 0.55f, 0.8f, 0.9f, 0}};
    const Stain *s = pit ? s106 : s173;
    int k, n = pit ? (int)(sizeof s106 / sizeof *s106) : (int)(sizeof s173 / sizeof *s173);
    V3 c = room_center(room);
    float l[3];
    for (k = 0; k < 3; k++) l[k] = clampf(sign_amb[k] * 0.75f + 0.25f, 0, 1);
    shadow_begin();
    for (k = 0; k < n; k++) {
        glBindTexture(GL_TEXTURE_2D, s[k].blood ? T_blood : T_rot);
        glColor4f(l[0], l[1], l[2], s[k].a);
        floor_quad(c.x + s[k].x, 0.007f + k * 0.001f, c.z + s[k].z, s[k].r, s[k].r, s[k].yaw);
    }
    shadow_end();
}

static void draw_012(void) {
    V3 c = vadd(room_center(r_012), v3(0, 0, -2.5f));
    int k;
    glPushMatrix(); glTranslatef(c.x, 0, c.z);
    shadow_begin(); shadow(0, 0, 0, 0.6f, 0.6f, 0, 0.6f);
    glBindTexture(GL_TEXTURE_2D, T_blood);
    glColor4f(0.8f, 0.8f, 0.8f, 1); floor_quad(0.15f, 0.012f, 0.55f, 0.75f, 0.75f, 0.7f);
    floor_quad(-0.45f, 0.014f, 0.2f, 0.35f, 0.35f, 2.4f);
    shadow_end();
    glCallList(L012);
    screen_quad(v3(-0.29f, 1.09f, 0.108f), v3(0.29f, 1.09f, 0.108f), v3(0.29f, 1.51f, -0.052f), v3(-0.29f, 1.51f, -0.052f), T_score, 1, 1, sign_amb[0] * 0.55f + 0.45f, sign_amb[1] * 0.55f + 0.4f, sign_amb[2] * 0.55f + 0.38f);
    glDisable(GL_LIGHTING);
    glColor3f(0.35f, 0.01f, 0.01f);
    for (k = 0; k < 4; k++) {   /* smears and runs down the page */
        float x = -0.2f + k * 0.13f, len = 0.05f + 0.04f * ((k * 7) % 4);
        V3 a = v3(x, 1.09f, 0.111f), b = v3(x + 0.018f, 1.09f, 0.111f);
        V3 d = v3(x, 1.09f + len, 0.111f - len * 0.38f), e = v3(x + 0.012f, 1.09f + len, 0.111f - len * 0.38f);
        glBindTexture(GL_TEXTURE_2D, tex_white);
        glBegin(GL_QUADS); glVertex3f(a.x, a.y, a.z); glVertex3f(b.x, b.y, b.z); glVertex3f(e.x, e.y, e.z); glVertex3f(d.x, d.y, d.z); glEnd();
    }
    glEnable(GL_LIGHTING);
    label3(v3(0, 0.99f, 0.175f), v3(0, 0, 1), 0.05f, "SCP-012", 0.85f, 0.2f, 0.15f, 0.4f);
    glow_begin();
    spark(v3(0, 1.32f, 0.12f), 0.6f, 0.55f, 1.0f, 0.85f, 0.6f, 0.13f);
    glow_end();
    glPopMatrix();
}

static void mask_shape(float r, float a, float *x, float *y, float *z) {
    float low = sinf(a) < 0 ? -sinf(a) * r : 0;   /* the face narrows to a pointed chin */
    *x = 0.15f * r * cosf(a) * (1 - 0.34f * low * low); *y = 0.2f * r * sinf(a) * (sinf(a) < 0 ? 1.1f : 0.98f);
    *z = 0.085f * sqrtf(clampf(1 - r * r * 0.86f, 0, 1));
}
static void mask_strip(const float *xy, int n, float w, float cz) {
    int i;
    glBegin(GL_QUAD_STRIP);
    for (i = 0; i < n; i++) {
        float t = (float)i / (n - 1), th = w * (0.25f + 0.75f * sinf(t * PI));
        float x = xy[i*2], y = xy[i*2+1], r2 = x * x / 0.0225f + y * y / 0.04f, z = 0.085f * sqrtf(clampf(1 - r2 * 0.86f, 0, 1)) + cz;
        glVertex3f(x, y - th, z); glVertex3f(x, y + th, z);
    }
    glEnd();
}
static float mask_z(float x, float y) { return 0.085f * sqrtf(clampf(1 - (x * x / 0.0225f + y * y / 0.04f) * 0.86f, 0, 1)); }
/* the gap between two curves on the shell: t runs across the mouth, top and bot are how far each sags */
static void mask_grin(float t0, float t1, float top, float bot, float lift) {
    int i;
    glBegin(GL_QUAD_STRIP);
    for (i = 0; i <= 10; i++) {
        float t = t0 + (t1 - t0) * i / 10, x = -0.098f + 0.196f * t, s = sinf(t * PI);
        float y0 = -0.04f - top * s - 0.012f * (1 - s), y1 = -0.04f - bot * s - 0.018f * (1 - s);
        glVertex3f(x, y1, mask_z(x, y1) + lift); glVertex3f(x, y0, mask_z(x, y0) + lift);
    }
    glEnd();
}
static void draw_035(void) {
    V3 c = room_center(r_035);
    int i, j, k;
    float drip = fmodf(game_time * 0.35f, 1.0f);
    static const float eyeL[] = {-0.1f, 0.045f, -0.07f, 0.072f, -0.04f, 0.07f, -0.02f, 0.048f};
    static const float eyeR[] = {0.02f, 0.048f, 0.04f, 0.07f, 0.07f, 0.072f, 0.1f, 0.045f};
    static const float browL[] = {-0.108f, 0.092f, -0.072f, 0.114f, -0.046f, 0.11f, -0.016f, 0.086f};
    static const float browR[] = {0.016f, 0.086f, 0.046f, 0.11f, 0.072f, 0.114f, 0.108f, 0.092f};
    static const float nose[] = {-0.022f, -0.02f, -0.006f, -0.028f, 0.006f, -0.028f, 0.022f, -0.02f};
    static const float crack[] = {0.018f, 0.19f, 0.038f, 0.16f, 0.03f, 0.138f, 0.052f, 0.118f};
    glPushMatrix(); glTranslatef(c.x, 0, c.z);
    shadow_begin(); shadow(0, 0, 0, 1.0f, 1.0f, 0, 0.6f);
    glBindTexture(GL_TEXTURE_2D, T_rot); glColor4f(0.5f, 0.45f, 0.4f, 1); floor_quad(0.25f, 0.01f, 0.65f, 0.4f, 0.4f, 1.1f);
    shadow_end();
    glCallList(L035);
    /* the mask: a porcelain shell with a laughing face */
    glPushMatrix(); glTranslatef(0, 1.34f, 0.02f); glRotatef(-6, 1, 0, 0);
    tint(1.25f, 1.2f, 1.12f);
    glBindTexture(GL_TEXTURE_2D, T_mask035);
    for (i = 0; i < 4; i++) {
        glBegin(GL_QUAD_STRIP);
        for (j = 0; j <= 16; j++) for (k = 0; k < 2; k++) {
            float r = (i + k) / 4.0f, a = j * 2 * PI / 16, x, y, z;
            mask_shape(r, a, &x, &y, &z);
            vshade(vnorm(v3(x / 0.022f * 0.35f, y / 0.04f * 0.35f, 0.4f + z * 6)), 1);
            glTexCoord2f(x * 3 + 0.5f, y * 2.5f + 0.5f); glVertex3f(x, y, z);
        }
        glEnd();
    }
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glColor3f(0.02f, 0.015f, 0.01f);
    mask_strip(eyeL, 4, 0.016f, 0.009f); mask_strip(eyeR, 4, 0.016f, 0.009f);
    mask_grin(0, 1, 0.018f, 0.092f, 0.008f);
    mask_strip(browL, 4, 0.005f, 0.008f); mask_strip(browR, 4, 0.005f, 0.008f);
    mask_strip(nose, 4, 0.005f, 0.01f); mask_strip(crack, 4, 0.002f, 0.006f);
    glColor3f(0.62f, 0.58f, 0.5f); mask_grin(0.2f, 0.8f, 0.02f, 0.038f, 0.0095f);   /* teeth */
    glColor3f(0.05f, 0.035f, 0.02f);   /* the black fluid it weeps */
    for (k = -1; k <= 1; k += 2) {
        float x = k * 0.062f;
        glBegin(GL_QUADS);
        glVertex3f(x - 0.005f, -0.09f, 0.082f); glVertex3f(x + 0.005f, -0.09f, 0.082f);
        glVertex3f(x + 0.008f, 0.03f, 0.09f); glVertex3f(x - 0.008f, 0.03f, 0.09f);
        glEnd();
    }
    glBegin(GL_QUADS);
    glVertex3f(0.055f, -0.1f - drip * 0.22f, 0.085f); glVertex3f(0.069f, -0.1f - drip * 0.22f, 0.085f);
    glVertex3f(0.066f, -0.07f - drip * 0.22f, 0.085f); glVertex3f(0.058f, -0.07f - drip * 0.22f, 0.085f);
    glEnd();
    glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
    glPopMatrix();
    label3(v3(0, 0.89f, 0.462f), v3(0, 0, 1), 0.06f, "SCP-035", 0.1f, 0.07f, 0.04f, 0.4f);
    glow_begin();
    spark(v3(0, 1.34f, 0.3f), 0.55f, 0.65f, 1.0f, 0.95f, 0.85f, 0.10f);
    glow_end();
    /* display case glass */
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glColor4f(0.55f, 0.75f, 0.85f, 0.10f);
    glBegin(GL_QUADS);
    for (k = -1; k <= 1; k += 2) {
        glVertex3f(-0.37f, 0.99f, k * 0.33f); glVertex3f(0.37f, 0.99f, k * 0.33f); glVertex3f(0.37f, 1.57f, k * 0.33f); glVertex3f(-0.37f, 1.57f, k * 0.33f);
        glVertex3f(k * 0.37f, 0.99f, -0.33f); glVertex3f(k * 0.37f, 0.99f, 0.33f); glVertex3f(k * 0.37f, 1.57f, 0.33f); glVertex3f(k * 0.37f, 1.57f, -0.33f);
    }
    glEnd();
    glColor4f(0.9f, 0.95f, 1.0f, 0.12f);
    glBegin(GL_QUADS); glVertex3f(-0.32f, 1.05f, 0.332f); glVertex3f(-0.26f, 1.05f, 0.332f); glVertex3f(-0.12f, 1.53f, 0.332f); glVertex3f(-0.18f, 1.53f, 0.332f); glEnd();
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
    glPopMatrix();
}

/* ---------------- all the things this file draws into rooms ---------------- */
static void draw_machines(V3 eye) {
    int i;
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    draw_levers(eye);
    for (i = 0; i < 2; i++) {
        int rr = i ? r_maint : r_controls;
        if (rr >= 0 && dist2d(room_center(rr), eye) < 30) draw_console(rr, i);
    }
    if (r_914 >= 0 && dist2d(room_center(r_914), eye) < 30) draw_914(p914(0, 0));
    if (r_1162 >= 0 && dist2d(room_center(r_1162), eye) < 25) {   /* a hole in the north wall */
        V3 h = v3(room_center(r_1162).x, 1.22f, rooms[r_1162].z0);
        tint(0.55f, 0.45f, 0.38f); cyl(vadd(h, v3(0, 0, -0.02f)), vadd(h, v3(0, 0, 0.022f)), 0.17f, 0.15f, 12, T_dark);
        glDisable(GL_LIGHTING); glColor3f(0, 0, 0);
        glBindTexture(GL_TEXTURE_2D, tex_white);
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(h.x, h.y, h.z + 0.025f);
        for (i = 0; i <= 14; i++) glVertex3f(h.x + cosf(i * 2 * PI / 14) * 0.11f, h.y + sinf(i * 2 * PI / 14) * 0.11f, h.z + 0.025f);
        glEnd();
        glEnable(GL_LIGHTING);
        label3(v3(h.x, 1.52f, h.z + 0.02f), v3(0, 0, 1), 0.07f, "SCP-1162", 0.9f, 0.85f, 0.75f, 0.2f);
    }
    if (r_173 >= 0 && dist2d(room_center(r_173), eye) < 25) draw_stains(r_173, 0);
    if (r_106 >= 0 && dist2d(room_center(r_106), eye) < 25) draw_stains(r_106, 1);
    if (r_012 >= 0 && dist2d(room_center(r_012), eye) < 25) draw_012();
    if (r_035 >= 0 && dist2d(room_center(r_035), eye) < 25) draw_035();
    if (r_079 >= 0 && dist2d(room_center(r_079), eye) < 25) draw_079();
    if (r_tesla >= 0 && dist2d(room_center(r_tesla), eye) < 30) draw_tesla();
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    glColor3f(1, 1, 1);
}

/* ---------------- items ---------------- */
static void card_color(int lv) {
    switch (lv) {
    case 1: tint(1.5f, 1.55f, 1.6f); break;
    case 2: tint(1.7f, 1.45f, 0.35f); break;
    case 3: tint(1.8f, 0.85f, 0.2f); break;
    case 4: tint(1.7f, 0.25f, 0.2f); break;
    default: tint(0.25f, 0.25f, 0.3f); break;
    }
}
static void item_color(const Item *it, float *c) {
    static const float card[6][3] = {{0.8f,0.9f,1.0f},{0.8f,0.9f,1.0f},{1.0f,0.85f,0.25f},{1.0f,0.55f,0.15f},{1.0f,0.2f,0.15f},{0.75f,0.45f,1.0f}};
    const float *s = card[0];
    static const float snav[3] = {0.3f,1.0f,0.45f}, gun[3] = {0.55f,0.75f,1.0f}, ammo[3] = {1.0f,0.7f,0.25f}, med[3] = {1.0f,0.45f,0.4f}, doc[3] = {1.0f,0.93f,0.7f}, pill[3] = {1.0f,0.15f,0.2f};
    switch (it->kind) {
    case I_CARD: s = card[it->val < 0 || it->val > 5 ? 0 : it->val]; break;
    case I_SNAV: s = snav; break;
    case I_P90: s = gun; break;
    case I_AMMO: s = ammo; break;
    case I_MEDKIT: s = med; break;
    case I_DOC: s = doc; break;
    case I_PILL: s = pill; break;
    }
    c[0] = s[0]; c[1] = s[1]; c[2] = s[2];
}
static void draw_items(V3 eye) {
    int i;
    float t = game_time;
    shadow_begin();
    for (i = 0; i < nitems; i++)
        if (!items[i].taken && dist2d(items[i].pos, eye) < 16) shadow(items[i].pos.x, items[i].pos.y - 0.012f, items[i].pos.z, 0.26f, 0.26f, 0, 0.55f);
    shadow_end();
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    for (i = 0; i < nitems; i++) {
        Item *it = &items[i];
        V3 p = it->pos;
        if (it->taken || dist2d(p, eye) > 25) continue;
        glPushMatrix();
        glTranslatef(p.x, p.y, p.z);
        glRotatef(t * 40 + i * 30, 0, 1, 0);
        switch (it->kind) {
        case I_CARD:
            card_color(it->val); qbox(-0.14f, 0, -0.09f, 0.14f, 0.016f, 0.09f, T_sheetlike);
            tint(0.12f, 0.12f, 0.14f); qbox(-0.14f, 0.0165f, -0.07f, 0.14f, 0.017f, -0.03f, T_dark);
            tint(1.9f, 1.5f, 0.5f); qbox(-0.11f, 0.0165f, 0.0f, -0.05f, 0.018f, 0.055f, T_sheetlike);
            tint(0.15f, 0.15f, 0.18f); qbox(0.02f, 0.0165f, 0.02f, 0.12f, 0.017f, 0.035f, T_dark);
            qbox(0.02f, 0.0165f, 0.048f, 0.09f, 0.017f, 0.06f, T_dark);
            break;
        case I_SNAV:
            tint(1.3f, 1.3f, 1.25f); qbox(-0.085f, 0, -0.14f, 0.085f, 0.035f, 0.14f, T_olive_fx);
            tint(0.5f, 0.5f, 0.55f); qbox(-0.07f, 0.035f, -0.115f, 0.07f, 0.04f, 0.05f, T_dark);
            cyl(v3(0.055f, 0.018f, -0.14f), v3(0.055f, 0.018f, -0.22f), 0.012f, 0.01f, 5, T_dark);
            screen_quad(v3(-0.058f, 0.0405f, 0.04f), v3(0.058f, 0.0405f, 0.04f), v3(0.058f, 0.0405f, -0.105f), v3(-0.058f, 0.0405f, -0.105f), T_screen, 1, 1, it->val > 1 ? 2.0f : 1.4f, 2.0f, 1.4f);
            tint(1.6f, 1.2f, 0.4f); for (int k = -1; k <= 1; k++) qbox(k * 0.04f - 0.012f, 0.035f, 0.08f, k * 0.04f + 0.012f, 0.044f, 0.105f, T_sheetlike);
            break;
        case I_P90:
            tint(1, 1, 1); glRotatef(90, 0, 0, 1); glTranslatef(0.1f, 0, 0); model_draw(mp90, 0, 0, 1.2f); break;
        case I_AMMO:
            tint(1.0f, 1.0f, 0.95f); qbox(-0.14f, 0, -0.04f, 0.11f, 0.06f, 0.04f, T_olive_fx);
            tint(1.9f, 1.35f, 0.45f); qbox(0.11f, 0.008f, -0.032f, 0.14f, 0.052f, 0.032f, T_tan);
            tint(1.8f, 1.2f, 0.35f); for (int k = 0; k < 5; k++) qbox(-0.11f + k * 0.042f, 0.06f, -0.02f, -0.092f + k * 0.042f, 0.063f, 0.02f, T_sheetlike);
            break;
        case I_MEDKIT:
            tint(1.55f, 1.55f, 1.5f); qbox(-0.17f, 0, -0.11f, 0.17f, 0.13f, 0.11f, T_sheetlike);
            tint(1.7f, 0.18f, 0.14f); qbox(-0.025f, 0.1305f, -0.075f, 0.025f, 0.131f, 0.075f, T_sheetlike);
            qbox(-0.075f, 0.131f, -0.025f, 0.075f, 0.1315f, 0.025f, T_sheetlike);
            qbox(-0.02f, 0.03f, 0.11f, 0.02f, 0.11f, 0.112f, T_sheetlike);
            qbox(-0.045f, 0.055f, 0.11f, 0.045f, 0.085f, 0.1125f, T_sheetlike);
            tint(0.35f, 0.35f, 0.4f); qbox(-0.06f, 0.13f, -0.135f, 0.06f, 0.155f, -0.11f, T_dark);
            break;
        case I_DOC:
            tint(1.55f, 1.5f, 1.38f); qbox(-0.11f, 0, -0.15f, 0.11f, 0.007f, 0.15f, T_sheetlike);
            tint(0.25f, 0.25f, 0.28f); for (int k = 0; k < 6; k++) qbox(-0.08f, 0.0072f, -0.095f + k * 0.035f, 0.04f + ((k * 5) % 3) * 0.02f, 0.008f, -0.083f + k * 0.035f, T_dark);
            tint(1.6f, 0.2f, 0.15f); qbox(0.02f, 0.0072f, -0.135f, 0.09f, 0.008f, -0.11f, T_sheetlike);
            break;
        case I_PILL:
            tint(1.6f, 0.25f, 0.2f); cyl(v3(0, 0.0f, 0), v3(0, 0.07f, 0), 0.035f, 0.035f, 8, T_sheetlike);
            tint(1.6f, 1.6f, 1.6f); cyl(v3(0, 0.07f, 0), v3(0, 0.095f, 0), 0.03f, 0.03f, 8, T_sheetlike);
            break;
        }
        glPopMatrix();
    }
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
}
/* halos and the odd glint, so things on the floor can be found */
static void item_glints(V3 eye) {
    int i;
    for (i = 0; i < nitems; i++) {
        Item *it = &items[i];
        float c[3], d = dist2d(it->pos, eye), pulse, fade, tw;
        V3 p;
        if (it->taken || d > 22) continue;
        item_color(it, c);
        pulse = 0.75f + 0.25f * sinf(game_time * 2.6f + i);
        fade = clampf(d / 2.5f, 0.35f, 1);   /* gentle when you are right on top of it */
        p = vadd(it->pos, v3(0, 0.07f, 0));
        spark(p, 0.38f, 0.27f, c[0], c[1], c[2], 0.36f * pulse * fade);
        spark(p, 0.1f, 0.07f, c[0], c[1], c[2], 0.45f * pulse * fade);
        glColor4f(c[0], c[1], c[2], 0.40f * pulse * fade);   /* a ring of light where it lies: reads even under full lighting */
        floor_quad(it->pos.x, it->pos.y + 0.008f, it->pos.z, 0.27f, 0.27f, 0);
        tw = fmodf(game_time * 0.7f + i * 0.37f, 1.8f);
        if (tw < 0.35f) {
            float s = sinf(tw / 0.35f * PI);
            V3 q = vadd(p, v3(0, 0.07f, 0));
            spark(q, 0.22f * s, 0.014f, 1, 1, 1, 0.9f * s);
            spark(q, 0.014f, 0.22f * s, 1, 1, 1, 0.9f * s);
            spark(q, 0.045f, 0.045f, 1, 1, 1, s);
        }
    }
}

/* ---------------- characters ---------------- */
static float key_dir[3] = {0.35f, 0.85f, 0.4f};
static void key_light_on(const float *col, int view_space) {
    float zero[4] = {0, 0, 0, 1}, dif[4], pos[4];
    dif[0] = col[0]; dif[1] = col[1]; dif[2] = col[2]; dif[3] = 1;
    pos[0] = key_dir[0]; pos[1] = key_dir[1]; pos[2] = key_dir[2]; pos[3] = 0;
    if (view_space) { pos[0] = -0.4f; pos[1] = 0.7f; pos[2] = 0.5f; }
    glLightfv(GL_LIGHT2, GL_POSITION, pos);
    glLightfv(GL_LIGHT2, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT2, GL_AMBIENT, zero);
    glLightfv(GL_LIGHT2, GL_SPECULAR, zero);
    glEnable(GL_LIGHT2);
}
static int human_rig(const Npc *n) { return n->model && (n->model == mguard || n->model == mclassd); }
/* the soldiers and SCP-049-2 have a pose of their own for lying dead */
static int dead_clip(const Npc *n) { int c; if (!n->model) return 0; c = model_clip(n->model, "dead"); return strcmp(n->model->clip[c].name, "dead") ? 0 : c; }
static int lies_dead(const Npc *n) { return n->kind == N_CORPSE || (!n->alive && (n->kind == N_939 || n->kind == N_0492)); }

/* blood, pools and contact shadows, under everyone */
static void npc_ground(V3 eye) {
    int i;
    shadow_begin();
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        float fx = sinf(n->yaw), fz = -cosf(n->yaw);
        if (dist2d(n->pos, eye) > 24 || !room_visible(room_at(n->pos))) continue;
        if (n->kind == N_106) {
            float rise;
            if (!n->alive) continue;
            rise = n->state == 1 ? clampf(n->timer / 3.0f, 0, 1) : 1;
            glBindTexture(GL_TEXTURE_2D, T_rot);
            glColor4f(1, 1, 1, 1); floor_quad(n->pos.x, 0.012f, n->pos.z, 0.6f + rise * 1.0f, 0.6f + rise * 1.0f, game_time * 0.15f);
            glColor4f(0.3f, 0.3f, 0.3f, 1); floor_quad(n->pos.x, 0.016f, n->pos.z, 0.4f + rise * 0.55f, 0.4f + rise * 0.55f, -game_time * 0.3f);
        } else if (lies_dead(n)) {
            /* the body lies behind where it stood (human rigs are turned round) */
            float off = human_rig(n) ? -1.0f : 1.0f;
            float cx = n->pos.x + fx * off * 0.55f, cz = n->pos.z + fz * off * 0.55f;
            float spin = fmodf(n->pos.x * 7.31f + n->pos.z * 3.17f, 6.283f);
            glBindTexture(GL_TEXTURE_2D, T_blood);
            glColor4f(sign_amb[0] * 0.75f + 0.25f, sign_amb[1] * 0.75f + 0.25f, sign_amb[2] * 0.75f + 0.25f, 1);
            floor_quad(cx + fx * off * 0.3f, 0.011f, cz + fz * off * 0.3f, 0.9f, 0.9f, spin);
            floor_quad(cx - fx * off * 0.7f + fz * 0.3f, 0.013f, cz - fz * off * 0.7f - fx * 0.3f, 0.42f, 0.42f, spin * 2.3f);
            glBindTexture(GL_TEXTURE_2D, T_shadow);
            shadow(cx, 0.008f, cz, 0.55f, 1.15f, n->yaw, 0.6f);
        } else if (n->alive && n->script == SC_VICTIM) {   /* the rot that takes them */
            float k = clampf(n->timer / 0.8f, 0, 1) * 1.5f;
            glBindTexture(GL_TEXTURE_2D, T_rot);
            glColor4f(1, 1, 1, 1); floor_quad(n->pos.x, 0.012f, n->pos.z, k, k, game_time * 0.2f);
        } else if (n->alive && n->model != NULL) {
            float rx = n->kind == N_939 ? 0.65f : 0.52f, rz = n->kind == N_939 ? 1.05f : 0.48f;
            glBindTexture(GL_TEXTURE_2D, T_shadow);
            shadow(n->pos.x, n->pos.y, n->pos.z, rx, rz, n->yaw, 0.72f);
        } else if (n->alive && n->kind == N_173) {
            glBindTexture(GL_TEXTURE_2D, T_shadow);
            shadow(n->pos.x, n->pos.y, n->pos.z, 0.62f, 0.55f, n->yaw, 0.75f);
        }
    }
    shadow_end();
}

static void draw_npcs(V3 eye, const float *key) {
    int i;
    npc_ground(eye);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    key_light_on(key, 0);
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        float bright = 1.0f;
        if (dist2d(n->pos, eye) > 32 || !room_visible(room_at(n->pos))) continue;   /* behind walls: not worth posing */
        if (n->kind == N_106 && !n->alive) continue;
        glPushMatrix();
        glTranslatef(n->pos.x, n->pos.y, n->pos.z);
        glRotatef(-n->yaw * DEG, 0, 1, 0);
        /* the human rigs from SCP:CB face +Z after conversion; the SCP rigs face -Z */
        if (human_rig(n)) glRotatef(180, 0, 1, 0);
        if (n->kind == N_173) { if (m173) { glRotatef(180, 0, 1, 0); glColor3f(1, 1, 1); model_draw(m173, 0, 0, bright); } else draw_173(); }
        else if (n->kind == N_106) {
            float rise = n->state == 1 ? clampf(n->timer / 3.0f, 0, 1) : 1;
            glTranslatef(0, -1.9f * (1 - rise), 0);
            model_draw(n->model, model_clip(n->model, n->state == 1 ? "rise" : "walk"), n->anim, 0.8f);
        } else if (n->model && lies_dead(n) && dead_clip(n)) {
            model_draw(n->model, dead_clip(n), 0, bright * 0.85f);
        } else if (n->model && lies_dead(n)) {
            GLuint keep = n->model->sub[0].tex;
            glRotatef(-90, 1, 0, 0);
            glTranslatef(0, -0.35f, 0.15f);
            if (n->skin) n->model->sub[0].tex = n->skin;
            g_model_tint[0] = n->tint[0]; g_model_tint[1] = n->tint[1]; g_model_tint[2] = n->tint[2];
            model_draw(n->model, model_clip(n->model, "idle"), 0, bright * 0.75f);
            g_model_tint[0] = g_model_tint[1] = g_model_tint[2] = 1;
            n->model->sub[0].tex = keep;
        } else if (n->model) {
            GLuint keep = n->model->sub[0].tex;
            if (n->skin) n->model->sub[0].tex = n->skin;
            g_model_tint[0] = n->tint[0]; g_model_tint[1] = n->tint[1]; g_model_tint[2] = n->tint[2];
            model_draw(n->model, n->clip, n->anim, bright);
            g_model_tint[0] = g_model_tint[1] = g_model_tint[2] = 1;
            n->model->sub[0].tex = keep;
        }
        glPopMatrix();
    }
    glDisable(GL_LIGHT2);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
}

static void draw_viewmodel(const float *key) {
    float bob = sinf(P.bob) * 0.012f, bob2 = fabsf(cosf(P.bob)) * 0.01f;
    float lower = P.reload > 0 ? sinf(clampf(P.reload / 2.2f, 0, 1) * PI) * 0.25f : 0;
    float gx, gy, gz;
    if (!P.has_gun || !mp90) return;
    gx = 0.17f + bob; gy = -0.2f - bob2 - lower + P.recoil * 0.01f; gz = -0.36f + P.recoil * 0.04f;
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    key_light_on(key, 1);
    glTranslatef(gx, gy, gz);
    glRotatef(P.recoil * 3, 1, 0, 0);
    glRotatef(vm_ry, 0, 1, 0);
    glRotatef(vm_rx, 1, 0, 0);
    glRotatef(vm_rz, 0, 0, 1);
    glColor3f(1, 1, 1);
    model_draw(mp90, 0, 0, 1.1f);
    glDisable(GL_LIGHT2);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    if (P.flash > 0) {   /* muzzle flash */
        float a = clampf(P.flash / 0.05f, 0, 1), s = 0.8f + 0.4f * vrand();
        V3 m;
        cam_r = v3(1, 0, 0); cam_u = v3(0, 1, 0);
        glLoadIdentity();
        m = v3(gx, gy + 0.015f, gz - 0.4f);
        glDisable(GL_FOG);
        glow_begin();
        spark(m, 0.11f * s, 0.11f * s, 1.0f, 0.65f, 0.25f, a);
        spark(m, 0.19f * s, 0.018f, 1.0f, 0.8f, 0.4f, a);
        spark(m, 0.018f, 0.15f * s, 1.0f, 0.8f, 0.4f, a);
        spark(m, 0.04f, 0.04f, 1, 1, 0.9f, a);
        glow_end();
        glEnable(GL_FOG);
    }
    glPopMatrix();
}

/* ---------------- lighting ---------------- */
typedef struct { float amb[3], fog[3], fog0, fog1, key[3]; float fov, roll; float glow; int red; float pulse; int flashlight; int beacon; V3 beacon_at; } Mood;

static float light_level(void) {
    float k;
    if (blackout > 0) return 0;
    if (!breached) k = 1;
    else if (!(g_flags & F_POWER)) k = 0.42f;
    else { ambient_fade = clampf(ambient_fade + 0.01f, 0.42f, 1); k = ambient_fade; }
    if (flicker > 0 && rand() % 3 == 0) k *= 0.25f;
    return k;
}
/* the red alarm lamps: a sharp swell and a dark gap */
static float alarm_pulse(void) { float s = sinf(game_time * 2.9f); return s > 0 ? s * s : 0; }

static Mood game_mood(void) {
    Mood m;
    float k = light_level();
    int q;
    memset(&m, 0, sizeof m);
    m.fov = 70;
    m.flashlight = P.flashlight && blackout <= 0;
    if (blackout > 0) {
        m.amb[0] = m.amb[1] = m.amb[2] = 0.015f;
        m.fog0 = 2; m.fog1 = 8;
    } else if (breached && !(g_flags & F_POWER)) {
        /* emergency: dim, cold and readable, swept by the red alarm lamps */
        float f = k / 0.42f, p = alarm_pulse() * (alarm_voice >= 0 ? 1.0f : 0.45f);
        m.amb[0] = (0.43f + p * 0.18f) * f; m.amb[1] = (0.455f - p * 0.02f) * f; m.amb[2] = (0.54f - p * 0.05f) * f;
        m.fog[0] = 0.008f + p * 0.018f; m.fog[1] = 0.010f; m.fog[2] = 0.018f;
        m.fog0 = 9; m.fog1 = 28;
        m.key[0] = 0.20f * f + p * 0.36f; m.key[1] = 0.23f * f; m.key[2] = 0.32f * f;
        m.glow = f; m.red = 1; m.pulse = p;
        if (P.room >= 0) { m.beacon = 1; m.beacon_at = v3(room_center(P.room).x, WALL_H - 0.16f, room_center(P.room).z); }
    } else {
        float a = 0.04f + k * 0.92f;
        m.amb[0] = a; m.amb[1] = a * 0.985f; m.amb[2] = a * 0.955f;
        m.fog[0] = 0.012f; m.fog[1] = 0.014f; m.fog[2] = 0.018f;
        m.fog0 = 12; m.fog1 = 34;
        m.key[0] = 0.30f * k; m.key[1] = 0.29f * k; m.key[2] = 0.26f * k;
        m.glow = k;
    }
    if (blackout <= 0) for (q = 0; q < 3; q++) { m.amb[q] *= bright_adj; }
    if (pd_on) {
        float w = 0.5f + 0.5f * sinf(game_time * 0.9f);
        m.amb[0] = 0.72f + 0.10f * w; m.amb[1] = 0.68f + 0.07f * w; m.amb[2] = 0.56f;
        m.fog[0] = 0.050f; m.fog[1] = 0.038f; m.fog[2] = 0.014f;
        m.fog0 = 2.0f; m.fog1 = 19.0f;
        m.key[0] = 0.3f; m.key[1] = 0.26f; m.key[2] = 0.18f;
        m.fov = 72 + 4 * sinf(game_time * 0.7f); m.roll = sinf(game_time * 0.5f) * 2.2f;
        m.flashlight = P.flashlight; m.glow = 1; m.red = 0; m.beacon = 0;
    }
    if (P.pd_timer > 0) {   /* dragged under: everything rots */
        float w = sinf(game_time * 2.3f);
        m.amb[0] = 0.72f + 0.1f * w; m.amb[1] = 0.54f + 0.05f * w; m.amb[2] = 0.28f;
        m.fog[0] = 0.055f; m.fog[1] = 0.028f; m.fog[2] = 0.004f;
        m.fog0 = 1.0f; m.fog1 = 10.5f;
        m.fov = 72 + 11 * w; m.roll = sinf(game_time * 3) * 8;
        m.glow = 0; m.beacon = 0;
    }
    if (breached && (g_flags & F_POWER) && r_tesla >= 0 && P.room == r_tesla && blackout <= 0) {
        float ph = fmodf(tesla_t, 4.0f);
        if (ph > 2.8f && ph < 3.3f) { m.amb[1] += 0.1f * vrand(); m.amb[2] += 0.3f * vrand(); }
    }
    return m;
}

static void setup_lights(const Mood *m) {
    float amb[4], dif[4] = {1.3f, 1.2f, 1.02f, 1}, zero[4] = {0, 0, 0, 1}, pos[4] = {0, 0, 0, 1}, dir[3] = {0, 0, -1};
    float mat_d[4] = {0.9f, 0.9f, 0.9f, 1};
    int q;
    amb[0] = m->amb[0]; amb[1] = m->amb[1]; amb[2] = m->amb[2]; amb[3] = 1;
    for (q = 0; q < 3; q++) sign_amb[q] = clampf(amb[q] * 1.25f + (m->red ? 0.2f : 0), 0, 1);
    if (P.flash > 0 && state != ST_TITLE) { amb[0] += 0.3f; amb[1] += 0.25f; amb[2] += 0.15f; }
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glEnable(GL_LIGHTING);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, mat_d);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    if (m->flashlight) {
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glLightfv(GL_LIGHT0, GL_POSITION, pos);
        glLightfv(GL_LIGHT0, GL_SPOT_DIRECTION, dir);
        glPopMatrix();
        glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT0, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT0, GL_SPECULAR, zero);
        /* a wide cutoff and a steep fall-off: a round beam without a jagged edge on coarse geometry */
        glLightf(GL_LIGHT0, GL_SPOT_CUTOFF, 48);
        glLightf(GL_LIGHT0, GL_SPOT_EXPONENT, 13);
        glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 0.5f);
        glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.055f);
        glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0.005f);
        glEnable(GL_LIGHT0);
        /* spill: a weak lamp at the hand. Vertex lighting leaves a big wall right in front of you black when all its
           corners fall outside the cone; this keeps it readable and fades out within a few metres. */
        {
            float sd[4] = {0.34f, 0.31f, 0.26f, 1};
            glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
            glLightfv(GL_LIGHT3, GL_POSITION, pos);
            glPopMatrix();
            glLightfv(GL_LIGHT3, GL_DIFFUSE, sd);
            glLightfv(GL_LIGHT3, GL_AMBIENT, zero);
            glLightfv(GL_LIGHT3, GL_SPECULAR, zero);
            glLightf(GL_LIGHT3, GL_CONSTANT_ATTENUATION, 1.0f);
            glLightf(GL_LIGHT3, GL_LINEAR_ATTENUATION, 0);
            glLightf(GL_LIGHT3, GL_QUADRATIC_ATTENUATION, 0.22f);
            glEnable(GL_LIGHT3);
        }
    } else { glDisable(GL_LIGHT0); glDisable(GL_LIGHT3); }
    if (m->beacon) {   /* a rotating red lamp on the ceiling of the room you are in */
        float a = game_time * 2.7f, loud = alarm_voice >= 0 || state == ST_TITLE ? 1.0f : 0.55f;
        float bd[4] = {1.0f, 0.07f, 0.03f, 1}, bp[4], bdir[3];
        bd[0] *= loud * 0.98f;
        bp[0] = m->beacon_at.x; bp[1] = m->beacon_at.y; bp[2] = m->beacon_at.z; bp[3] = 1;
        bdir[0] = sinf(a); bdir[1] = -0.42f; bdir[2] = cosf(a);
        glLightfv(GL_LIGHT1, GL_POSITION, bp);
        glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, bdir);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, bd);
        glLightfv(GL_LIGHT1, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT1, GL_SPECULAR, zero);
        glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 55);
        glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 7);
        glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 0.5f);
        glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.08f);
        glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.012f);
        glEnable(GL_LIGHT1);
    } else glDisable(GL_LIGHT1);
}

/* halos under the ceiling panels and around the door keypads */
static void light_halos(V3 eye, float yaw, const Mood *m) {
    V3 fwd = v3(sinf(yaw), 0, -cosf(yaw));
    int i, k;
    if (m->glow <= 0.01f) return;
    glBindTexture(GL_TEXTURE_2D, T_soft);
    for (i = 0; i < nrooms; i++) {
        Room *R = &rooms[i];
        float cx = clampf(eye.x, R->x0, R->x1), cz = clampf(eye.z, R->z0, R->z1), dx = cx - eye.x, dz = cz - eye.z;
        if (dx * dx + dz * dz > 18 * 18) continue;
        for (k = 0; k < R->nlights; k++) {
            V3 L = R->lights[k], to = vsub(L, eye);
            float d2 = to.x * to.x + to.z * to.z;
            if (d2 > 24 * 24 || (d2 > 9 && vdot(to, fwd) < -1)) continue;
            if (m->red) {   /* every other panel carries the alarm strip */
                if ((k + i) & 1) continue;
                glColor4f(1.0f, 0.1f, 0.05f, (0.16f + 0.55f * m->pulse) * m->glow);
                floor_quad(L.x, WALL_H - 0.05f, L.z, 1.35f, 0.8f, 0);
                glColor4f(1.0f, 0.25f, 0.15f, (0.25f + 0.6f * m->pulse) * m->glow);
                floor_quad(L.x, WALL_H - 0.06f, L.z, 0.62f, 0.12f, 0);
            } else {
                glColor4f(1.0f, 0.95f, 0.82f, 0.36f * m->glow * m->glow);
                floor_quad(L.x, WALL_H - 0.05f, L.z, 1.7f, 1.1f, 0);
            }
        }
    }
}
/* the keypads' lamps glow, so doors can be picked out in the dark (mirrors door_draw_all) */
static void door_halos(V3 eye, const Mood *m) {
    int d, side;
    float strength = m->red ? 0.8f : 0.38f;
    for (d = 0; d < ndoors; d++) {
        Door *D = &doors[d];
        V3 c = D->pos, p;
        if (D->type == E_HALL || D->type == E_WINDOW) continue;
        if (fabsf(c.x - eye.x) > 18 || fabsf(c.z - eye.z) > 18) continue;
        for (side = -1; side <= 1; side += 2) {
            int usable, red = 0, blue = 0;
            if (D->vertical ? (eye.x - c.x) * side < 0 : (eye.z - c.z) * side < 0) continue;
            {
                int from = door_side_room(d, (float)side);
                usable = door_usable(d, from, g_card, 0) || door_exit_ok(d, from, -1);
            }
            if (D->lock079 > 0) blue = 1;
            else if (!(D->type == E_OPEN || D->type == E_DROP) && !usable) red = 1;
            if ((D->type == E_LOCK || D->type == E_EXIT) && !(g_flags & F_POWER)) continue;
            if (D->type == E_LOCK && !(g_flags & F_UNLOCKED)) red = 1, blue = 0;
            if (D->vertical) p = v3(c.x + side * (WALL_T + 0.12f), 1.335f, c.z + D->width / 2 + 0.45f);
            else p = v3(c.x - D->width / 2 - 0.45f, 1.335f, c.z + side * (WALL_T + 0.12f));
            spark(p, 0.3f, 0.26f, red ? 1.0f : blue ? 0.3f : 0.2f, red ? 0.12f : blue ? 0.45f : 1.0f, red ? 0.08f : blue ? 1.0f : 0.45f, strength);
        }
    }
}

/* the pocket dimension: its walls, its pools, and the eyes on the throne */
static void pd_draw(void) {
    int k;
    static const char pool[3] = {'A', 'B', 'C'};
    if (!pd_list) pd_build();
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glCallList(pd_list);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    glColor3f(1, 1, 1);
    glDisable(GL_CULL_FACE);
    shadow_begin();
    glBindTexture(GL_TEXTURE_2D, T_rot);
    for (k = 0; k < 3; k++) {
        V3 p = pd_mark(pool[k]);
        glColor4f(1, 1, 1, 1); floor_quad(p.x, 0.015f, p.z, 1.5f, 1.5f, game_time * 0.12f);
        glColor4f(0.15f, 0.15f, 0.15f, 1); floor_quad(p.x, 0.02f, p.z, 1.0f, 1.0f, -game_time * 0.3f);
    }
    shadow_end();
}
static void pd_glow(void) {
    V3 t = pd_mark('T'), a, c;
    float p = 0.6f + 0.4f * sinf(game_time * 1.3f), wide = pd_throne > 0 ? 1 : 0.35f;
    int k;
    /* a sick light over each pool, so they can be made out down the halls */
    for (k = 0; k < 3; k++) { c = pd_mark("ABC"[k]); c.y = 0.35f; spark(c, 1.5f, 0.7f, 0.42f, 0.34f, 0.10f, 0.32f + 0.12f * sinf(game_time * 2 + k)); }
    for (k = -1; k <= 1; k += 2) {
        a = v3(t.x - 0.25f, 2.75f, t.z + k * 0.26f);
        spark(a, 0.5f * wide, 0.32f * wide, 1.0f, 0.75f, 0.35f, 0.5f * p);
        spark(a, 0.11f, 0.05f + 0.03f * wide, 1.0f, 0.95f, 0.8f, 0.95f);
    }
}

/* the world as seen from a camera, lit by a mood. with_actors: items and characters too */
static void render_scene(V3 e, float yaw, float pitch, const Mood *m, int with_actors) {
    float mv[16];
    glViewport(0, 0, g_win_w, g_win_h);
    glClearColor(m->fog[0], m->fog[1], m->fog[2], 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(m->fov, (double)g_win_w / g_win_h, 0.05, 60);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    if (m->roll != 0) glRotatef(m->roll, 0, 0, 1);
    glRotatef(-pitch * DEG, 1, 0, 0);
    glRotatef(yaw * DEG, 0, 1, 0);
    glTranslatef(-e.x, -e.y, -e.z);
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    cam_r = v3(mv[0], mv[4], mv[8]); cam_u = v3(mv[1], mv[5], mv[9]);
    glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    glEnable(GL_TEXTURE_2D);
    fog_now[0] = m->fog[0]; fog_now[1] = m->fog[1]; fog_now[2] = m->fog[2];
    glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fog_now);
    glFogf(GL_FOG_START, m->fog0); glFogf(GL_FOG_END, m->fog1);
    setup_lights(m);
    if (pd_on) {
        pd_draw();
        if (with_actors) draw_npcs(e, m->key);
    } else {
        world_draw(e, yaw);
        glDisable(GL_CULL_FACE);
        door_draw_all(e);
        sign_draw_all(e, sign_amb[0], sign_amb[1], sign_amb[2]);
        draw_machines(e);
        if (with_actors) {
            draw_items(e);
            draw_npcs(e, m->key);
        }
        window_draw_all(e);
    }
    glow_begin();
    glDisable(GL_CULL_FACE);
    if (pd_on) pd_glow();
    else {
    light_halos(e, yaw, m);
    door_halos(e, m);
    }
    if (with_actors) {   /* muzzle flashes of guards and soldiers */
        int k;
        for (k = 0; k < nnpc; k++) if (npc[k].alive && npc[k].timer2 > 0.04f && (npc[k].kind == N_GUARD || npc[k].kind == N_MTF) && dist2d(npc[k].pos, e) < 40) {
            float a = npc[k].yaw, s = 0.7f + 0.5f * vrand();
            V3 g = v3(npc[k].pos.x + sinf(a) * 0.75f + cosf(a) * 0.12f, 1.38f, npc[k].pos.z - cosf(a) * 0.75f + sinf(a) * 0.12f);
            spark(g, 0.34f * s, 0.34f * s, 1.0f, 0.62f, 0.22f, 0.9f);
            spark(g, 0.1f, 0.1f, 1, 0.95f, 0.8f, 1);
        }
    }
    if (with_actors && !pd_on) item_glints(e);
    if (m->beacon) {   /* the lamp itself, brightest when it sweeps past you */
        float a = game_time * 2.7f;
        V3 to = vnorm(v3(e.x - m->beacon_at.x, 0, e.z - m->beacon_at.z));
        float face = clampf(to.x * sinf(a) + to.z * cosf(a), 0, 1);
        spark(m->beacon_at, 0.3f + face * 0.55f, 0.2f + face * 0.25f, 1.0f, 0.1f, 0.05f, 0.55f + 0.4f * face);
        spark(m->beacon_at, 0.07f, 0.05f, 1.0f, 0.6f, 0.5f, 0.9f);
    }
    glow_end();
}

static void draw_world(void) {
    Mood m = game_mood();
    float sh = P.shake * P.shake * 0.022f, fall = dead_fall();
    m.fov += 5.5f * P.run_fov;
    m.roll += sinf(P.bob) * 0.35f * (0.4f + P.run_fov) + fall * 62;
    render_scene(eye_pos(), P.yaw + (vrand() - 0.5f) * sh, P.pitch * (1 - fall) + fall * 0.12f + (vrand() - 0.5f) * sh, &m, 1);
    if (state != ST_DEAD && !pd_on) draw_viewmodel(m.key);
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
}

/* =================================================================
   2D: screen effects and the HUD. Sizes follow the window height.
   ================================================================= */
static float U = 1;   /* HUD unit: 1 at 768 lines */
static float ts(float base) {   /* text scale, snapped to whole pixels when close */
    float s = base * U, r = floorf(s + 0.5f);
    if (fabsf(s - r) < 0.17f) s = r;
    return s < 1 ? 1 : s;
}
static float tw(const char *s, float sc) { return text_width(s, sc); }
/* crisp at whole scales, smoothed in between */
static void text_at(float x, float y, float sc, const char *s, float r, float g, float b, float a) {
    int whole = fabsf(sc - floorf(sc + 0.5f)) < 0.01f;
    x = floorf(x + 0.5f); y = floorf(y + 0.5f);
    glBindTexture(GL_TEXTURE_2D, T_font);
    if (!whole) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); }
    draw_text(x, y, sc, s, r, g, b, a);
    if (!whole) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); }
}
static void text_c(float cx, float y, float sc, const char *s, float r, float g, float b, float a) { text_at(cx - tw(s, sc) / 2, y, sc, s, r, g, b, a); }
/* dark ink on paper: no drop shadow */
static void ink(float x, float y, float sc, const char *s, float r, float g, float b, float a) {
    float cw = 6 * sc, ch = 9 * sc;
    x = floorf(x + 0.5f); y = floorf(y + 0.5f);
    glBindTexture(GL_TEXTURE_2D, T_font);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    for (; *s; s++, x += cw) {
        int c = (unsigned char)*s, col, row;
        float u0, v0, u1, v1;
        if (c < 32 || c > 126) c = '?';
        c -= 32; col = c % 19; row = c / 19;
        u0 = col * 24 / 512.0f; u1 = (col * 24 + 24) / 512.0f;
        v0 = 1 - row * 36 / 256.0f; v1 = 1 - (row * 36 + 36) / 256.0f;
        glTexCoord2f(u0, v0); glVertex2f(x, y); glTexCoord2f(u1, v0); glVertex2f(x + cw, y);
        glTexCoord2f(u1, v1); glVertex2f(x + cw, y + ch); glTexCoord2f(u0, v1); glVertex2f(x, y + ch);
    }
    glEnd();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

#define MAXL 28
static char wl[MAXL][132];
/* break s into lines no longer than maxc characters; returns the number of lines */
static int wrap(const char *s, int maxc) {
    int n = 0;
    if (maxc < 10) maxc = 10;
    if (maxc > 131) maxc = 131;
    while (*s && n < MAXL) {
        int len = 0, brk = -1;
        while (s[len] && s[len] != '\n' && len < maxc) { if (s[len] == ' ') brk = len; len++; }
        if (s[len] && s[len] != '\n' && s[len] != ' ' && brk > 0) len = brk;
        memcpy(wl[n], s, len); wl[n][len] = 0; n++;
        s += len;
        if (*s == '\n') s++; else while (*s == ' ') s++;
    }
    return n;
}

static void solid(void) { glBindTexture(GL_TEXTURE_2D, tex_white); }
static void rect(float x, float y, float w, float h, float r, float g, float b, float a) { draw_rect(x, y, w, h, r, g, b, a); }
/* vertical gradient */
static void grad(float x, float y, float w, float h, float r0, float g0, float b0, float a0, float r1, float g1, float b1, float a1) {
    solid();
    glBegin(GL_QUADS);
    glColor4f(r0, g0, b0, a0); glVertex2f(x, y); glVertex2f(x + w, y);
    glColor4f(r1, g1, b1, a1); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
/* rectangle with cut corners */
static void chamfer(float x, float y, float w, float h, float c, float r, float g, float b, float a) {
    solid();
    glColor4f(r, g, b, a);
    glBegin(GL_POLYGON);
    glVertex2f(x + c, y); glVertex2f(x + w - c, y); glVertex2f(x + w, y + c); glVertex2f(x + w, y + h - c);
    glVertex2f(x + w - c, y + h); glVertex2f(x + c, y + h); glVertex2f(x, y + h - c); glVertex2f(x, y + c);
    glEnd();
}
static void chamfer_line(float x, float y, float w, float h, float c, float r, float g, float b, float a) {
    solid();
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x + c, y + 0.5f); glVertex2f(x + w - c, y + 0.5f); glVertex2f(x + w - 0.5f, y + c); glVertex2f(x + w - 0.5f, y + h - c);
    glVertex2f(x + w - c, y + h - 0.5f); glVertex2f(x + c, y + h - 0.5f); glVertex2f(x + 0.5f, y + h - c); glVertex2f(x + 0.5f, y + c);
    glEnd();
}
/* the standard HUD panel: smoked glass, a hairline and an accent bar */
static void panel(float x, float y, float w, float h, float a, float ar, float ag, float ab) {
    chamfer(x, y, w, h, 5 * U, 0.030f, 0.040f, 0.050f, 0.74f * a);
    chamfer_line(x, y, w, h, 5 * U, 0.55f, 0.65f, 0.72f, 0.22f * a);
    if (ar + ag + ab > 0) rect(x, y + 5 * U, 3 * U < 2 ? 2 : floorf(3 * U), h - 10 * U, ar, ag, ab, a);
}
static void disc2(float cx, float cy, float rad, float r, float g, float b, float a) {
    int i;
    solid(); glColor4f(r, g, b, a);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (i = 0; i <= 16; i++) glVertex2f(cx + cosf(i * PI / 8) * rad, cy + sinf(i * PI / 8) * rad);
    glEnd();
}
static void tri2(float ax, float ay, float bx, float by, float cx, float cy, float r, float g, float b, float a) {
    solid(); glColor4f(r, g, b, a);
    glBegin(GL_TRIANGLES); glVertex2f(ax, ay); glVertex2f(bx, by); glVertex2f(cx, cy); glEnd();
}
/* a key on a keyboard; returns its width */
static float keycap(float x, float y, const char *k, float sc) {
    float h = 9 * sc + 8 * U, w = tw(k, sc) + 10 * U;
    if (w < h) w = h;
    chamfer(x, y, w, h, 3 * U, 0.55f, 0.58f, 0.62f, 0.95f);
    chamfer(x + 1.5f * U, y + 1.5f * U, w - 3 * U, h - 4.5f * U, 2 * U, 0.86f, 0.88f, 0.90f, 0.98f);
    ink(x + (w - tw(k, sc)) / 2 + sc * 0.5f, y + (h - 9 * sc) / 2 - U * 0.5f, sc, k, 0.06f, 0.07f, 0.09f, 1);
    return w;
}

/* ---------------- screen effects ---------------- */
/* darkness gathering at the edges: only the border is filled, the middle costs nothing */
static void vignette(float r, float g, float b, float a, float inner) {
    float W = (float)g_win_w, H = (float)g_win_h, mid = (inner + 0.74f) / 2;
    int ring, i;
    if (a <= 0.005f) return;
    solid();
    for (ring = 0; ring < 2; ring++) {
        float r0 = ring ? mid : inner, r1 = ring ? 0.74f : mid, a0 = ring ? a * 0.45f : 0, a1 = ring ? a : a * 0.45f;
        glBegin(GL_TRIANGLE_STRIP);
        for (i = 0; i <= 32; i++) {
            float th = i * 2 * PI / 32, c = cosf(th), s = sinf(th);
            glColor4f(r, g, b, a0); glVertex2f(W / 2 + c * W * r0, H / 2 + s * H * r0);
            glColor4f(r, g, b, a1); glVertex2f(W / 2 + c * W * r1, H / 2 + s * H * r1);
        }
        glEnd();
    }
}
static void film_grain(float strength) {
    float W = (float)g_win_w, H = (float)g_win_h, px = g_win_h >= 1000 ? 2.0f : 1.0f, tu, tv, u, v;
    if (!grain_on) return;
    tu = W / (128 * px); tv = H / (128 * px); u = floorf(vrand() * 128) / 128; v = floorf(vrand() * 128) / 128;
    glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.004f);
    glBindTexture(GL_TEXTURE_2D, T_grain);
    glColor4f(1, 1, 1, strength);
    glBegin(GL_TRIANGLE_STRIP);   /* a ring: the middle of the screen stays clean and costs nothing */
    {
        int i;
        for (i = 0; i <= 32; i++) {
            float th = i * 2 * PI / 32, c = cosf(th), s = sinf(th), x, y;
            x = W / 2 + c * W * 0.27f; y = H / 2 + s * H * 0.27f;
            glTexCoord2f(u + tu * x / W, v + tv * y / H); glVertex2f(x, y);
            x = W / 2 + c * W * 0.74f; y = H / 2 + s * H * 0.74f;
            glTexCoord2f(u + tu * x / W, v + tv * y / H); glVertex2f(x, y);
        }
    }
    glEnd();
    glDisable(GL_ALPHA_TEST);
}
/* two lids with a soft rim, corners meeting first; l = 1 is shut */
static void eyelids(float l) {
    float W = (float)g_win_w, H = (float)g_win_h, soft = H * 0.09f * (1 - l) + 2;
    int lidn, i;
    if (l <= 0.01f) return;
    if (l >= 0.995f) { rect(0, 0, W, H, 0, 0, 0, 1); return; }
    solid();
    for (lidn = 0; lidn < 2; lidn++) {
        float ye[25];
        for (i = 0; i <= 24; i++) {
            float t = i / 12.0f - 1, y = H * 0.57f * l - H * 0.17f * (1 - t * t) * (1 - l);
            ye[i] = y > 0 ? y : 0;
        }
        glColor4f(0, 0, 0, 1);
        glBegin(GL_TRIANGLE_STRIP);
        for (i = 0; i <= 24; i++) { float x = W * i / 24; glVertex2f(x, lidn ? H : 0); glVertex2f(x, lidn ? H - ye[i] : ye[i]); }
        glEnd();
        glBegin(GL_TRIANGLE_STRIP);
        for (i = 0; i <= 24; i++) {
            float x = W * i / 24;
            glColor4f(0, 0, 0, 1); glVertex2f(x, lidn ? H - ye[i] : ye[i]);
            glColor4f(0, 0, 0, 0); glVertex2f(x, lidn ? H - ye[i] - soft : ye[i] + soft);
        }
        glEnd();
    }
}
static void pocket_overlay(void) {
    float W = (float)g_win_w, H = (float)g_win_h, t = game_time;
    int k, i;
    float in = clampf((1.7f - P.pd_timer) * 1.6f, 0, 1);
    rect(0, 0, W, H, 0.10f, 0.055f, 0.01f, 0.28f * in);
    solid();
    for (k = 0; k < 5; k++) {   /* a tunnel of rot closing in */
        float ph = fmodf(t * 0.45f + k * 0.2f, 1.0f), rad = 0.08f + (1 - ph) * 0.62f, a = sinf(ph * PI) * 0.45f * in;
        glBegin(GL_TRIANGLE_STRIP);
        for (i = 0; i <= 40; i++) {
            float th = i * 2 * PI / 40, wob = 1 + 0.08f * sinf(th * 5 + t * 3 + k) + 0.05f * sinf(th * 9 - t * 2);
            float c = cosf(th), s = sinf(th);
            glColor4f(0.05f, 0.025f, 0, 0); glVertex2f(W / 2 + c * W * rad * wob * 0.8f, H / 2 + s * H * rad * wob * 0.8f);
            glColor4f(0.03f, 0.012f, 0, a); glVertex2f(W / 2 + c * W * rad * wob, H / 2 + s * H * rad * wob);
        }
        glEnd();
    }
    for (k = 0; k < 9; k++) {
        float a = t * (0.3f + k * 0.07f) + k * 2.4f, d = 0.3f + 0.14f * sinf(t * 0.9f + k), sz = H * (0.07f + 0.03f * (k % 3));
        float x = W / 2 + cosf(a) * W * d, y = H / 2 + sinf(a) * H * d;
        glBindTexture(GL_TEXTURE_2D, T_rot);
        glColor4f(0.3f, 0.3f, 0.3f, 0.75f * in);
        glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex2f(x - sz, y - sz); glTexCoord2f(1, 0); glVertex2f(x + sz, y - sz);
        glTexCoord2f(1, 1); glVertex2f(x + sz, y + sz); glTexCoord2f(0, 1); glVertex2f(x - sz, y + sz); glEnd();
    }
    vignette(0.02f, 0.006f, 0, 0.90f * in, 0.20f);
}
static void screen_effects(void) {
    int dark = breached && !(g_flags & F_POWER);
    /* one blended pass over the edges only (fill rate is what integrated graphics lacks); the flashlight beam is
       the same pass drawn tighter and darker */
    {
        float edge = dark ? 0.72f : 0.55f;
        if (state != ST_TITLE && P.flashlight && blackout <= 0) vignette(0, 0, 0.006f, 1 - (1 - edge) * (dark ? 0.38f : 0.70f), 0.28f);
        else if (!g_lowdetail) vignette(0, 0, 0.012f, edge, 0.42f);   /* mood only */
    }
    if (dark || state == ST_TITLE) film_grain(0.045f);   /* grain belongs to the dark; lit rooms stay clean and cheap */
    if (state == ST_TITLE) return;
    if (state == ST_PLAY && P.blink < 0.2f) vignette(0, 0, 0, (0.2f - P.blink) * 2.2f, 0.24f);   /* dry eyes */
    if (P.hp < 40 && state == ST_PLAY) {
        float low = clampf((40 - P.hp) / 40, 0, 1), beat = fmodf(fx_time, 1.1f);
        float th = beat < 0.16f ? sinf(beat / 0.16f * PI) : beat > 0.22f && beat < 0.38f ? 0.7f * sinf((beat - 0.22f) / 0.16f * PI) : 0;
        vignette(0.35f, 0.0f, 0.0f, 0.35f + 0.35f * low + 0.25f * th, 0.30f - 0.08f * th);
    }
    if (P.hurt > 0) {
        rect(0, 0, (float)g_win_w, (float)g_win_h, 0.5f, 0, 0, clampf(P.hurt, 0, 1) * 0.09f);
        vignette(0.50f, 0.0f, 0.0f, clampf(P.hurt, 0, 1) * 0.82f, 0.28f);
    }
    if (pd_on) vignette(0.03f, 0.012f, 0, 0.8f, 0.30f);
    if (P.pd_timer > 0) pocket_overlay();
    eyelids(lid);
}

/* ---------------- HUD pieces ---------------- */
static void eye_icon(float cx, float cy, float s, float open, float r, float g, float b) {
    int i;
    solid(); glColor4f(r, g, b, 1);
    glLineWidth(U > 1.2f ? 2.0f : 1.0f);
    glBegin(GL_LINE_LOOP);
    for (i = 0; i <= 8; i++) glVertex2f(cx - s + i * s / 4, cy - sinf(i * PI / 8) * s * 0.55f * open);
    for (i = 7; i > 0; i--) glVertex2f(cx - s + i * s / 4, cy + sinf(i * PI / 8) * s * 0.55f * open);
    glEnd();
    glLineWidth(1);
    if (open > 0.4f) disc2(cx, cy, s * 0.27f, r, g, b, 1);
}
static void meter(float x, float y, float w, float h, float v, float r, float g, float b) {
    int i, n = 20;
    float step = w / n;
    v = clampf(v, 0, 1);
    for (i = 0; i < n; i++) {
        float f = clampf(v * n - i, 0, 1), sx = floorf(x + i * step), sw = floorf(step) - 2;
        if (sw < 1) sw = 1;
        rect(sx, y, sw, h, 0.25f, 0.28f, 0.31f, 0.55f);
        if (f > 0) rect(sx, y, ceilf(sw * f), h, r, g, b, 0.95f);
    }
}
static void card_icon(float x, float y, float w, int level) {
    static const float col[6][3] = {{0.35f,0.38f,0.42f},{0.78f,0.80f,0.82f},{0.90f,0.74f,0.20f},{0.92f,0.48f,0.12f},{0.80f,0.18f,0.16f},{0.16f,0.16f,0.20f}};
    float h = w * 0.64f;
    const float *c = col[level < 0 || level > 5 ? 0 : level];
    char b[4];
    if (!level) { chamfer_line(x, y, w, h, 3 * U, 0.6f, 0.65f, 0.7f, 0.6f); return; }
    chamfer(x, y, w, h, 3 * U, c[0], c[1], c[2], 1);
    chamfer_line(x, y, w, h, 3 * U, 1, 1, 1, 0.45f);
    rect(x, y + h * 0.14f, w, h * 0.17f, 0.06f, 0.06f, 0.07f, 1);
    rect(x + w * 0.1f, y + h * 0.46f, w * 0.22f, h * 0.3f, 0.95f, 0.82f, 0.45f, 1);
    rect(x + w * 0.1f, y + h * 0.59f, w * 0.22f, 1, 0.45f, 0.35f, 0.15f, 1);
    sprintf(b, "L%d", level);
    ink(x + w - tw(b, ts(1.2f)) - 3 * U, y + h - 9 * ts(1.2f) - 2 * U, ts(1.2f), b, level == 5 || level == 4 ? 1.0f : 0.08f, level == 5 || level == 4 ? 0.95f : 0.08f, level == 5 ? 0.85f : level == 4 ? 0.9f : 0.1f, 1);
}
/* a right-hand status line with a lamp */
static float status_row(float y, const char *s, float r, float g, float b, float lamp_r, float lamp_g, float lamp_b) {
    float sc = ts(1.25f), w = tw(s, sc) + 30 * U, h = 9 * sc + 8 * U, x = g_win_w - 14 * U - w;
    panel(x, y, w, h, 0.85f, 0, 0, 0);
    disc2(x + 11 * U, y + h / 2, 4 * U, lamp_r, lamp_g, lamp_b, 1);
    text_at(x + 21 * U, y + (h - 9 * sc) / 2, sc, s, r, g, b, 1);
    return y + h + 3 * U;
}

static void hud_objective(void) {
    const char *ob = objective();   /* also sets hint, the arrow and the map target */
    float W = (float)g_win_w, sc = ts(1.45f), hs = ts(1.2f), lh = 11 * sc, hlh = 11 * hs, cap = ts(1.15f);
    float x = 14 * U, y = 14 * U, pad = 10 * U, maxw = W * 0.5f - 46 * U, w, h;
    static char keep[8][132];
    int n, nh = 0, i;
    float longest = tw("OBJECTIVE", cap);
    if (maxw > 470 * U) maxw = 470 * U;
    if (maxw < 228) maxw = 228;
    n = wrap(ob, (int)((maxw - 2 * pad) / (6 * sc)));
    if (n > 4) n = 4;
    for (i = 0; i < n; i++) { strcpy(keep[i], wl[i]); if (tw(wl[i], sc) > longest) longest = tw(wl[i], sc); }
    if (hint) {
        nh = wrap(hint, (int)((maxw - 2 * pad) / (6 * hs)));
        if (nh > 4) nh = 4;
        for (i = 0; i < nh; i++) if (tw(wl[i], hs) > longest) longest = tw(wl[i], hs);
    }
    w = longest + 2 * pad + 4 * U;
    h = pad + 9 * cap + 6 * U + n * lh + (nh ? nh * hlh + 5 * U : 0) + pad - 4 * U;
    panel(x, y, w, h, 1, 0.95f, 0.72f, 0.30f);
    y += pad - 2 * U;
    text_at(x + pad + 3 * U, y, cap, "OBJECTIVE", 0.95f, 0.72f, 0.30f, 1);
    y += 9 * cap + 6 * U;
    for (i = 0; i < n; i++, y += lh) text_at(x + pad + 3 * U, y, sc, keep[i], 0.95f, 0.96f, 0.97f, 1);
    if (nh) y += 5 * U;
    for (i = 0; i < nh; i++, y += hlh) text_at(x + pad + 3 * U, y, hs, wl[i], 0.62f, 0.72f, 0.80f, 1);
    if (arrow_on) {   /* a chevron that points the way */
        V3 d = vsub(arrow_at, P.pos);
        float a = atan2f(d.x, -d.z) - P.yaw, cx = W / 2, cy = 40 * U, s = 15 * U;
        char b[16];
        disc2(cx, cy, s * 1.35f, 0.03f, 0.04f, 0.05f, 0.7f);
        glPushMatrix(); glTranslatef(cx, cy, 0); glRotatef(a * DEG, 0, 0, 1);
        tri2(0, -s, s * 0.75f, s * 0.7f, 0, s * 0.3f, 1.0f, 0.82f, 0.40f, 1);
        tri2(0, -s, 0, s * 0.3f, -s * 0.75f, s * 0.7f, 0.85f, 0.66f, 0.28f, 1);
        glPopMatrix();
        sprintf(b, "%.0f m", vlen(v3(d.x, 0, d.z)));
        text_c(cx, cy + s * 1.35f + 4 * U, ts(1.2f), b, 1.0f, 0.86f, 0.52f, 1);
    }
}

static void hud_status(void) {
    float W = (float)g_win_w, y = 14 * U, sc = ts(1.55f);
    char buf[64];
    if (P.room >= 0) {
        const char *nm = map_room_def(P.room)->name;
        float w = tw(nm, sc) + 20 * U, h = 9 * sc + 12 * U;
        panel(W - 14 * U - w, y, w, h, 1, 0, 0, 0);
        rect(W - 14 * U - w + 6 * U, y + h - 3 * U, w - 12 * U, 1, 0.95f, 0.72f, 0.30f, 0.8f);
        text_at(W - 14 * U - w + 10 * U, y + 5 * U, sc, nm, 1.0f, 0.86f, 0.55f, 1);
        y += h + 4 * U;
    }
    {   /* keycard */
        float cw = 40 * U, h = cw * 0.64f + 10 * U, s2 = ts(1.25f), w;
        if (P.card) sprintf(buf, "LEVEL %d", P.card); else strcpy(buf, "NO KEYCARD");
        w = cw + tw(buf, s2) + 24 * U;
        panel(W - 14 * U - w, y, w, h, 0.85f, 0, 0, 0);
        card_icon(W - 14 * U - w + 6 * U, y + 5 * U, cw, P.card);
        text_at(W - 14 * U - w + cw + 14 * U, y + (h - 9 * s2) / 2, s2, buf, P.card ? 0.95f : 0.55f, P.card ? 0.93f : 0.60f, P.card ? 0.88f : 0.65f, 1);
        y += h + 3 * U;
    }
    if (P.snav) y = status_row(y, P.snav > 1 ? "S-NAV ULT  [M]" : "S-NAV  [M]", 0.75f, 0.95f, 0.78f, 0.35f, 0.95f, 0.45f);
    if (breached) {
        int lifted = (g_flags & F_UNLOCKED) != 0, pw = (g_flags & F_POWER) != 0;
        float blink = 0.55f + 0.45f * alarm_pulse();
        y = status_row(y, lifted ? "LOCKDOWN LIFTED" : "HCZ LOCKDOWN", 0.85f, 0.88f, 0.9f, lifted ? 0.35f : blink, lifted ? 0.95f : 0.12f, lifted ? 0.45f : 0.1f);
        y = status_row(y, pw ? "MAIN POWER" : "EMERGENCY POWER", 0.85f, 0.88f, 0.9f, pw ? 0.35f : 1.0f, pw ? 0.95f : 0.6f, pw ? 0.45f : 0.1f);
    }
}

static void hud_meters(void) {
    float H = (float)g_win_h, sc = ts(1.15f), rowh = 22 * U, lw = 7 * 6 * sc + 7 * U, bw = 150 * U, x = 14 * U;
    float w = 34 * U + lw + bw + 14 * U, h = 3 * rowh + 12 * U, y = H - 14 * U - h, cy, bx = x + 32 * U + lw, bh = 9 * U;
    int low_hp = P.hp < 35, low_blink = P.blink < 0.2f;
    float fl = 0.6f + 0.4f * sinf(fx_time * 10);
    panel(x, y, w, h, 1, 0, 0, 0);
    cy = y + 6 * U + rowh / 2;
    eye_icon(x + 17 * U, cy, 9 * U, P.blink_closed > 0 ? 0.12f : clampf(0.3f + P.blink, 0.3f, 1), 0.85f, 0.9f, 0.95f);
    text_at(x + 32 * U, cy - 4.5f * sc, sc, "BLINK", 0.75f, 0.8f, 0.85f, 1);
    meter(bx, cy - bh / 2, bw, bh, P.blink, low_blink ? 1.0f : 0.82f, low_blink ? 0.75f * fl : 0.88f, low_blink ? 0.2f : 0.95f);
    cy += rowh;
    tri2(x + 10 * U, cy - 7 * U, x + 18 * U, cy, x + 10 * U, cy + 7 * U, 0.45f, 0.85f, 0.55f, 1);
    tri2(x + 18 * U, cy - 7 * U, x + 26 * U, cy, x + 18 * U, cy + 7 * U, 0.45f, 0.85f, 0.55f, P.stamina > 0.3f ? 1.0f : 0.3f);
    text_at(x + 32 * U, cy - 4.5f * sc, sc, P.winded ? "WINDED" : "STAMINA", P.winded ? 1.0f : 0.75f, P.winded ? 0.6f : 0.8f, P.winded ? 0.35f : 0.85f, 1);
    meter(bx, cy - bh / 2, bw, bh, P.stamina, P.winded ? 0.95f : 0.40f, P.winded ? 0.5f : 0.80f, P.winded ? 0.25f : 0.52f);
    cy += rowh;
    rect(x + 14 * U, cy - 8 * U, 6 * U, 16 * U, 0.95f, low_hp ? 0.2f * fl : 0.28f, 0.22f, 1);
    rect(x + 9 * U, cy - 3 * U, 16 * U, 6 * U, 0.95f, low_hp ? 0.2f * fl : 0.28f, 0.22f, 1);
    text_at(x + 32 * U, cy - 4.5f * sc, sc, "HEALTH", low_hp ? 1.0f : 0.75f, low_hp ? 0.5f : 0.8f, low_hp ? 0.45f : 0.85f, 1);
    meter(bx, cy - bh / 2, bw, bh, P.hp / 100, 0.90f, low_hp ? 0.18f * fl : 0.27f, 0.22f);
    if (P.medkits || P.pills) {
        char buf[80];
        float s2 = ts(1.25f), bh2, kw, yy, ww;
        buf[0] = 0;
        if (P.medkits) sprintf(buf + strlen(buf), "First aid x%d  ", P.medkits);
        if (P.pills) sprintf(buf + strlen(buf), "SCP-500 x%d  ", P.pills);
        buf[strlen(buf) - 2] = 0;
        bh2 = 9 * ts(1.15f) + 8 * U;
        kw = tw("H", ts(1.15f)) + 10 * U; if (kw < bh2) kw = bh2;
        ww = tw(buf, s2) + kw + 24 * U;
        yy = y - bh2 - 12 * U;
        panel(x, yy, ww, bh2 + 8 * U, 1, 0, 0, 0);
        keycap(x + 6 * U, yy + 4 * U, "H", ts(1.15f));
        text_at(x + kw + 14 * U, yy + 4 * U + (bh2 - 9 * s2) / 2, s2, buf, 0.92f, 0.94f, 0.95f, 1);
    }
}

static void hud_weapon(void) {
    float W = (float)g_win_w, H = (float)g_win_h, y = H - 14 * U;
    char a[16], b[32];
    if (P.has_gun) {
        float big = ts(3.4f), sm = ts(1.3f), w, h = 9 * big + 9 * sm + 20 * U;
        int low = P.ammo <= 10;
        sprintf(a, "%d", P.ammo);
        sprintf(b, "/ %d", P.mags * 50);
        w = tw("00", big) + tw("/ 000", ts(1.6f)) + 34 * U;
        panel(W - 14 * U - w, y - h, w, h, 1, 0, 0, 0);
        text_at(W - 14 * U - w + 10 * U, y - h + 8 * U, sm, P.reload > 0 ? "RELOADING" : "FN P90", P.reload > 0 ? 1.0f : 0.7f, P.reload > 0 ? 0.8f : 0.76f, P.reload > 0 ? 0.35f : 0.82f, 1);
        if (P.reload > 0) rect(W - 14 * U - w + 10 * U, y - 6 * U, (w - 20 * U) * (1 - clampf(P.reload / 2.2f, 0, 1)), 3 * U, 1.0f, 0.8f, 0.35f, 1);
        text_at(W - 14 * U - w + 10 * U, y - 9 * big - 9 * U, big, a, 1.0f, low ? 0.35f : 0.92f, low ? 0.25f : 0.78f, 1);
        text_at(W - 14 * U - w + 16 * U + tw("00", big), y - 9 * ts(1.6f) - 9 * U, ts(1.6f), b, 0.65f, 0.7f, 0.75f, 1);
        y -= h + 6 * U;
    }
    if (P.flashlight) {
        float sc = ts(1.15f), h = 9 * sc + 16 * U, kw, w;
        kw = tw("F", sc) + 10 * U; if (kw < 9 * sc + 8 * U) kw = 9 * sc + 8 * U;
        w = kw + tw("FLASHLIGHT", sc) + 24 * U;
        panel(W - 14 * U - w, y - h, w, h, 1, 0, 0, 0);
        keycap(W - 14 * U - w + 6 * U, y - h + 4 * U, "F", sc);
        text_at(W - 14 * U - w + kw + 14 * U, y - h + 8 * U, sc, "FLASHLIGHT", 1.0f, 0.93f, 0.7f, 1);
    }
}

/* "[E] do something" drawn as a key cap and a label */
static void hud_prompt(const char *pr) {
    float W = (float)g_win_w, H = (float)g_win_h, sc = ts(1.5f), y = H / 2 + 34 * U, ks = ts(1.4f);
    const char *s = pr;
    int key = !strncmp(pr, "[E] ", 4);
    float kw = 0, w, h = 9 * ks + 8 * U + 10 * U, x;
    if (key) { s = pr + 4; kw = 9 * ks + 8 * U; }
    w = tw(s, sc) + 20 * U + (key ? kw + 8 * U : 0);
    x = W / 2 - w / 2;
    panel(x, y, w, h, 0.92f, 0, 0, 0);
    if (key) keycap(x + 7 * U, y + 5 * U, "E", ks);
    text_at(x + 10 * U + (key ? kw + 6 * U : 0), y + (h - 9 * sc) / 2, sc, s, key ? 0.96f : 0.75f, key ? 0.97f : 0.78f, key ? 0.98f : 0.8f, 1);
}

/* subtitle (lower centre) with the speaker picked out, and the message toast above it */
static void hud_lines(void) {
    float W = (float)g_win_w, H = (float)g_win_h, sc = ts(1.45f), lh = 11 * sc, bottom = H - 118 * U;
    float maxw = W * 0.66f;
    int n, i;
    if (maxw > 700 * U) maxw = 700 * U;
    if (maxw < 300) maxw = 300;
    if (sub_timer > 0) {
        float a = clampf(sub_timer, 0, 1), longest = 0, h, y;
        const char *colon = strchr(sub, ':');
        int spk = colon && colon - sub < 26 ? (int)(colon - sub) + 1 : 0;
        float sr = 0.65f, sg = 0.85f, sb = 1.0f;
        if (!strncmp(sub, "SCP-", 4)) sr = 1.0f, sg = 0.42f, sb = 0.35f;
        else if (!strncmp(sub, "PA", 2) || !strncmp(sub, "INTERCOM", 8)) sr = 1.0f, sg = 0.78f, sb = 0.38f;
        else if (!strncmp(sub, "D-", 2)) sr = 1.0f, sg = 0.6f, sb = 0.3f;
        n = wrap(sub, (int)((maxw - 24 * U) / (6 * sc)));
        for (i = 0; i < n; i++) if (tw(wl[i], sc) > longest) longest = tw(wl[i], sc);
        h = n * lh + 12 * U; y = bottom - h;
        chamfer(W / 2 - longest / 2 - 12 * U, y, longest + 24 * U, h, 5 * U, 0.01f, 0.012f, 0.018f, 0.72f * a);
        for (i = 0; i < n; i++) {
            float x = W / 2 - tw(wl[i], sc) / 2, ty = y + 7 * U + i * lh;
            int bracket = sub[0] == '[';
            if (i == 0 && spk && spk <= (int)strlen(wl[0])) {
                char who[40];
                memcpy(who, wl[0], spk); who[spk] = 0;
                text_at(x, ty, sc, who, sr, sg, sb, a);
                text_at(x + tw(who, sc), ty, sc, wl[0] + spk, 0.94f, 0.95f, 0.98f, a);
            } else text_at(x, ty, sc, wl[i], bracket ? 0.68f : 0.94f, bracket ? 0.72f : 0.95f, bracket ? 0.8f : 0.98f, a);
        }
        bottom = y - 7 * U;
    }
    if (msg_timer > 0) {
        float a = clampf(msg_timer * 1.5f, 0, 1), slide = clampf((4.0f - msg_timer) * 6, 0, 1), longest = 0, h, y, w, x;
        float msc = ts(1.35f), mlh = 11 * msc;
        n = wrap(msg, (int)((maxw - 30 * U) / (6 * msc)));
        for (i = 0; i < n; i++) if (tw(wl[i], msc) > longest) longest = tw(wl[i], msc);
        h = n * mlh + 12 * U; w = longest + 30 * U;
        y = bottom - h + (1 - slide) * 10 * U; x = W / 2 - w / 2;
        panel(x, y, w, h, a * (0.3f + 0.7f * slide), 0.95f, 0.72f, 0.30f);
        for (i = 0; i < n; i++) text_at(W / 2 - tw(wl[i], msc) / 2 + 2 * U, y + 7 * U + i * mlh, msc, wl[i], 1.0f, 0.94f, 0.80f, a);
    }
}

static void hud_intake_menu(void) {
    float W = (float)g_win_w, H = (float)g_win_h, sc = ts(1.45f), row = 9 * sc + 16 * U;
    float w = 24 * U + tw("2  First aid kit (000)  ", sc) + 60 * U, h = 46 * U + 4 * row + 30 * U, x = W / 2 - w / 2, y = H / 2 - h / 2;
    char buf[4][64];
    int have[4], i;
    have[0] = P.card > 0; have[1] = P.medkits > 0; have[2] = P.mags > 0; have[3] = P.snav > 0;
    if (P.card) sprintf(buf[0], "Keycard (Level %d)", P.card); else strcpy(buf[0], "Keycard (none)");
    sprintf(buf[1], "First aid kit (%d)", P.medkits);
    sprintf(buf[2], "P90 magazine (%d)", P.mags);
    strcpy(buf[3], P.snav ? "S-NAV" : "S-NAV (none)");
    panel(x, y, w, h, 1.2f, 0.95f, 0.72f, 0.30f);
    text_at(x + 16 * U, y + 12 * U, ts(1.55f), "SCP-914 INTAKE", 1.0f, 0.86f, 0.55f, 1);
    text_at(x + 16 * U, y + 12 * U + 11 * ts(1.55f), ts(1.15f), "Put in one item:", 0.65f, 0.72f, 0.78f, 1);
    y += 46 * U + 6 * U;
    for (i = 0; i < 4; i++, y += row) {
        char k[2] = {(char)('1' + i), 0};
        float kw = keycap(x + 16 * U, y + (row - 9 * sc - 8 * U) / 2, k, sc);
        if (!have[i]) rect(x + 16 * U, y + (row - 9 * sc - 8 * U) / 2, kw, 9 * sc + 8 * U, 0.04f, 0.05f, 0.06f, 0.65f);
        text_at(x + 26 * U + kw, y + (row - 9 * sc) / 2, sc, buf[i], have[i] ? 0.95f : 0.45f, have[i] ? 0.96f : 0.48f, have[i] ? 0.98f : 0.52f, 1);
    }
    text_at(x + 16 * U, y + 8 * U, ts(1.15f), "[E] cancel", 0.6f, 0.66f, 0.72f, 1);
}

/* a document laid out as a sheet of paper */
static void draw_document(void) {
    float W = (float)g_win_w, H = (float)g_win_h, sc = ts(1.45f), pw, ph, x, y, m, lh, tsc;
    static char body[1024];
    const char *d = docs[showdoc], *nl = strchr(d, '\n');
    char title[96];
    int n, i, tries, len = nl ? (int)(nl - d) : (int)strlen(d);
    if (len > 95) len = 95;
    memcpy(title, d, len); title[len] = 0;
    strncpy(body, nl ? nl + 1 : "", sizeof body - 1); body[sizeof body - 1] = 0;
    for (tries = 0;; tries++) {
        pw = 372 * sc; if (pw > W - 30) pw = W - 30;
        m = 6 * sc * 3.2f; lh = 12 * sc; tsc = sc * 1.25f;
        n = wrap(body, (int)((pw - 2 * m) / (6 * sc)));
        ph = 9 * sc * 9 + n * lh;
        if (ph <= H - 30 || sc <= 1.0f || tries > 10) break;
        sc -= 0.1f;
    }
    x = floorf(W / 2 - pw / 2); y = floorf(H / 2 - ph / 2); if (y < 8) y = 8;
    rect(0, 0, W, H, 0, 0, 0, 0.55f);
    rect(x + 9 * U, y + 11 * U, pw, ph, 0, 0, 0, 0.5f);
    glBindTexture(GL_TEXTURE_2D, T_paper);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x, y); glTexCoord2f(pw / 256, 0); glVertex2f(x + pw, y);
    glTexCoord2f(pw / 256, ph / 256); glVertex2f(x + pw, y + ph); glTexCoord2f(0, ph / 256); glVertex2f(x, y + ph);
    glEnd();
    chamfer_line(x, y, pw, ph, 0, 0.35f, 0.32f, 0.25f, 0.8f);
    disc2(x + m * 0.4f, y + ph * 0.3f, 4 * sc, 0.12f, 0.11f, 0.1f, 0.85f);   /* punch holes */
    disc2(x + m * 0.4f, y + ph * 0.7f, 4 * sc, 0.12f, 0.11f, 0.1f, 0.85f);
    ink(x + m, y + 10 * sc, sc * 0.85f, "SITE-09  //  FOUNDATION FILE", 0.35f, 0.33f, 0.3f, 1);
    rect(x + m, y + 21 * sc, pw - 2 * m, 1, 0.3f, 0.28f, 0.25f, 0.9f);
    if (tw(title, tsc) > pw - 2 * m) tsc = (pw - 2 * m) / tw(title, 1);
    ink(x + m, y + 28 * sc, tsc, title, 0.06f, 0.05f, 0.06f, 1);
    ink(x + m + 1, y + 28 * sc, tsc, title, 0.06f, 0.05f, 0.06f, 0.8f);
    rect(x + m, y + 28 * sc + 12 * tsc, pw - 2 * m, 2, 0.12f, 0.1f, 0.1f, 0.9f);
    for (i = 0; i < n; i++) ink(x + m, y + 50 * sc + i * lh, sc, wl[i], 0.09f, 0.08f, 0.09f, 1);
    {   /* stamp */
        float ssc = sc * 1.1f, sw = tw("CLASSIFIED", ssc) + 12 * sc, sh = 9 * ssc + 10 * sc;
        glPushMatrix(); glTranslatef(x + pw - m - sw / 2, y + ph - 26 * sc, 0); glRotatef(-9, 0, 0, 1);
        glLineWidth(2);
        chamfer_line(-sw / 2, -sh / 2, sw, sh, 3, 0.62f, 0.08f, 0.06f, 0.75f);
        glLineWidth(1);
        ink(-sw / 2 + 6 * sc, -sh / 2 + 5 * sc, ssc, "CLASSIFIED", 0.62f, 0.08f, 0.06f, 0.75f);
        glPopMatrix();
    }
    ink(x + m, y + ph - 20 * sc, sc * 0.9f, "[ENTER] close", 0.3f, 0.28f, 0.26f, 1);
}

/* ---------------- the site map ---------------- */
/* with an S-NAV: a handheld unit. without one: what you have scribbled down yourself */
static void draw_map(void) {
    float W = (float)g_win_w, H = (float)g_win_h, cs, ox, oy, mw, mh, sx, sy, sw, sh, pad, head, foot, sc = ts(1.2f);
    float bez = 20 * U, top = 40 * U, bot = 46 * U, dx, dy, dw, dh;
    int i, full = P.snav > 0;
    char buf[96];
    pad = 10 * U; head = 9 * ts(1.35f) + 10 * U; foot = 9 * sc + 10 * U;
    mh = H * 0.96f - top - bot - head - foot - 2 * pad;
    mw = W * 0.95f - 2 * bez - 2 * pad;
    cs = mw / map_grid_w;
    if (mh / map_grid_h < cs) cs = mh / map_grid_h;
    mw = map_grid_w * cs; mh = map_grid_h * cs;
    sw = mw + 2 * pad;
    if (sw < 58 * 6 * sc) sw = 58 * 6 * sc;
    if (sw > W * 0.95f - 2 * bez) sw = W * 0.95f - 2 * bez;
    sh = mh + head + foot + 2 * pad;
    dw = sw + 2 * bez; dh = sh + top + bot;
    dx = floorf(W / 2 - dw / 2); dy = floorf(H / 2 - dh / 2);
    sx = dx + bez; sy = dy + top;
    ox = floorf(sx + sw / 2 - mw / 2); oy = sy + head + pad;
    rect(0, 0, W, H, 0, 0, 0, 0.62f);
    if (full) {
        chamfer(dx + 30 * U, dy - 26 * U, 16 * U, 34 * U, 5 * U, 0.07f, 0.08f, 0.08f, 1);   /* antenna stub */
        chamfer(dx + 8 * U, dy + 10 * U, dw, dh, 18 * U, 0, 0, 0, 0.5f);
        chamfer(dx, dy, dw, dh, 18 * U, 0.23f, 0.25f, 0.23f, 1);
        chamfer(dx + 4 * U, dy + 4 * U, dw - 8 * U, dh - 8 * U, 15 * U, 0.165f, 0.18f, 0.17f, 1);
        chamfer_line(dx, dy, dw, dh, 18 * U, 0.55f, 0.6f, 0.55f, 0.8f);
        chamfer(sx - 6 * U, sy - 6 * U, sw + 12 * U, sh + 12 * U, 8 * U, 0.04f, 0.045f, 0.045f, 1);
        grad(sx, sy, sw, sh, 0.035f, 0.115f, 0.085f, 1, 0.012f, 0.055f, 0.045f, 1);
        text_at(dx + bez, dy + (top - 9 * ts(1.5f)) / 2, ts(1.5f), "S-NAV", 0.86f, 0.9f, 0.84f, 1);
        if (P.snav > 1) text_at(dx + bez + tw("S-NAV ", ts(1.5f)), dy + (top - 9 * ts(1.5f)) / 2, ts(1.5f), "ULTIMATE", 1.0f, 0.75f, 0.3f, 1);
        disc2(dx + dw - bez - 6 * U, dy + top / 2 - 2 * U, 5 * U, 0.2f, 0.45f + 0.5f * (sinf(fx_time * 4) > 0), 0.25f, 1);
        for (i = 0; i < 4; i++) {   /* screws */
            float cx = i & 1 ? dx + dw - 10 * U : dx + 10 * U, cy = i & 2 ? dy + dh - 10 * U : dy + 10 * U;
            disc2(cx, cy, 4 * U, 0.45f, 0.48f, 0.45f, 1); rect(cx - 3 * U, cy - 0.5f, 6 * U, 1, 0.12f, 0.13f, 0.12f, 1);
        }
        {
            float ky = sy + sh + 6 * U + (bot - 6 * U - (9 * sc + 8 * U)) / 2, kw = keycap(dx + bez, ky, "M", sc);
            text_at(dx + bez + kw + 8 * U, ky + 4 * U, sc, "CLOSE", 0.8f, 0.85f, 0.78f, 1);
            for (i = 0; i < 3; i++) chamfer(dx + dw - bez - (3 - i) * 30 * U, ky + 3 * U, 22 * U, 12 * U, 4 * U, 0.34f, 0.37f, 0.34f, 1);
        }
        /* faint survey grid */
        for (i = 0; i <= map_grid_w; i += 4) rect(floorf(ox + i * cs), sy + head, 1, sh - head - foot, 0.3f, 1.0f, 0.6f, 0.07f);
        for (i = 0; i <= map_grid_h; i += 4) rect(sx, floorf(oy + i * cs), sw, 1, 0.3f, 1.0f, 0.6f, 0.07f);
    } else {
        rect(dx + 9 * U, dy + 11 * U, dw, dh, 0, 0, 0, 0.45f);
        glBindTexture(GL_TEXTURE_2D, T_paper);
        glColor4f(0.93f, 0.9f, 0.82f, 1);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(dx, dy); glTexCoord2f(dw / 256, 0); glVertex2f(dx + dw, dy);
        glTexCoord2f(dw / 256, dh / 256); glVertex2f(dx + dw, dy + dh); glTexCoord2f(0, dh / 256); glVertex2f(dx, dy + dh);
        glEnd();
        ink(dx + bez, dy + (top - 9 * ts(1.4f)) / 2, ts(1.4f), "WHERE YOU HAVE BEEN", 0.1f, 0.1f, 0.2f, 1);
        ink(dx + bez, dy + dh - bot / 2 - 4.5f * sc, sc, "No S-NAV.   [M] close", 0.3f, 0.28f, 0.25f, 1);
        for (i = 0; i <= (int)(sh / (22 * U)); i++) rect(sx, floorf(sy + i * 22 * U), sw, 1, 0.3f, 0.4f, 0.7f, 0.14f);
    }
    for (i = 0; i < nrooms; i++) {
        const MapRoom *m = map_room_def(i);
        float x = ox + m->x * cs, y = oy + m->y * cs, w = m->w * cs, h = m->h * cs, k;
        int z = zone_of(i);
        float r, g, b;
        if (!full && !rooms[i].visited && i != P.room) continue;
        if (full) {
            k = rooms[i].visited || i == P.room ? 0.62f : 0.30f;
            if (z == 0) r = 0.45f, g = 0.95f, b = 1.0f; else if (z == 1) r = 1.0f, g = 0.66f, b = 0.34f; else r = 0.42f, g = 1.0f, b = 0.52f;
            if (rooms[i].corridor) rect(x, y, w, h, r * k * 0.62f, g * k * 0.62f, b * k * 0.62f, 1);
            else {
                rect(x + 1, y + 1, w - 2, h - 2, r * k * 0.45f, g * k * 0.45f, b * k * 0.45f, 0.95f);
                rect(x + 1, y + 1, w - 2, 1, r * k, g * k, b * k, 1); rect(x + 1, y + h - 2, w - 2, 1, r * k, g * k, b * k, 1);
                rect(x + 1, y + 1, 1, h - 2, r * k, g * k, b * k, 1); rect(x + w - 2, y + 1, 1, h - 2, r * k, g * k, b * k, 1);
            }
        } else {
            if (z == 0) r = 0.45f, g = 0.62f, b = 0.72f; else if (z == 1) r = 0.76f, g = 0.55f, b = 0.45f; else r = 0.52f, g = 0.66f, b = 0.45f;
            if (rooms[i].corridor) rect(x, y, w, h, r, g, b, 0.75f);
            else {
                rect(x + 1, y + 1, w - 2, h - 2, r, g, b, 0.45f);
                rect(x + 1, y + 1, w - 2, 1, 0.15f, 0.14f, 0.2f, 1); rect(x + 1, y + h - 2, w - 2, 1, 0.15f, 0.14f, 0.2f, 1);
                rect(x + 1, y + 1, 1, h - 2, 0.15f, 0.14f, 0.2f, 1); rect(x + w - 2, y + 1, 1, h - 2, 0.15f, 0.14f, 0.2f, 1);
            }
        }
        if (full && i == target_room) {
            float p = 0.5f + 0.5f * sinf(fx_time * 5), o = 3 + 3 * p;
            rect(x + 1, y + 1, w - 2, h - 2, 1.0f, 0.85f, 0.3f, 0.3f + 0.35f * p);
            chamfer_line(x - o, y - o, w + 2 * o, h + 2 * o, 3, 1.0f, 0.88f, 0.4f, 1);
        }
        if (i == map_exit_rooms[0] || i == map_exit_rooms[1]) rect(x + 2, y + 2, w - 4, h - 4, 1.0f, 1.0f, 1.0f, full ? 0.22f : 0.0f);
    }
    for (i = 0; i < ndoors; i++) {
        float x = ox + doors[i].pos.x / CELL * cs, y = oy + doors[i].pos.z / CELL * cs, d = floorf(cs * 0.22f);
        int ok;
        Door *D = &doors[i];
        if (D->type == E_HALL || D->type == E_WINDOW) continue;
        if (!full && !rooms[D->a].visited && !rooms[D->b].visited) continue;
        ok = door_usable(i, D->a, P.card, 1);
        if (d < 2) d = 2;
        if (full) rect(x - d, y - d, d * 2, d * 2, ok ? 0.75f : 1.0f, ok ? 1.0f : 0.25f, ok ? 0.8f : 0.2f, 1);
        else rect(x - d, y - d, d * 2, d * 2, ok ? 0.2f : 0.7f, ok ? 0.3f : 0.08f, ok ? 0.25f : 0.06f, 1);
    }
    /* names last, so doors don't cross them out */
    for (i = 0; i < nrooms; i++) {
        const MapRoom *m = map_room_def(i);
        float x = ox + m->x * cs, y = oy + m->y * cs, w = m->w * cs, h = m->h * cs, s = ts(0.9f);
        const char *nm = m->name;
        if (i == map_exit_rooms[0] || i == map_exit_rooms[1]) {
            if (full || rooms[i].visited) {
                if (full) text_c(x + w / 2, y + h / 2 - 4.5f * s, s, "EXIT", 0.9f, 1.0f, 0.95f, 1);
                else ink(x + w / 2 - tw("EXIT", s) / 2, y + h / 2 - 4.5f * s, s, "EXIT", 0.5f, 0.05f, 0.05f, 1);
            }
            continue;
        }
        if (rooms[i].corridor || !(full || rooms[i].visited) || tw(nm, s) > w - 4 || 9 * s > h - 3) continue;
        if (full) text_c(x + w / 2, y + 3, s, nm, 0.88f, 0.96f, 0.9f, rooms[i].visited ? 0.95f : 0.6f);
        else ink(x + w / 2 - tw(nm, s) / 2, y + 3, s, nm, 0.08f, 0.07f, 0.15f, 1);
    }
    if (P.snav > 1) {   /* the Ultimate tracks anything big that moves */
        for (i = 0; i < nnpc; i++) {
            Npc *n = &npc[i];
            float x, y, ph;
            if (!n->alive || n->kind > N_939 || n->contained || n->pos.x < 0) continue;
            x = ox + n->pos.x / CELL * cs; y = oy + n->pos.z / CELL * cs; ph = fmodf(fx_time * 1.4f + i * 0.3f, 1);
            disc2(x, y, 4 * U + 8 * U * ph, 1.0f, 0.2f, 0.1f, 0.35f * (1 - ph));
            disc2(x, y, 3.5f * U, 1.0f, 0.22f, 0.15f, 1);
        }
    }
    if (P.room >= 0) {   /* you, and which way you face */
        float x = ox + P.pos.x / CELL * cs, y = oy + P.pos.z / CELL * cs, a = 8 * U + 2;
        disc2(x, y, a * 1.15f, full ? 0.0f : 1.0f, full ? 0.0f : 1.0f, full ? 0.0f : 1.0f, 0.5f);
        glPushMatrix(); glTranslatef(x, y, 0); glRotatef(P.yaw * DEG, 0, 0, 1);
        tri2(0, -a, a * 0.7f, a * 0.7f, 0, a * 0.3f, full ? 1.0f : 0.75f, full ? 0.95f : 0.08f, full ? 0.45f : 0.05f, 1);
        tri2(0, -a, 0, a * 0.3f, -a * 0.7f, a * 0.7f, full ? 1.0f : 0.75f, full ? 0.95f : 0.08f, full ? 0.45f : 0.05f, 1);
        glPopMatrix();
    }
    if (full) {
        static const char *zn[] = {"ENTRANCE ZONE", "HEAVY CONTAINMENT", "LIGHT CONTAINMENT"};
        float hs = ts(1.35f);
        int z = zone_of(P.room);
        rect(sx, sy + head - 2, sw, 1, 0.4f, 1.0f, 0.65f, 0.5f);
        rect(sx, sy + sh - foot, sw, 1, 0.4f, 1.0f, 0.65f, 0.5f);
        text_at(sx + pad, sy + (head - 9 * hs) / 2, hs, "SITE 09", 0.6f, 1.0f, 0.7f, 1);
        if (z >= 0) text_at(sx + sw - pad - tw(zn[z], hs), sy + (head - 9 * hs) / 2, hs, zn[z], 0.6f, 1.0f, 0.7f, 1);
        if (P.room >= 0) text_at(sx + pad, sy + sh - foot + 5 * U, sc, map_room_def(P.room)->name, 0.95f, 0.95f, 0.7f, 1);
        sprintf(buf, "Rooms crossed: %d", rooms_crossed);
        text_at(sx + sw - pad - tw(buf, sc), sy + sh - foot + 5 * U, sc, buf, 0.6f, 0.9f, 0.7f, 1);
        /* scanlines over the whole screen */
        solid(); glColor4f(0, 0, 0, 0.18f);
        glBegin(GL_LINES);
        for (i = 0; i < (int)sh; i += 3) { glVertex2f(sx, sy + i + 0.5f); glVertex2f(sx + sw, sy + i + 0.5f); }
        glEnd();
    } else {
        sprintf(buf, "Rooms crossed: %d", rooms_crossed);
        ink(dx + dw - bez - tw(buf, sc), dy + dh - bot / 2 - 4.5f * sc, sc, buf, 0.3f, 0.28f, 0.25f, 1);
    }
}

/* an eye that opens as a guard becomes sure of you */
static void hud_noticed(void) {
    float best = 0, W = (float)g_win_w, H = (float)g_win_h; int k, hot = 0;
    if (!breached || pd_on) return;
    for (k = 0; k < nnpc; k++) {
        if (!npc[k].alive || (npc[k].kind != N_GUARD && npc[k].kind != N_MTF) || npc[k].script || dist2d(npc[k].pos, P.pos) > 40) continue;
        if (npc[k].aware > best) best = npc[k].aware;
        if (npc[k].state == H_ENGAGE) hot = 1;
    }
    if (best < 0.08f) return;
    eye_icon(W / 2, H * 0.5f - 74 * U, 13 * U, 0.12f + 0.88f * best, 1.0f, hot ? 0.25f : 0.9f - 0.45f * best, hot ? 0.2f : 0.75f - 0.6f * best);
}

static void draw_hud(void) {
    int what = 0, idx;
    const char *pr;
    float W = (float)g_win_w, H = (float)g_win_h;
    U = clampf(H / 768.0f, 0.62f, 2.2f);
    begin_2d();
    screen_effects();
    if (state != ST_PLAY) { end_2d(); return; }
    if (show_map) {
        objective();
        draw_map();
        end_2d();
        return;
    }
    if (lid < 0.5f && P.pd_timer <= 0) {
        disc2(W / 2, H / 2, 2.6f * U + 0.6f, 0, 0, 0, 0.45f);
        disc2(W / 2, H / 2, 1.5f * U + 0.5f, 1, 1, 1, 0.8f);
    }
    hud_objective();
    hud_status();
    hud_meters();
    hud_weapon();
    hud_noticed();
    pr = interact_prompt(&what, &idx);
    if (pr && !P.menu && showdoc < 0) hud_prompt(pr);
    hud_lines();
    if (saved_t > 0) {
        float a = clampf(saved_t, 0, 1), ssc = ts(1.2f), w = tw("SAVED", ssc) + 30 * U;
        panel(W / 2 - w / 2, 84 * U, w, 9 * ssc + 10 * U, a, 0, 0, 0);
        disc2(W / 2 - w / 2 + 11 * U, 84 * U + (9 * ssc + 10 * U) / 2, 4 * U, 0.35f, 0.95f, 0.45f, a);
        text_at(W / 2 - w / 2 + 21 * U, 84 * U + 5 * U, ssc, "SAVED", 0.85f, 0.95f, 0.88f, a);
    }
    if (P.menu) hud_intake_menu();
    if (showdoc >= 0) draw_document();
    end_2d();
}

/* ---------------- full screens ---------------- */
/* a row of [key] label pairs, centred on cx */
static void key_row(float cx, float y, const char *const *kv, int n, float sc) {
    float w = 0, x, ks = sc;
    int i;
    for (i = 0; i < n; i++) {
        float kw = tw(kv[i*2], ks) + 10 * U, mn = 9 * ks + 8 * U;
        w += (kw < mn ? mn : kw) + 8 * U + tw(kv[i*2+1], sc) + (i < n - 1 ? 24 * U : 0);
    }
    x = cx - w / 2;
    for (i = 0; i < n; i++) {
        x += keycap(x, y, kv[i*2], ks) + 8 * U;
        text_at(x, y + 4 * U, sc, kv[i*2+1], 0.85f, 0.88f, 0.92f, 1);
        x += tw(kv[i*2+1], sc) + 24 * U;
    }
}

static void draw_pause(void) {
    float W = (float)g_win_w, H = (float)g_win_h, sc = ts(1.45f), row = 9 * sc + 17 * U, big = ts(4.2f);
    float w = tw("Mouse sensitivity   0.00000", sc) + 150 * U, h = 9 * big + 8 * row + 56 * U, x = W / 2 - w / 2, y = H / 2 - h / 2;
    static const char *keys[] = {"ESC", "Q", "T", "- +", "[ ]", "N", "G", "ALT+ENTER"};
    char lab[8][64];
    int i;
    float kx, maxk = tw("ALT+ENTER", sc) + 10 * U;
    strcpy(lab[0], "Resume");
    strcpy(lab[1], "Quit to desktop");
    strcpy(lab[2], "Quit to title");
    sprintf(lab[3], "Mouse sensitivity   %.4f", mouse_sens);
    sprintf(lab[4], "Brightness   %d%%", (int)(bright_adj * 100 + 0.5f));
    sprintf(lab[5], "Music   %d%%", (int)(mus_level * 100 + 0.5f));
    sprintf(lab[6], "Film grain   %s", grain_on ? "on" : "off");
    strcpy(lab[7], "Fullscreen");
    begin_2d();
    rect(0, 0, W, H, 0.0f, 0.005f, 0.01f, 0.62f);
    panel(x, y, w, h, 1.15f, 0.95f, 0.72f, 0.30f);
    text_c(W / 2, y + 18 * U, big, "PAUSED", 1.0f, 0.86f, 0.55f, 1);
    y += 9 * big + 34 * U;
    rect(x + 20 * U, y - 8 * U, w - 40 * U, 1, 0.95f, 0.72f, 0.30f, 0.5f);
    kx = x + 24 * U;
    for (i = 0; i < 8; i++, y += row) {
        keycap(kx, y + 2 * U, keys[i], sc);
        text_at(kx + maxk + 14 * U, y + 6 * U, sc, lab[i], 0.9f, 0.92f, 0.95f, 1);
    }
    end_2d();
}

static int have_save; static SaveHead save_info;   /* looked up when a menu needs it */
static void draw_death(void) {
    float W = (float)g_win_w, H = (float)g_win_h, a = clampf(death_t / 1.1f, 0, 1), a2 = clampf((death_t - 0.45f) / 0.8f, 0, 1);
    float big = ts(7.5f), sc = ts(1.55f), y;
    char buf[64];
    int n, i;
    begin_2d();
    rect(0, 0, W, H, 0.07f, 0.0f, 0.0f, 0.70f * clampf((death_t - 0.5f) / 1.1f, 0, 1));
    vignette(0.0f, 0.0f, 0.0f, 0.9f * a, 0.16f);
    y = H * 0.22f;
    text_c(W / 2, y, big, "YOU DIED", 0.93f, 0.17f, 0.13f, a);
    y += 9 * big + 16 * U;
    rect(W / 2 - 180 * U * a, y, 360 * U * a, 2, 0.75f, 0.12f, 0.1f, a);
    y += 24 * U;
    n = wrap(death_cause, (int)((W * 0.7f < 640 * U ? W * 0.7f : 640 * U) / (6 * sc)));
    for (i = 0; i < n; i++, y += 12 * sc) text_c(W / 2, y, sc, wl[i], 0.93f, 0.9f, 0.88f, a2);
    y += 18 * U;
    sprintf(buf, "Time survived  %d:%02d", (int)game_time / 60, (int)game_time % 60);
    text_c(W / 2, y, ts(1.35f), buf, 0.65f, 0.62f, 0.62f, a2);
    if (a2 > 0.5f) {
        const char *const kv[] = {"R", have_save ? "Load last save" : breached ? "Retry from the breach" : "Restart", "ESC", "Title"};
        key_row(W / 2, H * 0.76f, kv, 2, ts(1.45f));
    }
    end_2d();
}

static void draw_win(void) {
    float W = (float)g_win_w, H = (float)g_win_h, big = ts(6.5f), sc = ts(1.5f), y, a = clampf(death_t / 1.0f, 0, 1), w, h, x;
    char v[7][48], l[64];
    static const char *lab[] = {"Time", "Classification", "Anomalies met", "Documents read", "Rooms crossed", "Shots fired", "Saves loaded"};
    int nd = 0, k, met = 0, rows = P.has_gun ? 7 : 6, n;
    const char *tale;
    for (k = 0; k < NDOCS; k++) if (P.docs & (1 << k)) nd++;
    sprintf(v[0], "%d:%02d", (int)game_time / 60, (int)game_time % 60);
    for (k = 0; k < 13; k++) if (k != N_0492 && k != 6 && k != 7 && (P.met & (1 << k))) met++;
    strcpy(v[1], diff_name[difficulty]);
    sprintf(v[2], "%d / %d", met, 10);
    sprintf(v[3], "%d / %d", nd, NDOCS);
    sprintf(v[4], "%d", rooms_crossed);
    if (P.has_gun) { sprintf(v[5], "%d", P.shots); sprintf(v[6], "%d", P.loads); }
    else sprintf(v[5], "%d", P.loads);
    /* what became of you depends on the gate and on what you left behind */
    if (P.room == map_exit_rooms[0])
        tale = !s106_done ? "The surface is floodlit and loud. Nine-Tailed Fox have the yard, but nobody is looking at you: the concrete by the gatehouse is turning black, and an old man is climbing out of it. You walk into the trees and do not look back."
             : "The surface is quiet. With SCP-106 back in its pit there are guards to spare, and two of them are waiting by the fence. They are too tired to shoot. By morning you have a new number, a new cell, and a commendation nobody will ever read.";
    else
        tale = s079_deal ? "The train starts by itself. The signals all turn green, one after the other, for forty kilometres. On the cab's little screen a face made of white squares watches you go. It is out as well."
             : "You ride the last supply train out, flat on the floor between two crates. Behind you the site's alarms fade, then stop, all at once. You never find out whether that was good news.";
    begin_2d();
    grad(0, 0, W, H, 0.02f, 0.09f, 0.09f, 0.88f * a, 0.005f, 0.02f, 0.02f, 0.93f * a);
    vignette(0, 0, 0, 0.8f * a, 0.25f);
    y = H * 0.09f;
    text_c(W / 2, y, big, "ESCAPED", 0.55f, 1.0f, 0.75f, a);
    y += 9 * big + 14 * U;
    sprintf(l, "You got out through %s.", map_room_def(P.room)->name);
    text_c(W / 2, y, sc, l, 0.88f, 0.92f, 0.92f, a);
    y += 9 * sc + 16 * U;
    n = wrap(tale, (int)((W * 0.7f < 640 * U ? W * 0.7f : 640 * U) / (6 * ts(1.35f))));
    for (k = 0; k < n; k++, y += 12 * ts(1.35f)) text_c(W / 2, y, ts(1.35f), wl[k], 0.72f, 0.80f, 0.79f, clampf(death_t - 0.6f, 0, 1));
    y += 14 * U;
    w = 380 * U < 30 * 6 * sc ? 30 * 6 * sc : 380 * U; h = rows * 14 * sc + 20 * U; x = W / 2 - w / 2;
    panel(x, y, w, h, a, 0.45f, 0.95f, 0.65f);
    for (k = 0; k < rows; k++) {
        float yy = y + 12 * U + k * 14 * sc;
        text_at(x + 22 * U, yy, sc, lab[k == 5 && !P.has_gun ? 6 : k], 0.65f, 0.75f, 0.76f, a);
        text_at(x + w - 22 * U - tw(v[k], sc), yy, sc, v[k], 0.96f, 0.98f, 0.96f, a);
    }
    {
        static const char *const kv[] = {"R", "Play again", "ESC", "Title"};
        key_row(W / 2, H * 0.92f, kv, 2, ts(1.45f));
    }
    end_2d();
}

/* ---------------- title ---------------- */
#define TITLE_SHOT 15.0f
/* three slow looks around the site behind the menu */
static void title_background(void) {
    float t = fmodf(fx_time, TITLE_SHOT * 3), u = fmodf(fx_time, TITLE_SHOT) / TITLE_SHOT, yaw = 0, pitch = 0, flick;
    int shot = (int)(t / TITLE_SHOT), rr;
    V3 e, look, c;
    Mood m;
    float W = (float)g_win_w, H = (float)g_win_h, fade;
    rr = shot == 0 ? r_914 : shot == 1 ? r_173 : r_079;
    if (rr < 0) rr = map_start_room;
    c = room_center(rr);
    if (shot == 0) {
        e = v3(c.x - 3.6f + u * 2.6f, 1.75f, rooms[rr].z0 + 9.6f - u * 1.0f);
        look = v3(c.x - 4.3f + u * 1.0f, 1.45f, rooms[rr].z0 + 1.5f);
    } else if (shot == 1) {
        e = v3(c.x + 0.6f - u * 1.0f, 1.55f, c.z + 2.6f - u * 1.4f);
        look = v3(c.x - 1.3f, 1.25f, c.z - 2.6f);
    } else {
        e = v3(c.x - 2.1f + u * 1.0f, 1.65f, rooms[rr].z0 + 3.9f - u * 0.7f);
        look = v3(c.x - 1.0f, 1.2f, rooms[rr].z0 + 0.5f);
    }
    yaw = atan2f(look.x - e.x, -(look.z - e.z));
    pitch = atan2f(look.y - e.y, sqrtf((look.x - e.x) * (look.x - e.x) + (look.z - e.z) * (look.z - e.z)));
    flick = 1.0f;
    if (fmodf(fx_time, 6.3f) > 5.7f) flick = vrand() < 0.45f ? 0.3f : 1.0f;
    memset(&m, 0, sizeof m);
    m.fov = 66;
    m.amb[0] = 0.46f * flick; m.amb[1] = 0.49f * flick; m.amb[2] = 0.59f * flick;
    m.fog[0] = 0.006f; m.fog[1] = 0.009f; m.fog[2] = 0.016f; m.fog0 = 5; m.fog1 = 22;
    m.key[0] = 0.55f * flick; m.key[1] = 0.55f * flick; m.key[2] = 0.62f * flick;
    m.glow = flick; m.red = 1; m.pulse = alarm_pulse() * 0.7f;
    m.beacon = 1; m.beacon_at = v3(c.x, WALL_H - 0.16f, c.z);
    render_scene(e, yaw, pitch, &m, 0);
    if (shot == 1) {   /* it stands where they left it */
        V3 p = v3(c.x - 0.9f, 0, c.z - 2.2f);
        float face = atan2f(e.x - p.x, -(e.z - p.z));
        shadow_begin(); shadow(p.x, 0, p.z, 0.65f, 0.6f, face, 0.8f); shadow_end();
        glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
        key_light_on(m.key, 0);
        glPushMatrix(); glTranslatef(p.x, 0, p.z); glRotatef(-face * DEG, 0, 1, 0);
        if (m173) { glRotatef(180, 0, 1, 0); glColor3f(1, 1, 1); model_draw(m173, 0, 0, 1); } else draw_173();
        glPopMatrix();
        glDisable(GL_LIGHT2);
        glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    }
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
    fade = clampf((0.5f - (u < 0.5f ? u : 1 - u) * TITLE_SHOT) / 0.5f, 0, 1);   /* dip to black between looks */
    if (fade > 0) { begin_2d(); rect(0, 0, W, H, 0, 0, 0, fade); end_2d(); }
}

static void draw_title(void) {
    float W = (float)g_win_w, H = (float)g_win_h, x, y, big = ts(7.6f), sub = ts(2.2f), body = ts(1.3f), sc = ts(1.55f), w;
    float pulse = 0.5f + 0.5f * sinf(fx_time * 3);
    int n, i;
    static const char *story = "You are D-0917, a Class-D at Site-09. This morning you are on SCP-173 duty. Do as the guard says.";
    static const char *rules = "Keycards open doors up to their level. SCP-914 refines what you feed it. An S-NAV shows the site map.";
    U = clampf(H / 768.0f, 0.62f, 2.2f);
    title_background();
    begin_2d();
    screen_effects();
    x = floorf(W * 0.055f);
    {   /* darken the left so the words read */
        solid();
        glBegin(GL_QUADS);
        glColor4f(0, 0.004f, 0.01f, 0.88f); glVertex2f(0, 0); glColor4f(0, 0.004f, 0.01f, 0.55f); glVertex2f(W * 0.36f, 0);
        glVertex2f(W * 0.36f, H); glColor4f(0, 0.004f, 0.01f, 0.88f); glVertex2f(0, H);
        glColor4f(0, 0.004f, 0.01f, 0.55f); glVertex2f(W * 0.36f, 0); glColor4f(0, 0, 0, 0); glVertex2f(W * 0.66f, 0);
        glVertex2f(W * 0.66f, H); glColor4f(0, 0.004f, 0.01f, 0.55f); glVertex2f(W * 0.36f, H);
        glEnd();
    }
    y = floorf(H * 0.085f);
    text_at(x, y, big, "BLACKWATER", 0.95f, 0.93f, 0.88f, 1);
    y += 9 * big + 4 * U;
    w = tw("BLACKWATER", big);
    rect(x, y, w, 3 * U, 0.95f, 0.72f, 0.30f, 1);
    y += 14 * U;
    text_at(x, y, sub, "S I T E   0 9", 0.95f, 0.72f, 0.30f, 1);
    y += 9 * sub + 28 * U;
    w = 430 * U; if (w < 300) w = 300;
    n = wrap(story, (int)(w / (6 * body)));
    for (i = 0; i < n; i++, y += 11.5f * body) text_at(x, y, body, wl[i], 0.80f, 0.84f, 0.88f, 1);
    y += 6 * U;
    n = wrap(rules, (int)(w / (6 * body)));
    for (i = 0; i < n; i++, y += 11.5f * body) text_at(x, y, body, wl[i], 0.60f, 0.66f, 0.72f, 1);
    y += 5 * U;
    text_at(x, y, body, "Never look at SCP-096's face.", 0.92f, 0.45f, 0.38f, 1);
    y += 11.5f * body;
    text_at(x, y, body, "Never stop watching SCP-173.", 0.92f, 0.45f, 0.38f, 1);
    y += 11.5f * body + 20 * U;
    {   /* menu */
        const char *k[5], *l[5];
        char cont[80], diff[80];
        float kw = tw("ENTER", sc) + 10 * U, rh = 9 * sc + 13 * U;
        int m = 0;
        static const char *dn[] = {"SAFE - they hurt less, and come less often", "EUCLID - as intended", "KETER - faster, crueller, no quicksaves"};
        if (have_save) {
            static const char *zn[] = {"Entrance Zone", "Heavy Containment", "Light Containment"};
            sprintf(cont, "Continue   %d:%02d, %s", (int)save_info.time / 60, (int)save_info.time % 60, save_info.zone >= 0 && save_info.zone < 3 ? zn[save_info.zone] : "Site 09");
            k[m] = "C"; l[m++] = cont;
        }
        k[m] = "ENTER"; l[m++] = have_save ? "New game" : "Begin";
        k[m] = "B"; l[m++] = "Skip the opening (start at the breach)";
        sprintf(diff, "Class: %s", dn[difficulty]);
        k[m] = "D"; l[m++] = diff;
        k[m] = "ESC"; l[m++] = "Quit";
        for (i = 0; i < m; i++, y += rh) {
            if (!i) {
                rect(x - 8 * U, y - 4 * U, kw + 22 * U + tw(l[have_save ? 2 : 1], sc), 9 * sc + 16 * U, 0.95f, 0.72f, 0.30f, 0.10f + 0.10f * pulse);
                rect(x - 8 * U, y - 4 * U, 3 * U, 9 * sc + 16 * U, 0.95f, 0.72f, 0.30f, 1);
            }
            keycap(x + 2 * U, y, k[i], sc);
            text_at(x + kw + 14 * U, y + 4 * U, sc, l[i], !i ? 1.0f : 0.82f, !i ? 0.95f : 0.85f, !i ? 0.82f : 0.88f, 1);
        }
    }
    {   /* controls, above the credits */
        static const char *c[] = {"WASD move   SHIFT run   CTRL crouch   SPACE blink", "E use   F flashlight   M map   H heal", "LMB fire   R reload   F5 save   ESC pause   ALT+ENTER full screen"};
        static const char *credit = "SCP Foundation material CC BY-SA 3.0. Models and sounds from SCP - Containment Breach (CC BY-SA 3.0). See CREDITS.txt";
        float cs = ts(1.15f), fs = ts(1.0f), fy;
        n = wrap(credit, (int)((W - 2 * x) / (6 * fs)));
        fy = H - 10 * U - n * 11 * fs;
        for (i = 0; i < n; i++) text_at(x, fy + i * 11 * fs, fs, wl[i], 0.45f, 0.50f, 0.56f, 1);
        fy -= 3 * 12 * cs + 12 * U;
        if (fy > y + 4 * U) for (i = 0; i < 3; i++) text_at(x, fy + i * 12 * cs, cs, c[i], 0.66f, 0.72f, 0.78f, 1);
    }
    if (screen_fade > 0) rect(0, 0, W, H, 0, 0, 0, clampf(screen_fade, 0, 1));
    end_2d();
}

static void draw_overlay_screens(void) {
    U = clampf(g_win_h / 768.0f, 0.62f, 2.2f);
    if (state == ST_PAUSE) draw_pause();
    else if (state == ST_DEAD) draw_death();
    else if (state == ST_WIN) draw_win();
    if (screen_fade > 0) { begin_2d(); rect(0, 0, (float)g_win_w, (float)g_win_h, 0, 0, 0, clampf(screen_fade, 0, 1)); end_2d(); }
}

static void save_tga(const char *name) {
    int w = g_win_w, h = g_win_h, i;
    unsigned char *px = (unsigned char *)malloc(w * h * 3), hdr[18];
    FILE *f;
    char path[300];
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px);
    for (i = 0; i < w * h; i++) { unsigned char t = px[i*3]; px[i*3] = px[i*3+2]; px[i*3+2] = t; }
    memset(hdr, 0, 18); hdr[2] = 2; hdr[12] = w & 255; hdr[13] = w >> 8; hdr[14] = h & 255; hdr[15] = h >> 8; hdr[16] = 24;
    sprintf(path, "%s", name);
    f = fopen(path, "wb");
    if (f) { fwrite(hdr, 1, 18, f); fwrite(px, 1, w * h * 3, f); fclose(f); }
    free(px);
}

/* ---------------- test automation (screenshots under wine) ----------------
   "room:Lab_02_-_SCP-914 yaw:90 card:3 frames:40 shot:a.tga ;..."  */
static int test_follow;
static void test_follow_step(void) {
    static V3 trail[64]; static int nt;
    Npc *g = find_script(SC_ESCORT);
    if (!g) return;
    trail[nt++ % 64] = g->pos;
    if (nt > 45) { V3 p = trail[(nt - 45) % 64]; if (dist2d(p, g->pos) > 1.5f) { P.pos = p; P.yaw = atan2f(g->pos.x - p.x, -(g->pos.z - p.z)); } }
}
/* presentation states that are awkward to reach by playing */
static void test_view(const char *tok) {
    if (!strncmp(tok, "size:", 5)) {
        int w = 1024, h = 768;
        RECT r;
        HWND wnd = WindowFromDC(wglGetCurrentDC());
        sscanf(tok + 5, "%d,%d", &w, &h);
        r.left = r.top = 0; r.right = w; r.bottom = h;
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        SetWindowPos(wnd, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
    }
    else if (!strncmp(tok, "pause", 5)) state = ST_PAUSE;
    else if (!strncmp(tok, "die", 3)) kill_player("SCP-173 snapped your neck while you weren't looking.");
    else if (!strncmp(tok, "win", 3)) { state = ST_WIN; death_t = 0; }
    else if (!strncmp(tok, "hp:", 3)) P.hp = (float)atof(tok + 3);
    else if (!strncmp(tok, "hurt", 4)) P.hurt = 1;
    else if (!strncmp(tok, "lid:", 4)) lid = (float)atof(tok + 4);
    else if (!strncmp(tok, "pd:", 3)) P.pd_timer = (float)atof(tok + 3);
    else if (!strncmp(tok, "fx:", 3)) fx_time = (float)atof(tok + 3);   /* picks the title camera shot */
    else if (!strncmp(tok, "doc:", 4)) { showdoc = atoi(tok + 4) % NDOCS; showdoc_timer = 999; }
    else if (!strncmp(tok, "nodoc", 5)) showdoc = -1;
    else if (!strncmp(tok, "menu", 4) && r_914 >= 0) { P.room = r_914; P.pos = p914(-4.3f, 3.6f); P.yaw = 0; P.pitch = -0.1f; P.menu = 1; }   /* the menu closes if you walk away */
    else if (!strncmp(tok, "talk", 4)) {
        say("PA: Good morning, Site-09. Dr. Halvorsen to Lab 02. The SCP-914 test series resumes at ten o'clock; Level 3 personnel only beyond Checkpoint A.", 60);
        message("You put a Level 2 keycard in the intake booth. Set the dial, then wind the key.");
    }
    else if (!strncmp(tok, "run914:", 7)) { s914_run = (float)atof(tok + 7); s914_kind = I_MEDKIT; }
    else if (!strncmp(tok, "tesla:", 6)) tesla_t = (float)atof(tok + 6);
    else if (!strncmp(tok, "items", 5)) {   /* one of everything, laid out in front of you */
        static const int kinds[] = {I_CARD, I_SNAV, I_P90, I_AMMO, I_MEDKIT, I_DOC, I_PILL};
        V3 f = v3(sinf(P.yaw), 0, -cosf(P.yaw)), r = v3(cosf(P.yaw), 0, sinf(P.yaw));
        int k;
        for (k = 0; k < 7; k++) add_item(kinds[k], P.room, vadd(vadd(P.pos, vmul(f, 2.0f + (k & 1) * 0.5f)), vadd(vmul(r, (k - 3) * 0.45f), v3(0, 0.02f, 0))), kinds[k] == I_CARD ? 3 : 1);
    }
    else if (!strncmp(tok, "pocket", 6)) { pd_from = P.room; pd_enter(); }
    else if (!strncmp(tok, "pdat:", 5)) { int x = 12, z = 12; sscanf(tok + 5, "%d,%d", &x, &z); P.pos = pd_at((float)x, (float)z); }
    else if (!strncmp(tok, "diff:", 5)) difficulty = atoi(tok + 5) % 3;
    else if (!strncmp(tok, "savegame", 8)) { printf("save: %d (safe %d)\n", save_game(), safe_to_save()); fflush(stdout); }
    else if (!strncmp(tok, "loadgame", 8)) { printf("load: %d\n", load_game()); fflush(stdout); }
    else if (!strncmp(tok, "femur", 5)) femur_t = 3;
    else if (!strncmp(tok, "dark173", 7)) { s173_met = 1; ev_dark = 0; s173_cd = 0; n173->state = 8; }
    else if (!strncmp(tok, "106now", 6)) { s106_first = 0; s106_cd = 0; }
    else if (!strncmp(tok, "corpse", 6)) {
        V3 f = v3(sinf(P.yaw), 0, -cosf(P.yaw)), r = v3(cosf(P.yaw), 0, sinf(P.yaw));
        corpse(P.room, vadd(P.pos, vadd(vmul(f, 2.8f), vmul(r, -0.9f))), 0);
        corpse(P.room, vadd(P.pos, vadd(vmul(f, 3.2f), vmul(r, 1.1f))), 1);
    }
}
/* gameplay checks: results are printed, so run these with stdout captured */
static const char *test_room(int r) { return r >= 0 ? map_room_def(r)->name : "-"; }
/* a spot to stand on within reach of item k, or 0 if it can't be picked up from anywhere */
static int test_stand(int k, V3 *out) {
    int i, j;
    for (i = 0; i < 4; i++) for (j = 0; j < 24; j++) {
        static const float dist[4] = {1.1f, 0.85f, 1.35f, 0.6f};
        V3 q = v3(items[k].pos.x + sinf(j * PI / 12) * dist[i], 0, items[k].pos.z + cosf(j * PI / 12) * dist[i]), t = q;
        if (room_at(q) != items[k].room) continue;
        collide_move(&t, 0.3f, 1);
        if (dist2d(t, q) > 0.001f || !line_clear(q, items[k].pos)) continue;
        *out = q;
        return 1;
    }
    return 0;
}
static int test_items(int print) {
    int k, bad = 0;
    for (k = 0; k < nitems; k++) {
        V3 t = items[k].pos, q;
        int buried = 0, stand;
        if (items[k].taken) continue;
        if (items[k].pos.y < 0.1f) { collide_move(&t, 0.15f, 1); buried = dist2d(t, items[k].pos) > 0.001f; }
        stand = test_stand(k, &q);
        if (buried || !stand) bad++;
        if (print || buried || !stand) printf("  item %d kind=%d val=%d %s at %.2f,%.2f,%.2f%s%s\n", k, items[k].kind, items[k].val, test_room(items[k].room),
            items[k].pos.x - room_center(items[k].room).x, items[k].pos.y, items[k].pos.z - room_center(items[k].room).z, buried ? " BURIED" : "", stand ? "" : " UNREACHABLE");
    }
    return bad;
}
static int test_command(const char *tok) {
    int i, j, k;
    if (!strncmp(tok, "seed:", 5)) srand(atoi(tok + 5));
    else if (!strncmp(tok, "items?", 6)) printf("items: %d bad\n", test_items(1));
    else if (!strncmp(tok, "fuzzitems:", 10)) {
        int bad = 0;
        for (i = 0; i < atoi(tok + 10); i++) { srand(i * 7919 + 1); new_game(); intro_skip(); bad += test_items(0); }
        printf("fuzzitems: %d runs, %d bad placements\n", i, bad);
    }
    else if (!strncmp(tok, "see:", 4)) {   /* see:n, or see:spare for the replacement card */
        V3 q, d;
        int what, idx = -1;
        k = atoi(tok + 4);
        if (tok[4] == 's') for (k = 0; k < nitems && !(items[k].spare && !items[k].taken); k++) ;
        if (k >= nitems) { printf("see: no such item\n"); return 1; }
        if (!test_stand(k, &q)) { printf("see %d: nowhere to stand\n", k); return 1; }
        P.pos = q; P.room = items[k].room; rooms[P.room].visited = 1; P.flashlight = 1; P.blink = 1; P.blink_closed = 0; lid = 0;
        d = vsub(items[k].pos, eye_pos());
        P.yaw = atan2f(d.x, -d.z); P.pitch = atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z));
        interact_prompt(&what, &idx);
        printf("see %d: %s %s\n", k, test_room(P.room), what == 1 && idx == k ? "can take it" : "CANNOT TAKE IT");
    }
    else if (!strncmp(tok, "place:", 6)) {   /* place:Room_name,kind,dx,y,dz */
        char nm[96]; int kind = 0; float dx = 0, y = 0, dz = 0;
        strcpy(nm, tok + 6); for (i = 0; nm[i] && nm[i] != ','; i++) if (nm[i] == '_') nm[i] = ' ';
        if (nm[i]) { nm[i] = 0; sscanf(tok + 6 + i + 1, "%d,%f,%f,%f", &kind, &dx, &y, &dz); item_in(kind, nm, dx, y, dz, kind == I_CARD ? 5 : 1); }
    }
    else if (!strncmp(tok, "cards", 5)) {
        int n = 0, sp = 0;
        for (i = 0; i < nitems; i++) if (items[i].kind == I_CARD && !items[i].taken) { n++; sp += items[i].spare; printf("  card L%d %s%s\n", items[i].val, test_room(items[i].room), items[i].spare ? " (spare)" : ""); }
        printf("cards: %d lying, %d spare, carrying L%d, in %s, state=%d, intro=%d, 914 holds %d\n", n, sp, P.card, test_room(P.room), state, intro, s914_kind);
    }
    else if (!strncmp(tok, "takecards", 9)) { for (i = 0; i < nitems; i++) if (items[i].kind == I_CARD) items[i].taken = 1; }
    else if (!strncmp(tok, "dial:", 5)) s914_setting = atoi(tok + 5);
    else if (!strncmp(tok, "wind", 4)) run_914();
    else if (!strncmp(tok, "hold:", 5)) g_keys[(unsigned char)tok[5]] = 1;
    else if (!strncmp(tok, "rel:", 4)) g_keys[(unsigned char)tok[4]] = 0;
    else if (!strncmp(tok, "prompt", 6)) { int what, idx = -1; const char *p = interact_prompt(&what, &idx); printf("prompt: %s (in %s)\n", p ? p : "-", test_room(P.room)); }
    else if (!strncmp(tok, "said", 4)) printf("msg: %s | sub: %s | objective: %s\n", msg_timer > 0 ? msg : "-", sub_timer > 0 ? sub : "-", objective());
    else if (!strncmp(tok, "atdoor:", 7)) {   /* atdoor:Room_name,n: inside the room, facing its n-th door */
        char nm[96]; int want = 0, r;
        strcpy(nm, tok + 7); for (i = 0; nm[i] && nm[i] != ','; i++) if (nm[i] == '_') nm[i] = ' ';
        if (nm[i]) { nm[i] = 0; want = atoi(tok + 7 + i + 1); }
        r = R(nm);
        if (r >= 0) for (i = 0; i < rooms[r].ndoors; i++) {
            int d = rooms[r].doors[i]; V3 q, to;
            if (doors[d].type == E_WINDOW || doors[d].type == E_HALL || want--) continue;
            q = door_side_point(d, r, 0.9f); to = vsub(doors[d].pos, q);
            P.room = r; P.pos = q; P.yaw = atan2f(to.x, -to.z); P.pitch = 0;
            break;
        }
    }
    else if (!strncmp(tok, "trapcheck", 9)) {
        /* every door shut, no power, lockdown on, no card: nobody may be shut in, or get further in */
        int trapped = 0, forward = 0, total = 0, flags = g_flags;
        g_flags = 0;
        for (i = 0; i < ndoors; i++) if (doors[i].type != E_HALL) { doors[i].open = doors[i].target = 0; doors[i].broken = 0; doors[i].script_lock = 0; }
        for (i = 0; i < nrooms; i++) for (j = 0; j < rooms[i].ndoors; j++) {
            int d = rooms[i].doors[j], from = doors[d].a == i ? doors[d].b : doors[d].a, q, out = 0;
            int chk = !strncmp(map_room_def(i)->name, "Checkpoint", 10);
            if (doors[d].type == E_WINDOW || doors[d].type == E_EXIT || (rooms[i].corridor && j)) continue;
            reach_flood(i, 0, from); total++;
            for (q = 0; q < nrooms; q++) if (reach_has(q)) {
                if (rooms[q].corridor) out = 1;
                if (zone_of(q) < zone_of(i) && !(chk && zone_of(from) < zone_of(i))) { forward++; printf("  forward: from %s reaches %s\n", test_room(i), test_room(q)); break; }
            }
            if (!out) { trapped++; printf("  trapped in %s (came from %s)\n", test_room(i), test_room(from)); }
        }
        g_flags = flags;
        printf("trapcheck: %d starts, %d trapped, %d get further without a card\n", total, trapped, forward);
    }
    else if (!strncmp(tok, "aitest", 6)) {   /* what do guards and soldiers notice, and who wins against what? */
        static const char *nm[] = {"behind it, standing still", "behind it, crouch-walking", "behind it, walking", "behind it, running", "in front, lit", "in front, dark, crouched", "in front, dark, flashlight"};
        static const float loud[] = {0, 1.5f, 6, 16, 0, 0, 0};
        int home = R("H205"), post = R("H207");
        const float s = 1.0f / 30;
        float t;
        for (k = 0; k < nnpc; k++) { npc[k].alive = 0; npc[k].pos = v3(-100, 0, -100); }
        for (k = 0; k < 7; k++) {
            Npc *n = spawn(N_GUARD, post, room_center(post));
            int first = -1, full = -1;
            if (k >= 5) g_flags &= ~F_POWER; else g_flags |= F_POWER;
            P.pos = room_center(home); P.room = home; P.crouched = k == 1 || k == 5; P.flashlight = k == 6; P.vel = v3(0, 0, 0); P.hp = 1e6f;
            n->yaw = k < 4 ? PI / 2 : -PI / 2; n->mark.x = n->yaw; n->think = 99; n->state = H_PATROL; shot_t = 99;
            for (i = 0; i < 240; i++) {
                P.noise = loud[k]; update_human(n, s);
                if (first < 0 && n->state) first = i;
                if (full < 0 && n->state == H_ENGAGE) full = i;
            }
            printf("aitest: 9 m %-28s reacts %5.1f s, engages %5.1f s, hits for %.0f\n", nm[k], first < 0 ? -1 : first * s, full < 0 ? -1 : full * s, 1e6f - P.hp);
            nnpc--;
        }
        g_flags |= F_POWER; P.pos = v3(-300, 0, -300); P.room = -1; P.noise = 0;
        for (k = 0; k < 4; k++) {   /* soldiers against SCP-049-2, SCP-939, SCP-173, SCP-049 */
            static const int foe[] = {N_0492, N_939, N_173, N_049};
            int base = nnpc; Npc *a, *b, *f; V3 fp;
            a = spawn(N_MTF, post, room_center(post)); b = spawn(N_MTF, post, vadd(room_center(post), v3(1, 0, 0.6f)));
            f = spawn(foe[k], R("H204"), room_center(R("H204"))); fp = f->pos; f->room = R("H204"); f->contained = 0;
            a->yaw = b->yaw = -PI / 2;
            for (t = 0; t < 20 && f->alive && (a->alive || b->alive); t += s) {
                shot_t += s; game_time += s;
                for (i = base; i < nnpc; i++) if (npc[i].alive) switch (npc[i].kind) {
                    case N_MTF: update_human(&npc[i], s); break;
                    case N_0492: update_0492(&npc[i], s); break;
                    case N_939: update_939(&npc[i], s); break;
                    case N_173: update_173(&npc[i], s); break;
                    case N_049: update_049(&npc[i], s); break;
                }
            }
            printf("aitest: 2 MTF v kind %d: %.1f s, soldiers left %d, it is %s and moved %.1f m\n", foe[k], t, (a->kind == N_MTF) + (b->kind == N_MTF), f->alive ? "alive" : "dead", dist2d(f->pos, fp));
            nnpc = base;
        }
    }
    else if (!strncmp(tok, "dupetest", 8)) {   /* can SCP-914 still make endless magazines or kits? */
        static const int kd[] = {I_AMMO, I_MEDKIT};
        for (k = 0; k < 2; k++) for (s914_setting = 2; s914_setting < 5; s914_setting++) {
            int n = 0, most = 0, it;
            P.mags = P.medkits = 3; P.mags914 = P.kits914 = 0;
            for (i = 0; i < 40; i++) {
                if (!(k ? P.medkits : P.mags)) break;
                intake_put(kd[k]); refine_done(); n++;
                for (it = 0; it < nitems; it++) if (!items[it].taken && items[it].room == r_914 && items[it].kind == kd[k]) { items[it].taken = 1; if (k) { P.medkits++; P.kits914 += items[it].val == 1; } else { P.mags++; P.mags914 += items[it].val == 1; } }
                it = k ? P.medkits : P.mags; if (it > most) most = it;
            }
            printf("dupetest: 3 %s on %s: %d passes, most held %d, left %d\n", k ? "kits" : "magazines", k914[s914_setting], n, most, k ? P.medkits : P.mags);
        }
    }
    else if (!strncmp(tok, "gateteam", 8)) {
        int tries;
        P.card = 5; g_flags |= F_POWER;
        for (tries = 0; tries < 50 && !mtf_hold_gates(); tries++) ;
        gate_team = 1; printf("gateteam: placed after %d tries\n", tries);
        for (i = 0; i < nnpc; i++) if (npc[i].kind == N_MTF && npc[i].alive) printf("  soldier in %s at %.0f,%.0f, beat of %d, %.0f m from you\n", test_room(npc[i].room), npc[i].pos.x, npc[i].pos.z, npc[i].nroute, dist2d(npc[i].pos, P.pos));
    }
    else if (!strncmp(tok, "shuffle:", 8)) {   /* where do things land, over n new games? */
        for (i = 0; i < atoi(tok + 8); i++) {
            srand(i * 7919 + 1); new_game(); intro_skip(); printf("shuffle %d:", i);
            for (k = 0; k < nitems; k++) if (items[k].kind == I_SNAV || (items[k].kind == I_CARD && items[k].val >= 4)) printf(" %s=%s", items[k].kind == I_SNAV ? "S-NAV" : items[k].val == 4 ? "L4" : "L5", test_room(items[k].room));
            printf("\n");
        }
    }
    else if (!strncmp(tok, "pausetest", 9)) {   /* does a pause hold every sound still, and let it go on after? */
        static short b[2048]; int p, peak[3] = {0, 0, 0}, v;
        snd_stop_all(); v = snd_play(S("heavy_close"), 1, 0, 0);
        for (p = 0; p < 3; p++) { plat_lock_audio(1); snd_freeze(p == 1, -1); for (k = 0; k < 20; k++) { snd_mix(b, 1024); for (i = 0; i < 2048; i++) if (abs(b[i]) > peak[p]) peak[p] = abs(b[i]); } plat_lock_audio(0); }
        printf("pausetest: peak before %d, paused %d, after %d, still going %d\n", peak[0], peak[1], peak[2], snd_playing(v));
    }
    else if (!strncmp(tok, "mixtest", 7)) {   /* do the streamed tracks make sound, loop, and survive restarts? */
        static const char *t[] = {"m_menu", "m_lcz", "m_hcz", "m_ez", "m_pd", "m_pdt", "m_106", "m_049", "m_096a", "m_096c", "m_012", "m_914", "m_end", "m_gate", "femur", "pd_voices", "s939_step1", "s939_step2"};
        static short b[2048];
        for (k = 0; k < 18; k++) {
            int v, peak = 0, secs, late = 0;
            snd_stop_all(); v = snd_play(S(t[k]), 1, 0, k < 14);
            for (secs = 0; secs < 21 * 240; secs++) { plat_lock_audio(1); snd_mix(b, 1024); plat_lock_audio(0); for (i = 0; i < 2048; i++) if (abs(b[i]) > peak) peak = abs(b[i]); if (secs > 21 * 238) for (i = 0; i < 2048; i++) if (b[i]) late = 1; }
            printf("mixtest: %-10s id %3d peak %5d, after 4 minutes %s\n", t[k], S(t[k]), peak, snd_playing(v) ? late ? "still sounding" : "playing silence" : "ended");
        }
        snd_stop_all();
    }
    else if (!strncmp(tok, "soak:", 5)) {   /* minutes of play with a restless, unkillable player */
        float until = game_time + 60 * atof(tok + 5), hop = 0, both = 0; int pd = 0, bad = 0, saves = 0, v106 = 0, v173 = 0, n079 = 0, clash = 0, w106 = 0, w173 = 0; float w079 = 0; float s = 1.0f / 30;
        while (game_time < until) {
            if ((hop -= s) <= 0 && !pd_on) { hop = 12; do i = rand() % nrooms; while (i == map_exit_rooms[0] || i == map_exit_rooms[1]); P.pos = room_center(i); P.room = i; P.yaw = frand() * 6.28f; g_keys['W'] = rand() & 1; g_keys[VK_SHIFT] = rand() & 1; }
            if (rand() % 90 == 0) P.yaw += frand() * 2 - 1;
            P.hp = 1e6f; game_time += s; state = ST_PLAY;
            if (pd_on) { pd++; pd_update(s); } else { player_update(s); if (!pd_on) { doors_update(s); update_npcs(s); facility_update(s); } }
            if (state == ST_DEAD || state == ST_WIN) state = ST_PLAY;
            {   /* who is about, and do they come one at a time? */
                int a = n106->alive, b = n173->alive && n173->state < 7 && !n173->contained;
                if (a && !w106) { v106++; if (b) clash++; }
                if (b && !w173) { v173++; if (a) clash++; }
                if (s079_cd > w079 + 20) { n079++; if (a || b) clash++; }
                if (a && b) both += s;
                w106 = a; w173 = b; w079 = s079_cd;
            }
            if (safe_to_save()) saves++;
            if (P.pos.x != P.pos.x || P.pos.z != P.pos.z) { printf("soak: player NaN\n"); break; }
            for (i = 0; i < nnpc; i++) if (npc[i].pos.x != npc[i].pos.x || npc[i].yaw != npc[i].yaw) bad++;
        }
        g_keys['W'] = g_keys[VK_SHIFT] = 0;
        printf("soak: t=%.0f npcs=%d items=%d bad=%d, %.0f s in the pocket dimension, could save %.0f%% of the time, mtf waves %d, 106 done %d, met %x\n", game_time, nnpc, nitems, bad, pd * s, saves * 100.0f / (60 * 30 * atof(tok + 5)), mtf_spawned, s106_done, P.met);
        printf("soak: visits 106 x%d, 173 x%d, 079 x%d; %d began during another, %.1f s with two at once; gate team %d\n", v106, v173, n079, clash, both, gate_team);
        for (i = 0; i < nnpc; i++) if (npc[i].alive) printf("%d:%d ", npc[i].kind, npc[i].state);
        printf("\n");
    }
    else if (!strncmp(tok, "gatetest", 8)) {   /* guards and soldiers try to walk into both gate rooms */
        for (k = 0; k < 2; k++) for (j = 0; j < 2; j++) {
            int gr = map_exit_rooms[k], d = door_of(gr), o = doors[d].a == gr ? doors[d].b : doors[d].a, t;
            Npc *n = spawn(j ? N_GUARD : N_MTF, o, room_center(o));
            float widest = 0;
            g_flags |= F_POWER;
            for (t = 0; t < 600; t++) { npc_goto(n, room_center(gr), 2.6f, 1.0f / 30); doors_update(1.0f / 30); for (i = 0; i < rooms[gr].ndoors; i++) if (doors[rooms[gr].doors[i]].open > widest) widest = doors[rooms[gr].doors[i]].open; }
            printf("gatetest: %s %s: door opened %.2f, ends in %s; player L5 usable %d, L4 usable %d\n", j ? "guard" : "MTF", test_room(gr), widest, test_room(n->room), door_usable(d, o, 5, 1), door_usable(d, o, 4, 1));
            n->alive = 0; n->pos = v3(-100, 0, -100);
        }
    }
    else return 0;
    fflush(stdout);
    return 1;
}
static void run_test(void) {
    static const char *cur;
    static int wait = -1;
    char tok[96], shot[64] = "";
    if (!cur) cur = g_test_script;
    if (wait > 0) { wait--; return; }
    if (wait == 0) wait = -1;
    while (*cur == ' ' || *cur == ';') cur++;
    if (!*cur) { g_quit = 1; return; }
    while (*cur && *cur != ';') {
        int n = 0;
        while (*cur == ' ') cur++;
        while (*cur && *cur != ' ' && *cur != ';' && n < 95) tok[n++] = *cur++;
        tok[n] = 0;
        if (!strncmp(tok, "room:", 5)) {
            char nm[96]; int k, r;
            strcpy(nm, tok + 5); for (k = 0; nm[k]; k++) if (nm[k] == '_') nm[k] = ' ';
            r = R(nm);
            if (r >= 0) { P.room = r; P.pos = room_center(r); rooms[r].visited = 1; }
        }
        else if (!strncmp(tok, "dx:", 3)) P.pos.x += (float)atof(tok + 3);
        else if (!strncmp(tok, "dz:", 3)) P.pos.z += (float)atof(tok + 3);
        else if (!strncmp(tok, "yaw:", 4)) P.yaw = (float)atof(tok + 4) / DEG;
        else if (!strncmp(tok, "pitch:", 6)) P.pitch = (float)atof(tok + 6) / DEG;
        else if (!strncmp(tok, "power", 5)) { g_flags |= F_POWER; gen_on = 1; power_time = game_time; }
        else if (!strncmp(tok, "unlock", 6)) g_flags |= F_UNLOCKED;
        else if (!strncmp(tok, "card:", 5)) P.card = atoi(tok + 5);
        else if (!strncmp(tok, "snav:", 5)) P.snav = atoi(tok + 5);
        else if (!strncmp(tok, "skip", 4)) intro_skip();
        else if (!strncmp(tok, "gun", 3)) { P.has_gun = 1; P.ammo = 50; }
        else if (!strncmp(tok, "fire", 4)) { P.gun_cool = 0; player_shoot(); }
        else if (!strncmp(tok, "map", 3)) show_map = 1;
        else if (!strncmp(tok, "nomap", 5)) show_map = 0;
        else if (!strncmp(tok, "title", 5)) state = ST_TITLE;
        else if (!strncmp(tok, "play", 4)) state = ST_PLAY;
        else if (!strncmp(tok, "light", 5)) P.flashlight = 1;
        else if (!strncmp(tok, "nolight", 7)) P.flashlight = 0;
        else if (!strncmp(tok, "use", 3)) interact();
        else if (!strncmp(tok, "key:", 4)) g_keys_hit[(unsigned char)tok[4]] = 1;
        else if (!strncmp(tok, "follow:", 7)) test_follow = atoi(tok + 7);
        else if (!strncmp(tok, "god", 3)) P.hp = 1e6f;
        else if (!strncmp(tok, "open", 4)) { int d; for (d = 0; d < ndoors; d++) if (doors[d].type != E_WINDOW) doors[d].target = doors[d].open = 1; }
        else if (!strncmp(tok, "npc:", 4)) { int k = atoi(tok + 4); V3 p = vadd(P.pos, vmul(v3(sinf(P.yaw), 0, -cosf(P.yaw)), 3.5f)); int j; for (j = 0; j < nnpc; j++) if (npc[j].kind == k) { npc[j].pos = p; npc[j].room = P.room; npc[j].alive = 1; npc[j].yaw = P.yaw + PI; npc[j].state = 0; break; } if (j == nnpc) { Npc *n = spawn(k, P.room, p); if (n) n->yaw = P.yaw + PI; } }
        else if (!strncmp(tok, "vm:", 3)) sscanf(tok + 3, "%f,%f,%f", &vm_rx, &vm_ry, &vm_rz);
        else if (!strncmp(tok, "clear", 5)) { int j; for (j = 0; j < nnpc; j++) if (npc[j].kind != N_106 && npc[j].kind != N_173) npc[j].alive = 0, npc[j].pos = v3(-100, 0, -100); }
        else if (!strncmp(tok, "breach", 6)) do_breach();
        else if (!strncmp(tok, "time:", 5)) game_time = (float)atof(tok + 5);
        else if (!strncmp(tok, "frames:", 7)) wait = atoi(tok + 7);
        else if (!strncmp(tok, "shot:", 5)) strcpy(shot, tok + 5);
        else if (!strncmp(tok, "dump", 4)) {
            int j;
            printf("t=%.1f intro=%d it=%.1f room=%d(%s) pos=%.1f,%.1f card=%d hp=%.0f state=%d flags=%d %s\n", game_time, intro, intro_t, P.room, P.room >= 0 ? map_room_def(P.room)->name : "-", P.pos.x, P.pos.z, P.card, P.hp, state, g_flags, state == ST_DEAD ? death_cause : "");
            for (j = 0; j < nnpc; j++) if (npc[j].script || npc[j].kind == N_173 || npc[j].kind == N_MTF) printf("  npc kind=%d sc=%d alive=%d room=%d pos=%.1f,%.1f st=%d\n", npc[j].kind, npc[j].script, npc[j].alive, npc[j].room, npc[j].pos.x, npc[j].pos.z, npc[j].state);
            fflush(stdout);
        }
        else if (!test_command(tok)) test_view(tok);
    }
    if (shot[0]) { game_frame(0.0001f); save_tga(shot); }
}

/* ---------------- frame ---------------- */
void game_focus_lost(void) { if (state == ST_PLAY) state = ST_PAUSE; }
void game_frame(float dt) {
    static int in_test;
    if (g_test_script && !in_test) { in_test = 1; run_test(); in_test = 0; }
    if (dt > 0.1f) dt = 0.1f;
    frame_dt = dt;
    fx_time += dt;
    if (screen_fade > 0) screen_fade -= dt / 1.1f;
    if (music_peek > 0) music_peek -= dt;
    snd_freeze(state == ST_PAUSE, music_peek > 0 ? mus_v : -1);
    if (state == ST_TITLE) {
        static float peek;
        game_time += dt;
        if ((peek -= dt) <= 0) { have_save = save_peek(&save_info); peek = 1.0f; }
        music_update(dt); snd_update();
        draw_title();
        if (g_keys_hit['D']) { difficulty = (difficulty + 1) % 3; snd_play(S("button"), 0.6f, 0, 0); }
        if (g_keys_hit['C'] && have_save) { if (!load_game()) have_save = 0; }
        else if (g_keys_hit[VK_RETURN]) new_game();
        else if (g_keys_hit['B']) { new_game(); intro_skip(); }
        if (g_keys_hit[VK_ESCAPE]) g_quit = 1;
        return;
    }
    if (state == ST_PLAY) {
        death_t = 0;
        if (g_keys_hit[VK_ESCAPE]) { if (show_map) show_map = 0; else if (P.menu) P.menu = 0; else { state = ST_PAUSE; plat_set_mouse_capture(0); } }
        if (g_mouse_l_hit && !g_mouse_captured) plat_set_mouse_capture(1);
        game_time += dt;
        if (msg_timer > 0) msg_timer -= dt;
        if (sub_timer > 0) sub_timer -= dt;
        if (test_follow > 0) { test_follow--; test_follow_step(); }
        if (pd_on) pd_update(dt);
        else {
            player_update(dt);
            if (!pd_on) {
                doors_update(dt);
                update_npcs(dt);
                facility_update(dt);
            }
        }
        save_update(dt);
        /* eyelids: shut quickly while the blink lasts, then open (the blink itself is unchanged) */
        if (P.blink_closed > 0) lid = clampf((lid > 0.4f ? lid : 0.4f) + dt / 0.03f, 0, 1);   /* builds up over frames, so holding it shuts fully at any FPS */
        else lid = clampf(lid - dt / 0.11f, 0, 1);
    } else if (state == ST_PAUSE) {
        if (g_keys_hit[VK_ESCAPE] || g_keys_hit[VK_RETURN]) { state = ST_PLAY; plat_set_mouse_capture(1); }
        if (g_keys_hit['Q'] || g_keys_hit['T']) {   /* leaving: keep what you have, if it is safe to */
            state = ST_PLAY;
            if (difficulty < 2 && safe_to_save()) save_game();
            state = ST_PAUSE;
        }
        if (g_keys_hit['Q']) g_quit = 1;
        if (g_keys_hit['T']) { state = ST_TITLE; pd_on = 0; screen_fade = 1; snd_stop_all(); return; }
        if (g_keys_hit['N']) { mus_level = mus_level > 0.95f ? 0 : mus_level + 0.25f; music_peek = 2.5f; }   /* let them hear what they picked */
        if (g_keys_hit[VK_OEM_PLUS] || g_keys_hit[VK_ADD]) mouse_sens *= 1.15f;
        if (g_keys_hit[VK_OEM_MINUS] || g_keys_hit[VK_SUBTRACT]) mouse_sens /= 1.15f;
        if (g_keys_hit[VK_OEM_4]) bright_adj = clampf(bright_adj - 0.1f, 0.7f, 1.8f);
        if (g_keys_hit[VK_OEM_6]) bright_adj = clampf(bright_adj + 0.1f, 0.7f, 1.8f);
        if (g_keys_hit['G']) grain_on = !grain_on;
    } else if (state == ST_DEAD || state == ST_WIN) {
        if (death_t <= 0) have_save = state == ST_DEAD && save_peek(&save_info);
        death_t += dt;
        lid = clampf(lid - dt / 0.5f, 0, 1);   /* if it got you mid-blink, your eyes open on it */
        if (g_keys_hit['R'] || g_keys_hit[VK_RETURN]) {
            int again = state == ST_DEAD && breached;   /* don't sit through the intro twice */
            if (state == ST_DEAD && have_save && load_game()) return;
            new_game();
            if (again) intro_skip();
            return;
        }
        if (g_keys_hit[VK_ESCAPE]) { state = ST_TITLE; pd_on = 0; screen_fade = g_test_script && !test_has("fade") ? 0 : 1; snd_stop_all(); }
    }
    g_card = P.card;
    music_update(dt);
    snd_listener(eye_pos(), P.yaw);
    snd_update();
    draw_world();
    draw_hud();
    draw_overlay_screens();
}
