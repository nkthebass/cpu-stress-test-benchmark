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
} Player;
static Player P;
static float game_time, power_time = -1;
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
    int script;               /* part of the opening scene */
} Npc;
#define MAX_NPC 64
static Npc npc[MAX_NPC];
static int nnpc;
static Model *m173, *m049, *m096, *m106, *m939, *mmtf, *mguard, *mclassd, *m0492, *mp90;
enum { SC_NONE, SC_ESCORT, SC_DA, SC_DB, SC_RESEARCHER };
static Npc *n173, *n096, *n049, *n106;

typedef struct { int kind; V3 pos; int taken; int room; int val; } Item;
enum { I_CARD, I_SNAV, I_P90, I_AMMO, I_MEDKIT, I_DOC, I_PILL };
#define MAX_ITEMS 96
static Item items[MAX_ITEMS]; static int nitems;

static GLuint T_scientist, T_crate, T_stone, T_rebar, T_paint, T_orange, T_skin, T_score, T_mask035, T_914, T_card, T_doc, T_muzzle, T_glow, T_steel, T_dark, T_tar, T_hazard, T_monitor, T_face079, T_light, T_flesh;

/* fixed places */
static int r_gen, r_096, r_106, r_049, r_173, r_obs173, r_012, r_035, r_914, r_079, r_tesla, r_controls, r_1162, r_chkA, r_chkB, r_obs049, r_chief;
static int door_cell, door_173, door_049;
static V3 esc_point;
static int gen_on, tesla_vert;
static float tesla_t; static int tesla_voice = -1;
static int amb_voice = -1, alarm_voice = -1, s096_voice = -1, s106_voice = -1;
static float amb_cd, s079_cd, s106_cd, mtf_cd, flicker, alarm_left, s035_cd;
static int mtf_spawned;
static int r_maint, r_exciter, door_096w, exciter_on, r_l4, r_l5;
/* SCP-173 after the test: 0 not met again yet, 1 met; cd until it may turn up again */
static int s173_met, s173_hcz; static float s173_cd, s173_unseen; static int last_room = -1, pd_from = -1;
/* SCP-914 */
static int s914_setting = 3;   /* 0 rough .. 4 very fine */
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
static V3 eye_pos(void) { return v3(P.pos.x, (P.crouched ? 0.95f : 1.62f) + sinf(P.bob * 2) * 0.03f, P.pos.z); }
static V3 fwd3(void) { return v3(sinf(P.yaw) * cosf(P.pitch), sinf(P.pitch), -cosf(P.yaw) * cosf(P.pitch)); }
static int test_has(const char *k) { return g_test_script && strstr(g_test_script, k) != NULL; }
static int zone_of(int r) { int y; if (r < 0) return -1; y = map_room_def(r)->y; return y <= 12 ? 0 : y <= 28 ? 1 : 2; }   /* 0 EZ 1 HCZ 2 LCZ */
static int east_half(int r) { return r >= 0 && zone_of(r) == 1 && map_room_def(r)->x >= 23; }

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
static void kill_npc(Npc *v) { v->alive = 0; v->kind = N_CORPSE; v->script = 0; }
static Item *add_item(int kind, int room, V3 pos, int val) {
    if (nitems >= MAX_ITEMS) return NULL;
    items[nitems].kind = kind; items[nitems].room = room; items[nitems].pos = pos; items[nitems].taken = 0; items[nitems].val = val;
    return &items[nitems++];
}

/* a room by id ("L4") or by its full name ("Watch desk") */
static int R(const char *id) {
    int i = room_by_id(id);
    if (i >= 0) return i;
    for (i = 0; i < nrooms; i++) if (!strcmp(map_room_def(i)->name, id)) return i;
    return -1;
}
static V3 at(const char *room, float dx, float y, float dz) { int r = R(room); V3 c = room_center(r < 0 ? 0 : r); return v3(c.x + dx, y, c.z + dz); }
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
    s173_met = 0; s173_hcz = 0; s173_cd = 0; s173_unseen = 0; last_room = P.room;
    s914_kind = -1; s914_run = 0; s914_setting = 2; s1162_cd = 0; exciter_on = 0;
    show_map = 0; showdoc = -1; msg_timer = sub_timer = 0; arrow_on = 0;
    snd_stop_all(); amb_voice = alarm_voice = s096_voice = s106_voice = tesla_voice = -1;
    for (i = 0; i < ndoors; i++) { doors[i].open = doors[i].target = doors[i].type == E_HALL; doors[i].broken = 0; doors[i].lock079 = 0; doors[i].autoclose = 0; doors[i].script_lock = 0; }
    for (i = 0; i < nrooms; i++) rooms[i].visited = 0;
    rooms[P.room].visited = 1;
    nnpc = 0; nitems = 0;

    r_gen = R("Generator"); r_096 = R("SCP-096 containment"); r_106 = R("SCP-106 Pressure pit"); r_049 = R("SCP-049 chamber");
    r_173 = R("SCP-173 chamber"); r_obs173 = R("Observation 173"); r_012 = R("SCP-012 room"); r_035 = R("SCP-035 chamber");
    r_914 = R("Lab 02 - SCP-914"); r_079 = R("SCP-079 chamber"); r_tesla = R("Tesla gate"); r_controls = R("Containment Controls");
    r_1162 = R("SCP-1162 room"); r_chkA = R("Checkpoint A"); r_chkB = R("Checkpoint B"); r_obs049 = R("Observation 049"); r_chief = R("Security chief");
    r_maint = R("H23"); r_exciter = R("Exciter room");
    door_096w = -1;
    for (i = 0; i < rooms[r_096].ndoors; i++) { int d = rooms[r_096].doors[i]; if (doors[d].pos.x < room_center(r_096).x) door_096w = d; }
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
    item_in(I_SNAV, "Admin offices", 1.5f, 0.82f, -3.0f, 1);
    item_in(I_MEDKIT, "Clinic", 1, 0.55f, -2.3f, 0);
    item_in(I_MEDKIT, "Clinic", -1, 0.02f, 2.0f, 0);
    item_in(I_MEDKIT, "Medical bay", 0, 0.02f, 1.5f, 0);
    item_in(I_MEDKIT, "Supply room", 0, 0.02f, 1.0f, 0);
    item_in(I_MEDKIT, "Infirmary", 0, 0.55f, -2.3f, 0);
    item_in(I_PILL, "Specimens", -1, 0.02f, -1.5f, 0);
    item_in(I_AMMO, "Security wing", 1, 0.02f, 1, 0);
    item_in(I_AMMO, "Heavy armory", 1, 0.02f, 0, 0);
    item_in(I_AMMO, "Heavy armory", -1, 0.02f, 0, 0);
    item_in(I_P90, "Armory", 0, 0.02f, 1.5f, 0);
    item_in(I_AMMO, "Armory", 1, 0.02f, 0, 0);
    item_in(I_AMMO, "Security HQ", -2, 0.02f, 1.5f, 0);
    {   /* the Level 5 card is in one of the senior offices; which one changes every run */
        static const char *c5[] = {"Security chief", "Director's office", "Security HQ", "Server room"};
        int k = rand() % 4;
        r_l5 = R(c5[k]);
        item_in(I_CARD, c5[k], -1.2f, 0.82f, -1.8f, 5);
        corpse(r_l5, at(c5[k], 0.8f, 0, 0.6f), 0);
        item_in(I_DOC, c5[(k + 1) % 4], 0.5f, 0.02f, 0.5f, DCARD);
    }

    amb_voice = snd_play(S("amb_vent"), 0.25f, 0, 1);
    state = ST_PLAY;
    plat_set_mouse_capture(1);
}

