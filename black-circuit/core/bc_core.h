/*
 * Black Circuit: Site Director - shared game rules (C99, integers only).
 *
 * You are the Site Director of Site-19's Annex. Each day runs 06:00-22:00
 * (one tick = 10 game minutes). You staff the site, schedule research tests
 * and containment maintenance from a task board, take in D-Class, answer
 * containment breaches and Chaos Insurgency raids, and keep the O5 Council
 * satisfied with research output. The site layout follows the Light,
 * Heavy and Entrance zones of SCP: Containment Breach (CC BY-SA 3.0).
 *
 * The core is deterministic: the same seed and orders give the same game.
 * Front ends call bc_tick() once per game tick and bc_order() for orders.
 */
#ifndef BC_CORE_H
#define BC_CORE_H

#include <stdint.h>

/* ------------------------------------------------------------------ time */
#define BC_TICK_MINUTES 10
#define BC_DAY_START_MINUTES (6 * 60)
#define BC_DAY_TICKS 96            /* 06:00 - 22:00 */
#define BC_CAMPAIGN_DAYS 30
/* First-person pacing: one tick every 6 real seconds while walking, so a 16-hour
   day is about 10 minutes of play. People move one room per tick; front ends walk
   them from `from` to `room` in between. */
#define BC_FP_TICK_MS 6000

/* ------------------------------------------------------------------ site */
enum { BC_LCZ = 0, BC_HCZ, BC_EZ, BC_ZONES };

enum {
    BC_K_HALL = 0, BC_K_CELL, BC_K_DCELLS, BC_K_TEST, BC_K_OFFICE, BC_K_DIRECTOR, BC_K_SECURITY,
    BC_K_BARRACKS, BC_K_GATE, BC_K_MEDICAL, BC_K_POWER, BC_K_TESLA, BC_K_CHECK, BC_K_WARHEAD,
    BC_K_SERVER, BC_K_CAFE, BC_K_STORAGE, BC_KINDS
};

enum {
    /* Entrance Zone */
    BC_R_GATEA = 0, BC_R_EZHALL, BC_R_OFFICES, BC_R_DIRECTOR, BC_R_CAFE, BC_R_EZJUNC, BC_R_MEDBAY, BC_R_GATEB,
    BC_R_BARRACKS, BC_R_EZTESLA, BC_R_SERVERS, BC_R_SCP079, BC_R_ELEC, BC_R_CHECKEZ, BC_R_SECURITY,
    /* Heavy Containment Zone */
    BC_R_CELL106, BC_R_TUNNEL, BC_R_HCZTESLA, BC_R_HCZHALL, BC_R_HCZJUNC, BC_R_LAB008,
    BC_R_CELL035, BC_R_HCZTEST, BC_R_CELL049, BC_R_PIPES, BC_R_WARHEAD, BC_R_CHECKLCZ,
    /* Light Containment Zone */
    BC_R_CELL173, BC_R_LCZHALL, BC_R_LCZTESLA, BC_R_LCZJUNC, BC_R_LCZHALL2,
    BC_R_CELL012, BC_R_DCELLS, BC_R_CELL914, BC_R_LCZTEST, BC_R_STORAGE939,
    BC_R_SURVEIL, BC_R_SCPSTORE, BC_R_ARCHIVE,
    BC_ROOMS
};

typedef struct {
    const char *name;   /* short, fits a map tile tooltip (<= 13 chars) */
    const char *source; /* SCP: Containment Breach room it is based on */
    uint8_t zone, kind;
    int8_t scp;         /* SCP housed here, or -1 */
    uint8_t x, y;       /* map grid position (9 x 8) */
    uint8_t visual;     /* 3D room archetype for the CCTV feed */
} bc_room_info;

extern const bc_room_info BC_ROOM[BC_ROOMS];
#define BC_MAP_W 9
#define BC_MAP_H 8
#define BC_MAX_LINKS 4

