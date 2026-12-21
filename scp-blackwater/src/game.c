/* Blackwater: Site 09 - gameplay.
   You are a Class-D at Site-09 when a containment breach knocks the power
   out. Get an ID card, the vault override and the generator, then leave by
   the rail platform or the surface gate. SCP behaviour follows the SCP Wiki
   (CC BY-SA 3.0); see CREDITS.txt. */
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
    int medkits, noise_level;
    float noise;           /* how loud the player is right now, metres */
    int docs;              /* bitmask of documents read */
    float pd_timer;        /* pocket dimension */
    float cough;
} Player;
static Player P;
static float game_time, power_time = -1;
static int breached;          /* 0 = normal operations (prologue), 1 = containment breach */
static float breach_at = -1;  /* game time the breach was scheduled for */
static int phase;             /* prologue step */
static int carrying;          /* holding the supply crate */
static float pa_cd;
static int pa_step;
static int target_room = -1;  /* objective marker */
static const char *death_cause = "";
static int doors_crossed;
static float msg_timer; static char msg[256];
static float sub_timer; static char sub[256];
static float showdoc_timer; static int showdoc = -1;
static int show_map;
static float mouse_sens = 0.0025f;
static float ambient_fade = 0;
static int test_shots, test_frame;
static float vm_rx = 0, vm_ry = 0, vm_rz = 180;

/* ---------------- NPCs ---------------- */
enum { N_173, N_106, N_049, N_0492, N_096, N_939, N_GUARD, N_MTF, N_CLASSD, N_CORPSE, N_STAFF };
typedef struct {
    int kind, alive, room, clip, path_door;
    V3 pos, target, wp;
    float yaw, anim, hp, timer, timer2, speed, think, voice_cd, step_cd;
    int state, voice, seen_player;
    Model *model;
    GLuint skin;              /* texture override (researchers reuse the D-class rig) */
    float tint[3];
    int route[8], nroute, ridx; /* rooms walked in a loop during normal operations */
    int contained;            /* SCP still in its chamber */
    float rise_at;            /* corpse touched by SCP-049 rises as 049-2 */
} Npc;
#define MAX_NPC 48
static Npc npc[MAX_NPC];
static int nnpc;
static Model *m173, *m049, *m096, *m106, *m939, *mmtf, *mguard, *mclassd, *m0492, *mp90;

typedef struct { int kind; V3 pos; int taken; int room; } Item;
enum { I_IDCARD, I_OVERRIDE, I_P90, I_AMMO, I_MEDKIT, I_DOC, I_CRATE };
#define MAX_ITEMS 40
static Item items[MAX_ITEMS]; static int nitems;
static int doc_of_item[MAX_ITEMS];

static GLuint T_scientist, T_crate, T_stone, T_rebar, T_paint, T_orange, T_skin, T_score, T_mask035, T_914, T_card, T_doc, T_muzzle, T_glow, T_steel, T_dark, T_tar, T_hazard, T_monitor, T_face079, T_light, T_flesh;

/* fixed things in rooms */
static int r_gen, r_vault, r_watch, r_096, r_106, r_049, r_173, r_012, r_035, r_914, r_079, r_tesla, r_armory;
static int gen_on;
static float tesla_t; static int tesla_voice = -1;
static int amb_voice = -1, alarm_voice = -1, s096_voice = -1, s106_voice = -1;
static float amb_cd, s079_cd, s106_cd, mtf_cd, flicker;
static int mtf_spawned;
static int s914_setting = 2;   /* 0 rough .. 4 very fine */

/* ---------------- sounds ---------------- */
static int S(const char *n) { return snd_load(n); }
static void say(const char *s, float t) { strncpy(sub, s, 255); sub[255] = 0; sub_timer = t; }
static void message(const char *s) { strncpy(msg, s, 255); msg[255] = 0; msg_timer = 3.5f; }

/* ---------------- documents (written for this game, summarising the SCP Wiki) ---------------- */
static const char *docs[] = {
 "SCP-173  (Euclid)\nConcrete and rebar figure with spray-paint\nmarkings. It cannot move while in direct\nline of sight. Keep eye contact at all\ntimes and warn colleagues before you blink.\nIt kills by breaking the neck.",
 "SCP-106  (Keter)\nAn elderly humanoid that corrodes what it\ntouches. It passes through solid matter and\ndrags victims into a 'pocket dimension'.\nThe chamber is lead-lined. Do not let it\nreach you - run.",
 "SCP-049  (Euclid)\nHumanoid in plague-doctor dress. It believes\nit is curing 'the Pestilence'. A touch stops\nthe heart; it then 'treats' the corpse,\nwhich rises as SCP-049-2. It is articulate\nand opens doors.",
 "SCP-096  (Euclid)\nPale, emaciated humanoid. Viewing its FACE,\neven in a picture, triggers a minute or two\nof distress, then it runs to the viewer at\nextreme speed through anything in its way.\nNever look at its face.",
 "SCP-939  (Keter)\nPack predators, eyeless, hunting by sound.\nThey imitate the voices of people they\nhave killed to lure prey. Move slowly and\nquietly near the power plant.",
 "SCP-079  (Euclid)\nA sentient AI on an old microcomputer, kept\noff the network. During the breach it has\nreached the door controllers. Expect doors\nto lock and lights to fail at random.",
 "SCP-914  (Safe)\nA clockwork 'refiner'. Place an item in the\nintake, choose ROUGH, COARSE, 1:1, FINE or\nVERY FINE, and collect the result. Very Fine\nresults are unpredictable.",
 "SITE-09 BREACH PROTOCOL\nOn loss of main power the maintenance crawlway\nfrom Heavy Containment to the Entrance Zone\nunseals for evacuation. It locks again when the\ngenerator restarts; Checkpoint B then opens to ID.\nGates A and B need main power AND the vault\noverride. MTF Epsilon-11 deploys at Gate A.",
 "SCP-012  (Euclid)\nAn unfinished musical score. People near it\nfeel compelled to finish it in their own\nblood. Do not approach. Look away and leave.",
};
#define NDOCS (int)(sizeof docs / sizeof docs[0])

/* ---------------- helpers ---------------- */
static V3 eye_pos(void) { return v3(P.pos.x, (P.crouched ? 0.95f : 1.62f) + sinf(P.bob * 2) * 0.03f, P.pos.z); }
static V3 fwd3(void) { return v3(sinf(P.yaw) * cosf(P.pitch), sinf(P.pitch), -cosf(P.yaw) * cosf(P.pitch)); }

static Npc *spawn(int kind, int room, V3 pos) {
    Npc *n;
    if (nnpc >= MAX_NPC) return NULL;
    n = &npc[nnpc++];
    memset(n, 0, sizeof *n);
    n->kind = kind; n->alive = 1; n->room = room; n->pos = pos; n->target = pos; n->voice = -1; n->path_door = -1;
    n->yaw = frand() * 6.28f; n->anim = frand() * 5;
    n->tint[0] = n->tint[1] = n->tint[2] = 1;
    switch (kind) {
    case N_049: n->model = m049; n->hp = 1e9f; break;
    case N_0492: n->model = mclassd; n->hp = 60; n->tint[0] = 0.55f; n->tint[1] = 0.68f; n->tint[2] = 0.5f; break;
    case N_096: n->model = m096; n->hp = 1e9f; break;
    case N_106: n->model = m106; n->hp = 1e9f; break;
    case N_939: n->model = m939; n->hp = 140; break;
    case N_GUARD: n->model = mguard; n->hp = 70; break;
    case N_MTF: n->model = mguard; n->hp = 100; n->tint[0] = 0.35f; n->tint[1] = 0.37f; n->tint[2] = 0.4f; break;
    case N_STAFF: n->model = mclassd; n->hp = 40; n->skin = T_scientist; break;
    case N_CLASSD: n->model = mclassd; n->hp = 40; break;
    case N_CORPSE: n->model = mguard; n->hp = 0; break;
    case N_173: n->model = NULL; n->hp = 1e9f; break;
    }
    return n;
}
static void add_item(int kind, int room, V3 pos) {
    if (nitems >= MAX_ITEMS) return;
    items[nitems].kind = kind; items[nitems].room = room; items[nitems].pos = pos; items[nitems].taken = 0; nitems++;
}
static void add_doc(int room, V3 pos, int doc) { doc_of_item[nitems] = doc; add_item(I_DOC, room, pos); }

/* a room by id ("L4") or by its full name ("Watch desk") */
static int R(const char *id) {
    int i = room_by_id(id);
    if (i >= 0) return i;
    for (i = 0; i < nrooms; i++) if (!strcmp(map_room_def(i)->name, id)) return i;
    return -1;
}

/* ---------------- setup ---------------- */
static Npc *staff(int kind, const char *room, const char *route) {
    /* route: space separated room ids walked in a loop */
    int r = R(room);
    Npc *n = spawn(kind, r, room_random_point(r, 1.5f));
    char buf[64], *t;
    if (!n || !route) return n;
    strncpy(buf, route, 63); buf[63] = 0;
    for (t = strtok(buf, " "); t && n->nroute < 8; t = strtok(NULL, " ")) n->route[n->nroute++] = R(t);
    n->ridx = rand() % (n->nroute ? n->nroute : 1);
    return n;
}

