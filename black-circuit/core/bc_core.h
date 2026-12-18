/*
 * Black Circuit: Lockdown -- shared game core (C99).
 *
 * This file and bc_core.c hold every gameplay rule. They have no platform
 * dependencies: no rendering, input, sound, clocks or allocation. Each
 * platform adapter calls bc_init(), bc_select(), bc_command(), bc_set_monitor()
 * and bc_tick() (once per elapsed real second of active play).
 *
 * The JavaScript core in web/Black_Circuit_Lockdown.html (between GAME CORE
 * START and GAME CORE END) mirrors this file line for line. tests/ checks both
 * against the same traces.
 *
 * Night 1 is the original Black Circuit shift with unchanged rules.
 */
#ifndef BC_CORE_H
#define BC_CORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rooms. Indices 0-5 match the original six cameras. */
enum {
    BC_CONTAINMENT = 0, /* CAM 01  SCP-173 cell            */
    BC_WEST_HALL,       /* CAM 02                          */
    BC_RELAY,           /* CAM 03                          */
    BC_JUNCTION,        /* CAM 04  Tesla Junction          */
    BC_INTAKE,          /* CAM 05  D-Class Intake          */
    BC_EVAC,            /* CAM 06  Evac Lift               */
    BC_CELL049,         /* CAM 07  SCP-049 cell            */
    BC_MEDICAL,         /* CAM 08  Medical Bay             */
    BC_EAST_HALL,       /* CAM 09  outside the booth door  */
    BC_CHAMBER106,      /* CAM 10  SCP-106 chamber         */
    BC_VENTS,           /* CAM 11  Vent Junction           */
    BC_LAB008,          /* CAM 12  Biohazard Lab 008       */
    BC_ROOMS,           /* 12 cameras                      */
    BC_BOOTH = BC_ROOMS /* the operator's booth (not a camera) */
};

/* Doors that the operator controls. */
enum { BC_DOOR_NONE = 0, BC_DOOR_WEST, BC_DOOR_EXIT, BC_DOOR_BOOTH, BC_DOOR_VENT, BC_DOORS };

/* Commands. The order is also the on-screen button order. */
enum {
    BC_CMD_WEST = 0, /* toggle West door (diverts SCP-173 through Relay) */
    BC_CMD_EXIT,     /* toggle Exit door (Junction to Evac Lift)         */
    BC_CMD_TESLA,    /* fire the Tesla gate in Tesla Junction           */
    BC_CMD_GUARD,    /* dispatch the security team to the selected room */
    BC_CMD_RESTORE,  /* restore the selected jammed feed               */
    BC_CMD_DOOR,     /* toggle the booth door (East Hall side)         */
    BC_CMD_VENT,     /* toggle the booth vent seal                     */
    BC_CMD_LURE,     /* play an audio lure in the selected vent room    */
    BC_CMD_RECALL,   /* recontainment broadcast for SCP-106            */
    BC_CMD_PURGE,    /* decontaminate the selected room                */
    BC_COMMANDS
};

/* Anomalies tracked on the map. */
enum { BC_SCP173 = 0, BC_SCP049, BC_SCP939, BC_SCP106, BC_SCP008, BC_THREATS };

#define BC_THREAT_BIT(t) (1u << (t))

enum { BC_RUNNING = 0, BC_WON, BC_LOST };
enum { BC_PENDING = 0, BC_ACTIVE, BC_RESCUED, BC_GONE };
enum { BC_TONE_INFO = 0, BC_TONE_ALERT, BC_TONE_OK, BC_TONE_MIMIC };
enum { BC_CUE_NONE = 0, BC_CUE_CLICK, BC_CUE_TESLA, BC_CUE_ALARM, BC_CUE_SUCCESS, BC_CUE_KNOCK, BC_CUE_MIMIC };

#define BC_MAX_PEOPLE 6
#define BC_MAX_EVENTS 8
#define BC_MESSAGE 72
#define BC_NIGHTS 6
#define BC_LINKS 16