/* ------------------------------------------------------------------ SCPs */
enum { BC_S173 = 0, BC_S049, BC_S106, BC_S939, BC_S008, BC_S914, BC_S079, BC_S012, BC_S035, BC_SCPS };
enum { BC_SAFE = 0, BC_EUCLID, BC_KETER };
enum { BC_CONTAINED = 0, BC_BREACHED, BC_TESTING, BC_MISSING }; /* BC_MISSING: escaped or stolen */

typedef struct {
    const char *name, *nick;
    uint8_t objectClass, cell;
    uint8_t decay;     /* integrity lost per day */
    uint8_t mobile;    /* roams the site when breached */
    uint8_t upkeep;    /* days between its upkeep jobs (0: none); see docs/SITE_OPERATIONS.md */
} bc_scp_info;
extern const bc_scp_info BC_SCP[BC_SCPS];

typedef struct {
    uint8_t state, room, integrity, hp;
    uint8_t hold;      /* ticks of MTF pressure toward recontainment */
    int16_t next;      /* tick of its next action */
    uint8_t down;      /* knocked out (049, 939): ticks until it comes round; 0 = up */
    int16_t due;       /* day its next upkeep job must be done by (end of that day) */
} bc_scp;
#define BC_HP_049 6
#define BC_HP_939 6
#define BC_DOWN_TICKS 24   /* four hours to carry it home */

/* ------------------------------------------------------------------ people */
/* Site staff come first (BC_CREW of them: the crew a test or job asks for), then the hostiles.
   Containment specialists work in hazmat suits: Keter upkeep needs them, and SCP-008 contamination doesn't take them. */
enum { BC_U_DCLASS = 0, BC_U_RESEARCHER, BC_U_GUARD, BC_U_MTF, BC_U_SPECIALIST, BC_U_CI, BC_U_INSTANCE, BC_UNIT_TYPES };
#define BC_CREW 5
enum {
    BC_ST_IDLE = 0,   /* at home or at a post */
    BC_ST_MOVING,
    BC_ST_TASK,       /* assigned to a scheduled test */
    BC_ST_HOSTILE,    /* CI agent, SCP-008 instance or rioting D-Class */
    BC_ST_ARRIVING,   /* in transit to a gate */
    BC_ST_RESPOND,    /* guard or MTF answering a threat (or hunting an SCP); returns to `post` after */
    BC_ST_ESCORT      /* guard walking D-Class to `goal`; returns to `post` after */
};
#define BC_MAX_UNITS 112

typedef struct {
    uint8_t alive, type, state, room, dest, home, hp, mole;
    int8_t task;      /* schedule slot, or -1 */
    uint8_t goal;     /* CI: target room; rioters: exit gate; moles: cell to sabotage */
    uint8_t wait;     /* ticks held at a locked door, or at the goal */
    int16_t arrive;   /* tick of arrival (BC_ST_ARRIVING) */
    uint16_t number;  /* D-9341, staff number */
    uint8_t post;     /* BC_ST_RESPOND: room to return to */
    int8_t hunt;      /* BC_ST_RESPOND: SCP being hunted, or -1 */
    int8_t escort;    /* D-Class: unit escorting them, or -1. D-Class never walk anywhere alone. */
    uint8_t led;      /* D-Class: walking with their escort */
    uint8_t patrol;   /* 1-4: walks a patrol route while idle; 0: none */
    uint8_t way;      /* patrol: next waypoint */
    uint8_t from;     /* room at the start of this tick (first person: walk from here to `room`) */
    uint8_t you;      /* the player: the simulation never moves or orders this unit */
    uint8_t classE;   /* exposed to an anomaly: the SCP + 1 (0: no). Off duty until the Medical Bay clears them. */
    uint8_t screen;   /* Class E: ticks of screening done at the Medical Bay (BC_ISOLATED: held in isolation) */
    uint8_t infected; /* SCP-008: ticks since infection, from 1 (0: clean). Turns at BC_008_TURN. */
    uint8_t force;    /* BC_FORCE_*: a task force called in from outside; leaves through its gate when its job is done */
} bc_unit;
/* Task forces the O5 send on call (docs/SITE_OPERATIONS.md, section 6), one call of each a day. They take no
   orders and draw no pay: Beta-7 "Maz Hatters" (4 hazmat MTF) clean SCP-008 contamination and hunt instances;
   Nu-7 "Hammer Down" (8 MTF, an hour out, only at RED alert) fight every hostile and hold every loose SCP;
   Alpha-45 "Janitors" (3 specialists) rebuild the weakest cells' containment after breaches. */