static void new_game(void) {
    int i;
    Npc *n;
    memset(&P, 0, sizeof P);
    P.room = map_start_room; P.pos = room_center(P.room); P.pos.z += 2; P.yaw = 0;
    P.hp = 100; P.stamina = 1; P.blink = 1; P.flashlight = 0;
    /* normal operations: main power is on, the site is running */
    g_flags = F_POWER; game_time = 0; power_time = 0; gen_on = 1; doors_crossed = 0;
    breached = 0; breach_at = -1; phase = 0; carrying = 0; pa_cd = 6; pa_step = 0;
    mtf_spawned = 0; s106_cd = 1e9f; s079_cd = 1e9f; mtf_cd = 0; amb_cd = 25; flicker = 0; ambient_fade = 1;
    show_map = 0; showdoc = -1; msg_timer = sub_timer = 0;
    snd_stop_all(); amb_voice = alarm_voice = s096_voice = s106_voice = tesla_voice = -1;
    for (i = 0; i < ndoors; i++) { doors[i].open = doors[i].target = doors[i].type == E_HALL; doors[i].broken = 0; doors[i].lock079 = 0; doors[i].autoclose = 0; }
    for (i = 0; i < nrooms; i++) rooms[i].visited = 0;
    rooms[P.room].visited = 1;
    nnpc = 0; nitems = 0;

    r_watch = R("Watch desk"); r_vault = R("Vault"); r_gen = R("Generator"); r_096 = R("SCP-096 cell");
    r_106 = R("SCP-106 Pressure pit"); r_049 = R("SCP-049 chamber"); r_173 = R("SCP-173 chamber"); r_012 = R("SCP-012 room");
    r_035 = R("SCP-035 chamber"); r_914 = R("Lab 02 - SCP-914"); r_079 = R("SCP-079 Scan room"); r_tesla = R("Tesla gate");
    r_armory = R("Armory");

    /* --- the anomalies, all in their chambers --- */
    n = spawn(N_173, r_173, vadd(room_center(r_173), v3(2.5f, 0, -1.5f))); n->contained = 1;
    n = spawn(N_096, r_096, vadd(room_center(r_096), v3(5, 0, -2))); n->yaw = PI; n->contained = 1;
    n = spawn(N_049, r_049, room_center(r_049)); n->contained = 1;
    n = spawn(N_939, R("SCP-939 cold storage"), vadd(room_center(R("SCP-939 cold storage")), v3(0, 0, -4))); n->contained = 1;
    n = spawn(N_939, R("SCP-939 cold storage"), vadd(room_center(R("SCP-939 cold storage")), v3(0, 0, 4))); n->contained = 1;
    n = spawn(N_106, r_106, room_center(r_106)); n->alive = 0;

    /* --- staff going about their day (routes are room ids; see data/site09.json) --- */
    n = staff(N_GUARD, "Roll call", NULL); n->pos = vadd(room_center(R("Roll call")), v3(0, 0, -2.5f)); n->yaw = PI; n->state = 0;   /* roll call officer */
    n = staff(N_GUARD, "Watch desk", NULL); n->pos = vadd(room_center(r_watch), v3(-1.5f, 0, -2.0f)); n->yaw = PI;                   /* watch desk */
    staff(N_GUARD, "Mess hall", "L7 L1 L2 L3 L9 L10 L11 L17");      /* Light Containment patrol */
    staff(N_GUARD, "Checkpoint A", NULL);
    staff(N_GUARD, "Transfer bay", "H16 H12 H11 H8 H3 H7");        /* Heavy Containment patrol */
    staff(N_GUARD, "Containment Controls", "H6 H10 H9 H5 H14");
    staff(N_GUARD, "Security HQ", "E2 E8 E13 E15 E14 E11");        /* Entrance Zone */
    staff(N_GUARD, "Checkpoint B", NULL);
    staff(N_GUARD, "Gate A - Surface", NULL);
    staff(N_GUARD, "Loading dock", "S1 S2 S3 S4 S5");
    staff(N_STAFF, "Lab 02 - SCP-914", "R3 R4 R5 R2");
    staff(N_STAFF, "Admin offices", "R1 R2 H24 R1");
    staff(N_STAFF, "Observation 096", "H5 H9 H6 H10");
    staff(N_STAFF, "Isolation hall", "H12 H14 H17 H16");
    staff(N_STAFF, "Turbine hall", "P1 P2 P3 P4 P6 P5");
    staff(N_STAFF, "Offices", "E13 E11 E9 E8 E12");
    staff(N_STAFF, "Director's office", NULL);
    staff(N_CLASSD, "Mess hall", NULL); staff(N_CLASSD, "Mess hall", NULL);
    staff(N_CLASSD, "Day room", "L1 L7 L5 L6 L2");
    staff(N_CLASSD, "Cell block B", NULL);
    staff(N_CLASSD, "Workshop", "S8 L17 S9");

    /* items that exist from the start; the ID card and P90 appear when the watch guard dies */
    add_item(I_CRATE, R("Stores"), vadd(room_center(R("Stores")), v3(0, 0, 1.0f)));
    add_item(I_AMMO, r_armory, vadd(room_center(r_armory), v3(1, 0.02f, 0)));
    add_item(I_AMMO, R("Transfer bay"), vadd(room_center(R("Transfer bay")), v3(1.0f, 0.02f, 1.0f)));
    add_item(I_AMMO, R("Exciter room"), vadd(room_center(R("Exciter room")), v3(0, 0.02f, 2.0f)));
    add_item(I_AMMO, R("Security HQ"), vadd(room_center(R("Security HQ")), v3(-2, 0.02f, 1.5f)));
    add_item(I_OVERRIDE, r_vault, vadd(room_center(r_vault), v3(0, 1.0f, -2.5f)));
    add_item(I_MEDKIT, R("Clinic"), vadd(room_center(R("Clinic")), v3(1, 0.55f, -2.3f)));
    add_item(I_MEDKIT, R("Decon"), vadd(room_center(R("Decon")), v3(0, 0.02f, 1.5f)));
    add_item(I_MEDKIT, R("Infirmary"), vadd(room_center(R("Infirmary")), v3(0, 0.55f, -2.3f)));
    add_doc(R("Observation 173"), vadd(room_center(R("Observation 173")), v3(0, 0.02f, 1)), 0);
    add_doc(R("Femur breaker"), vadd(room_center(R("Femur breaker")), v3(0, 0.02f, 1)), 1);
    add_doc(R("Isolation hall"), vadd(room_center(R("Isolation hall")), v3(-2, 0.02f, 0)), 2);
    add_doc(R("Observation 096"), vadd(room_center(R("Observation 096")), v3(1, 0.02f, 1)), 3);
    add_doc(R("Sample cold storage"), vadd(room_center(R("Sample cold storage")), v3(0, 0.02f, 1)), 4);
    add_doc(R("Containment Controls"), vadd(room_center(R("Containment Controls")), v3(1.5f, 0.02f, 1.5f)), 5);
    add_doc(r_914, vadd(room_center(r_914), v3(-2, 0.02f, 3.0f)), 6);
    add_doc(R("Briefing room"), vadd(room_center(R("Briefing room")), v3(0, 0.02f, 0)), 7);
    add_doc(R("Records"), vadd(room_center(R("Records")), v3(1, 0.02f, 1)), 8);

    amb_voice = snd_play(S("amb_vent"), 0.25f, 0, 1);
    state = ST_PLAY;
    plat_set_mouse_capture(1);
    say("PA: Good morning, Site-09. Class-D personnel, report to Roll call for morning count.", 6);
}

void game_init(void) {
    static const char *preload[] = {"step1","step2","step3","step4","run1","run2","run3","metal1","metal2","door_open1","door_open2","door_close1","door_close2","heavy_open","heavy_close","door_error","keycard","keycard_bad","button","lever","pickup","pickup2","alarm","alarm2","gunshot","gunshot2","bullet_hit","bullet_miss","bodyfall","generator","lightswitch","s173_drag","s173_rattle","s173_snap1","s173_snap2","s173_snap3","s106_laugh","s106_breath","s106_corrode1","s106_decay","s106_wall","s049_spot1","s049_spot2","s049_spot3","s049_search1","s049_search2","s049_kidnap","s0492_breath","s096_cry","s096_trigger","s939_lure1","s939_lure2","s939_lure3","s939_alert","s939_attack","s079_broadcast1","s079_broadcast2","door_079","mtf_announce","mtf_spot1","mtf_spot2","mtf_stop1","mtf_classd","mtf_search1","mtf_search2","mtf_lost","mtf_terminated","pl_damage1","pl_damage2","pl_breath","pl_heart","amb1","amb2","amb3","amb4","amb5","amb_vent","amb_drone","horror1","horror2","horror3","horror4","blackout","tesla_idle","tesla_windup","tesla_shock","siren","s012_speech","s914_open","door_sparks","hiss","pl_cough", NULL};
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
    world_build();
    for (i = 0; preload[i]; i++) S(preload[i]);
    m049 = model_load("scp049"); m096 = model_load("scp096"); m106 = model_load("scp106"); m939 = model_load("scp939");
    mguard = model_load("guard"); mclassd = model_load("classd"); mmtf = mguard; m0492 = mclassd;
    T_scientist = tex_load("scientist", 1); T_crate = tex_load("bc_tan", 2);
    mp90 = model_load("p90");
    m173 = model_load("scp173");   /* optional private add-on; falls back to the built-in figure */
    T_stone = tex_load("bc_stone", 2); T_orange = tex_load("bc_orange", 2); T_skin = tex_load("bc_skin", 2);
    T_score = tex_load("bc_score012", 2); T_mask035 = tex_load("bc_mask035", 2); T_914 = tex_load("bc_scp914", 2);
    T_card = tex_load("bc_patch", 2); T_doc = tex_load("bc_document", 2); T_glow = tex_load("bc_glow", 2);
    T_steel = tex_load("bc_steel", 2); T_dark = tex_load("bc_dark", 2); T_tar = tex_load("bc_tar", 2);
    T_hazard = tex_load("bc_hazard", 2); T_monitor = tex_load("bc_monitor", 2); T_face079 = tex_load("bc_face079", 2);
    T_light = tex_load("bc_light", 2); T_rebar = tex_load("bc_rubber", 2); T_paint = tex_load("bc_red", 2); T_flesh = tex_load("bc_green", 2);
    T_muzzle = tex_load("bc_amber", 2);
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
    P.hp -= d; P.hurt = 1;
    if (P.hp <= 0) kill_player(cause);
    else snd_play(S(rand() & 1 ? "pl_damage1" : "pl_damage2"), 0.8f, 0, 0);
}