void game_init(void) {
    static const char *preload[] = {"step1","step2","step3","step4","run1","run2","run3","metal1","metal2","door_open1","door_open2","door_close1","door_close2","heavy_open","heavy_close","door_error","keycard","keycard_bad","button","lever","pickup","pickup2","alarm","alarm2","gunshot","gunshot2","bullet_hit","bullet_miss","bodyfall","generator","lightswitch","s173_drag","s173_rattle","s173_snap1","s173_snap2","s173_snap3","s106_laugh","s106_breath","s106_corrode1","s106_decay","s106_wall","s049_spot1","s049_spot2","s049_spot3","s049_search1","s049_search2","s049_kidnap","s0492_breath","s096_cry","s096_trigger","s939_lure1","s939_lure2","s939_lure3","s939_alert","s939_attack","s079_broadcast1","s079_broadcast2","door_079","mtf_announce","mtf_spot1","mtf_spot2","mtf_stop1","mtf_classd","mtf_search1","mtf_search2","mtf_lost","mtf_terminated","pl_damage1","pl_damage2","pl_breath","pl_heart","amb1","amb2","amb3","amb4","amb5","amb_vent","amb_drone","horror1","horror2","horror3","horror4","blackout","tesla_idle","tesla_windup","tesla_shock","siren","s012_speech","s914_open","s914_close","s914_refine","s914_use","light1","light2","light3","intro_horror","door_sparks","hiss","pl_cough","mtf_beep", NULL};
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

/* put SCP-173 in a hallway some way off, out of sight, preferably ahead of the player */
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
    if (n->state == 7) {            /* lingering in the observation booth after the test */
        if (!seen) { s173_unseen += dt; if (s173_unseen > 0.15f) { n->state = 8; n->pos = v3(-500, 0, -500); n->room = -1; s173_cd = 1e9f; } }
        else s173_unseen = 0;
        return;
    }
    if (n->state == 8) return;      /* somewhere else in the site */
    /* it wanders off when it has lost you for a while */
    if (!seen && d > 45) { s173_unseen += dt; if (s173_unseen > 40) { n->state = 8; n->pos = v3(-500, 0, -500); n->room = -1; s173_cd = 120 + frand() * 100; return; } }
    else s173_unseen = 0;
    /* anyone else standing next to it while you aren't watching */
    if (!seen) {
        int k;
        for (k = 0; k < nnpc; k++) {
            Npc *v = &npc[k];
            if (!v->alive || (v->kind != N_STAFF && v->kind != N_CLASSD && v->kind != N_GUARD)) continue;
            if (dist2d(v->pos, n->pos) < 3.0f && frand() < dt) {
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
            static const char *st[] = {"horror1", "horror2", "horror3", "horror4"};
            snd_play(S(st[rand() % 4]), 0.8f, 0, 0);
            snd_play_at(S("s173_rattle"), n->pos, 1, 30, 0);
            warn_cd = 45;
        }
        if (seen) { if (n->timer > 0) n->timer = 0; if (n->voice >= 0) { snd_stop(n->voice); n->voice = -1; } return; }
        n->timer += dt;
        {
            float sp = closing ? 9.0f : 2.2f;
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

static void update_106(Npc *n, float dt) {
    if (!n->alive) {
        s106_cd -= dt;
        if (s106_cd <= 0 && P.room >= 0 && P.pd_timer <= 0 && intro == IN_FREE) {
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
        if (l > 0.1f) n->pos = vadd(n->pos, vmul(d, 1.45f * dt / l));  /* through walls */
        if (l < 0.9f && P.pd_timer <= 0) {
            snd_play(S("s106_corrode1"), 1, 0, 0);
            hurt(35, "SCP-106 dragged you into its pocket dimension.");
            if (state == ST_PLAY) { P.pd_timer = 4; pd_from = P.room; }
            n->alive = 0; s106_cd = frand() < 0.5f ? 240 + frand() * 180 : 420 + frand() * 300;
        }
        if (n->timer > 55 || dist2d(n->pos, P.pos) > 40) { n->alive = 0; s106_cd = 300 + frand() * 300; snd_play_at(S("s106_wall"), n->pos, 1, 20, 0); }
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
        npc_goto(n, n->target, 1.75f, dt);
        if (sees && n->voice_cd <= 0) {
            static const char *v[] = {"s049_spot1", "s049_spot2", "s049_spot3"};
            npc_voice(n, v[rand() % 3], 1, 22); n->voice_cd = 9;
            if (!n->seen_player) say("SCP-049: \"Ah. Another one. I sense the Pestilence in you. Hold still.\"", 4);
            n->seen_player = 1;
        }
        if (!sees) { n->timer -= dt; if (n->timer <= 0) { n->state = 0; if (n->voice_cd <= 0) { npc_voice(n, "s049_search1", 1, 20); n->voice_cd = 12; } } }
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
            if (d < 6) n->yaw += clampf(angdiff(atan2f(P.pos.x - n->pos.x, -(P.pos.z - n->pos.z)), n->yaw), -2 * dt, 2 * dt);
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
        if (n->kind == N_MTF) {   /* hunt: each soldier searches a different room near where you are */
            n->think -= dt;
            if (n->think <= 0 && P.room >= 0) {
                int tries, pick = P.room;
                n->think = 9 + frand() * 8;
                for (tries = 0; tries < 60; tries++) { int q = rand() % nrooms; if (dist2d(room_center(q), P.pos) < 28 && zone_of(q) == zone_of(P.room)) { pick = q; break; } }
                n->target = room_random_point(pick, 1.2f);
                if (n->voice_cd <= 0 && dist2d(n->pos, P.pos) < 35) { npc_voice(n, rand() & 1 ? "mtf_search1" : "mtf_search2", 1, 25); n->voice_cd = 15; }
            }
            n->clip = model_clip(n->model, "walk");
            npc_goto(n, n->target, 1.9f, dt);
        } else if (n->nroute) {   /* surviving guards keep walking their beat */
            if (n->think <= 0) { n->think = 5 + frand() * 5; n->target = room_random_point(n->route[n->ridx], 1.5f); n->ridx = (n->ridx + 1) % n->nroute; }
            if (npc_goto(n, n->target, 1.4f, dt)) { n->think -= dt; n->clip = model_clip(n->model, "idle"); }
            else n->clip = model_clip(n->model, "walk");
        }
    }
}

static void update_script_npc(Npc *n, float dt);

static void update_npcs(float dt) {
    int i;
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        V3 before = n->pos;
        float fd = dist2d(n->pos, P.pos);
        if (n->kind == N_106) { update_106(n, dt); n->anim += dt; continue; }
        if (n->kind == N_CORPSE && n->rise_at > 0 && game_time > n->rise_at) {
            /* SCP-049's "cure" takes effect */
            n->rise_at = 0; n->kind = N_0492; n->alive = 1; n->hp = 60; n->state = 0;
            n->model = mclassd; n->skin = 0; n->tint[0] = 0.55f; n->tint[1] = 0.68f; n->tint[2] = 0.5f;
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
                if (n->kind == N_CORPSE && n->model == mmtf) add_item(I_AMMO, n->room, v3(n->pos.x + 0.5f, 0.02f, n->pos.z), 0); }
        } else if (n->kind == N_173) snd_play_at(S("s173_rattle"), n->pos, 0.6f, 10, 0);
    }
}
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
    case I_MEDKIT: if (!P.medkits) return; P.medkits--; s914_val = 0; break;
    case I_AMMO: if (!P.mags) return; P.mags--; s914_val = 0; break;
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
        else if (s == 2) { out914(I_MEDKIT, 0, 0); strcpy(b, "1:1: a first aid kit from a different supplier."); }
        else if (s == 3) { out914(I_MEDKIT, 0, -0.4f); out914(I_MEDKIT, 0, 0.4f); strcpy(b, "FINE: two compact first aid kits."); }
        else { if (r < 0.5f) { out914(I_PILL, 0, 0); strcpy(b, "VERY FINE: a single red pill. It looks very much like SCP-500."); } else strcpy(b, "VERY FINE: a jar of something that is still moving."); }
        break;
    case I_AMMO:
        if (s <= 1) strcpy(b, "Loose brass and springs.");
        else if (s == 2) { out914(I_AMMO, 0, 0); strcpy(b, "1:1: one P90 magazine."); }
        else if (s == 3) { out914(I_AMMO, 0, -0.3f); out914(I_AMMO, 0, 0.3f); strcpy(b, "FINE: two magazines, oddly light."); }
        else { if (r < 0.5f) { out914(I_AMMO, 0, -0.4f); out914(I_AMMO, 0, 0); out914(I_AMMO, 0, 0.4f); strcpy(b, "VERY FINE: three magazines."); } else strcpy(b, "VERY FINE: a single bullet the size of your arm."); }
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
static V3 hole_pt(void) { return v3(room_center(r_1162).x, 0, rooms[r_1162].z0 + 0.5f); }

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
    if (P.room == r_035 && dist2d(P.pos, room_center(r_035)) < 2.0f) { *what = 4; return "[E] Put on the mask"; }
    if (P.room == r_1162 && near_pt(hole_pt(), 1.6f)) { *what = 9; return "[E] Reach into the hole"; }
    i = nearest_door(1.3f);
    if (i >= 0) { *what = 5; *idx = i; return doors[i].open > 0.5f ? "[E] Close door" : "[E] Open door"; }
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
        case I_CARD: { char b[120]; P.card = it->val; sprintf(b, "Level %d keycard.%s", P.card, P.card < 3 ? " Doors marked up to that level open for you." : ""); message(b); } break;
        case I_SNAV: P.snav = it->val; message(P.snav > 1 ? "S-NAV Ultimate: the map [M] also shows what is moving." : "S-NAV. Press [M] for the site map."); break;
        case I_P90: P.has_gun = 1; P.ammo = 50; message("FN P90 - 50 rounds. [LMB] fire, [R] reload."); break;
        case I_AMMO: P.mags++; message("P90 magazine."); break;
        case I_MEDKIT: P.medkits++; message("First aid kit. [H] to use."); break;
        case I_PILL: P.pills++; message("SCP-500. [H] uses it when you are badly hurt."); break;
        case I_DOC: showdoc = it->val; showdoc_timer = 14; P.docs |= 1 << showdoc; break;
        }
    } else if (what == 2 && !exciter_on) {
        snd_play(S("lever"), 0.8f, 0, 0); snd_play(S("door_error"), 0.7f, 0, 0);
        message("The generator won't turn over. Its field exciter is offline - prime it in the Exciter room.");
    } else if (what == 2) {
        gen_on = 1; g_flags |= F_POWER; power_time = game_time;
        snd_play(S("lever"), 1, 0, 0);
        snd_play(S("generator"), 1, 0, 0);
        say(g_flags & F_UNLOCKED ? "PA: Main power restored. Checkpoint B is open." : "PA: Main power restored. Heavy Containment remains in lockdown.", 6);
        message("The generator spins up. The lights come back.");
    } else if (what == 10) {
        doors[door_096w].script_lock = 0;
        snd_play(S("lever"), 1, 0, 0); snd_play(S("mtf_beep"), 0.6f, 0, 0);
        say("PA: Warning. SCP-096 containment doors released by manual override.", 6);
        message("The panel clunks. Somewhere east, SCP-096's door unlocks.");
    } else if (what == 11) {
        exciter_on = 1;
        snd_play(S("lever"), 1, 0, 0); snd_play_at(S("tesla_windup"), room_center(r_exciter), 0.8f, 20, 0);
        message("The field exciter whines up to speed. The generator will start now.");
    } else if (what == 6) {
        g_flags |= F_UNLOCKED;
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
    } else if (what == 9) {
        reach_1162();
    } else if (what == 5) {
        Door *D = &doors[idx];
        int from = P.room;
        if (D->broken) return;
        if (D->open > 0.5f && !D->script_lock) { D->target = 0; snd_play_at(S(D->heavy ? "heavy_close" : "door_close1"), D->pos, 0.9f, 20, 0); return; }
        if (from < 0) from = room_at(vadd(P.pos, vmul(fwd3(), -1)));
        if (door_usable(idx, from, P.card, 1)) {
            if (D->type != E_OPEN && D->type != E_DROP) snd_play(S("keycard"), 0.8f, 0, 0);
            else snd_play(S("button"), 0.7f, 0, 0);
            D->target = 1; D->autoclose = 0;
            snd_play_at(S(D->heavy ? "heavy_open" : (rand() & 1) ? "door_open1" : "door_open2"), D->pos, 0.9f, 22, 0);
        } else {
            snd_play(S(D->type == E_OPEN || D->type == E_DROP ? "door_error" : "keycard_bad"), 0.8f, 0, 0);
            if (idx == door_096w && D->script_lock) message("Sealed by the lockdown. SCP-096's door controller is in the Maintenance tunnel, far west Heavy Containment.");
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
            if (r == R("Watch desk")) { add_item(I_P90, r, vadd(n->pos, v3(0.6f, 0.02f, 0.4f)), 0); add_item(I_AMMO, r, vadd(n->pos, v3(-0.5f, 0.02f, 0.6f)), 0); }
            if (r == R("Guard post")) add_item(I_CARD, r, vadd(n->pos, v3(0.5f, 0.03f, 0.3f)), 3);
        }
    }
    /* people who didn't make it, and what they carried */
    corpse(R("Lockers"), at("Lockers", 0.5f, 0, 0.8f), 2); item_in(I_CARD, "Lockers", 1.1f, 0.03f, 0.4f, 1);
    corpse(R("Genetics lab"), at("Genetics lab", -1.0f, 0, 1.6f), 1); item_in(I_CARD, "Genetics lab", -0.3f, 0.03f, 1.2f, 1);
    corpse(R("Observation 049"), at("Observation 049", -0.8f, 0, -1.0f), 1);
    {   /* a Level 4 card on one of the dead in east Heavy Containment; which one changes every run */
        static const char *c4[] = {"Turbine hall", "H30", "Security wing", "Capacitor bank", "Medical bay"};
        int k = rand() % 5, j;
        r_l4 = R(c4[k]);
        for (j = 0; j < 5; j++) {
            V3 p = room_random_point(R(c4[j]), 1.6f);
            corpse(R(c4[j]), p, j & 1 ? 0 : 1);
            if (j == k) add_item(I_CARD, R(c4[j]), vadd(p, v3(0.6f, 0.03f, 0.3f)), 4);
            else if (j == (k + 2) % 5) add_item(I_MEDKIT, R(c4[j]), vadd(p, v3(0.6f, 0.02f, 0.3f)), 0);
        }
    }
    /* security who held their posts: they shoot Class-D on sight */
    { Npc *g = staff(N_GUARD, "Security wing", "Security wing|Medical bay|H30|Observation 049"); if (g) g->state = 0; }
    { Npc *g = staff(N_GUARD, "Isolation hall", "Isolation hall|Sample prep|Waste processing|Transfer bay"); if (g) g->state = 0; }
    doors[door_096w].script_lock = 1; doors[door_096w].target = 0;
    corpse(R("SCP-096 containment"), at("SCP-096 containment", -3.5f, 0, -2.5f), 2);
    corpse(R("Transfer bay"), at("Transfer bay", 1.0f, 0, 0.5f), 0);
    s106_cd = 240 + frand() * 120; s079_cd = 90; amb_cd = 10;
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
    intro = IN_FREE;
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
    int z = zone_of(P.room);
    hint = NULL; arrow_on = 0;
    switch (intro) {
    case IN_CELL: target_room = -1; return "Wait in your cell.";
    case IN_ESCORT: { Npc *g = find_script(SC_ESCORT); target_room = -1; if (g) { arrow_on = 1; arrow_at = g->pos; } return "Follow the guard."; }
    case IN_ENTER: target_room = r_173; arrow_on = 1; arrow_at = room_center(r_173); return "Enter SCP-173's containment chamber.";
    case IN_TEST: target_room = r_173; return breached ? "Get out." : "Keep your eyes on SCP-173. Blink [SPACE] only when you must.";
    }
    if (P.card == 0) { target_room = r_obs173; return "Find a keycard. The researcher in the observation booth next door had one."; }
    if (z == 2) {
        if (!P.snav) hint = "Admin offices (Level 1) keeps S-NAV units. Without one, [M] shows only where you've been.";
        if (P.card < 3) { target_room = r_914; if (P.room == r_914) hint = "Read the operator notes by the machine."; return "Checkpoint A needs Level 3. Refine your card in SCP-914 (Lab 02, east side of Light Containment)."; }
        target_room = r_chkA; return "You have Level 3. Leave Light Containment through Checkpoint A.";
    }
    if (z == 1) {
        if (!P.seen_east) {
            if (door_096w >= 0 && doors[door_096w].script_lock) { target_room = r_maint; hint = "SCP-106's pressure pit is out west. If the floor starts to rot under you, run."; return "The only way east is through SCP-096's room, and the lockdown sealed it. Release its doors from the Maintenance tunnel, far west Heavy Containment."; }
            target_room = r_096; hint = "SCP-096 is in there. Walk behind it. Never look at its face."; return "Go through SCP-096's containment into east Heavy Containment.";
        }
        if (!(g_flags & F_UNLOCKED)) {
            if (P.card < 4) { target_room = -1; hint = "SCP-049 is out of its chamber. It is slow - keep moving."; return "Containment Controls needs Level 4. Search the staff who died in east Heavy Containment."; }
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
static void facility_update(float dt) {
    int i;
    if (intro < IN_FREE) intro_update(dt);
    if (blackout > 0) blackout -= dt;
    if (flicker > 0) flicker -= dt;
    if (s1162_cd > 0) s1162_cd -= dt;
    if (s914_run > 0) { s914_run -= dt; if (s914_run <= 0) refine_done(); }
    if (!breached) return;
    if (alarm_voice >= 0) { alarm_left -= dt; if (alarm_left <= 0) { snd_stop(alarm_voice); alarm_voice = -1; } }

    /* SCP-173 turns up again */
    if (intro == IN_FREE && n173->state == 8 && P.room >= 0 && rooms[P.room].corridor) {
        int z = zone_of(P.room);
        if (!s173_met && z == 2 && P.card >= 2 && (last_room == r_914 || game_time > breach_at + 300)) { if (place_173_near(8, 15, 1) || place_173_near(9, 16, 0)) { s173_met = 1; say("[stone scraping on concrete, somewhere ahead]", 3); s173_cd = 150 + frand() * 90; } }
        else if (s173_met) {
            s173_cd -= dt;
            if (s173_cd <= 0) {
                s173_cd = 120 + frand() * 90;
                if (z == 2 && frand() < 0.55f) place_173_near(13, 20, 0);
                else if (z == 1 && !s173_hcz) { s173_hcz = 1; if (frand() < 0.4f) place_173_near(13, 20, 0); }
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
    /* never leave the player without a way to get a card */
    if (P.card == 0 && intro == IN_FREE && s914_kind < 0) {
        int k, any = 0;
        for (k = 0; k < nitems; k++) if (items[k].kind == I_CARD && !items[k].taken) any = 1;
        if (!any) item_in(I_CARD, "Lockers", -1.0f, 0.03f, 1.0f, 1);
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
        if (best < 0) best = R("Gate A - Surface");
        mtf_spawned++;
        snd_play(S("mtf_announce"), 1, 0, 0);
        say(mtf_spawned == 1 ? "INTERCOM: Mobile Task Force unit Epsilon-11, designated Nine-Tailed Fox, has entered the facility."
                             : "INTERCOM: Epsilon-11 second team deployed. All Class-D personnel are to be terminated on sight.", 8);
        for (k = 0; k < 3; k++) { Npc *n = spawn(N_MTF, best, room_random_point(best, 0.8f)); if (n) n->think = k * 3; }
    }

    /* SCP-079 locks doors near the player and talks on the PA */
    s079_cd -= dt;
    if (s079_cd <= 0 && P.room >= 0 && rooms[P.room].ndoors) {
        int d = rooms[P.room].doors[rand() % rooms[P.room].ndoors], tries = 0;
        s079_cd = 80 + frand() * 70;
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
        for (i = 0; i < nnpc; i++) if (ph > 2.8f && ph < 3.3f && npc[i].alive && npc[i].room == r_tesla && TESLA_OFF(npc[i].pos) < 0.9f && npc[i].hp < 1e8f) npc[i].alive = 0;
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
        say(l[rand() % 3], 5); s035_cd = 10;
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
    running = g_keys[VK_SHIFT] && P.stamina > 0.05f && !P.crouched && vlen(mv) > 0;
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
            if (P.room >= 0) last_room = P.room;
            P.room = nr; rooms[nr].visited = 1; rooms_crossed++;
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
    if (P.menu) {
        static const int kinds[] = {I_CARD, I_MEDKIT, I_AMMO, I_SNAV};
        int k;
        for (k = 0; k < 4; k++) if (g_keys_hit['1' + k]) intake_put(kinds[k]);
        if (g_keys_hit['E'] || g_keys_hit[VK_ESCAPE] || !near_pt(p914(-4.3f, 3.6f), 2.5f)) P.menu = 0;
        return;
    }
    if (g_keys_hit['F'] && blackout <= 0) { P.flashlight = !P.flashlight; snd_play(S("lightswitch"), 0.6f, 0, 0); }
    if (g_keys_hit['E']) interact();
    if (g_keys_hit['H'] && P.hp < 100) {
        if (P.pills && (P.hp < 40 || !P.medkits)) { P.pills--; P.hp = 100; message("You swallow the pill. The pain is simply... gone."); snd_play(S("pickup"), 0.6f, 0, 0); }
        else if (P.medkits) { P.medkits--; P.hp = clampf(P.hp + 50, 0, 100); message("You patch yourself up."); snd_play(S("pickup"), 0.6f, 0, 0); }
    }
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
            pocket_exit(pd_from >= 0 ? pd_from : P.room);
            message("You claw your way out of the dark... somewhere else in the site.");
        }
    }
    if (showdoc >= 0) { showdoc_timer -= dt; if (showdoc_timer <= 0 || g_keys_hit[VK_RETURN]) showdoc = -1; }
    if (P.hp < 30) { P.cough -= dt; if (P.cough <= 0) { P.cough = 4; snd_play(S("pl_heart"), 0.6f, 0, 0); } }
    g_card = P.card;
}

/* ---------------- dynamic props ---------------- */
static void card_color(int lv) {
    switch (lv) {
    case 1: glColor3f(1.5f, 1.5f, 1.5f); break;
    case 2: glColor3f(1.6f, 1.4f, 0.4f); break;
    case 3: glColor3f(1.6f, 0.8f, 0.3f); break;
    case 4: glColor3f(1.5f, 0.35f, 0.3f); break;
    default: glColor3f(0.35f, 0.35f, 0.4f); break;
    }
}
static void draw_props_dynamic(void) {
    int i;
    float t = game_time;
    for (i = 0; i < nitems; i++) {
        Item *it = &items[i];
        V3 p = it->pos;
        if (it->taken || dist2d(p, P.pos) > 25) continue;
        glPushMatrix();
        glTranslatef(p.x, p.y, p.z);
        glRotatef(t * 40 + i * 30, 0, 1, 0);
        glColor3f(1, 1, 1);
        switch (it->kind) {
        case I_CARD: card_color(it->val); draw_box(v3(-0.14f, 0, -0.09f), v3(0.14f, 0.015f, 0.09f), T_card); break;
        case I_SNAV: glColor3f(0.9f, 0.9f, 0.9f); draw_box(v3(-0.08f, 0, -0.13f), v3(0.08f, 0.03f, 0.13f), T_dark);
                     glColor3f(it->val > 1 ? 1.2f : 0.6f, 1.6f, 0.8f); draw_box(v3(-0.06f, 0.031f, -0.1f), v3(0.06f, 0.033f, 0.04f), T_monitor); break;
        case I_P90: glRotatef(90, 0, 0, 1); glTranslatef(0.1f, 0, 0); model_draw(mp90, 0, 0, 1); break;
        case I_AMMO: draw_box(v3(-0.12f, 0, -0.04f), v3(0.12f, 0.05f, 0.04f), T_dark); break;
        case I_MEDKIT: glColor3f(1.4f, 1.4f, 1.4f); draw_box(v3(-0.15f, 0, -0.1f), v3(0.15f, 0.12f, 0.1f), T_paint); break;
        case I_DOC: draw_box(v3(-0.1f, 0, -0.14f), v3(0.1f, 0.006f, 0.14f), T_doc); break;
        case I_PILL: glColor3f(1.8f, 0.3f, 0.3f); draw_box(v3(-0.03f, 0, -0.03f), v3(0.03f, 0.03f, 0.03f), T_paint); break;
        }
        glPopMatrix();
    }
    /* generator and field exciter levers */
    for (i = 0; i < 2; i++) {
        int rr = i ? r_exciter : r_gen, on = i ? exciter_on : gen_on && breached;
        V3 c;
        if (rr < 0 || dist2d(room_center(rr), P.pos) > 30) continue;
        c = room_center(rr);
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.15f, 0, c.z + 1.3f), v3(c.x + 0.15f, 1.1f, c.z + 1.6f), T_dark);
        glPushMatrix(); glTranslatef(c.x, 1.0f, c.z + 1.45f); glRotatef(on ? 50.0f : -50.0f, 1, 0, 0);
        draw_box(v3(-0.03f, 0, -0.03f), v3(0.03f, 0.45f, 0.03f), T_hazard); glPopMatrix();
    }
    /* Containment Controls console, and the Maintenance door controller */
    for (i = 0; i < 2; i++) {
        int rr = i ? r_maint : r_controls, lit = i ? (door_096w >= 0 && !doors[door_096w].script_lock) : (g_flags & F_UNLOCKED) != 0;
        V3 c;
        float x0;
        if (rr < 0 || dist2d(room_center(rr), P.pos) > 30) continue;
        c = v3(rooms[rr].x0 + 0.8f, 0, room_center(rr).z); x0 = rooms[rr].x0;
        glColor3f(0.9f, 0.9f, 0.9f);
        draw_box(v3(x0, 0, c.z - 1.4f), v3(x0 + 0.55f, 0.95f, c.z + 1.4f), T_steel);
        draw_box(v3(x0, 0.95f, c.z - 1.3f), v3(x0 + 0.2f, 1.6f, c.z + 1.3f), T_dark);
        glColor3f(1.6f, 1.6f, 1.6f);
        draw_box(v3(x0 + 0.2f, 1.02f, c.z - 1.2f), v3(x0 + 0.21f, 1.55f, c.z - 0.1f), T_monitor);
        draw_box(v3(x0 + 0.2f, 1.02f, c.z + 0.1f), v3(x0 + 0.21f, 1.55f, c.z + 1.2f), T_monitor);
        /* the lockdown switch: red until lifted */
        if (lit) glColor3f(0.3f, 1.6f, 0.4f); else glColor3f(1.8f, 0.25f, 0.2f);
        draw_box(v3(x0 + 0.3f, 0.95f, c.z - 0.12f), v3(x0 + 0.5f, 1.05f, c.z + 0.12f), T_light);
    }
    /* SCP-914: intake booth, the clockwork body, output booth */
    if (r_914 >= 0 && dist2d(room_center(r_914), P.pos) < 30) {
        V3 b = p914(0, 0);
        float z0 = b.z, cx = b.x, k = s914_run > 0 ? 0.06f * sinf(game_time * 40) : 0;
        glColor3f(1, 1, 1);
        draw_box(v3(cx - 6.0f, 0, z0), v3(cx - 2.6f, 2.9f, z0 + 3.0f), T_914);
        draw_box(v3(cx + 2.6f, 0, z0), v3(cx + 6.0f, 2.9f, z0 + 3.0f), T_914);
        draw_box(v3(cx - 2.6f, 0.4f, z0 + 0.4f), v3(cx + 2.6f, 2.2f, z0 + 1.2f), T_steel);  /* pipes between */
        draw_box(v3(cx - 2.3f + k, 0, z0), v3(cx + 2.3f + k, 2.8f, z0 + 1.8f), T_914);
        /* booth hatches: dark openings */
        glColor3f(0.5f, 0.5f, 0.5f);
        draw_box(v3(cx - 5.4f, 0.02f, z0 + 3.0f), v3(cx - 3.2f, 2.3f, z0 + 3.02f), s914_run > 0 ? T_steel : T_dark);
        draw_box(v3(cx + 3.2f, 0.02f, z0 + 3.0f), v3(cx + 5.4f, 2.3f, z0 + 3.02f), s914_run > 0 ? T_steel : T_dark);
        /* the dial and its pointer */
        glColor3f(1.2f, 1.2f, 1.1f);
        draw_box(v3(cx - 0.95f, 1.05f, z0 + 1.8f), v3(cx - 0.25f, 1.75f, z0 + 1.84f), T_steel);
        glPushMatrix(); glTranslatef(cx - 0.6f, 1.4f, z0 + 1.86f); glRotatef(70.0f - s914_setting * 35.0f, 0, 0, 1);
        glColor3f(1.6f, 0.4f, 0.3f);
        draw_box(v3(-0.025f, 0, 0), v3(0.025f, 0.3f, 0.03f), T_paint); glPopMatrix();
        /* the winding key */
        glPushMatrix(); glTranslatef(cx + 0.7f, 1.3f, z0 + 1.9f); glRotatef(s914_run > 0 ? game_time * 200 : 0, 0, 0, 1);
        glColor3f(1.3f, 1.1f, 0.6f);
        draw_box(v3(-0.04f, -0.04f, -0.1f), v3(0.04f, 0.04f, 0.1f), T_steel);
        draw_box(v3(-0.2f, -0.04f, 0.08f), v3(0.2f, 0.04f, 0.14f), T_steel); glPopMatrix();
    }
    /* SCP-1162: a hole in the north wall */
    if (r_1162 >= 0 && dist2d(room_center(r_1162), P.pos) < 25) {
        V3 h = hole_pt();
        glDisable(GL_LIGHTING); glColor3f(0, 0, 0);
        draw_box(v3(h.x - 0.12f, 1.1f, rooms[r_1162].z0 - 0.01f), v3(h.x + 0.12f, 1.34f, rooms[r_1162].z0 + 0.012f), T_dark);
        glEnable(GL_LIGHTING);
    }
    /* SCP-012 */
    if (r_012 >= 0 && dist2d(room_center(r_012), P.pos) < 25) {
        V3 c = vadd(room_center(r_012), v3(0, 0, -2.5f));
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.05f, 0, c.z - 0.05f), v3(c.x + 0.05f, 1.1f, c.z + 0.05f), T_dark);
        glColor3f(1.3f, 1.3f, 1.3f);
        draw_box(v3(c.x - 0.3f, 1.05f, c.z - 0.02f), v3(c.x + 0.3f, 1.45f, c.z + 0.02f), T_score);
    }
    /* SCP-035 on a pedestal */
    if (r_035 >= 0 && dist2d(room_center(r_035), P.pos) < 25) {
        V3 c = room_center(r_035);
        glColor3f(1, 1, 1);
        draw_box(v3(c.x - 0.4f, 0, c.z - 0.4f), v3(c.x + 0.4f, 1.0f, c.z + 0.4f), T_steel);
        glColor3f(1.3f, 1.3f, 1.3f);
        draw_box(v3(c.x - 0.15f, 1.0f, c.z - 0.05f), v3(c.x + 0.15f, 1.38f, c.z + 0.05f), T_mask035);
    }
    /* SCP-079's terminal */
    if (r_079 >= 0 && dist2d(room_center(r_079), P.pos) < 25) {
        V3 c = room_center(r_079);
        float zb = rooms[r_079].z0;
        glColor3f(0.8f, 0.8f, 0.8f);
        draw_box(v3(c.x - 0.7f, 0, zb), v3(c.x + 0.7f, 1.0f, zb + 0.8f), T_dark);
        draw_box(v3(c.x - 0.5f, 1.0f, zb + 0.1f), v3(c.x + 0.5f, 1.8f, zb + 0.7f), T_dark);
        glColor3f(2.0f, 2.0f, 2.0f);
        draw_box(v3(c.x - 0.42f, 1.07f, zb + 0.7f), v3(c.x + 0.42f, 1.72f, zb + 0.72f), T_face079);
    }
    /* Tesla gate, drawn across its hallway */
    if (r_tesla >= 0 && dist2d(room_center(r_tesla), P.pos) < 30) {
        Room *T = &rooms[r_tesla];
        V3 c = room_center(r_tesla);
        float hs = (tesla_vert ? T->z1 - T->z0 : T->x1 - T->x0) / 2, ph = fmodf(tesla_t, 4.0f);
        glPushMatrix();
        glTranslatef(c.x, 0, c.z);
        if (!tesla_vert) glRotatef(90, 0, 1, 0);
        /* local: the passage runs along local z, the gate spans local x */
        glColor3f(0.8f, 0.8f, 0.8f);
        draw_box(v3(-hs, 0, -0.4f), v3(-hs + 0.6f, WALL_H, 0.4f), T_steel);
        draw_box(v3(hs - 0.6f, 0, -0.4f), v3(hs, WALL_H, 0.4f), T_steel);
        draw_box(v3(-hs, WALL_H - 0.5f, -0.4f), v3(hs, WALL_H, 0.4f), T_hazard);
        if ((g_flags & F_POWER) && breached && ph > 2.8f && ph < 3.3f) {
            int k;
            glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glColor4f(0.5f, 0.7f, 1.0f, 0.8f);
            glBegin(GL_LINES);
            for (k = 0; k < 40; k++) {
                float x = -hs + 0.6f + frand() * (2 * hs - 1.2f);
                glVertex3f(x, WALL_H - 0.5f, (frand() - 0.5f) * 0.3f);
                glVertex3f(x + (frand() - 0.5f), frand() * WALL_H, (frand() - 0.5f) * 0.3f);
            }
            glEnd();
            glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
        }
        glPopMatrix();
    }
}

static void draw_npcs(void) {
    int i;
    for (i = 0; i < nnpc; i++) {
        Npc *n = &npc[i];
        float bright = 1.0f;
        if (dist2d(n->pos, P.pos) > 32) continue;
        if (n->kind == N_106 && !n->alive) continue;
        glPushMatrix();
        glTranslatef(n->pos.x, n->pos.y, n->pos.z);
        glRotatef(-n->yaw * DEG, 0, 1, 0);
        /* the human rigs from SCP:CB face +Z after conversion; the SCP rigs face -Z */
        if (n->model == mguard || n->model == mclassd) glRotatef(180, 0, 1, 0);
        if (n->kind == N_173) { if (m173) { glRotatef(180, 0, 1, 0); glColor3f(1, 1, 1); model_draw(m173, 0, 0, bright); } else draw_173(); }
        else if (n->kind == N_106) {
            float rise = n->state == 1 ? clampf(n->timer / 3.0f, 0, 1) : 1;
            glDisable(GL_LIGHTING);
            glColor3f(0.25f, 0.2f, 0.15f);
            draw_box(v3(-0.9f, 0.01f, -0.9f), v3(0.9f, 0.015f, 0.9f), T_tar);
            glEnable(GL_LIGHTING);
            glTranslatef(0, -1.9f * (1 - rise), 0);
            model_draw(n->model, model_clip(n->model, n->state == 1 ? "rise" : "walk"), n->anim, 0.8f);
        } else if (n->kind == N_CORPSE || (!n->alive && (n->kind == N_939 || n->kind == N_0492))) {
            GLuint keep = n->model->sub[0].tex;
            /* blood */
            glDisable(GL_LIGHTING); glColor3f(0.3f, 0.03f, 0.02f);
            draw_box(v3(-0.5f, 0.012f, -0.6f), v3(0.5f, 0.016f, 0.9f), T_tar);
            glEnable(GL_LIGHTING);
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
    if (!P.has_gun || !mp90) return;
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glTranslatef(0.17f + bob, -0.2f - bob2 - lower + P.recoil * 0.01f, -0.36f + P.recoil * 0.04f);
    glRotatef(P.recoil * 3, 1, 0, 0);
    glRotatef(vm_ry, 0, 1, 0);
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

/* ---------------- lighting ---------------- */
static float light_level(void) {
    float k;
    if (blackout > 0) return 0;
    if (!breached) k = 1;
    else if (!(g_flags & F_POWER)) k = 0.42f;
    else { ambient_fade = clampf(ambient_fade + 0.01f, 0.42f, 1); k = ambient_fade; }
    if (flicker > 0 && rand() % 3 == 0) k *= 0.25f;
    return k;
}
static float sign_amb[3];
static void setup_lights(float k) {
    float amb[4], dif[4] = {0.95f, 0.92f, 0.82f, 1}, zero[4] = {0, 0, 0, 1}, pos[4] = {0, 0, 0, 1}, dir[3] = {0, 0, -1};
    float mat_d[4] = {0.9f, 0.9f, 0.9f, 1};
    int emergency = breached && !(g_flags & F_POWER);
    if (blackout > 0) { amb[0] = amb[1] = amb[2] = 0.015f; }
    else if (emergency) {
        /* red emergency strips, pulsing with the klaxon */
        float pulse = alarm_voice >= 0 ? 0.05f * (1 + sinf(game_time * 3.5f)) : 0;
        amb[0] = 0.3f + pulse + k * 0.3f; amb[1] = 0.07f + k * 0.32f; amb[2] = 0.07f + k * 0.3f;
    } else { amb[0] = 0.04f + k * 0.92f; amb[1] = 0.04f + k * 0.92f; amb[2] = 0.04f + k * 0.92f; }
    amb[3] = 1;
    { int q; for (q = 0; q < 3; q++) sign_amb[q] = clampf(amb[q] * 1.25f, 0, 1); }
    if (P.flash > 0) { amb[0] += 0.3f; amb[1] += 0.25f; amb[2] += 0.15f; }
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glEnable(GL_LIGHTING);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, mat_d);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    if (P.flashlight && blackout <= 0) {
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
    float fogc[4] = {0, 0, 0, 1}, k = light_level();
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
    if (blackout > 0) { glFogf(GL_FOG_START, 2); glFogf(GL_FOG_END, 8); }
    else if (breached && !(g_flags & F_POWER)) { glFogf(GL_FOG_START, 9); glFogf(GL_FOG_END, 28); }
    else { glFogf(GL_FOG_START, 12); glFogf(GL_FOG_END, 34); }
    setup_lights(k);
    world_draw(e, P.yaw);
    glDisable(GL_CULL_FACE);
    door_draw_all(e);
    sign_draw_all(e, sign_amb[0], sign_amb[1], sign_amb[2]);
    draw_props_dynamic();
    draw_npcs();
    window_draw_all(e);
    draw_viewmodel();
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
}

/* ---------------- HUD ---------------- */
static void bar(float x, float y, float w, float v, float r, float g, float b, const char *label) {
    draw_rect(x, y, w, 10, 0, 0, 0, 0.5f);
    draw_rect(x + 1, y + 1, (w - 2) * clampf(v, 0, 1), 8, r, g, b, 0.85f);
    draw_text(x, y - 14, 1.3f, label, 0.8f, 0.85f, 0.85f, 0.9f);
}

/* the site map: without an S-NAV only the rooms you have been in */
static void draw_map(void) {
    float cs, ox, oy;
    int i, full = P.snav > 0;
    char buf[96];
    cs = (g_win_w - 60.0f) / map_grid_w;
    if ((g_win_h - 110.0f) / map_grid_h < cs) cs = (g_win_h - 110.0f) / map_grid_h;
    ox = g_win_w / 2 - map_grid_w * cs / 2; oy = g_win_h / 2 - map_grid_h * cs / 2 + 12;
    draw_rect(0, 0, (float)g_win_w, (float)g_win_h, 0.02f, 0.05f, 0.04f, 0.9f);
    draw_text(ox, oy - 30, 1.8f, full ? (P.snav > 1 ? "S-NAV ULTIMATE - SITE 09" : "S-NAV - SITE 09") : "WHERE YOU HAVE BEEN (no S-NAV)", 0.55f, 1, 0.6f, 1);
    for (i = 0; i < nrooms; i++) {
        const MapRoom *m = map_room_def(i);
        float x = ox + m->x * cs, y = oy + m->y * cs, w = m->w * cs, h = m->h * cs, k;
        int z = zone_of(i);
        float r, g, b;
        if (!full && !rooms[i].visited && i != P.room) continue;
        k = rooms[i].visited ? 0.6f : 0.3f;
        r = g = b = k;
        if (z == 0) { b *= 1.4f; g *= 1.15f; } else if (z == 1) { r *= 1.35f; g *= 0.9f; b *= 0.85f; } else { g *= 1.3f; }
        if (rooms[i].corridor) { r *= 0.7f; g *= 0.7f; b *= 0.7f; draw_rect(x, y, w, h, r, g, b, 0.9f); }
        else draw_rect(x + 1, y + 1, w - 2, h - 2, r, g, b, 0.95f);
        if (full && i == target_room) draw_rect(x + 2, y + 2, w - 4, h - 4, 0.95f, 0.8f, 0.3f, 0.35f + 0.3f * sinf(game_time * 5));
        if (i == P.room) draw_rect(x + w / 2 - 4, y + h / 2 - 4, 8, 8, 1, 0.85f, 0.3f, 1);
        if (!rooms[i].corridor && w > 30 && (full || rooms[i].visited)) {
            const char *nm = m->name;
            float s = 0.75f;
            if (text_width(nm, s) < w - 4) draw_text(x + 2, y + 2, s, nm, 1, 1, 1, 0.75f);
        }
        if (i == map_exit_rooms[0] || i == map_exit_rooms[1]) draw_text(x + 3, y + h - 10, 0.8f, "EXIT", 0.5f, 1, 0.7f, 1);
    }
    for (i = 0; i < ndoors; i++) {
        float x = ox + doors[i].pos.x / CELL * cs, y = oy + doors[i].pos.z / CELL * cs;
        int ok;
        Door *D = &doors[i];
        if (D->type == E_HALL || D->type == E_WINDOW) continue;
        if (!full && !rooms[D->a].visited && !rooms[D->b].visited) continue;
        ok = door_usable(i, D->a, P.card, 1);
        draw_rect(x - 2, y - 2, 4, 4, ok ? 0.5f : 1, ok ? 0.9f : 0.3f, ok ? 0.6f : 0.25f, 1);
    }
    if (P.snav > 1) {   /* the Ultimate tracks anything big that moves */
        for (i = 0; i < nnpc; i++) {
            Npc *n = &npc[i];
            if (!n->alive || n->kind > N_939 || n->contained || n->pos.x < 0) continue;
            draw_rect(ox + n->pos.x / CELL * cs - 3, oy + n->pos.z / CELL * cs - 3, 6, 6, 1, 0.15f, 0.1f, 0.6f + 0.4f * sinf(game_time * 8));
        }
    }
    sprintf(buf, "Rooms crossed: %d", rooms_crossed);
    draw_text(ox, oy + map_grid_h * cs + 6, 1.2f, buf, 0.7f, 0.85f, 0.75f, 1);
    draw_text(ox + 200, oy + map_grid_h * cs + 6, 1.2f, "[M] close map", 0.7f, 0.85f, 0.75f, 1);
}

static void chip(float *x, const char *s, int on, float r, float g, float b) {
    float w = text_width(s, 1.3f) + 12;
    draw_rect(*x, 10, w, 19, on ? r * 0.25f : 0.05f, on ? g * 0.25f : 0.07f, on ? b * 0.25f : 0.09f, 0.8f);
    draw_text(*x + 6, 14, 1.3f, s, on ? r : 0.55f, on ? g : 0.6f, on ? b : 0.65f, 1);
    *x += w + 5;
}

static void draw_hud(void) {
    char buf[160];
    int what = 0, idx;
    const char *pr;
    float W = (float)g_win_w, H = (float)g_win_h;
    begin_2d();
    if (P.blink_closed > 0) draw_rect(0, 0, W, H, 0, 0, 0, 1);
    if (P.hurt > 0) draw_rect(0, 0, W, H, 0.6f, 0, 0, P.hurt * 0.35f);
    if (P.pd_timer > 0) draw_rect(0, 0, W, H, 0.15f, 0.08f, 0.02f, 0.6f);
    draw_rect(W / 2 - 1, H / 2 - 1, 3, 3, 1, 1, 1, 0.6f);
    {
        float x = 12;
        if (P.card) { sprintf(buf, "KEYCARD L%d", P.card); chip(&x, buf, 1, 1, 0.85f, 0.5f); } else chip(&x, "NO KEYCARD", 0, 1, 1, 1);
        chip(&x, P.snav > 1 ? "S-NAV ULT" : "S-NAV", P.snav > 0, 0.55f, 1, 0.6f);
        if (breached) {
            chip(&x, g_flags & F_UNLOCKED ? "HCZ LOCKDOWN LIFTED" : "HCZ LOCKDOWN", (g_flags & F_UNLOCKED) != 0, 0.55f, 1, 0.6f);
            chip(&x, g_flags & F_POWER ? "MAIN POWER" : "EMERGENCY POWER", (g_flags & F_POWER) != 0, 0.55f, 1, 0.6f);
        }
        if (P.room >= 0) draw_text(x + 8, 14, 1.3f, map_room_def(P.room)->name, 1, 0.86f, 0.52f, 1);
    }
    {
        const char *ob = objective();
        draw_rect(10, 34, text_width(ob, 1.4f) + 16, 20, 0, 0, 0, 0.55f);
        draw_text(18, 39, 1.4f, ob, 1, 1, 1, 1);
        if (hint) draw_text(18, 60, 1.2f, hint, 0.75f, 0.8f, 0.85f, 0.9f);
        if (arrow_on) {
            V3 d = vsub(arrow_at, P.pos);
            float a = atan2f(d.x, -d.z) - P.yaw, cx = W / 2, cy = 86;
            glBindTexture(GL_TEXTURE_2D, tex_white);
            glPushMatrix(); glTranslatef(cx, cy, 0); glRotatef(a * DEG, 0, 0, 1);
            glColor4f(1, 0.86f, 0.52f, 0.9f);
            glBegin(GL_TRIANGLES); glVertex2f(0, -14); glVertex2f(9, 9); glVertex2f(-9, 9); glEnd();
            glPopMatrix();
        }
    }
    bar(14, H - 70, 160, P.blink, 0.85f, 0.85f, 0.85f, "BLINK [SPACE]");
    bar(14, H - 40, 160, P.stamina, 0.4f, 0.8f, 0.5f, "STAMINA");
    bar(190, H - 40, 120, P.hp / 100, 0.85f, 0.25f, 0.2f, "HEALTH");
    buf[0] = 0;
    if (P.medkits) sprintf(buf + strlen(buf), "First aid x%d  ", P.medkits);
    if (P.pills) sprintf(buf + strlen(buf), "SCP-500 x%d  ", P.pills);
    if (buf[0]) { strcat(buf, "[H]"); draw_text(190, H - 72, 1.3f, buf, 0.9f, 0.9f, 0.9f, 1); }
    if (P.has_gun) {
        sprintf(buf, P.reload > 0 ? "RELOADING" : "P90  %d / %d", P.ammo, P.mags * 50);
        draw_text(W - text_width(buf, 2) - 16, H - 36, 2, buf, 1, 0.9f, 0.7f, 1);
    }
    if (P.flashlight) draw_text(W - 120, H - 60, 1.2f, "FLASHLIGHT [F]", 0.8f, 0.8f, 0.6f, 0.8f);
    pr = interact_prompt(&what, &idx);
    if (pr && !P.menu) draw_text(W / 2 - text_width(pr, 1.6f) / 2, H / 2 + 30, 1.6f, pr, 1, 1, 1, 0.95f);
    if (P.menu) {
        float x = W / 2 - 170, y = H / 2 - 70;
        draw_rect(x, y, 340, 150, 0.05f, 0.05f, 0.06f, 0.92f);
        draw_text(x + 12, y + 10, 1.6f, "SCP-914 INTAKE - put in:", 1, 0.86f, 0.52f, 1);
        if (P.card) sprintf(buf, "1  Keycard (Level %d)", P.card); else strcpy(buf, "1  Keycard (none)");
        draw_text(x + 16, y + 38, 1.5f, buf, P.card ? 1.0f : 0.45f, P.card ? 1.0f : 0.45f, P.card ? 1.0f : 0.45f, 1);
        sprintf(buf, "2  First aid kit (%d)", P.medkits); draw_text(x + 16, y + 60, 1.5f, buf, P.medkits ? 1.0f : 0.45f, P.medkits ? 1.0f : 0.45f, P.medkits ? 1.0f : 0.45f, 1);
        sprintf(buf, "3  P90 magazine (%d)", P.mags); draw_text(x + 16, y + 82, 1.5f, buf, P.mags ? 1.0f : 0.45f, P.mags ? 1.0f : 0.45f, P.mags ? 1.0f : 0.45f, 1);
        draw_text(x + 16, y + 104, 1.5f, P.snav ? "4  S-NAV" : "4  S-NAV (none)", P.snav ? 1.0f : 0.45f, P.snav ? 1.0f : 0.45f, P.snav ? 1.0f : 0.45f, 1);
        draw_text(x + 16, y + 128, 1.2f, "[E] cancel", 0.6f, 0.6f, 0.6f, 1);
    }
    if (msg_timer > 0) draw_text(W / 2 - text_width(msg, 1.5f) / 2, H - 110, 1.5f, msg, 1, 0.95f, 0.8f, clampf(msg_timer, 0, 1));
    if (sub_timer > 0) {
        draw_rect(W / 2 - text_width(sub, 1.5f) / 2 - 8, H - 150, text_width(sub, 1.5f) + 16, 22, 0, 0, 0, 0.6f * clampf(sub_timer, 0, 1));
        draw_text(W / 2 - text_width(sub, 1.5f) / 2, H - 145, 1.5f, sub, 0.9f, 0.9f, 1, clampf(sub_timer, 0, 1));
    }
    if (showdoc >= 0) {
        draw_rect(W / 2 - 230, H / 2 - 120, 460, 230, 0.9f, 0.88f, 0.8f, 0.97f);
        draw_text(W / 2 - 215, H / 2 - 105, 1.6f, docs[showdoc], 0.1f, 0.1f, 0.12f, 1);
        draw_text(W / 2 - 215, H / 2 + 92, 1.2f, "[ENTER] close", 0.3f, 0.3f, 0.3f, 1);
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

static void draw_title(void) {
    float W = (float)g_win_w, H = (float)g_win_h;
    begin_2d();
    draw_rect(0, 0, W, H, 0.035f, 0.06f, 0.08f, 1);
    draw_text(W / 2 - text_width("/// BLACKWATER", 5) / 2, H * 0.12f, 5, "/// BLACKWATER", 1, 0.86f, 0.52f, 1);
    draw_text(W / 2 - text_width("SITE 09", 2) / 2, H * 0.12f + 60, 2, "SITE 09", 0.7f, 0.8f, 0.85f, 1);
    draw_text(W / 2 - 250, H * 0.33f, 1.6f,
        "You are D-0917, a Class-D at Site-09. This morning you\n"
        "are on SCP-173 duty. Do as the guard says.\n\n"
        "Keycards open doors up to their level. SCP-914 refines\n"
        "what you feed it. An S-NAV shows the site map.\n"
        "Never look at SCP-096's face. Never stop watching SCP-173.\n\n"
        "WASD move   SHIFT run   CTRL crouch   SPACE blink\n"
        "E use   F flashlight   M map   H heal\n"
        "LMB fire   R reload   ESC pause   ALT+ENTER fullscreen", 0.85f, 0.88f, 0.9f, 1);
    draw_text(W / 2 - text_width("Press ENTER to begin", 2) / 2, H * 0.82f, 2, "Press ENTER to begin", 1, 1, 1, 0.6f + 0.4f * sinf(game_time * 3));
    draw_text(W / 2 - text_width("B - skip the opening (start at the breach)", 1.4f) / 2, H * 0.82f + 30, 1.4f, "B - skip the opening (start at the breach)", 0.7f, 0.75f, 0.8f, 1);
    draw_text(8, H - 18, 1.1f, "SCP Foundation material CC BY-SA 3.0. Models & sounds from SCP - Containment Breach (CC BY-SA 3.0). See CREDITS.txt", 0.5f, 0.55f, 0.6f, 1);
    end_2d();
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
        else if (!strncmp(tok, "npc:", 4)) { int k = atoi(tok + 4); V3 p = vadd(P.pos, vmul(v3(sinf(P.yaw), 0, -cosf(P.yaw)), 3.5f)); int j; for (j = 0; j < nnpc; j++) if (npc[j].kind == k) { npc[j].pos = p; npc[j].room = P.room; npc[j].alive = 1; npc[j].yaw = P.yaw + PI; npc[j].state = 0; break; } }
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
    }
    if (shot[0]) { game_frame(0.0001f); save_tga(shot); }
}

/* ---------------- frame ---------------- */
void game_frame(float dt) {
    static int in_test;
    if (g_test_script && !in_test) { in_test = 1; run_test(); in_test = 0; }
    if (dt > 0.1f) dt = 0.1f;
    if (state == ST_TITLE) {
        game_time += dt;
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glViewport(0, 0, g_win_w, g_win_h);
        draw_title();
        if (g_keys_hit[VK_RETURN]) new_game();
        else if (g_keys_hit['B']) { new_game(); intro_skip(); }
        if (g_keys_hit[VK_ESCAPE]) g_quit = 1;
        return;
    }
    if (state == ST_PLAY) {
        if (g_keys_hit[VK_ESCAPE]) { if (show_map) show_map = 0; else if (P.menu) P.menu = 0; else { state = ST_PAUSE; plat_set_mouse_capture(0); } }
        if (g_mouse_l_hit && !g_mouse_captured) plat_set_mouse_capture(1);
        game_time += dt;
        if (msg_timer > 0) msg_timer -= dt;
        if (sub_timer > 0) sub_timer -= dt;
        if (test_follow > 0) { test_follow--; test_follow_step(); }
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
    g_card = P.card;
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
        int nd = 0, k;
        for (k = 0; k < NDOCS; k++) if (P.docs & (1 << k)) nd++;
        sprintf(b, "You got out through %s.\n\nTime: %d:%02d   Rooms crossed: %d   Documents read: %d/%d\n\nR play again     ESC title",
                map_room_def(P.room)->name, (int)game_time / 60, (int)game_time % 60, rooms_crossed, nd, NDOCS);
        draw_center_screen("ESCAPED", b, 0.5f, 1, 0.75f);
    }
}
