/* Shared trace helpers for the native tests and the parity tool. */
#ifndef BC_TRACE_H
#define BC_TRACE_H
#include <stdio.h>
#include "../core/bc_core.h"

/* One line that captures every rule-visible field of the state. */
static void bc_trace_line(const bc_state *s, char *out, size_t size) {
    int mask = 0, inst = 0, i, n;
    for (i = 0; i < BC_ROOMS; i++)
        if (s->contaminated[i]) mask |= 1 << i;
    for (i = 0; i < BC_MAX_PEOPLE; i++)
        if (s->instance[i].alive) inst = inst * 13 + s->instance[i].room + 1;
    n = snprintf(out, size,
                 "t%d p%d st%d sel%d d%d%d%d%d 173:%d/%d 049:%d/%d 939:%d/%d 106:%d/%d/%d g%d,%d,%d,%d j%d,%d "
                 "r%d l%d c%x a%d i%d lu%d ev%d",
                 s->tick, s->power, s->status, s->room, s->doors[1], s->doors[2], s->doors[3], s->doors[4],
                 s->scp[0].room, s->scp[0].next, s->scp[1].room, s->scp[1].next, s->scp[2].room, s->scp[2].next,
                 s->scp[3].room, s->scp[3].next, s->stage106, s->guard.room, s->guard.arrive, s->guard.leave,
                 s->guard.ready, s->jam.room, s->jam.until, bc_count(s, BC_RESCUED), bc_count(s, BC_GONE), mask,
                 s->boothAir, inst, s->lure, s->eventNumber);
    (void)n;
}
#endif