/* is a world point on screen and visible to the player? */
static int player_sees(V3 p, float h, float cone) {
    V3 e = eye_pos(), d = vsub(v3(p.x, p.y + h, p.z), e);
    float l = vlen(d);
    if (l < 0.01f) return 1;
    if (vdot(vmul(d, 1 / l), fwd3()) < cone) return 0;
    if (!line_clear(e, p)) return 0;
    /* in the dark beyond the flashlight things are not visible */
    if (!(g_flags & F_POWER) && !P.flashlight && l > 6) return 0;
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
    if (tr >= 0 && n->room != tr) {
        int door;
        if (find_path_next(n->room, tr, n->kind == N_MTF || n->kind == N_GUARD ? 7 : 0, npc_kind_path(n->kind), &wp, &door)) {
            Door *D = &doors[door];
            if (dist2d(n->pos, wp) < 0.7f || dist2d(n->pos, D->pos) < 1.0f) {
                /* step through the doorway */
                V3 c = room_center(D->a == n->room ? D->b : D->a), dir = vsub(c, D->pos);
                if (D->vertical) dir = v3(dir.x > 0 ? 1.0f : -1.0f, 0, 0); else dir = v3(0, 0, dir.z > 0 ? 1.0f : -1.0f);
                wp = vadd(D->pos, vmul(dir, 1.2f));
                if (D->open < 0.9f) {
                    if (D->target < 1) {
                        if (n->kind == N_096 && D->type != E_OPEN) { D->broken = 1; snd_play_at(S("door_sparks"), D->pos, 1, 25, 0); }
                        else snd_play_at(S(D->heavy ? "heavy_open" : "door_open1"), D->pos, 0.8f, 18, 0);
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
    n->pos = vadd(n->pos, vmul(d, (speed * dt < l ? speed * dt : l)));
    collide_move(&n->pos, n->kind == N_939 ? 0.45f : 0.3f, n->kind == N_096);
    return 0;
}

static void npc_voice(Npc *n, const char *s, float vol, float range) {
    if (n->voice >= 0 && snd_playing(n->voice)) return;
    n->voice = snd_play_at(S(s), v3(n->pos.x, 1.6f, n->pos.z), vol, range, 0);
}

static int test_has(const char *k) { return g_test_script && strstr(g_test_script, k) != NULL; }

static void update_173(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    int seen = (P.blink_closed <= 0) && player_sees(n->pos, 1.0f, 0.55f) && d < 30;
    if (n->contained || !breached || game_time < breach_at + 40 || test_has("freeze")) return;
    n->seen_player = seen;
    /* anyone else standing next to it while you aren't watching */
    if (!seen) {
        int k;
        for (k = 0; k < nnpc; k++) {
            Npc *v = &npc[k];
            if (!v->alive || (v->kind != N_STAFF && v->kind != N_CLASSD && v->kind != N_GUARD)) continue;
            if (dist2d(v->pos, n->pos) < 3.0f && frand() < dt) {
                n->pos = vadd(v->pos, vmul(vnorm(vsub(n->pos, v->pos)), 0.7f));
                v->alive = 0; v->kind = N_CORPSE;
                snd_play_at(S("s173_snap2"), v->pos, 1, 25, 0);
            }
        }
    }
    {   /* first sighting / getting close: a sting so it never arrives unannounced */
        static float warn_cd;
        int closing = d < 12 && (n->room == P.room || line_clear(v3(n->pos.x, 1.2f, n->pos.z), eye_pos()));
        warn_cd -= dt;
        if (closing && warn_cd <= 0) {
            static const char *st[] = {"horror1", "horror2", "horror3", "horror4"};
            snd_play(S(st[rand() % 4]), 0.8f, 0, 0);
            snd_play_at(S("s173_rattle"), n->pos, 1, 30, 0);
            warn_cd = 45;
        }
        if (seen) { n->timer = 0; if (n->voice >= 0) { snd_stop(n->voice); n->voice = -1; } return; }
        n->timer += dt;
        /* unobserved: it moves. Fast only when it has a clear run at you (same room or
           line of sight); otherwise it travels through the corridors at walking pace. */
        {
            float sp = closing ? 9.0f : 2.2f;
            V3 old = n->pos;
            if (P.room >= 0) npc_goto(n, P.pos, sp, dt);
            if (dist2d(old, n->pos) > 0.001f && (n->voice < 0 || !snd_playing(n->voice)) && d < 35)
                n->voice = snd_play_at(S("s173_drag"), n->pos, 1.0f, 32, 0);
            if (n->voice >= 0) snd_set_pos(n->voice, n->pos);
        }
    }
    /* it must reach you and you must have been looking away for a moment */
    if (dist2d(n->pos, P.pos) < 0.8f && n->timer > 0.3f && state == ST_PLAY) {
        static const char *snaps[] = {"s173_snap1", "s173_snap2", "s173_snap3"};
        snd_play(S(snaps[rand() % 3]), 1, 0, 0);
        kill_player("SCP-173 snapped your neck while you weren't looking.");
    }
}

static void update_106(Npc *n, float dt) {
    /* periodically breaks out and stalks the player through walls */
    if (!n->alive) {
        s106_cd -= dt;
        if (s106_cd <= 0 && P.room >= 0 && P.pd_timer <= 0) {
            float a = frand() * 6.28f;
            n->alive = 1; n->state = 1; n->timer = 0;
            n->pos = vadd(P.pos, v3(sinf(a) * 7, 0, cosf(a) * 7));
            snd_play(S("s106_laugh"), 0.9f, 0, 0);
            snd_play_at(S("s106_decay"), n->pos, 1, 25, 0);
            say("[a wet, rasping laugh]", 3);
            if (s106_voice >= 0) snd_stop(s106_voice);
            s106_voice = snd_play_at(S("s106_breath"), n->pos, 0.8f, 20, 1);
        }
        return;
    }
    n->timer += dt;
    if (n->state == 1) { if (n->timer > 3.0f) n->state = 2; }   /* rising out of the floor */
    else if (n->state == 2) {
        V3 d = vsub(P.pos, n->pos);
        float l = vlen(d);
        n->yaw = atan2f(d.x, -d.z);
        if (l > 0.1f) n->pos = vadd(n->pos, vmul(d, 1.45f * dt / l));  /* through walls */
        if (l < 0.9f && P.pd_timer <= 0) {
            /* pulled into the pocket dimension */
            snd_play(S("s106_corrode1"), 1, 0, 0);
            hurt(35, "SCP-106 dragged you into its pocket dimension.");
            if (state == ST_PLAY) { P.pd_timer = 4; }
            n->alive = 0; s106_cd = 160 + frand() * 80;
        }
        if (n->timer > 55 || dist2d(n->pos, P.pos) > 40) { n->alive = 0; s106_cd = 120 + frand() * 90; snd_play_at(S("s106_wall"), n->pos, 1, 20, 0); }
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
            if (!v->alive || (v->kind != N_STAFF && v->kind != N_CLASSD && v->kind != N_GUARD)) continue;
            if (dist2d(v->pos, n->pos) < 12 && line_clear(v->pos, n->pos)) {
                n->clip = 1;
                npc_goto(n, v->pos, 1.75f, dt);
                if (dist2d(v->pos, n->pos) < 0.9f) {
                    v->alive = 0; v->kind = N_CORPSE; v->rise_at = game_time + 25;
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
        npc_goto(n, n->target, 1.75f, dt);
        if (sees && n->voice_cd <= 0) {
            static const char *v[] = {"s049_spot1", "s049_spot2", "s049_spot3"};
            npc_voice(n, v[rand() % 3], 1, 22); n->voice_cd = 9;
            if (!n->seen_player) say("SCP-049: \"I sense the disease in you.\"", 3);
            n->seen_player = 1;
        }
        if (!sees) { n->timer -= dt; if (n->timer <= 0) { n->state = 0; if (n->voice_cd <= 0) { npc_voice(n, "s049_search1", 1, 20); n->voice_cd = 12; } } }
        if (d < 0.9f && state == ST_PLAY) { snd_play(S("s049_kidnap"), 1, 0, 0); kill_player("SCP-049's touch stopped your heart. You have been \"cured\"."); }
    } else {
        n->clip = 0;
        n->think -= dt;
        if (n->think <= 0) { n->think = 6 + frand() * 6; n->target = room_random_point(n->room, 1.5f);
            /* wanders toward the player slowly */
            if (P.room >= 0 && frand() < 0.4f) n->target = room_center(P.room); }
        if (!npc_goto(n, n->target, 1.0f, dt)) n->clip = 1;
    }
    if (n->voice >= 0) snd_set_pos(n->voice, v3(n->pos.x, 1.6f, n->pos.z));
}

static void update_0492(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    if (d < 12 && line_clear(n->pos, P.pos)) { n->target = P.pos; n->state = 1; }
    n->clip = 0;
    if (n->state == 1) {
        n->clip = 1;
        npc_goto(n, n->target, 1.35f, dt);
        n->voice_cd -= dt;
        if (n->voice_cd <= 0) { npc_voice(n, "s0492_breath", 0.8f, 12); n->voice_cd = 4; }
        if (d < 1.0f) { n->timer -= dt; if (n->timer <= 0) { n->timer = 1.2f; hurt(18, "An instance of SCP-049-2 tore into you."); } }
    }
}

static void update_096(Npc *n, float dt) {
    /* 0 sitting, 1 distressed, 2 charging, 3 calm again */
    float d = dist2d(n->pos, P.pos);
    if (n->state == 0) {
        n->clip = 0;
        /* it sobs quietly while it sits: you hear it before you see it */
        if (d < 22 && s096_voice < 0) s096_voice = snd_play_at(S("s096_cry"), v3(n->pos.x, 1.0f, n->pos.z), 0.45f, 22, 1);
        else if (d > 26 && s096_voice >= 0) { snd_stop(s096_voice); s096_voice = -1; }
        /* face: in front of 096 and on screen (not while it is still in containment) */
        if (!n->contained && d < 26 && P.blink_closed <= 0) {
            V3 face = v3(sinf(n->yaw), 0, -cosf(n->yaw)), to = vnorm(vsub(P.pos, n->pos));
            if (vdot(face, to) > 0.2f && player_sees(n->pos, 2.0f, 0.82f)) {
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
    /* blind: hunts by sound */
    int hears = d < P.noise;
    if (n->contained) { n->clip = 0; return; }
    n->voice_cd -= dt;
    if (hears) { n->target = P.pos; n->state = 1; n->timer = 6; if (n->voice_cd < 3) { npc_voice(n, "s939_alert", 1, 30); n->voice_cd = 10; } }
    if (n->state == 1) {
        n->clip = 2;
        npc_goto(n, n->target, 3.3f, dt);
        n->timer -= dt;
        if (dist2d(n->pos, n->target) < 0.8f || n->timer < 0) n->state = 0;
        if (d < 1.5f) {
            n->timer2 -= dt;
            n->clip = 3;
            if (n->timer2 <= 0) { n->timer2 = 1.1f; snd_play_at(S("s939_attack"), n->pos, 1, 20, 0); hurt(30, "SCP-939 found you by the sound you made."); }
        }
    } else {
        n->clip = 1; n->think -= dt;
        if (n->think <= 0) { n->think = 5 + frand() * 6; n->target = room_random_point(n->room, 1.5f); }
        if (npc_goto(n, n->target, 1.1f, dt)) n->clip = 0;
        if (n->voice_cd <= 0 && d < 30) {
            static const char *l[] = {"s939_lure1", "s939_lure2", "s939_lure3"};
            npc_voice(n, l[rand() % 3], 0.9f, 28); n->voice_cd = 12 + frand() * 10;
            if (d < 16) say("[a voice calls out for help nearby]", 2.5f);
        }
    }
    if (n->voice >= 0) snd_set_pos(n->voice, n->pos);
}

static void npc_shoot(Npc *n, float acc, float dmg) {
    float d = dist2d(n->pos, P.pos);
    snd_play_at(S("gunshot2"), v3(n->pos.x, 1.4f, n->pos.z), 1, 50, 0);
    n->timer2 = 0.25f;
    if (frand() < acc * clampf(1.2f - d / 25, 0.15f, 1) * (P.crouched ? 0.7f : 1)) hurt(dmg, n->kind == N_MTF ? "Nine-Tailed Fox shot you. Class-D are terminated on sight during a breach." : "Site security shot you on sight.");
    else snd_play_at(S("bullet_miss"), P.pos, 0.6f, 10, 0);
}

static void update_human(Npc *n, float dt) {
    float d = dist2d(n->pos, P.pos);
    int sees = d < 24 && line_clear(n->pos, P.pos) && player_sees(n->pos, 1.5f, -1.0f);
    float face;
    n->voice_cd -= dt; n->timer -= dt; n->timer2 -= dt;
    if (!breached) {
        /* normal operations: walk the daily route, chat, ignore the player */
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
            if (d < 6) n->yaw += clampf(angdiff(atan2f(P.pos.x - n->pos.x, -(P.pos.z - n->pos.z)), n->yaw), -2 * dt, 2 * dt);
        }
        return;
    }
    if (n->kind == N_STAFF) {
        /* researchers run for the exits */
        n->think -= dt;
        if (n->think <= 0) {
            n->think = 6 + frand() * 6;
            if (rooms[n->room].ndoors) { int dd = rooms[n->room].doors[rand() % rooms[n->room].ndoors]; n->target = room_center(doors[dd].a == n->room ? doors[dd].b : doors[dd].a); }
        }
        n->clip = npc_goto(n, n->target, 3.0f, dt) ? model_clip(n->model, "idle") : model_clip(n->model, "run");
        return;
    }
    if (n->kind == N_CLASSD) {
        /* panicking Class-D: run around */
        n->think -= dt;
        if (n->think <= 0) { n->think = 4 + frand() * 5; n->target = room_random_point(n->room, 1.2f);
            if (frand() < 0.3f) { int dd = rooms[n->room].doors[rand() % rooms[n->room].ndoors]; n->target = room_center(doors[dd].a == n->room ? doors[dd].b : doors[dd].a); } }
        n->clip = npc_goto(n, n->target, 2.6f, dt) ? model_clip(n->model, "idle") : model_clip(n->model, "run");
        return;
    }
    if (sees) { n->target = P.pos; n->state = 1; n->seen_player = 1; }
    if (n->state == 1) {
        face = atan2f(P.pos.x - n->pos.x, -(P.pos.z - n->pos.z));
        if (sees && d < 18) {
            n->yaw += clampf(angdiff(face, n->yaw), -5 * dt, 5 * dt);
            n->clip = model_clip(n->model, "aim");
            if (n->voice_cd <= 0) {
                if (n->kind == N_MTF) npc_voice(n, rand() & 1 ? "mtf_spot1" : "mtf_stop1", 1, 30);
                else npc_voice(n, "mtf_stop1", 1, 30);
                n->voice_cd = 7; n->timer = 1.2f;
            }
            if (n->timer <= 0) { npc_shoot(n, n->kind == N_MTF ? 0.55f : 0.4f, n->kind == N_MTF ? 14 : 10); n->timer = n->kind == N_MTF ? 0.35f : 0.6f; }
        } else {
            n->clip = model_clip(n->model, "walk");
            if (npc_goto(n, n->target, n->kind == N_MTF ? 2.6f : 2.2f, dt)) {
                n->state = 0;
                if (n->kind == N_MTF && n->voice_cd <= 0) { npc_voice(n, "mtf_lost", 1, 25); n->voice_cd = 6; }
            }
        }
    } else {
        n->clip = model_clip(n->model, "idle");
        if (n->kind == N_MTF) {   /* sweep toward the player's area */
            n->think -= dt;
            if (n->think <= 0) { n->think = 10; n->target = P.room >= 0 ? room_random_point(P.room, 1.5f) : n->target; if (n->voice_cd <= 0) { npc_voice(n, rand() & 1 ? "mtf_search1" : "mtf_search2", 1, 25); n->voice_cd = 15; } }
            n->clip = model_clip(n->model, "walk");
            npc_goto(n, n->target, 1.8f, dt);
        }
    }
}

static void update_npcs(float dt) {
    int i;
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        V3 before = n->pos;
        if (n->kind == N_106) { update_106(n, dt); n->anim += dt; continue; }
        if (n->kind == N_CORPSE && n->rise_at > 0 && game_time > n->rise_at) {
            /* SCP-049's "cure" takes effect */
            n->rise_at = 0; n->kind = N_0492; n->alive = 1; n->hp = 60; n->state = 0;
            n->model = mclassd; n->skin = 0; n->tint[0] = 0.55f; n->tint[1] = 0.68f; n->tint[2] = 0.5f;
            snd_play_at(S("s0492_breath"), n->pos, 1, 15, 0);
        }
        if (!n->alive) continue;
        switch (n->kind) {
        case N_173: update_173(n, dt); break;
        case N_049: update_049(n, dt); break;
        case N_0492: update_0492(n, dt); break;
        case N_096: update_096(n, dt); break;
        case N_939: update_939(n, dt); break;
        default: update_human(n, dt); break;
        }
        n->anim += dt;
        /* footsteps */
        if (n->kind != N_173 && dist2d(before, n->pos) > 0.0005f) {
            n->step_cd -= dist2d(before, n->pos);
            if (n->step_cd <= 0) {
                n->step_cd = n->kind == N_096 ? 1.6f : 0.75f;
                snd_play_at(S(n->kind == N_049 ? "s049_step" : n->kind == N_MTF ? "mtf_step" : (rand() & 1) ? "step2" : "step3"), n->pos, n->kind == N_939 ? 0.3f : 0.55f, 14, 0);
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
    P.noise = 45;
    snd_play(S("gunshot"), 0.85f, 0, 0);
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        V3 c, oc;
        float t, h, r = 0.45f;
        if (!n->alive || n->kind == N_CORPSE) continue;
        h = n->kind == N_939 ? 1.2f : 1.9f;
        /* ray vs vertical cylinder (2D) */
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
            n->hp -= 9;
            n->state = 1; n->target = P.pos;
            if (n->hp <= 0) { n->alive = 0; n->kind = (n->kind == N_939 || n->kind == N_0492) ? n->kind : N_CORPSE; snd_play_at(S("bodyfall"), n->pos, 1, 15, 0);
                if (n->kind == N_CORPSE && n->model == mmtf) add_item(I_AMMO, n->room, v3(n->pos.x + 0.5f, 0.02f, n->pos.z)); }
        } else if (n->kind == N_173) snd_play_at(S("s173_rattle"), n->pos, 0.6f, 10, 0);
    }
}

/* ---------------- interaction ---------------- */
static void use_914(void) {
    /* refine whatever card you hold - Very Fine may produce an override (or destroy it) */
    static const char *names[] = {"ROUGH", "COARSE", "1:1", "FINE", "VERY FINE"};
    snd_play(S("s914_open"), 0.9f, 0, 0);
    if (!(P.has_gun) && !(g_flags & F_ID)) { message("You have nothing to put in the intake."); return; }
    if (g_flags & F_ID) {
        if (s914_setting <= 1) { g_flags &= ~F_ID; message("914 ground your ID card into a pile of plastic and metal."); }
        else if (s914_setting == 2) message("1:1 - you get back an identical-looking card.");
        else if (s914_setting == 3) message("FINE - the card comes back with a hologram. Nothing else changed.");
        else {
            if (frand() < 0.5f) { g_flags |= F_OVERRIDE; message("VERY FINE - the card now carries an override chip!"); }
            else { g_flags &= ~F_ID; message("VERY FINE - the card came out as a smoking lump of slag."); }
        }
    }
    (void)names;
}

static int nearest_door(float maxd) {
    int i, best = -1; float bd = maxd;
    V3 e = eye_pos(), f = fwd3();
    for (i = 0; i < ndoors; i++) {
        V3 c = doors[i].pos, to;
        float d;
        if (doors[i].type == E_HALL) continue;
        c.y = 1.2f;
        to = vsub(c, e); d = vlen(to);
        if (d > bd + 1.2f) continue;
        if (vdot(vmul(to, 1 / d), f) < 0.45f && d > 1.0f) continue;
        if (d < bd + 1.2f) { bd = d - 1.2f; best = i; }
    }
    return best;
}

static const char *interact_prompt(int *what, int *idx) {
    int i;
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
            case I_IDCARD: return "[E] Take ID card";
            case I_OVERRIDE: return "[E] Take override keycard";
            case I_P90: return "[E] Take P90";
            case I_AMMO: return "[E] Take P90 magazine";
            case I_MEDKIT: return "[E] Take first aid kit";
            case I_DOC: return "[E] Read document";
            case I_CRATE: return "[E] Pick up the supply crate";
            }
        }
    }
    if (breached && P.room == r_gen && dist2d(P.pos, room_center(r_gen)) < 3.2f && !gen_on) { *what = 2; return "[E] Start the generator"; }
    if (P.room == r_914) {
        V3 c = room_center(r_914);
        if (dist2d(P.pos, v3(c.x + 2.5f, 0, c.z - 1.5f)) < 2.2f) { *what = 3; return "[E] Turn 914's dial   [Q] Run 914"; }
    }
    if (P.room == r_035 && dist2d(P.pos, room_center(r_035)) < 2.0f) { *what = 4; return "[E] Put on the mask"; }
    i = nearest_door(1.3f);
    if (i >= 0) { *what = 5; *idx = i; return doors[i].open > 0.5f ? "[E] Close door" : "[E] Open door"; }
    return NULL;
}

static void interact(void) {
    int what, idx = -1;
    interact_prompt(&what, &idx);
    if (what == 1) {
        Item *it = &items[idx];
        it->taken = 1;
        snd_play(S(it->kind == I_P90 || it->kind == I_AMMO ? "pickup2" : "pickup"), 0.9f, 0, 0);
        switch (it->kind) {
        case I_IDCARD: g_flags |= F_ID; message("ID card (Level 2). Keycard doors will open for you."); break;
        case I_OVERRIDE: g_flags |= F_OVERRIDE; message("Override keycard. The exit gates will accept it once power is on."); break;
        case I_P90: P.has_gun = 1; P.ammo = 50; P.mags = 1; message("FN P90 - 50 rounds. [LMB] fire, [R] reload."); break;
        case I_AMMO: P.mags++; message("P90 magazine."); break;
        case I_MEDKIT: P.medkits++; message("First aid kit. [H] to use."); break;
        case I_DOC: showdoc = doc_of_item[idx]; showdoc_timer = 12; P.docs |= 1 << showdoc; break;
        case I_CRATE: carrying = 1; if (phase < 2) phase = 2; message("You lift the crate. It's heavy - you can't run while carrying it."); break;
        }
    } else if (what == 2) {
        gen_on = 1; g_flags |= F_POWER; power_time = game_time;
        snd_play(S("lever"), 1, 0, 0);
        snd_play(S("generator"), 1, 0, 0);
        message("The generator spins up. Main power restored. The crawlway seals and Checkpoint B unlocks.");
    } else if (what == 3) {
        s914_setting = (s914_setting + 1) % 5;
        snd_play(S("lever"), 0.7f, 0, 0);
        { static const char *n[] = {"ROUGH", "COARSE", "1:1", "FINE", "VERY FINE"}; char b[64]; sprintf(b, "914 set to %s", n[s914_setting]); message(b); }
    } else if (what == 4) {
        kill_player("You put on SCP-035. Its owner is wearing you now.");
    } else if (what == 5) {
        Door *D = &doors[idx];
        int from = P.room;
        if (D->broken) return;
        if (D->open > 0.5f) { D->target = 0; snd_play_at(S(D->heavy ? "heavy_close" : "door_close1"), D->pos, 0.9f, 20, 0); return; }
        if (from < 0) from = room_at(vadd(P.pos, vmul(fwd3(), -1)));
        if (door_usable(idx, from, g_flags, 1)) {
            if (D->type != E_OPEN && D->type != E_DROP) snd_play(S("keycard"), 0.8f, 0, 0);
            else snd_play(S("button"), 0.7f, 0, 0);
            D->target = 1; D->autoclose = 0;
            snd_play_at(S(D->heavy ? "heavy_open" : (rand() & 1) ? "door_open1" : "door_open2"), D->pos, 0.9f, 22, 0);
        } else {
            snd_play(S(D->type == E_OPEN || D->type == E_DROP ? "door_error" : "keycard_bad"), 0.8f, 0, 0);
            message(door_reason(idx, g_flags));
        }
    }
}


/* ---------------- normal operations, then the breach ---------------- */
static void do_breach(void) {
    int i;
    breached = 1; breach_at = game_time;
    g_flags = 0; gen_on = 0; power_time = -1; ambient_fade = 0;
    carrying = 0;
    snd_play(S("blackout"), 1, 0, 0);
    snd_play(S("alarm2"), 0.55f, 0, 0);                  /* spoken announcement, once */
    alarm_voice = snd_play(S("alarm"), 0.22f, 0, 1);      /* klaxon keeps going until power returns */
    say("PA: Main power lost. Containment breach in Heavy Containment. All personnel evacuate. Class-D are to be detained.", 9);
    /* without power the magnetic locks on the chambers release */
    for (i = 0; i < ndoors; i++) {
        Door *D = &doors[i];
        char sa = rooms[D->a].sector, sb = rooms[D->b].sector;
        if (D->type == E_OPEN && (sa == 'H' || sb == 'H' || sa == 'L' || sb == 'L')) D->target = 1;
    }
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        n->contained = 0; n->state = 0; n->think = frand() * 2;
        /* the watch-desk guard is caught in the first seconds */
        if (n->kind == N_GUARD && n->room == r_watch) {
            V3 c = room_center(r_watch);
            n->alive = 0; n->kind = N_CORPSE; n->pos = vadd(c, v3(-1.5f, 0, 1.2f)); n->yaw = 0.7f;
            add_item(I_IDCARD, r_watch, vadd(c, v3(-0.8f, 0.03f, 0.5f)));
            add_item(I_P90, r_watch, vadd(c, v3(-0.6f, 0.02f, 1.6f)));
        }
    }
    s106_cd = 200; s079_cd = 60; amb_cd = 10;
    P.flashlight = 1;
    message("The lights die. Sirens. Your flashlight comes on. [F] toggles it.");
}

static void prologue_update(float dt) {
    static const char *pa[] = {
        "PA: Reminder: Heavy Containment is restricted to cleared personnel.",
        "PA: Dr. Halvorsen to Lab 02. Dr. Halvorsen to Lab 02.",
        "PA: Scheduled maintenance on the Heavy Containment Tesla gate is complete.",
        "PA: SCP-173 chamber cleaning rota is posted at Booking.",
        "PA: Turbine hall reports pressure fluctuations. Maintenance, please respond.",
    };
    int r15 = R("Roll call"), r5 = R("Kitchen");
    /* staff announcements */
    pa_cd -= dt;
    if (pa_cd <= 0 && phase < 3) { pa_cd = 40 + frand() * 20; snd_play(S("mtf_beep"), 0.5f, 0, 0); say(pa[pa_step++ % 5], 5); }
    if (phase == 0 && P.room == r15) {
        phase = 1;
        snd_play(S("mtf_beep"), 0.3f, 0, 0);
        say("Officer: Count's done. You're on supply duty - grab the crate from Stores and take it to the Kitchen. Follow the arrow.", 8);
    }
    if (phase <= 2 && carrying && P.room == r5) {
        phase = 3; carrying = 0;
        say("Cook: Put it down there. ...Did the lights just flicker?", 5);
        breach_at = game_time + 14;
    }
    /* nobody waits forever: the turbine fails on its own after a while */
    if (breach_at < 0 && game_time > 360) breach_at = game_time + 10;
    if (breach_at > 0) {
        float t = breach_at - game_time;
        if (t < 9 && t + dt >= 9) { snd_play(S("mtf_beep"), 0.5f, 0, 0); say("PA: Generator fault in the Turbine hall. All maintenance staff to the Generator.", 5); flicker = 1.0f; }
        if (t < 3 && t + dt >= 3) { flicker = 2.5f; snd_play(S("lightswitch"), 0.8f, 0, 0); }
        if (t <= 0) do_breach();
    }
    if (flicker > 0) flicker -= dt;
}

static const char *objective(void) {
    if (!breached) {
        switch (phase) {
        case 0: target_room = R("Roll call"); return "Report to Roll call for morning count.";
        case 1: target_room = carrying ? R("Kitchen") : R("Stores"); return carrying ? "Deliver the supply crate to the Kitchen." : "Pick up the supply crate in Stores.";
        case 2: target_room = R("Kitchen"); return "Deliver the supply crate to the Kitchen.";
        default: target_room = -1; return "Stay put. Something is wrong with the power.";
        }
    }
    if (!(g_flags & F_ID)) { target_room = r_watch; return "BREACH. Get an ID card: the Watch desk guard carried one."; }
    if (P.room >= 0 && map_room_def(P.room)->y >= 23 && !(g_flags & F_OVERRIDE)) { target_room = R("Checkpoint A"); return "Leave Light Containment through Checkpoint A (your ID opens it)."; }
    if (!(g_flags & F_OVERRIDE)) { target_room = r_vault; return "Get the override from the Vault in Heavy Containment."; }
    if (!(g_flags & F_POWER)) { target_room = r_gen; return "Restart the Generator in the power plant (Heavy Containment, southeast)."; }
    if (P.room >= 0 && map_room_def(P.room)->y >= 11) { target_room = R("Checkpoint B"); return "Power is back. Checkpoint B to the Entrance Zone is open."; }
    {
        V3 a = room_center(map_exit_rooms[0]), b = room_center(map_exit_rooms[1]);
        target_room = dist2d(P.pos, a) < dist2d(P.pos, b) ? map_exit_rooms[0] : map_exit_rooms[1];
    }
    return "Gates are live. Get out through Gate A (surface) or Gate B (rail).";
}

/* ---------------- facility events ---------------- */
static void facility_update(float dt) {
    int i;
    if (!breached) { prologue_update(dt); return; }
    if (alarm_voice >= 0 && (g_flags & F_POWER) && game_time - power_time > 30) { snd_stop(alarm_voice); alarm_voice = -1; }

    /* MTF Epsilon-11 deploy after power comes back (or after 10 minutes) */
    if (!mtf_spawned && ((g_flags & F_POWER && game_time - power_time > 25) || game_time > breach_at + 600)) {
        int r = R("Gate A - Surface"), k;
        mtf_spawned = 1;
        snd_play(S("mtf_announce"), 1, 0, 0);
        say("INTERCOM: Mobile Task Force unit Epsilon-11, designated Nine-Tailed Fox, has entered the facility.", 8);
        for (k = 0; k < 3; k++) { Npc *n = spawn(N_MTF, r, room_random_point(r, 1.0f)); if (n) n->think = k * 2; }
    }

    /* SCP-079: locks doors near the player and talks on the PA */
    s079_cd -= dt;
    if (s079_cd <= 0 && game_time > breach_at + 30) {
        s079_cd = 70 + frand() * 60;
        if (P.room >= 0 && rooms[P.room].ndoors) {
            int d = rooms[P.room].doors[rand() % rooms[P.room].ndoors], tries = 0;
            while (doors[d].type == E_HALL && tries++ < 12) d = rooms[P.room].doors[rand() % rooms[P.room].ndoors];
            if (doors[d].type == E_HALL) return;
            doors[d].target = 0; doors[d].lock079 = 10;
            snd_play_at(S("door_079"), doors[d].pos, 1, 25, 0);
            snd_play(S(rand() & 1 ? "s079_broadcast1" : "s079_broadcast2"), 0.7f, 0, 0);
            say("[the PA crackles - SCP-079 is in the door system]", 4);
            flicker = 1.5f;
        }
    }
    if (flicker > 0) flicker -= dt;

    /* tesla gate in the Heavy Containment hallway, live only with power */
    if ((g_flags & F_POWER) && r_tesla >= 0) {
        V3 c = room_center(r_tesla);
        float ph;
        tesla_t += dt;
        ph = fmodf(tesla_t, 4.0f);
        if (tesla_voice < 0) tesla_voice = snd_play_at(S("tesla_idle"), c, 0.5f, 15, 1);
        if (ph >= 2.0f && ph - dt < 2.0f) snd_play_at(S("tesla_windup"), c, 0.9f, 20, 0);
        if (ph >= 2.8f && ph - dt < 2.8f) snd_play_at(S("tesla_shock"), c, 1, 25, 0);
        {
            int vert = rooms[r_tesla].z1 - rooms[r_tesla].z0 > rooms[r_tesla].x1 - rooms[r_tesla].x0;   /* walked through north-south */
            #define TESLA_OFF(p) (vert ? fabsf((p).z - c.z) : fabsf((p).x - c.x))
            if (ph > 2.8f && ph < 3.3f && TESLA_OFF(P.pos) < 0.9f && P.room == r_tesla) kill_player("Electrocuted by the Tesla gate. Site security works as designed.");
            for (i = 0; i < nnpc; i++) if (ph > 2.8f && ph < 3.3f && npc[i].alive && npc[i].room == r_tesla && TESLA_OFF(npc[i].pos) < 0.9f && npc[i].hp < 1e8f) { npc[i].alive = 0; }
            #undef TESLA_OFF
        }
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

    /* ambience */
    amb_cd -= dt;
    if (amb_cd <= 0) {
        static const char *a[] = {"amb1", "amb2", "amb3", "amb4", "amb5", "horror1", "horror2", "horror3"};
        amb_cd = 18 + frand() * 25;
        snd_play(S(a[rand() % 8]), 0.35f, frand() - 0.5f, 0);
    }
}

/* ---------------- player ---------------- */
static void player_update(float dt) {
    V3 f = v3(sinf(P.yaw), 0, -cosf(P.yaw)), r = v3(cosf(P.yaw), 0, sinf(P.yaw)), mv = v3(0, 0, 0), old = P.pos;
    float speed, moved;
    int running;
    if (g_mouse_captured) {
        P.yaw += g_mouse_dx * mouse_sens;
        P.pitch = clampf(P.pitch - g_mouse_dy * mouse_sens, -1.45f, 1.45f);
    }
    if (g_keys['W']) mv = vadd(mv, f);
    if (g_keys['S']) mv = vsub(mv, f);
    if (g_keys['D']) mv = vadd(mv, r);
    if (g_keys['A']) mv = vsub(mv, r);
    P.crouched = g_keys[VK_CONTROL] || g_keys['C'];
    running = g_keys[VK_SHIFT] && P.stamina > 0.05f && !P.crouched && vlen(mv) > 0 && !carrying;
    speed = P.crouched ? 1.2f : running ? 4.6f : 2.5f;
    if (P.pd_timer > 0) speed *= 0.5f;
    P.stamina = clampf(P.stamina + (running ? -0.12f : 0.08f) * dt, 0, 1);
    if (vlen(mv) > 0) mv = vmul(vnorm(mv), speed * dt);
    P.pos = vadd(P.pos, mv);
    collide_move(&P.pos, 0.3f, 0);
    moved = dist2d(old, P.pos);
    P.noise = P.crouched ? 1.5f : running ? 16 : moved > 0 ? 6 : 0;
    if (moved > 0.0005f) {
        float ob = P.bob;
        P.bob += moved * 1.9f;
        if ((int)(ob / PI) != (int)(P.bob / PI)) {
            static const char *st[] = {"step1", "step2", "step3", "step4"}, *rn[] = {"run1", "run2", "run3"};
            if (P.room >= 0 && rooms[P.room].sector == 'P') snd_play(S(rand() & 1 ? "metal1" : "metal2"), running ? 0.5f : 0.3f, 0, 0);
            else if (!P.crouched) snd_play(S(running ? rn[rand() % 3] : st[rand() % 4]), running ? 0.5f : 0.3f, 0, 0);
        }
    }
    {
        int nr = room_at(P.pos);
        if (nr >= 0 && nr != P.room) {
            P.room = nr; rooms[nr].visited = 1; doors_crossed++;
            if (nr == map_exit_rooms[0] || nr == map_exit_rooms[1]) {
                state = ST_WIN; plat_set_mouse_capture(0);
                snd_play(S("door_open1"), 1, 0, 0);
            }
        }
    }
    /* blinking */
    P.blink -= dt / 9.0f;
    if (g_keys[VK_SPACE] || P.blink <= 0) { P.blink_closed = 0.18f; P.blink = 1; }
    if (P.blink_closed > 0) P.blink_closed -= dt;
    if (g_keys_hit['F']) { P.flashlight = !P.flashlight; snd_play(S("lightswitch"), 0.6f, 0, 0); }
    if (g_keys_hit['E']) interact();
    if (g_keys_hit['Q'] && P.room == r_914) use_914();
    if (g_keys_hit['H'] && P.medkits > 0 && P.hp < 100) { P.medkits--; P.hp = clampf(P.hp + 50, 0, 100); message("You patch yourself up."); snd_play(S("pickup"), 0.6f, 0, 0); }
    if (g_keys_hit['M'] || g_keys_hit[VK_TAB]) show_map = !show_map;
    /* gun */
    if (P.has_gun) {
        P.gun_cool -= dt;
        if (P.reload > 0) {
            P.reload -= dt;
            if (P.reload <= 0) { P.ammo = 50; P.mags--; }
        } else if (g_mouse_l && P.gun_cool <= 0 && showdoc < 0) player_shoot();
        if (g_keys_hit['R'] && P.reload <= 0 && P.mags > 0 && P.ammo < 50) { P.reload = 2.2f; snd_play(S("pickup2"), 0.8f, 0, 0); }
    }
    P.recoil = clampf(P.recoil - dt * 8, 0, 1);
    if (P.flash > 0) P.flash -= dt;
    if (P.hurt > 0) P.hurt -= dt * 1.5f;
    if (P.pd_timer > 0) {
        P.pd_timer -= dt;
        if (P.pd_timer <= 0) {   /* spat out somewhere else */
            int rr = rand() % nrooms;
            while (rooms[rr].sector == 'E' || rr == r_096) rr = rand() % nrooms;
            P.pos = room_center(rr); P.room = rr;
            message("You claw your way out of the dark... somewhere else in the site.");
        }
    }
    if (showdoc >= 0) { showdoc_timer -= dt; if (showdoc_timer <= 0 || g_keys_hit[VK_RETURN]) showdoc = -1; }
    if (P.hp < 30) { P.cough -= dt; if (P.cough <= 0) { P.cough = 4; snd_play(S("pl_heart"), 0.6f, 0, 0); } }
}

/* ---------------- drawing ---------------- */
static void draw_box(V3 lo, V3 hi, GLuint t) {
    V3 p[8]; int i;
    static const int f[6][4] = {{4,5,7,6},{1,0,2,3},{5,1,3,7},{0,4,6,2},{6,7,3,2},{0,1,5,4}};
    static const float n[6][3] = {{0,0,1},{0,0,-1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
    for (i = 0; i < 8; i++) p[i] = v3(i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z);
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_QUADS);
    for (i = 0; i < 6; i++) {
        glNormal3fv(n[i]);
        glTexCoord2f(0, 0); glVertex3f(p[f[i][0]].x, p[f[i][0]].y, p[f[i][0]].z);
        glTexCoord2f(1, 0); glVertex3f(p[f[i][1]].x, p[f[i][1]].y, p[f[i][1]].z);
        glTexCoord2f(1, 1); glVertex3f(p[f[i][2]].x, p[f[i][2]].y, p[f[i][2]].z);
        glTexCoord2f(0, 1); glVertex3f(p[f[i][3]].x, p[f[i][3]].y, p[f[i][3]].z);
    }
    glEnd();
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

static void draw_props_dynamic(void) {
    int i;
    float t = game_time;
    /* items */
    for (i = 0; i < nitems; i++) {
        Item *it = &items[i];
        V3 p = it->pos;
        if (it->taken || dist2d(p, P.pos) > 25) continue;
        glPushMatrix();
        glTranslatef(p.x, p.y, p.z);
        glRotatef(t * 40 + i * 30, 0, 1, 0);
        glColor3f(1, 1, 1);
        switch (it->kind) {
        case I_IDCARD: glColor3f(1.6f, 1.6f, 1.6f); draw_box(v3(-0.14f, 0, -0.09f), v3(0.14f, 0.015f, 0.09f), T_card); break;
        case I_OVERRIDE: glColor3f(1.5f, 0.6f, 0.5f); draw_box(v3(-0.09f, 0, -0.055f), v3(0.09f, 0.012f, 0.055f), T_paint); break;
        case I_P90: glRotatef(90, 0, 0, 1); glTranslatef(0.1f, 0, 0); glColor3f(1, 1, 1); model_draw(mp90, 0, 0, 1); break;
        case I_AMMO: draw_box(v3(-0.12f, 0, -0.04f), v3(0.12f, 0.05f, 0.04f), T_dark); break;
        case I_MEDKIT: glColor3f(1.4f, 1.4f, 1.4f); draw_box(v3(-0.15f, 0, -0.1f), v3(0.15f, 0.12f, 0.1f), T_paint); break;
        case I_DOC: draw_box(v3(-0.1f, 0, -0.14f), v3(0.1f, 0.006f, 0.14f), T_doc); break;
        case I_CRATE: glPopMatrix(); glPushMatrix(); glTranslatef(p.x, 0, p.z); draw_box(v3(-0.35f, 0, -0.25f), v3(0.35f, 0.45f, 0.25f), T_crate); break;
        }
        glPopMatrix();
    }
    /* generator lever */
    if (r_gen >= 0) {
        V3 c = room_center(r_gen);
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.15f, 0, c.z + 1.3f), v3(c.x + 0.15f, 1.1f, c.z + 1.6f), T_dark);
        glPushMatrix(); glTranslatef(c.x, 1.0f, c.z + 1.45f); glRotatef(gen_on ? 50.0f : -50.0f, 1, 0, 0);
        draw_box(v3(-0.03f, 0, -0.03f), v3(0.03f, 0.45f, 0.03f), T_hazard); glPopMatrix();
    }
    /* SCP-914 */
    if (r_914 >= 0) {
        V3 c = room_center(r_914);
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 3.5f, 0, c.z - 3.2f), v3(c.x - 1.5f, 2.2f, c.z - 1.6f), T_914);   /* intake */
        draw_box(v3(c.x + 1.5f, 0, c.z - 3.2f), v3(c.x + 3.5f, 2.2f, c.z - 1.6f), T_914);   /* output */
        draw_box(v3(c.x - 1.5f, 0.3f, c.z - 3.4f), v3(c.x + 1.5f, 2.6f, c.z - 2.2f), T_steel);
        glPushMatrix(); glTranslatef(c.x, 1.6f, c.z - 2.19f); glRotatef(-45.0f + s914_setting * 22.5f, 0, 0, 1);
        draw_box(v3(-0.03f, 0, 0), v3(0.03f, 0.35f, 0.05f), T_hazard); glPopMatrix();
    }
    /* SCP-012 */
    if (r_012 >= 0) {
        V3 c = vadd(room_center(r_012), v3(0, 0, -2.5f));
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.05f, 0, c.z - 0.05f), v3(c.x + 0.05f, 1.1f, c.z + 0.05f), T_dark);
        glColor3f(1.3f, 1.3f, 1.3f);
        draw_box(v3(c.x - 0.3f, 1.05f, c.z - 0.02f), v3(c.x + 0.3f, 1.45f, c.z + 0.02f), T_score);
    }
    /* SCP-035 on a pedestal */
    if (r_035 >= 0) {
        V3 c = room_center(r_035);
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.4f, 0, c.z - 0.4f), v3(c.x + 0.4f, 1.0f, c.z + 0.4f), T_steel);
        glColor3f(1.3f, 1.3f, 1.3f);
        draw_box(v3(c.x - 0.15f, 1.0f, c.z - 0.05f), v3(c.x + 0.15f, 1.38f, c.z + 0.05f), T_mask035);
    }
    /* SCP-079 terminal */
    if (r_079 >= 0) {
        V3 c = room_center(r_079);
        glColor3f(0.8f, 0.8f, 0.8f);
        draw_box(v3(c.x - 0.7f, 0, c.z - 3.8f), v3(c.x + 0.7f, 1.0f, c.z - 3.0f), T_dark);
        draw_box(v3(c.x - 0.5f, 1.0f, c.z - 3.7f), v3(c.x + 0.5f, 1.8f, c.z - 3.1f), T_dark);
        glColor3f(2.0f, 2.0f, 2.0f);
        draw_box(v3(c.x - 0.42f, 1.07f, c.z - 3.1f), v3(c.x + 0.42f, 1.72f, c.z - 3.08f), T_face079);
    }
    /* tesla gate: drawn in local space (passage along local x), turned to fit its hallway */
    if (r_tesla >= 0) {
        Room *T = &rooms[r_tesla];
        V3 c = room_center(r_tesla);
        int vert = T->z1 - T->z0 > T->x1 - T->x0;
        float hs = (vert ? T->x1 - T->x0 : T->z1 - T->z0) / 2, ph = fmodf(tesla_t, 4.0f);
        glPushMatrix();
        glTranslatef(c.x, 0, c.z);
        if (vert) glRotatef(90, 0, 1, 0);
        glColor3f(0.8f, 0.8f, 0.8f);
        draw_box(v3(-0.4f, 0, -hs), v3(0.4f, WALL_H, -hs + 0.6f), T_steel);
        draw_box(v3(-0.4f, 0, hs - 0.6f), v3(0.4f, WALL_H, hs), T_steel);
        draw_box(v3(-0.4f, WALL_H - 0.5f, -hs), v3(0.4f, WALL_H, hs), T_hazard);
        if ((g_flags & F_POWER) && ph > 2.8f && ph < 3.3f) {
            int k;
            glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glColor4f(0.5f, 0.7f, 1.0f, 0.8f);
            glBegin(GL_LINES);
            for (k = 0; k < 40; k++) {
                float z = -hs + 0.6f + frand() * (2 * hs - 1.2f);
                glVertex3f((frand() - 0.5f) * 0.3f, WALL_H - 0.5f, z);
                glVertex3f((frand() - 0.5f) * 0.3f, frand() * WALL_H, z + (frand() - 0.5f));
            }
            glEnd();
            glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
        }
        glPopMatrix();
    }
    /* vault shelf with the override */
    if (r_vault >= 0) {
        V3 c = room_center(r_vault);
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.8f, 0, c.z - 2.9f), v3(c.x + 0.8f, 0.98f, c.z - 2.1f), T_steel);
    }
    /* 106 corrosion under it */
}