enum { BC_FORCE_NONE = 0, BC_FORCE_BETA7, BC_FORCE_NU7, BC_FORCE_ALPHA45, BC_FORCES };
#define BC_PATROLS 2  /* guards and researchers on patrol at once (each) */

/* ------------------------------------------------------------------ tests and tasks */
typedef struct {
    uint8_t scp;
    const char *name;
    uint8_t need[BC_CREW];  /* D-Class, researchers, guards, MTF, containment specialists */
    uint8_t ticks;          /* duration */
    uint8_t place;          /* 0: the SCP's cell, else a room id */
    uint8_t risk;           /* breach chance, percent */
    uint8_t lethal;         /* chance per D-Class of death, percent */
    uint8_t research;       /* research points on success */
    uint8_t funds;          /* funding on success (thousands) */
    int8_t integrity;       /* containment integrity change */
    uint8_t maintenance;    /* 1: the object's upkeep job (one per object, BC_SCP[].upkeep days apart) */
    uint8_t forbidden;      /* 1: the object's article forbids it: O5 Council only, and costs reputation when granted */
    uint8_t exposes;        /* 1: the staff in the room come out Class E (quarantine and screening at the Medical Bay) */
} bc_test_info;

/* Who signs a test off (docs/SITE_OPERATIONS.md, section 4): Safe objects' tests and every upkeep job are
   approved by a senior researcher; Euclid by the Site Director (booking it); Keter by the Director and a vote
   of the O5 Council (a majority of 13); forbidden ones by the O5 alone (two-thirds: 9 of 13). */
enum { BC_APPROVE_AUTO = 0, BC_APPROVE_DIRECTOR, BC_APPROVE_O5, BC_APPROVE_O5_ONLY };
int bc_test_approval(int test);
/* A board test's O5 request: none filed, waiting for the next sitting, granted or denied. */
enum { BC_O5_NONE = 0, BC_O5_PENDING, BC_O5_GRANTED, BC_O5_DENIED };
#define BC_O5_NOON 36      /* the Council sits at 12:00 and 18:00 (ticks) */
#define BC_O5_EVENING 72
#define BC_O5_SEATS 13
extern const bc_test_info BC_TEST[];
extern const int BC_TEST_COUNT;

#define BC_BOARD 6
#define BC_SCHEDULE 8
enum { BC_SCH_EMPTY = 0, BC_SCH_PENDING, BC_SCH_GATHER, BC_SCH_RUNNING };

typedef struct {
    uint8_t test, used;
    uint8_t o5, votes;      /* BC_O5_*; votes for, once the Council has sat */
} bc_board_item;

typedef struct {
    uint8_t state, test, room;
    int16_t start, timer;
} bc_sched;

/* ------------------------------------------------------------------ events and log */
enum { BC_TONE_INFO = 0, BC_TONE_ALERT, BC_TONE_OK, BC_TONE_CI };
enum { BC_CUE_NONE = 0, BC_CUE_CLICK, BC_CUE_ALARM, BC_CUE_SUCCESS, BC_CUE_GUNFIRE, BC_CUE_TESLA, BC_CUE_ANNOUNCE };

#define BC_EVENTS 24
typedef struct {
    int16_t day, tick;
    uint8_t tone, cue;
    int16_t number;
    char message[64];
} bc_event;

