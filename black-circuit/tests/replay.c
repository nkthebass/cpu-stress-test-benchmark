/*
 * Replays an input script through the C core and prints one trace line per tick,
 * plus every radio message. tests/parity.mjs runs the same script through the
 * HTML build's GAME CORE and compares the output.
 *
 * Script: first line "night seed"; then lines "after_tick kind value" where kind is
 * s (select camera), c (command) or m (monitor on/off). Inputs are applied after
 * the given tick completes, in file order.
 */
#include <stdio.h>
#include <stdlib.h>
#include "../core/bc_core.h"
#include "trace.h"

typedef struct { int tick; char kind; int value; } input;

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "r") : stdin;
    static input in[20000];
    int n = 0, night, i = 0, seen = 0;
    unsigned seed;
    bc_state s;
    char line[512];
    if (!f || fscanf(f, "%d %u", &night, &seed) != 2) return 2;
    while (n < 20000 && fscanf(f, "%d %c %d", &in[n].tick, &in[n].kind, &in[n].value) == 3) n++;
    bc_init(&s, night, seed);
    for (;;) {
        while (i < n && in[i].tick == s.tick) {
            if (in[i].kind == 's') bc_select(&s, in[i].value);
            else if (in[i].kind == 'c') bc_command(&s, in[i].value);
            else if (in[i].kind == 'm') bc_set_monitor(&s, in[i].value);
            i++;
        }
        while (seen < s.eventNumber) {
            int back = s.eventNumber - seen - 1;
            if (back < s.eventCount) printf("  > %d %d %d %s\n", s.events[back].tick, s.events[back].tone, s.events[back].cue, s.events[back].message);
            seen++;
        }
        bc_trace_line(&s, line, sizeof line);
        printf("%s seen:%d/%d,%d/%d,%d/%d,%d/%d\n", line, s.scp[0].seenRoom, s.scp[0].seenAt, s.scp[1].seenRoom,
               s.scp[1].seenAt, s.scp[2].seenRoom, s.scp[2].seenAt, s.scp[3].seenRoom, s.scp[3].seenAt);
        if (s.status != BC_RUNNING || s.tick > 400) break;
        bc_tick(&s);
    }
    printf("end %d %s\n", s.status, s.reason);
    return 0;
}