static void draw_npcs(void) {
    int i;
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        float bright = 1.0f;
        if (dist2d(n->pos, P.pos) > 30) continue;
        if (n->kind == N_106 && !n->alive) continue;
        if (n->room >= 0 && !(g_flags & F_POWER)) bright = 0.9f;
        glPushMatrix();
        glTranslatef(n->pos.x, n->pos.y, n->pos.z);
        glRotatef(-n->yaw * DEG, 0, 1, 0);
        /* the human rigs from SCP:CB face +Z after conversion; the SCP rigs face -Z */
        if (n->model == mguard || n->model == mmtf || n->model == mclassd || n->model == m0492) glRotatef(180, 0, 1, 0);
        if (n->kind == N_173) { if (m173) { glRotatef(180, 0, 1, 0); glColor3f(1, 1, 1); model_draw(m173, 0, 0, bright); } else draw_173(); }
        else if (n->kind == N_106) {
            float rise = n->state == 1 ? clampf(n->timer / 3.0f, 0, 1) : 1;
            glColor4f(1, 1, 1, 1);
            /* corrosion puddle */
            glDisable(GL_LIGHTING);
            glColor3f(0.25f, 0.2f, 0.15f);
            draw_box(v3(-0.9f, 0.01f, -0.9f), v3(0.9f, 0.015f, 0.9f), T_tar);
            glEnable(GL_LIGHTING);
            glTranslatef(0, -1.9f * (1 - rise), 0);
            model_draw(n->model, model_clip(n->model, n->state == 1 ? "rise" : "walk"), n->anim, 0.8f);
        } else if (n->kind == N_CORPSE || (!n->alive && (n->kind == N_939 || n->kind == N_0492))) {
            GLuint keep = n->model->sub[0].tex;
            glRotatef(-90, 1, 0, 0);
            glTranslatef(0, -0.35f, 0.15f);
            if (n->skin) n->model->sub[0].tex = n->skin;
            g_model_tint[0] = n->tint[0]; g_model_tint[1] = n->tint[1]; g_model_tint[2] = n->tint[2];
            model_draw(n->model, model_clip(n->model, "idle"), 0, bright * 0.7f);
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
}

static void draw_viewmodel(void) {
    float bob = sinf(P.bob) * 0.012f, bob2 = fabsf(cosf(P.bob)) * 0.01f;
    float lower = P.reload > 0 ? sinf(clampf(P.reload / 2.2f, 0, 1) * PI) * 0.25f : 0;
    if (carrying) {
        glClear(GL_DEPTH_BUFFER_BIT);
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glTranslatef(0, -0.42f - bob2, -0.55f);
        glColor3f(1, 1, 1);
        draw_box(v3(-0.33f, -0.2f, -0.22f), v3(0.33f, 0.2f, 0.22f), T_crate);
        glPopMatrix();
        return;
    }
    if (!P.has_gun || !mp90) return;
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glTranslatef(0.17f + bob, -0.2f - bob2 - lower + P.recoil * 0.01f, -0.36f + P.recoil * 0.04f);
    glRotatef(P.recoil * 3, 1, 0, 0);
    glRotatef(vm_ry, 0, 1, 0);   /* model: barrel along X, height along Z */
    glRotatef(vm_rx, 1, 0, 0);
    glRotatef(vm_rz, 0, 0, 1);
    glColor3f(1, 1, 1);
    model_draw(mp90, 0, 0, 1.1f);
    glPopMatrix();
    glPushMatrix();
    glLoadIdentity();
    glTranslatef(0.17f + bob, -0.2f - bob2 - lower + P.recoil * 0.01f, -0.36f + P.recoil * 0.04f);
    if (P.flash > 0) {
        glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glColor4f(1, 0.85f, 0.5f, 0.9f);
        draw_box(v3(-0.05f, -0.04f, -0.42f), v3(0.05f, 0.06f, -0.34f), T_muzzle);
        glDisable(GL_BLEND); glEnable(GL_LIGHTING);
    }
    glPopMatrix();
}

static void setup_lights(void) {
    float amb[4], dif[4] = {0.95f, 0.92f, 0.82f, 1}, zero[4] = {0, 0, 0, 1}, pos[4] = {0, 0, 0, 1}, dir[3] = {0, 0, -1};
    float mat_d[4] = {0.9f, 0.9f, 0.9f, 1};
    float k = 1;
    if (g_flags & F_POWER) {
        ambient_fade = clampf(ambient_fade + 0.02f, 0, 1);
    } else ambient_fade = 0;
    if (!breached) k = 1;
    else if (!(g_flags & F_POWER)) k = 0;
    else k = ambient_fade;
    if (flicker > 0 && rand() % 3 == 0) k *= 0.2f;
    /* emergency lighting while the power is out, pulsing with the alarm */
    {
        float pulse = alarm_voice >= 0 ? 0.04f * (1 + sinf(game_time * 3.5f)) : 0;
        amb[0] = 0.16f + pulse + k * 0.86f; amb[1] = 0.05f + k * 0.95f; amb[2] = 0.045f + k * 0.95f; amb[3] = 1;
    }
    if (P.flash > 0) { amb[0] += 0.3f; amb[1] += 0.25f; amb[2] += 0.15f; }
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glEnable(GL_LIGHTING);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, mat_d);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    if (P.flashlight) {
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glLightfv(GL_LIGHT0, GL_POSITION, pos);
        glLightfv(GL_LIGHT0, GL_SPOT_DIRECTION, dir);
        glPopMatrix();
        glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT0, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT0, GL_SPECULAR, zero);
        glLightf(GL_LIGHT0, GL_SPOT_CUTOFF, 32);
        glLightf(GL_LIGHT0, GL_SPOT_EXPONENT, 10);
        glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 0.6f);
        glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.10f);
        glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0.012f);
        glEnable(GL_LIGHT0);
    } else glDisable(GL_LIGHT0);
}