/* ------------------------------------------------------------------ orders */
enum {
    BC_O_SEND = 0,   /* a: unit type, b: room. Sends the nearest available unit and posts it there. */
    BC_O_RECALL,     /* a: room. Posted staff there go home. */
    BC_O_HIRE,       /* a: unit type up to BC_U_SPECIALIST (D-Class come in batches of 4, MTF in squads of 4). */
    BC_O_SCHEDULE,   /* a: board slot, b: start tick (today) */
    BC_O_CANCEL,     /* a: schedule slot */
    BC_O_DOOR,       /* a: checkpoint room. Toggle the lock. */
    BC_O_TESLA,      /* a: tesla room. Toggle. */
    BC_O_LOCKDOWN,   /* lock (or unlock) every checkpoint */
    BC_O_FEMUR,      /* SCP-106 Recall Protocol (SCP:CB's femur breaker): a D-Class lure is escorted to
                        its chamber and put on the PA until 106 comes. Runs over several ticks (bc_state.recall). */
    BC_O_DECON,      /* a: room. Decontamination sweep. */
    BC_O_CHECK,      /* a: room. Background check of the staff there. */
    BC_O_NEXTDAY,    /* begin the next day after the report */
    BC_O_RESPOND,    /* a: room. Up to 6 of the nearest free guards go and fight there, then return. */
    BC_O_RECONTAIN,  /* a: SCP. Every free MTF hunts it down (they follow it) and holds it until recontained. */
    BC_O_ARMORY,     /* upgrade guard weapons (two tiers) */
    BC_O_REQUEST,    /* a: board slot. File a Keter or forbidden test with the O5 Council; answered at its next sitting. */
    BC_O_BETA7,      /* call MTF Beta-7 for SCP-008: four hazmat MTF who clean out contamination and hunt instances */
    BC_O_NU7,        /* call MTF Nu-7 at RED alert: eight MTF, an hour out; they fight everything and leave when it is over */
    BC_O_ALPHA45,    /* call MTF Alpha-45: three specialists who restore the weakest cells' integrity */
    BC_ORDERS
};

/* SCP-106 Recall Protocol stages: the lure on its way, the lure on the PA (every 20 minutes until 106
   comes, as the SCP-106 article's protocol has it), 106 in the chamber and the chamber sealing. */
enum { BC_RECALL_OFF = 0, BC_RECALL_GATHER, BC_RECALL_LURE, BC_RECALL_SEAL };

/* Site alert levels (docs/SITE_OPERATIONS.md, section 6). The site raises the level at once and
   lowers it after half an hour of calm. Orange seals the checkpoints around the incident's zone, red
   seals them all; staff cards still open those (not while SCP-079 is loose), SCPs and rioters are held.
   Orange also holds new tests in that zone and sends free MTF after the loose SCPs. */
enum { BC_ALERT_GREEN = 0, BC_ALERT_YELLOW, BC_ALERT_ORANGE, BC_ALERT_RED };
extern const char *const BC_ALERT_NAME[4];
/* bc_state.locked[] values for a checkpoint */
/* checkpoint locks: the Director's seal, an alert lockdown (staff cards open it), and SCP-079's (lifted when it is rebooted) */
enum { BC_LOCK_OPEN = 0, BC_LOCK_SEALED, BC_LOCK_ALERT, BC_LOCK_079 };

enum { BC_COST_D = 40, BC_COST_RESEARCHER = 60, BC_COST_GUARD = 50, BC_COST_MTF = 260, BC_COST_SPECIALIST = 80,
       BC_COST_DECON = 35, BC_COST_CHECK = 15, BC_COST_FEMUR = 0, BC_COST_ARMORY = 200, BC_COST_BETA7 = 150,
       BC_COST_NU7 = 500, BC_COST_ALPHA45 = 180 };
#define BC_ARMORY_MAX 2
#define BC_MTF_CALLS 2  /* MTF squads the O5 Council will send per day */

/* ------------------------------------------------------------------ roles */
/* Who the player is. The Director game (DSi, PC) is BC_ROLE_DIRECTOR with no player unit. */
enum { BC_ROLE_DIRECTOR = 0, BC_ROLE_DCLASS, BC_ROLE_RESEARCHER, BC_ROLE_GUARD, BC_ROLE_MTF, BC_ROLE_CI, BC_ROLES };