typedef struct {
    int a, b;      /* room indices; b may be BC_BOOTH */
    int door;      /* BC_DOOR_* that seals this link, or 0 */
    int duct;      /* 1 for ventilation ducts (SCP-939 and air only) */
} bc_link;

typedef struct {
    const char *name;
    const char *shortName; /* at most 9 characters, for handheld maps */
    int x, y;              /* map position in percent */
} bc_room_info;

typedef struct {
    const char *title;
    const char *brief;
    int seconds;           /* real seconds from 00:00 to 06:00 */
    int power;             /* starting grid charge in tenths of a percent of capacity */
    int base;              /* base load per second */
    int people;            /* D-Class in this shift */
    int starts[BC_MAX_PEOPLE];
    int required;          /* D-Class that must be extracted */
    unsigned threats;      /* BC_THREAT_BIT mask */
    int scp173Step;        /* ticks between SCP-173 moves (8 in the original) */
    int scp049Start, scp049Step, scp049Knock;
    int scp939Start, scp939Step, scp939Window;
    int scp106Start, scp106Step, scp106Window;
    int outbreakAt, outbreakStep;
} bc_night;

typedef struct {
    int id, start, stage, next, status;
} bc_person;

typedef struct {
    int tick;
    int tone, cue, number;
    char message[BC_MESSAGE];
} bc_event;

typedef struct {
    /* shared */
    int night;
    const bc_night *cfg;
    uint32_t rng;
    int tick, room, power, capacity, status, monitor;
    char reason[BC_MESSAGE];
    int doors[BC_DOORS];
    int gateReady, flashUntil;
    struct { int room, arrive, leave, ready; } guard;
    struct { int room, until; } jam;
    bc_person people[BC_MAX_PEOPLE];
    int peopleCount;
    /* anomalies: room, next move tick, and last confirmed sighting */
    struct { int room, next, seenRoom, seenAt; } scp[BC_THREATS - 1];
    int stage106;           /* 0 dormant, 1-2 roaming, 3 in the booth */
    int lure, lureReady, recallReady, purgeReady;
    int outbreak, nextSpread, boothAir;
    int contaminated[BC_ROOMS];
    struct { int room, next, alive, banging; } instance[BC_MAX_PEOPLE];
    /* radio */
    bc_event events[BC_MAX_EVENTS];
    int eventCount, eventNumber;
} bc_state;

/* Static data */
extern const bc_room_info BC_ROOM[BC_ROOMS + 1];
extern const bc_link BC_LINK[BC_LINKS];
extern const bc_night BC_NIGHT[BC_NIGHTS];
extern const int BC_COST[BC_COMMANDS];
extern const char *const BC_THREAT_NAME[BC_THREATS];
#define BC_BASE_COST 3
#define BC_DOOR_COST 12
#define BC_VENT_COST 8

/* Life cycle */
void bc_init(bc_state *s, int night, uint32_t seed);
void bc_select(bc_state *s, int room);
int  bc_command(bc_state *s, int command); /* 1 if it took effect */
void bc_set_monitor(bc_state *s, int on);
void bc_tick(bc_state *s);

/* Queries for adapters */
int bc_offline(const bc_state *s, int room);
int bc_guard_at(const bc_state *s, int room);
int bc_people_at(const bc_state *s, int room, int *out); /* returns count */
int bc_load(const bc_state *s);
int bc_count(const bc_state *s, int status);
int bc_has(const bc_state *s, int threat);
int bc_command_enabled(const bc_state *s, int command);
int bc_command_used(const bc_state *s, int command); /* 0 if this night never uses it */
int bc_threat_room(const bc_state *s, int threat);   /* -1 if absent */
int bc_instances_at(const bc_state *s, int room);
void bc_display_time(const bc_state *s, int tick, char out[6]);
const bc_event *bc_event_at(const bc_state *s, int index); /* 0 = most recent */

#ifdef __cplusplus
}
#endif
#endif