static void draw_world(void) {
    V3 e = eye_pos();
    float fogc[4] = {0, 0, 0, 1};
    glViewport(0, 0, g_win_w, g_win_h);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(70, (double)g_win_w / g_win_h, 0.05, 60);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    if (P.pd_timer > 0) glRotatef(sinf(game_time * 3) * 8, 0, 0, 1);
    glRotatef(-P.pitch * DEG, 1, 0, 0);
    glRotatef(P.yaw * DEG, 0, 1, 0);
    glTranslatef(-e.x, -e.y, -e.z);
    glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fogc);
    glFogf(GL_FOG_START, (g_flags & F_POWER) ? 12 : 4); glFogf(GL_FOG_END, (g_flags & F_POWER) ? 34 : 22);
    setup_lights();
    world_draw(e, P.yaw);
    glDisable(GL_CULL_FACE);
    door_draw_all(eye_pos());
    draw_props_dynamic();
    draw_npcs();
    draw_viewmodel();
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
}

/* ---------------- HUD ---------------- */
static void bar(float x, float y, float w, float v, float r, float g, float b, const char *label) {
    draw_rect(x, y, w, 10, 0, 0, 0, 0.5f);
    draw_rect(x + 1, y + 1, (w - 2) * clampf(v, 0, 1), 8, r, g, b, 0.85f);
    draw_text(x, y - 14, 1.3f, label, 0.8f, 0.85f, 0.85f, 0.9f);
}