typedef struct {
    const char *name;
    uint8_t unit, start;   /* unit type and room the player starts as / in */
    /* odds, percent of the Director game's: the events this role cares about come more often */
    uint8_t tests;         /* tests the site books by itself (autopilot) */
    uint8_t riots, breaches, raids;
    uint8_t card;          /* keycard level the player carries (first person: which doors open) */
} bc_role_info;
extern const bc_role_info BC_ROLE[BC_ROLES];

/* ------------------------------------------------------------------ keycards */
/* docs/SITE_OPERATIONS.md, section 1. Every room's door has a level, 0-4, and a card opens that level and
   below: offices 1, labs and Safe/Euclid cells 2, Keter chambers (and SCP-008's biohazard lab) and the
   armories 3, the Director's office and the warheads 4. In the simulation a door decides who may be
   posted or work in a room, not who walks through: corridors are open, and an alarm opens every door
   to the response (guards answer a fight anywhere, MTF hunt anywhere). A test crew goes in on its
   senior member's card. CI agents' stolen cards are flagged, so they blow Level 3 chamber doors. */
int bc_room_level(int room);
int bc_clearance(int unitType);          /* card each kind of unit carries; D-Class none */
int bc_may_post(int unitType, int room); /* BC_O_SEND: their card opens it, or it is home; D-Class go with a guard */
int bc_test_level(int test);             /* door level a test needs (SCP-914's tests: Level 3, its article) */
int bc_test_card(int test);              /* the crew's senior card (every test's crew can open its door) */

/* ------------------------------------------------------------------ Class E */
/* docs/SITE_OPERATIONS.md, section 1: staff exposed to an anomaly are Class E until the Medical Bay clears
   them. Exposed by a test that `exposes`, by contact with SCP-035's host, or by light reaching SCP-012 (a
   power failure). They stop work, walk to the Medical Bay, and are screened there, BC_MEDBAY_BEDS at a
   time: an hour, or two with a psychological evaluation after SCP-012 or SCP-035 (their articles).
   A failed evaluation means amnestics and a transfer: they leave the site (not a death). */
#define BC_MEDBAY_BEDS 4
int bc_screen_ticks(int scp);           /* screening time for an exposure to this SCP */
int bc_psych_fail(int scp);             /* percent who fail the psychological evaluation (0: none given) */
#define BC_ISOLATED 255                  /* bc_unit.screen: tested positive for SCP-008, held at the Medical Bay */

/* ------------------------------------------------------------------ SCP-008 */
/* docs/SITE_OPERATIONS.md, SCP-008. Infection is a clock, not a coin toss: symptoms after BC_008_SYMPTOMS
   ticks, turning at BC_008_TURN (the article's 3 and ~23 hours, shortened for pace). Staff caught in a
   contaminated room or bitten are Class E: Medical finds the infection and holds them in isolation, where
   they die at the turn instead of turning. There is no cure on site. MTF, containment specialists and CI
   wear protection. DECON is incineration: it kills everyone in the room. The SCP-008 lab burns by itself
   soon after a breach if the power is on, and after BC_008_BLACKOUT ticks without power. */
#define BC_008_SYMPTOMS 18
#define BC_008_TURN 36
#define BC_008_BURN 2        /* ticks after a breach before the lab's own incinerators fire */
#define BC_008_BLACKOUT 48   /* eight hours without power */
#define BC_BETA7_SQUAD 4
#define BC_BETA7_WORK 3      /* ticks a Beta-7 team takes to clean a room (no instances in it) */
#define BC_NU7_SQUAD 8
#define BC_NU7_ETA 6         /* an hour: they come from outside the site */
#define BC_ALPHA45_SQUAD 3
#define BC_ALPHA45_FIX 90    /* they work on cells below this integrity */
#define BC_ALPHA45_CALL 60   /* and can be called when a cell is below this */

/* ------------------------------------------------------------------ incident reports */
/* docs/SITE_OPERATIONS.md, section 5: a report for every breach, riot, raid, exposure and staff death outside
   them. One is bad if staff died, it ran over three hours, it was still open at the end of the day, a D-Class
   got off the site or an SCP was lost. BC_REVIEW_BAD bad reports in a week bring an O5 review. */
