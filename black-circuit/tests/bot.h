/* A scripted Site Director used for balance tests and the attract/demo mode. */
#ifndef BC_BOT_H
#define BC_BOT_H
#include "../core/bc_core.h"

static int bot_unit_room(const bc_state *s, int type) {
    int i;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].type == type && s->unit[i].state == BC_ST_HOSTILE) return s->unit[i].room;
    return -1;
}

/* The site's own people of a type (task forces are the O5's, not the payroll's). */
static int bot_staff(const bc_state *s, int type) {
    int i, n = 0;
    for (i = 0; i < BC_MAX_UNITS; i++)
        if (s->unit[i].alive && s->unit[i].type == type && !s->unit[i].force) n++;
    return n;
}

/* One decision step; call before every bc_tick(). */
static void bot_step(bc_state *s) {
    int i, scp;
    if (s->status == BC_DAY_OVER) { bc_order(s, BC_O_NEXTDAY, 0, 0); return; }
    if (s->status != BC_RUNNING) return;
    /* staffing */
    if (bot_staff(s, BC_U_DCLASS) < 8 && s->funds > 120) bc_order(s, BC_O_HIRE, BC_U_DCLASS, 0);
    if (bot_staff(s, BC_U_RESEARCHER) < 4 && s->funds > 160) bc_order(s, BC_O_HIRE, BC_U_RESEARCHER, 0);
    /* escorts and patrols keep guards busy: staff eight */
    if (bot_staff(s, BC_U_GUARD) < 8 && s->funds > 150) bc_order(s, BC_O_HIRE, BC_U_GUARD, 0);
    if (bot_staff(s, BC_U_MTF) < 4 && s->funds > 600) bc_order(s, BC_O_HIRE, BC_U_MTF, 0);
    if (bot_staff(s, BC_U_SPECIALIST) < 3 && s->funds > 170) bc_order(s, BC_O_HIRE, BC_U_SPECIALIST, 0);
    if (s->tick == 2 && bc_count(s, BC_U_GUARD, BC_R_DCELLS) < 2) bc_order(s, BC_O_SEND, BC_U_GUARD, BC_R_DCELLS);
    /* task board: maintenance first thing, research spread through the day */
    /* upkeep goes ahead through a breach elsewhere; research waits for quiet */
    if (s->tick < 80) {
        for (i = 0; i < BC_BOARD; i++) {
            const bc_test_info *t;
            if (s->board[i].used) continue;
            t = &BC_TEST[s->board[i].test];
            if (!t->maintenance && (s->tick >= 60 || bc_breaches(s) || t->risk > 15 || s->scp[t->scp].integrity < 50)) continue;
            /* Keter tests go to the O5 in the morning; forbidden ones are not worth the reputation */
            if (t->forbidden) continue;
            if (bc_order_ok(s, BC_O_REQUEST, i, 0)) { bc_order(s, BC_O_REQUEST, i, 0); continue; }
            if (!bc_order_ok(s, BC_O_SCHEDULE, i, s->tick + 1)) continue;
            {
                int k, short_ = 0;
                for (k = 0; k < BC_CREW; k++)
                    if (bc_count_free(s, k) < t->need[k] + (k == BC_U_GUARD)) short_ = 1;
                if (short_) continue;
            }
            bc_order(s, BC_O_SCHEDULE, i, s->tick + 1);
            break;
        }
    }
    /* incidents */
    if (!s->power) bc_order(s, BC_O_SEND, BC_U_RESEARCHER, BC_R_ELEC);
    /* task forces: Nu-7 at RED when it can be afforded, Alpha-45 for a cell that is giving way */
    if (s->funds > 700) bc_order(s, BC_O_NU7, 0, 0);
    if (s->funds > 500) {
        int weak = 0;
        for (scp = 0; scp < BC_SCPS; scp++)
            weak |= s->scp[scp].state == BC_CONTAINED && scp != BC_S914 && scp != BC_S012 && s->scp[scp].integrity < 40;
        if (weak) bc_order(s, BC_O_ALPHA45, 0, 0);
    }
    for (scp = 0; scp < BC_SCPS; scp++) {
        const bc_scp *c = &s->scp[scp];
        if (c->state != BC_BREACHED) continue;
        if (scp == BC_S106) {
            bc_order(s, BC_O_FEMUR, 0, 0); /* the Recall Protocol sends its own lure */
        } else if (scp == BC_S079) {
            if (!bc_count(s, BC_U_RESEARCHER, BC_R_SERVERS)) bc_order(s, BC_O_SEND, BC_U_RESEARCHER, BC_R_SERVERS);
        } else if (BC_SCP[scp].mobile) {
            bc_order(s, BC_O_RECONTAIN, scp, 0);
            if (scp == BC_S173 && bc_count(s, BC_U_GUARD, c->room) < 2) bc_order(s, BC_O_SEND, BC_U_GUARD, c->room);
        }
    }
    /* SCP-008: burn rooms with nobody left to kill; Beta-7 for a room that has people in it */
    for (i = 0; i < BC_ROOMS; i++)
        if (s->contaminated[i] && !bc_burn_toll(s, i)) { bc_order(s, BC_O_DECON, i, 0); break; }
    for (i = 0; i < BC_ROOMS; i++)
        if (s->contaminated[i] && bc_burn_toll(s, i) > 1 && i != BC_R_LAB008) { bc_order(s, BC_O_BETA7, 0, 0); break; }
    {
        int r = bot_unit_room(s, BC_U_CI);
        if (r < 0) r = bot_unit_room(s, BC_U_INSTANCE);
        if (r < 0) r = bot_unit_room(s, BC_U_DCLASS);
        if (r >= 0) {
            bc_order(s, BC_O_RESPOND, r, 0);
        }
    }
    /* moles: screen the staff rooms */
    if (s->day >= 3 && s->tick == 40) bc_order(s, BC_O_CHECK, BC_R_OFFICES, 0);
    if (s->day >= 3 && s->tick == 44) bc_order(s, BC_O_CHECK, BC_R_SECURITY, 0);
    /* bring idle posted responders home when quiet */
    if (!bc_breaches(s) && s->tick % 12 == 11)
        for (i = 0; i < BC_ROOMS; i++)
            if (i != BC_R_DCELLS) bc_order(s, BC_O_RECALL, i, 0);
}
#endif
