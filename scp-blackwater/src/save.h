/* Saving: one file next to the exe. Everything that changes during a run is copied out as it is in memory, with
   pointers turned into indices. The header carries every size, so a save from another build is refused, not misread. */
typedef struct { void *p; int n; } SaveBit;
#define SV(x) {&x, sizeof x}
#define SVA(x) {x, sizeof x}
static SaveBit save_bits[] = {
    SV(P), SVA(npc), SV(nnpc), SVA(items), SV(nitems), SV(g_flags), SV(difficulty),
    SV(game_time), SV(power_time), SV(breached), SV(breach_at), SV(intro), SV(intro_t), SV(pa_cd), SV(pa_step), SV(rooms_crossed), SV(ambient_fade),
    SV(gen_on), SV(tesla_t), SV(amb_cd), SV(s079_cd), SV(s106_cd), SV(mtf_cd), SV(alarm_left), SV(s035_cd), SV(mtf_spawned), SV(exciter_on), SV(r_l4), SV(r_l5),
    SV(s173_met), SV(s173_hcz), SV(s173_cd), SV(s173_unseen), SV(last_room), SV(pd_from), SV(s914_setting), SV(card_item), SV(s914_kind), SV(s914_val), SV(s914_run), SV(s1162_cd),
    SV(s106_done), SV(s106_first), SV(s079_deal), SV(s079_talk), SV(ev_dark), SV(mtf_line173), SV(femur_t), SV(gate_team),
};
#define NSAVE (int)(sizeof save_bits / sizeof save_bits[0])
static const Model *const *save_models(int *n) {
    static const Model *m[10];
    m[0] = NULL; m[1] = m173; m[2] = m049; m[3] = m096; m[4] = m106; m[5] = m939; m[6] = mmtf; m[7] = mguard; m[8] = mclassd; m[9] = m0492;
    *n = 10;
    return m;
}
static void save_path(char *b, int n, const char *ext) { _snprintf(b, n, "%s/../blackwater.%s", g_datadir, ext); b[n - 1] = 0; }
static unsigned save_magic(void) {   /* changes with the layout of anything saved */
    unsigned h = 0x42573031u; int i;
    for (i = 0; i < NSAVE; i++) h = h * 31 + (unsigned)save_bits[i].n;
    h = h * 31 + (unsigned)nrooms; h = h * 31 + (unsigned)ndoors; h = h * 31 + (unsigned)sizeof(Door); h = h * 31 + (unsigned)map_rooms_hash();
    return h;
}
typedef struct { unsigned magic; int total; float time; int zone, card, diff; } SaveHead;