enum { BC_REP_BREACH = 0, BC_REP_RIOT, BC_REP_RAID, BC_REP_EXPOSURE, BC_REP_FATALITY };
enum { BC_FLAW_DEATHS = 1, BC_FLAW_SLOW = 2, BC_FLAW_OPEN = 4, BC_FLAW_ESCAPE = 8, BC_FLAW_LOST = 16 };
#define BC_REPORTS 16
#define BC_REPORT_SLOW 18
#define BC_REPORT_STAFF 2  /* staff deaths that make a report bad (one is a loss; two is a failure) */
#define BC_REVIEW_BAD 3
#define BC_REVIEW_COST 4
#define BC_COMMENDATION 3 /* reputation for a week with no bad report */
typedef struct {
    uint8_t kind, open, flaws;  /* BC_REP_*; still running; BC_FLAW_* once closed (0: a clean report) */
    int8_t scp;                 /* the SCP (breach, exposure), or -1 */
    uint8_t room;               /* where it started */
    uint8_t deaths, staff;      /* everyone killed while it was open; of those, staff */
    uint8_t count;              /* agents, rioters or staff exposed */
    int16_t start, end;         /* ticks */
} bc_report;

/* ------------------------------------------------------------------ state */
enum { BC_RUNNING = 0, BC_DAY_OVER, BC_WON, BC_LOST };

typedef struct {
    int day, dayLength;          /* day number from 1; dayLength grows while a breach is active */
    int tick;                    /* ticks into the current day */
    int status;
    uint32_t rng;
    int funds, research, weekResearch, reputation;
    int quota;                   /* research needed by the end of the week */
    int power, powerFix;         /* 1 on, 0 failure; repair progress */
    uint8_t locked[BC_ROOMS];    /* checkpoint locks */
    uint8_t tesla[BC_ROOMS];     /* tesla gates enabled */
    uint8_t contaminated[BC_ROOMS];
    uint8_t fight[BC_ROOMS];     /* shots fired there this tick */
    int armory;                  /* guard weapon tier, 0-BC_ARMORY_MAX */
    int captured;                /* CI agents taken alive */
    int mtfCalls;                /* MTF call-ins left today */
    int16_t deconReady, femurReady, nextSpread, raidAt, nextNumber;
    uint8_t recall, recallTries;  /* SCP-106 Recall Protocol: BC_RECALL_* stage; PA broadcasts so far */
    int16_t recallNext;           /* tick of the next step */
    uint8_t alert, alertZone, alertCalm; /* BC_ALERT_*; zone of the incident behind it; calm ticks so far */
    char alertWhy[48];            /* what raised it */
    bc_scp scp[BC_SCPS];
    bc_unit unit[BC_MAX_UNITS];
    bc_board_item board[BC_BOARD];
    bc_sched sched[BC_SCHEDULE];
    bc_event events[BC_EVENTS];
    int eventCount, eventNumber;
    /* today's figures for the end-of-day report */
    int dayResearch, dayFunds, dayDeaths, dayStaffDeaths, dayBreaches, dayTests, dayPayroll, dayGrant;
    int totalDeaths, totalBreaches, totalTests;
    int dayExposed, dayReassigned;  /* staff made Class E today; failed a psych evaluation and left the site */
    int16_t burnAt;               /* SCP-008 lab: tick its incinerators fire (0: none due) */
    int16_t powerOut;             /* ticks since the power failed */
    uint8_t forceCalls[BC_FORCES]; /* task force calls left today (one each) */
    bc_report report[BC_REPORTS]; /* today's incident reports */
    int reportCount, weekBad, reviews; /* bad reports this week (towards a review); O5 reviews so far */
    int weekFlawed;               /* bad reports this week in all (none: a commendation) */
    char reason[96];
    uint8_t links[BC_ROOMS][BC_MAX_LINKS];
    uint8_t linkCount[BC_ROOMS];
    int role;                    /* BC_ROLE_* */
    int player;                  /* unit index of the player, or -1 */
} bc_state;

