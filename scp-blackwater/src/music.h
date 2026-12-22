/* The score: one track at a time, cross-faded. What is after you decides what plays. */
static int mus_v = -1, mus_out = -1, mus_id;
static float mus_vol, mus_out_vol, mus_level = 1.0f, music_peek;
static void music_want(const char *name, float vol, float dt) {
    int id = name ? S(name) : 0;
    if (id != mus_id || (id && !snd_playing(mus_v))) {
        if (mus_v >= 0 && snd_playing(mus_v)) { snd_stop(mus_out); mus_out = mus_v; mus_out_vol = mus_vol; }
        mus_id = id; mus_vol = 0;
        mus_v = id ? snd_play(id, 0, 0, 1) : -1;
    }
    mus_vol += clampf(vol * mus_level - mus_vol, -0.5f * dt, 0.35f * dt);
    snd_set_vol(mus_v, mus_vol);
    if (mus_out >= 0) {
        mus_out_vol -= 0.45f * dt;
        if (mus_out_vol <= 0) { snd_stop(mus_out); mus_out = -1; } else snd_set_vol(mus_out, mus_out_vol);
    }
}
static void music_update(float dt) {
    const char *t = NULL; float v = 0;
    static float hold;   /* a chase theme lingers a little after the chase */
    static const char *chase; static float chase_v;
    if (state == ST_TITLE) { music_want("m_menu", 0.5f, dt); chase = NULL; return; }
    if (state == ST_WIN) { music_want("m_end", 0.6f, dt); chase = NULL; return; }
    if (state == ST_DEAD) { music_want(NULL, 0, dt); chase = NULL; return; }
    if (state == ST_PAUSE) { if (mus_v >= 0) snd_set_vol(mus_v, 0.27f * mus_level); return; }
    if (pd_on || P.pd_timer > 0) { music_want(pd_on && pd_throne > 0 ? "m_pdt" : "m_pd", 0.55f, dt); chase = NULL; return; }
    if (n096->alive && n096->state == 2) t = "m_096c", v = 0.7f;
    else if (n096->alive && n096->state == 1) t = "m_096a", v = 0.65f;
    else if (n106->alive && dist2d(n106->pos, P.pos) < 30) t = "m_106", v = 0.55f;
    else if (n049->alive && n049->state == 1 && !n049->contained && dist2d(n049->pos, P.pos) < 24) t = "m_049", v = 0.5f;
    if (t) { chase = t; chase_v = v; hold = 3.5f; }
    else if (chase) { hold -= dt; if (hold <= 0) chase = NULL; }
    if (chase) { music_want(chase, chase_v, dt); return; }
    if (P.room == r_012) music_want("m_012", 0.55f, dt);
    else if (P.room == r_914) music_want("m_914", 0.28f, dt);
    else if (!breached || intro < IN_FREE) music_want(NULL, 0, dt);
    else if (P.card >= 5 && zone_of(P.room) == 0 && (g_flags & F_POWER) && target_room >= 0 && dist2d(P.pos, room_center(target_room)) < 30) music_want("m_gate", 0.35f, dt);
    else music_want(zone_of(P.room) == 2 ? "m_lcz" : zone_of(P.room) == 1 ? "m_hcz" : "m_ez", 0.27f, dt);
}