static void draw_map(void) {
    float cs, ox, oy;
    int i;
    char buf[64];
    cs = (g_win_w - 80.0f) / map_grid_w;
    if ((g_win_h - 130.0f) / map_grid_h < cs) cs = (g_win_h - 130.0f) / map_grid_h;
    ox = g_win_w / 2 - map_grid_w * cs / 2; oy = g_win_h / 2 - map_grid_h * cs / 2 + 10;
    draw_rect(0, 0, (float)g_win_w, (float)g_win_h, 0.03f, 0.05f, 0.08f, 0.85f);
    draw_text(ox, oy - 34, 2, "BLACKWATER - SITE 09", 1, 0.86f, 0.52f, 1);
    for (i = 0; i < nrooms; i++) {
        const MapRoom *m = map_room_def(i);
        float x = ox + m->x * cs, y = oy + m->y * cs, w = m->w * cs, h = m->h * cs;
        float k = rooms[i].visited ? 0.55f : 0.18f;
        float r = k, g = k, b = k;
        switch (m->id[0]) { case 'L': r *= 1.3f; break; case 'H': b *= 1.4f; break; case 'R': g *= 1.3f; break; case 'P': r *= 1.4f; g *= 1.2f; break; case 'E': b *= 1.5f; g *= 1.2f; break; }
        if (rooms[i].corridor) { r *= 0.8f; g *= 0.8f; b *= 0.8f; draw_rect(x, y, w, h, r, g, b, 0.9f); }
        else draw_rect(x + 1.5f, y + 1.5f, w - 3, h - 3, r, g, b, 0.95f);
        if (i == target_room) draw_rect(x + 3, y + 3, w - 6, h - 6, 0.9f, 0.75f, 0.3f, 0.35f + 0.25f * sinf(game_time * 5));
        if (i == P.room) draw_rect(x + w / 2 - 5, y + h / 2 - 5, 10, 10, 1, 0.75f, 0.3f, 1);
        if (!rooms[i].corridor && (rooms[i].visited || i == P.room)) draw_text(x + 3, y + 3, 0.8f, m->id, 1, 1, 1, 0.8f);
        if (m->token && !(g_flags & m->token)) draw_text(x + 3, y + h - 11, 0.8f, m->token == 1 ? "ID" : m->token == 2 ? "OVR" : "PWR", 1, 0.86f, 0.52f, 1);
        if (i == map_exit_rooms[0] || i == map_exit_rooms[1]) draw_text(x + 3, y + h - 11, 0.8f, "EXIT", 0.5f, 1, 0.7f, 1);
    }
    for (i = 0; i < ndoors; i++) {
        float x = ox + doors[i].pos.x / CELL * cs, y = oy + doors[i].pos.z / CELL * cs;
        int ok = door_usable(i, doors[i].a, g_flags, 1) || doors[i].type == E_OPEN;
        if (doors[i].type == E_HALL) continue;
        draw_rect(x - 2.5f, y - 2.5f, 5, 5, ok ? 0.5f : 1, ok ? 0.9f : 0.3f, ok ? 0.6f : 0.25f, 1);
    }
    sprintf(buf, "Doors crossed: %d", doors_crossed);
    draw_text(ox, oy + map_grid_h * cs + 8, 1.3f, buf, 0.7f, 0.8f, 0.85f, 1);
    draw_text(ox + 260, oy + map_grid_h * cs + 8, 1.3f, "[M] close map", 0.7f, 0.8f, 0.85f, 1);
}