void bc_init(bc_state *s, uint32_t seed);
void bc_tick(bc_state *s);
/* Returns 1 if the order was carried out. */
int bc_order(bc_state *s, int order, int a, int b);
/* Would the order be accepted right now? */
int bc_order_ok(const bc_state *s, int order, int a, int b);
int bc_order_cost(const bc_state *s, int order, int a);

/* queries */
int bc_count(const bc_state *s, int type, int room);   /* room -1: whole site; counts living units */
int bc_count_free(const bc_state *s, int type);        /* idle at home, available for tasks */
int bc_class_e(const bc_state *s, int room);           /* Class E staff (room -1: whole site); see BC_MEDBAY_BEDS */
int bc_burn_toll(const bc_state *s, int room);         /* people an incineration there would kill (not the infected) */
int bc_isolated(const bc_state *s);                    /* staff in SCP-008 isolation at the Medical Bay */
int bc_force(const bc_state *s, int force);            /* that task force's people on site (or inbound) */
int bc_force_ok(const bc_state *s, int force);         /* whether it can be called now (BC_O_BETA7 / NU7 / ALPHA45) */
int bc_report_bad(const bc_state *s);                  /* today's bad incident reports */
/* One line for a report: "14:40 SCP-939 breach 3h40, 3 dead: KILLED" (narrow: "939 breach", for 40 columns). */
void bc_report_line(const bc_state *s, int index, int narrow, char *out, int size);
int bc_hostiles_at(const bc_state *s, int room);
int bc_scp_at(const bc_state *s, int room, int scp);   /* breached SCP present */
int bc_breaches(const bc_state *s);
int bc_humans_at(const bc_state *s, int room);
int bc_next_hop(const bc_state *s, int from, int to); /* -1 if unreachable */
int bc_is_linked(const bc_state *s, int a, int b);
const bc_event *bc_event_at(const bc_state *s, int index); /* 0 = newest */
void bc_clock(int tick, char out[6]);                  /* "HH:MM" */
int bc_test_room(int test);
const char *bc_unit_name(int type);
/* One line on how to recontain a breached SCP (fits 40 columns), or "". */
const char *bc_recontain_hint(int scp);
/* Upkeep: the object's job on BC_TEST (-1: none), and days until it is due (0: today, below 0: overdue;
   99 if it has none or isn't contained). */
int bc_upkeep_job(int scp);
int bc_upkeep_days(const bc_state *s, int scp);
/* Armed staff (guards, MTF) in a room. */
int bc_armed_at(const bc_state *s, int room);

/* first person */
/* Choose who the player is: sets the role's odds and puts the player's unit on the site
   (none for BC_ROLE_DIRECTOR). Call right after bc_init; returns the unit index or -1. */
int bc_join(bc_state *s, int role);
int bc_player(const bc_state *s);                     /* player's unit index, or -1 if dead or none */
int bc_player_move(bc_state *s, int room);            /* walk into a linked room through an open door; 1 if done */
int bc_scp_down(const bc_state *s, int scp);          /* knocked out and waiting to be carried back */
/* Damage a shootable SCP (049, 939) for the player's shots; returns 1 if that knocked it out. */
int bc_shoot_scp(bc_state *s, int scp, int damage);
/* Damage a hostile unit (CI, instance, rioter) for the player's shots; returns 1 if it died. */
int bc_shoot_unit(bc_state *s, int unit, int damage);
/* Start a site event now (the first-person game paces its own): BC_INC_RIOT; BC_INC_RAID with a: gate
   (BC_R_GATEA / BC_R_GATEB, else either) and b: agents (0: the usual); BC_INC_BREACH with a: SCP. 1 if it happened. */
enum { BC_INC_RIOT = 0, BC_INC_RAID, BC_INC_BREACH };
int bc_incident(bc_state *s, int kind, int a, int b);
/* The player died where they stand (`how`: "was killed by SCP-173"). */
void bc_player_die(bc_state *s, const char *how);

#endif