static int save_game(void) {
    char tmp[300], dst[300];
    FILE *f;
    SaveHead h;
    static Npc copy[MAX_NPC];
    int i, j, nm, ok = 1, idx[4];
    const Model *const *ms = save_models(&nm);
    if (g_test_script && !test_has("save")) return 0;
    save_path(tmp, sizeof tmp, "tmp"); save_path(dst, sizeof dst, "sav");
    f = fopen(tmp, "wb");
    if (!f) return 0;
    memcpy(copy, npc, sizeof npc);
    for (i = 0; i < nnpc; i++) {   /* pointers and texture names mean nothing in the next session */
        Npc *n = &copy[i];
        for (j = 0; j < nm && n->model != ms[j]; j++) ;
        n->model = (Model *)(size_t)(j < nm ? j : 0);
        n->skin = n->skin != 0;
        n->voice = -1;
    }
    memset(&h, 0, sizeof h);
    h.magic = save_magic(); h.time = game_time; h.zone = zone_of(P.room); h.card = P.card; h.diff = difficulty;
    ok &= fwrite(&h, sizeof h, 1, f) == 1;
    for (i = 0; i < NSAVE; i++) ok &= fwrite(save_bits[i].p == (void *)npc ? (void *)copy : save_bits[i].p, save_bits[i].n, 1, f) == 1;
    idx[0] = (int)(n173 - npc); idx[1] = (int)(n096 - npc); idx[2] = (int)(n049 - npc); idx[3] = (int)(n106 - npc);
    ok &= fwrite(idx, sizeof idx, 1, f) == 1;
    for (i = 0; i < ndoors; i++) ok &= fwrite(&doors[i], sizeof(Door), 1, f) == 1;
    for (i = 0; i < nrooms; i++) ok &= fwrite(&rooms[i].visited, sizeof(int), 1, f) == 1;
    ok &= fwrite(&h.magic, 4, 1, f) == 1;   /* a cut-off file has no tail */
    ok &= fclose(f) == 0;
    if (!ok) { remove(tmp); return 0; }
    remove(dst);
    if (rename(tmp, dst)) return 0;
    saved_t = 2.5f; autosave_want = 0; autosave_t = 0;
    snd_play(S("save"), 0.35f, 0, 0);
    return 1;
}
/* is there a save this build can read? */
static int save_peek(SaveHead *h) {
    char path[300];
    FILE *f;
    unsigned tail = 0;
    int ok;
    save_path(path, sizeof path, "sav");
    f = fopen(path, "rb");
    if (!f) return 0;
    ok = fread(h, sizeof *h, 1, f) == 1 && h->magic == save_magic() && !fseek(f, -4, SEEK_END) && fread(&tail, 4, 1, f) == 1 && tail == h->magic;
    fclose(f);
    return ok;
}
static int load_game(void) {
    char path[300];
    FILE *f;
    SaveHead h;
    int i, nm, ok = 1, idx[4], loads = P.loads;
    const Model *const *ms = save_models(&nm);
    if (!save_peek(&h)) return 0;
    i = difficulty;
    new_game();   /* a clean slate: sounds, timers, places */
    save_path(path, sizeof path, "sav");
    f = fopen(path, "rb");
    if (!f) { difficulty = i; return 0; }
    ok &= fread(&h, sizeof h, 1, f) == 1;
    for (i = 0; i < NSAVE; i++) ok &= fread(save_bits[i].p, save_bits[i].n, 1, f) == 1;
    ok &= fread(idx, sizeof idx, 1, f) == 1;
    for (i = 0; i < ndoors; i++) ok &= fread(&doors[i], sizeof(Door), 1, f) == 1;
    for (i = 0; i < nrooms; i++) ok &= fread(&rooms[i].visited, sizeof(int), 1, f) == 1;
    fclose(f);
    for (i = 0; i < 4; i++) if (idx[i] < 0 || idx[i] >= MAX_NPC) ok = 0;
    if (!ok || nnpc < 0 || nnpc > MAX_NPC || nitems < 0 || nitems > MAX_ITEMS) { new_game(); return 0; }
    for (i = 0; i < nnpc; i++) {
        int m = (int)(size_t)npc[i].model;
        npc[i].model = (Model *)(m > 0 && m < nm ? ms[m] : NULL);
        npc[i].skin = npc[i].skin ? T_scientist : 0;
    }
    n173 = &npc[idx[0]]; n096 = &npc[idx[1]]; n049 = &npc[idx[2]]; n106 = &npc[idx[3]];
    if (P.loads < loads) P.loads = loads;
    P.loads++; P.shake = P.hurt = 0; P.menu = 0; lid = 0; pd_on = 0; femur_t = 0; autosave_want = 0;
    if (breached && alarm_left > 0) alarm_voice = snd_play(S("alarm"), 0.2f, 0, 1);
    message("Loaded.");
    return 1;
}

/* would you be saving a death? */
static int safe_to_save(void) {
    int i;
    if (state != ST_PLAY || pd_on || P.pd_timer > 0 || P.hp < 15 || P.room < 0 || blackout > 0 || femur_t > 0 || P.menu) return 0;
    if (!breached || intro != IN_FREE) return 0;
    for (i = 0; i < nnpc; i++) {
        const Npc *n = &npc[i];
        float d;
        if (!n->alive) continue;
        d = dist2d(n->pos, P.pos);
        switch (n->kind) {
        case N_106: return 0;
        case N_096: if (n->state) return 0; break;
        case N_173: if (n->state < 7 && d < 22) return 0; break;
        case N_049: case N_0492: case N_939: if (d < 14 || (n->state == 1 && d < 25)) return 0; break;
        case N_GUARD: case N_MTF: if (n->state == H_ENGAGE && d < 40) return 0; break;
        }
    }
    return 1;
}
static void save_update(float dt) {
    if (saved_t > 0) saved_t -= dt;
    if (state != ST_PLAY) return;
    autosave_t += dt;
    if (autosave_t > 180 && difficulty < 2) autosave_want = 1;
    if (g_keys_hit[VK_F5]) {
        if (difficulty == 2) message("Keter: the game saves only at milestones.");
        else if (!breached || intro != IN_FREE) message("You can save once the breach has begun.");
        else if (!safe_to_save()) message("You can't save now. Something is too close.");
        else if (!save_game()) message("The save could not be written. Is the game folder read-only?");
        return;
    }
    if (autosave_want && safe_to_save()) { autosave_want = 0; autosave_t = 0; save_game(); }
}