static void draw_hud(void) {
    char buf[128];
    int what = 0, idx;
    const char *pr;
    float W = (float)g_win_w, H = (float)g_win_h;
    begin_2d();
    if (P.blink_closed > 0) draw_rect(0, 0, W, H, 0, 0, 0, 1);
    if (P.hurt > 0) draw_rect(0, 0, W, H, 0.6f, 0, 0, P.hurt * 0.35f);
    if (P.pd_timer > 0) draw_rect(0, 0, W, H, 0.15f, 0.08f, 0.02f, 0.6f);
    /* crosshair */
    draw_rect(W / 2 - 1, H / 2 - 1, 3, 3, 1, 1, 1, 0.6f);
    /* objectives strip like the Blackwater map */
    {
        static const char *g[] = {"ID CARD", "OVERRIDE", "POWER", "EXITS"};
        int on[4], k; float x = 12;
        on[0] = g_flags & 1; on[1] = (g_flags & 2) != 0; on[2] = (g_flags & 4) != 0; on[3] = (g_flags & 6) == 6;
        for (k = 0; k < 4; k++) {
            float w = text_width(g[k], 1.4f) + 12;
            draw_rect(x, 10, w, 20, on[k] ? 0.08f : 0.05f, on[k] ? 0.2f : 0.08f, on[k] ? 0.18f : 0.1f, 0.8f);
            draw_text(x + 6, 14, 1.4f, g[k], on[k] ? 0.54f : 0.6f, on[k] ? 0.97f : 0.68f, on[k] ? 0.8f : 0.75f, 1);
            x += w + 6;
        }
        if (P.room >= 0) { sprintf(buf, "%s / %s", map_room_def(P.room)->id, map_room_def(P.room)->name); draw_text(x + 10, 14, 1.4f, buf, 1, 0.86f, 0.52f, 1); }
    }
    {   /* current objective and a direction marker */
        const char *ob = objective();
        draw_rect(10, 36, text_width(ob, 1.4f) + 16, 20, 0, 0, 0, 0.55f);
        draw_text(18, 41, 1.4f, ob, 1, 1, 1, 1);
        if (target_room >= 0 && target_room != P.room) {
            V3 t = room_center(target_room), d = vsub(t, P.pos);
            float a = atan2f(d.x, -d.z) - P.yaw, cx = W / 2, cy = 80;
            char dist[32];
            glBindTexture(GL_TEXTURE_2D, tex_white);
            glPushMatrix(); glTranslatef(cx, cy, 0); glRotatef(a * DEG, 0, 0, 1);
            glColor4f(1, 0.86f, 0.52f, 0.9f);
            glBegin(GL_TRIANGLES); glVertex2f(0, -16); glVertex2f(10, 10); glVertex2f(-10, 10); glEnd();
            glPopMatrix();
            sprintf(dist, "%s  %dm", map_room_def(target_room)->id, (int)vlen(d));
            draw_text(cx - text_width(dist, 1.3f) / 2, cy + 18, 1.3f, dist, 1, 0.86f, 0.52f, 0.9f);
        }
    }
    bar(14, H - 70, 160, P.blink, 0.85f, 0.85f, 0.85f, "BLINK [SPACE]");
    bar(14, H - 40, 160, P.stamina, 0.4f, 0.8f, 0.5f, "STAMINA");
    bar(190, H - 40, 120, P.hp / 100, 0.85f, 0.25f, 0.2f, "HEALTH");
    if (P.medkits) { sprintf(buf, "First aid x%d [H]", P.medkits); draw_text(190, H - 72, 1.3f, buf, 0.9f, 0.9f, 0.9f, 1); }
    if (P.has_gun) {
        sprintf(buf, P.reload > 0 ? "RELOADING" : "P90  %d / %d", P.ammo, P.mags * 50);
        draw_text(W - text_width(buf, 2) - 16, H - 36, 2, buf, 1, 0.9f, 0.7f, 1);
    }
    if (P.flashlight) draw_text(W - 120, H - 60, 1.2f, "FLASHLIGHT [F]", 0.8f, 0.8f, 0.6f, 0.8f);
    pr = interact_prompt(&what, &idx);
    if (pr) draw_text(W / 2 - text_width(pr, 1.6f) / 2, H / 2 + 30, 1.6f, pr, 1, 1, 1, 0.95f);
    if (msg_timer > 0) draw_text(W / 2 - text_width(msg, 1.5f) / 2, H - 110, 1.5f, msg, 1, 0.95f, 0.8f, clampf(msg_timer, 0, 1));
    if (sub_timer > 0) {
        draw_rect(W / 2 - text_width(sub, 1.5f) / 2 - 8, H - 150, text_width(sub, 1.5f) + 16, 22, 0, 0, 0, 0.6f * clampf(sub_timer, 0, 1));
        draw_text(W / 2 - text_width(sub, 1.5f) / 2, H - 145, 1.5f, sub, 0.9f, 0.9f, 1, clampf(sub_timer, 0, 1));
    }
    if (showdoc >= 0) {
        draw_rect(W / 2 - 230, H / 2 - 120, 460, 220, 0.9f, 0.88f, 0.8f, 0.97f);
        draw_text(W / 2 - 215, H / 2 - 105, 1.6f, docs[showdoc], 0.1f, 0.1f, 0.12f, 1);
        draw_text(W / 2 - 215, H / 2 + 80, 1.2f, "[ENTER] close", 0.3f, 0.3f, 0.3f, 1);
    }
    if (show_map) draw_map();
    end_2d();
}

static void draw_center_screen(const char *title, const char *body, float r, float g, float b) {
    float W = (float)g_win_w, H = (float)g_win_h;
    begin_2d();
    draw_rect(0, 0, W, H, 0, 0, 0, 0.75f);
    draw_text(W / 2 - text_width(title, 4) / 2, H * 0.25f, 4, title, r, g, b, 1);
    draw_text(W / 2 - text_width("x", 1.6f) * 30, H * 0.25f + 70, 1.6f, body, 0.85f, 0.88f, 0.9f, 1);
    end_2d();
}

static void draw_title(void) {
    float W = (float)g_win_w, H = (float)g_win_h;
    begin_2d();
    draw_rect(0, 0, W, H, 0.035f, 0.06f, 0.08f, 1);
    draw_text(W / 2 - text_width("/// BLACKWATER", 5) / 2, H * 0.16f, 5, "/// BLACKWATER", 1, 0.86f, 0.52f, 1);
    draw_text(W / 2 - text_width("SITE 09 - CONTAINMENT BREACH", 2) / 2, H * 0.16f + 60, 2, "SITE 09 - CONTAINMENT BREACH", 0.7f, 0.8f, 0.85f, 1);
    draw_text(W / 2 - 230, H * 0.42f, 1.6f,
        "You are D-0917, a Class-D at Site-09. It is an ordinary\n"
        "morning: count, chores, staff on their rounds. Follow the\n"
        "objective line and the arrow at the top of the screen.\n"
        "When it goes wrong, get an ID card, the vault override and\n"
        "the generator, then leave by the rail platform or the surface.\n\n"
        "WASD move   SHIFT run   CTRL crouch   SPACE blink\n"
        "E use   Q run SCP-914   F flashlight   M map\n"
        "LMB fire   R reload   H first aid   ESC pause\n"
        "ALT+ENTER / F11 fullscreen", 0.85f, 0.88f, 0.9f, 1);
    draw_text(W / 2 - text_width("Press ENTER to begin", 2) / 2, H * 0.82f, 2, "Press ENTER to begin", 1, 1, 1, 0.6f + 0.4f * sinf(game_time * 3));
    draw_text(W / 2 - text_width("B - skip straight to the breach", 1.4f) / 2, H * 0.82f + 30, 1.4f, "B - skip straight to the breach", 0.7f, 0.75f, 0.8f, 1);
    draw_text(8, H - 18, 1.1f, "SCP Foundation material CC BY-SA 3.0. Models & sounds from SCP - Containment Breach (CC BY-SA 3.0). See CREDITS.txt", 0.5f, 0.55f, 0.6f, 1);
    end_2d();
}

/* ---------------- test automation (screenshots under wine) ---------------- */
static void save_tga(const char *name) {
    int w = g_win_w, h = g_win_h, i;
    unsigned char *px = (unsigned char *)malloc(w * h * 3), hdr[18];
    FILE *f;
    char path[300];
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px);
    for (i = 0; i < w * h; i++) { unsigned char t = px[i*3]; px[i*3] = px[i*3+2]; px[i*3+2] = t; }
    memset(hdr, 0, 18); hdr[2] = 2; hdr[12] = w & 255; hdr[13] = w >> 8; hdr[14] = h & 255; hdr[15] = h >> 8; hdr[16] = 24;
    sprintf(path, "%s", name);
    f = fopen(path, "wb");
    if (f) { fwrite(hdr, 1, 18, f); fwrite(px, 1, w * h * 3, f); fclose(f); }
    free(px);
}

/* script: "room:L11 yaw:90 pitch:-10 frames:40 shot:a.tga ;room:... ;" */
static void run_test(void) {
    static const char *cur;
    static int wait = -1;
    char tok[64], shot[64] = "";
    if (!cur) cur = g_test_script;
    if (wait > 0) { wait--; return; }
    if (wait == 0) { wait = -1; }
    while (*cur == ' ' || *cur == ';') cur++;
    if (!*cur) { g_quit = 1; return; }
    while (*cur && *cur != ';') {
        int n = 0;
        while (*cur == ' ') cur++;
        while (*cur && *cur != ' ' && *cur != ';' && n < 63) tok[n++] = *cur++;
        tok[n] = 0;
        if (!strncmp(tok, "room:", 5)) { int r = room_by_id(tok + 5); if (r >= 0) { P.room = r; P.pos = room_center(r); rooms[r].visited = 1; } }
        else if (!strncmp(tok, "dx:", 3)) P.pos.x += (float)atof(tok + 3);
        else if (!strncmp(tok, "dz:", 3)) P.pos.z += (float)atof(tok + 3);
        else if (!strncmp(tok, "yaw:", 4)) P.yaw = (float)atof(tok + 4) / DEG;
        else if (!strncmp(tok, "pitch:", 6)) P.pitch = (float)atof(tok + 6) / DEG;
        else if (!strncmp(tok, "power", 5)) { g_flags |= F_POWER; gen_on = 1; power_time = game_time; }
        else if (!strncmp(tok, "flags:", 6)) g_flags = atoi(tok + 6);
        else if (!strncmp(tok, "gun", 3)) { P.has_gun = 1; P.ammo = 50; }
        else if (!strncmp(tok, "fire", 4)) { P.gun_cool = 0; player_shoot(); }
        else if (!strncmp(tok, "map", 3)) show_map = 1;
        else if (!strncmp(tok, "nomap", 5)) show_map = 0;
        else if (!strncmp(tok, "title", 5)) state = ST_TITLE;
        else if (!strncmp(tok, "play", 4)) state = ST_PLAY;
        else if (!strncmp(tok, "nolight", 7)) P.flashlight = 0;
        else if (!strncmp(tok, "open", 4)) { int d; for (d = 0; d < ndoors; d++) doors[d].target = doors[d].open = 1; }
        else if (!strncmp(tok, "npc:", 4)) { int k = atoi(tok + 4); V3 p = vadd(P.pos, vmul(v3(sinf(P.yaw), 0, -cosf(P.yaw)), 3.5f)); int j; for (j = 0; j < nnpc; j++) if (npc[j].kind == k) { npc[j].pos = p; npc[j].room = P.room; npc[j].alive = 1; npc[j].yaw = P.yaw + PI; npc[j].state = 0; break; } }
        else if (!strncmp(tok, "vm:", 3)) sscanf(tok + 3, "%f,%f,%f", &vm_rx, &vm_ry, &vm_rz);
        else if (!strncmp(tok, "spawn:", 6)) { int k = atoi(tok + 6); V3 p = vadd(P.pos, vmul(v3(sinf(P.yaw), 0, -cosf(P.yaw)), 3.0f)); Npc *q = spawn(k, P.room, p); if (q) { q->yaw = P.yaw + PI; q->kind = k; q->state = 99; } }
        else if (!strncmp(tok, "clear", 5)) { int j; for (j = 0; j < nnpc; j++) if (npc[j].kind != N_106) npc[j].alive = 0, npc[j].pos = v3(-100, 0, -100); }
        else if (!strncmp(tok, "breach", 6)) { breach_at = game_time + 0.01f; phase = 3; }
        else if (!strncmp(tok, "time:", 5)) game_time = (float)atof(tok + 5);
        else if (!strncmp(tok, "frames:", 7)) wait = atoi(tok + 7);
        else if (!strncmp(tok, "shot:", 5)) strcpy(shot, tok + 5);
    }
    if (shot[0]) { test_shots++; strcpy((char *)tok, shot); }
    {
        static char pending[64];
        if (shot[0]) strcpy(pending, shot);
        (void)pending;
    }
    if (shot[0]) {
        /* render first, then capture next frame */
        static char last[64];
        strcpy(last, shot);
        game_frame(0.0001f);
        save_tga(last);
    }
}

/* ---------------- frame ---------------- */
void game_frame(float dt) {
    static int in_test;
    if (g_test_script && !in_test) { in_test = 1; run_test(); in_test = 0; test_frame++; }
    if (state == ST_TITLE) {
        game_time += dt;
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glViewport(0, 0, g_win_w, g_win_h);
        draw_title();
        if (g_keys_hit[VK_RETURN]) new_game();
        else if (g_keys_hit['B']) { new_game(); breach_at = game_time + 0.5f; phase = 3; }
        if (g_keys_hit[VK_ESCAPE]) g_quit = 1;
        return;
    }
    if (state == ST_PLAY) {
        if (g_keys_hit[VK_ESCAPE]) { if (show_map) show_map = 0; else { state = ST_PAUSE; plat_set_mouse_capture(0); } }
        if (g_mouse_l_hit && !g_mouse_captured) plat_set_mouse_capture(1);
        game_time += dt;
        if (msg_timer > 0) msg_timer -= dt;
        if (sub_timer > 0) sub_timer -= dt;
        player_update(dt);
        doors_update(dt);
        update_npcs(dt);
        facility_update(dt);
    } else if (state == ST_PAUSE) {
        if (g_keys_hit[VK_ESCAPE] || g_keys_hit[VK_RETURN]) { state = ST_PLAY; plat_set_mouse_capture(1); }
        if (g_keys_hit['Q']) g_quit = 1;
        if (g_keys_hit[VK_OEM_PLUS] || g_keys_hit[VK_ADD]) mouse_sens *= 1.15f;
        if (g_keys_hit[VK_OEM_MINUS] || g_keys_hit[VK_SUBTRACT]) mouse_sens /= 1.15f;
    } else if (state == ST_DEAD || state == ST_WIN) {
        if (g_keys_hit['R'] || g_keys_hit[VK_RETURN]) { new_game(); return; }
        if (g_keys_hit[VK_ESCAPE]) { state = ST_TITLE; snd_stop_all(); }
    }
    snd_listener(eye_pos(), P.yaw);
    snd_update();
    draw_world();
    draw_hud();
    if (state == ST_PAUSE) {
        char b[256];
        sprintf(b, "ESC / ENTER  resume\nQ            quit to desktop\n+ / -        mouse sensitivity (%.4f)\nALT+ENTER    fullscreen", mouse_sens);
        draw_center_screen("PAUSED", b, 1, 0.86f, 0.52f);
    } else if (state == ST_DEAD) {
        char b[400];
        sprintf(b, "%s\n\nTime survived: %d:%02d\n\nR restart     ESC title", death_cause, (int)game_time / 60, (int)game_time % 60);
        draw_center_screen("YOU DIED", b, 0.9f, 0.25f, 0.2f);
    } else if (state == ST_WIN) {
        char b[400];
        sprintf(b, "You got out through the %s.\n\nTime: %d:%02d   Rooms crossed: %d   Documents read: %d/%d\n\nR play again     ESC title",
                map_room_def(P.room)->name, (int)game_time / 60, (int)game_time % 60, doors_crossed,
                __builtin_popcount(P.docs), NDOCS);
        draw_center_screen("ESCAPED", b, 0.5f, 1, 0.75f);
    }
}
