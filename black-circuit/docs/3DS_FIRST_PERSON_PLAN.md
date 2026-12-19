# Black Circuit 3D: first-person 3DS plan

Status: steps 1 to 4 are built: the shared core changes, the walkable site,
a living site (the whole facility, with the simulation's people and loose
SCPs walking it) and the security guard with the P90. Step 2 ran on a real
3DS at 29-30 fps; steps 3 and 4 still need a run on hardware. It builds for
the 3DS (`3ds_fp/`, also as an installable .cia) and as a PC preview
(`web/Black_Circuit_3D.html`). The DSi and PC versions stay the site-director game; this is a second,
first-person game for the 3DS that runs the same site simulation underneath.

## The idea in one paragraph

You pick a role, then walk Site-19 in first person while the whole site keeps
running around you: tests are booked and run, D-Class are escorted, patrols
walk their routes, SCPs breach, the Chaos Insurgency raids. What you see
depends on where you are; what happens does not. The events your role cares
about happen more often, so every role has something to do.

## Roles

| Role | You do | Weapon | Happens more often |
|------|--------|--------|--------------------|
| D-Class | Get pulled from the cells and escorted to tests; survive them; start or join riots; escape | Pistol (taken from a guard in a riot) | Tests on you, riots, escape chances |
| Researcher | Book tests at a terminal, call guards, call the D-Class you need, walk to the SCP and run the test | None | Tests, containment upkeep |
| Security guard | Escort D-Class, guard tests, patrol, answer breaches, call backup | P90 | Escorts, small breaches, riots |
| MTF (Epsilon-11) | Same job as the guard, at a bigger scale | M4A1-style assault rifle | Breaches, CI raids |
| Chaos Insurgency | Raid the site: get in, reach a target (steal an SCP, copy the database), get out | AK-47 | Your own raid's objectives; site security responds to you |
| Site Director | Today's game: the map, orders and tests, plus walking the site in person | None | As now |

Choosing a role starts a fresh site for that role ("reset"); each role keeps
its own save.

### How the site has to work for this (changes to the shared core)

These make the simulation correct enough to walk around in. They go into the
shared core, so the DSi and PC director game gets them too.

1. **D-Class are escorted, never walk alone.** A test needing D-Class sends
   a guard to the D-Class cells first; the guard collects them and walks them
   to the test room. Today D-Class walk to tests by themselves; that goes.
   Escorts can fail (a D-Class breaks away during a riot).
2. **Calling people takes time.** A researcher calls guards; they come from
   where they are. Nobody teleports.
3. **Patrols.** Two guards and two researchers walk set routes around the site
   all day, and still react as guards and researchers (guards answer threats).
4. **SCP health and knock-out.** SCP-049, SCP-939 and SCP-008 instances
   have health.
   - 049 and 939: at zero they are knocked out, not killed. They then have to
     be carried back (MTF or guards escort them to their cell) before they
     come round.
   - SCP-008: every instance has to be killed and the rooms decontaminated.
   - SCP-173 cannot be shot (canon): keep eyes on it and cage it back.
   - SCP-106 cannot be shot: femur breaker, as now.
   - SCP-035: kill the host, recover the mask.
5. **A player slot.** One unit in the simulation is you. The simulation
   never moves it; your actions turn into the same orders the director gives
   (call guards, book a test, open a door).
6. **Role weights.** Each role has its own odds for tests, riots, breaches and
   raids (table above).
7. **Real-time pacing.** A walk across the site has to match the clock. Plan:
   one simulation tick (10 game minutes) every 6 real seconds while walking,
   so a 16-hour day is about 10 minutes of play. People move one room per tick
   in the simulation and walk that room in between.

## The walkable site

The site stays the same 40-room, 9x8 grid, laid out like SCP: Containment
Breach, where every room is one 8 m square tile. Each tile gets a walkable
module, and the map is fleshed out with more halls and side rooms between
the ones we have.

- **Modules by connections**, as SCP:CB does it: dead end, straight,
  corner, T and four-way. Each module's doorways come from the room links
  already in the core, so the walkable site always matches the map.
- **Interiors** reuse today's 12 room types and their props (cells, tesla
  gates, checkpoints, the 914 machine, server racks). Today's rooms are built
  to be seen from one camera; they need back walls, ceilings and doorways on
  every linked side.
- **Doors** open and close for real: checkpoints lock, cells seal, CI blow
  doors. Locked doors block your path the way they block the simulation's.
- **Collision** is per tile: walls with gaps at the doorways, plus a few
  boxes for props. That is cheap and enough for first person.
- **Drawing**: only your room, the rooms through open doorways, and one ring
  beyond. Old 3DS budget: about 4,000 to 6,000 triangles a frame at 30 fps,
  with a short fog distance down the long halls.

## Controls (stylus look)

| Input | Action |
|-------|--------|
| Circle Pad | Move and strafe |
| Stylus drag on the bottom screen | Look |
| R (ZR on a New 3DS) | Fire (built: the guard's P90) |
| L (ZL on a New 3DS) | Aim down sights (built: zoom, tighter spread, slower turning) |
| A | Interact (built: doors; to come: terminals, pick up, grab a D-Class) |
| B | Hold to run (built) |
| X | Radio (built: up to six free guards respond to your room) |
| Y | Reload (built) |
| START | Map menu (pauses the game) |
| SELECT | Role's task list (for now: the frame counter) |
| D-Pad | Look (built); weapon or item later |
| C-Stick (New 3DS) | Look (built) |

The bottom screen splits: most of it is the look pad, and a strip shows
health, ammo, your current task and a minimap. Opening the map pauses the
game; tap a room to see what is there or, as a researcher or director, give
orders.

## Combat

- Hitscan weapons, small magazines and spare ammo, a short reload.
  - Guards: P90.
  - MTF: M4A1-style rifle.
  - D-Class rioters: pistols.
  - CI: AK-47.
- People have health; the wounded can be helped to the Medical Bay.
- Weapons are our own low-poly models, built from the same parts as the
  characters, not copied from any game.

## Hardware targets

Every 3DS model, including the original 3DS and 2DS:

- **Speed:** 30 fps on the original's 268 MHz processor.
- **Memory:** the whole site is built at once: 56,736 vertices (about
  800 KB), so there is no need to load one zone at a time.
- **New 3DS:** the C-Stick looks too, and ZL/ZR aim and fire (built).
- **Stereo 3D:** the 3D slider works once the camera is in first person,
  which is cheap to add.

## Order of work (each step is playable)

1. **Core changes** (escorts, patrols, SCP health and knock-out, player slot,
   role weights, pacing). Also in the DSi game; tested with the existing core
   tests. **Done.** In `core/bc_core.h`: `bc_join` (pick a role, get the
   player's unit), `bc_player`, `bc_player_move`, `bc_shoot_scp`,
   `bc_scp_down`, `BC_ROLE[]` odds, `BC_FP_TICK_MS`, and each unit's `from`
   room for walking between ticks. Not yet: SCP-035's mask to recover, and the
   site booking its own tests for non-director roles (the `tests` odds are
   there for it; that comes with step 3).
2. **Walk the site**: modules, collision, doors, stylus look, pause map.
   Empty site, Light Containment only. Check 30 fps on an original 3DS.
   **Done, except the frame-rate check on hardware.** `shared/fp/bc_walk.c`
   builds the 13 Light Containment tiles from the room links (7,138
   triangles in all), with per-tile collision walls and boxes, doors that
   open, lock in a checkpoint lockdown and seal toward zones not built yet,
   and a view list (your room, rooms through open doors and one ring beyond,
   frustum-culled). `shared/fp/bc_fp.c` is the front end: Circle Pad walking
   (B runs), stylus or D-Pad look, A for doors, START for the pause map, a
   minimap, and the simulation ticking underneath every 6 seconds. The
   busiest view is 4,410 triangles with every door open, inside the
   4,000-6,000 budget; the 3DS build has fog from 9 m to 22 m. On hardware
   it holds 29-30 fps. Not done: stereo 3D (the C-Stick came with step 4).

   Learned on hardware (the emulator-free way): the GPU froze on the first
   frame that drew anything until the vertex shader became a pass-through.
   The CPU now transforms every vertex into clip space each frame and sends
   floats only (integer attributes also hung), as another 3DS port found.
   Every texture also needs t = 1 - row / height: the first stored row sits
   at t = 1 (read straight, the 2D screens, signs and SCP-173 were upside
   down; plain walls hid it). The 3DS build keeps a stall detector: if a frame does not
   finish in 3 s, the bottom screen says which startup stage it was in.
3. **A living site**: simulation people walk the halls, patrols, escorts,
   tests acted out where they happen (the camera choreography we already
   have, in 3D space). **Built; tests acted out are still to do.** All three
   zones are walkable (40 tiles, 18,718 triangles, 31 doors; the worst view
   is 3,890 triangles before people). `shared/fp/bc_life.c` gives everyone
   the simulation has on site a body: they walk from room to room through
   the doorways (opening doors on the way), stand at a spot of their own
   when they get there, and catch up out of sight if they fall behind.
   Hostiles in your room, or close with a clear line, come for you. SCP-173
   is no longer built into its cell: it stands there while contained and
   walks once it breaches. The nearest 8 people are drawn (about 300
   triangles each), lit from their normals.
4. **Security guard** role with the P90, breaches, backup calls. This is the
   first full mode. **Built.** You start in the Security office. The P90
   holds 50 rounds (200 spare, restocked at Security or the Barracks), fires
   14 a second, and is hitscan with spread that tightens while aiming; walls
   and shut doors stop shots. Three hits take one point of the simulation's
   health from a Chaos agent, an SCP-008 instance or a rioter, so a CI agent
   takes nine. SCP-049 and SCP-939 can be knocked out; bullets do nothing to
   SCP-173 or SCP-106. Chaos agents and armed rioters shoot back, instances
   and 939 claw, 049 kills at a touch, 106 drags you down. SCP-173 moves only
   while nobody looks: near it a blink meter runs out every 6.5 s and the
   screen goes dark for a quarter of a second, and if it reaches you unseen
   it kills you. Health comes back after 6 s out of harm. If you die (or the
   site is lost), A starts a new shift on a fresh site. The simulation no
   longer kills the player off-screen: its SCPs and hostiles pick other
   victims, and the front end hurts you where you stand.
   Pacing: the site's own odds suit a director's day (riots only when the
   cells are short of guards, breaches once containment wears down, raids
   from day 3), so a guard could wait half a day for anything. The front end
   now adds incidents (`bc_incident` in the core): two Chaos scouts at the
   gate nearest you 45-65 s into a shift, then a riot, a raid or a breach
   every two to three and a half minutes while the site is quiet (four
   times slower while trouble is loose). Alarms also show on the top screen.
   People wear the director game's models: security in the white suit and
   yellow visor, MTF in the dark gear (`bc_unit_model`, shared).
   `tests/test_fp.c` plays it: people keep up with the simulation, a CI
   agent goes down to the P90, reloading, the radio, SCP-173 holds still for
   two seconds while watched and kills when you look away, and a new shift.
   **Milestone 1 (feel and sound): built.**
   - Sound: 40 of SCP:CB's sounds (16 kHz mono, 2.2 MB, with the PA and siren added for alert levels) in
     `shared/fp/generated/bc_sfx_data.c`. The front end queues them each frame
     (`bc_fp.sounds`), quieter with distance and through walls and panned to
     where they happen. The 3DS plays them with ndsp on 16 channels, the PC
     preview with Web Audio. You hear your P90, hits and ricochets, the
     magazine, your steps, every door anyone opens or shuts, SCP-173's
     scraping when it moves unseen and the snap, 049, 939 and 106 when they
     hunt, hurt and falling bodies, alarms, the radio and the MTF's lines,
     and the site's ambience now and then.
   - Fights you can see: guards and MTF near you face Chaos agents, armed
     rioters, and SCP-049 or 939, stand their ground and fire bursts with
     muzzle flashes; Chaos and rioters do the same to them. Their bullets
     count a little (the simulation still decides who dies each tick).
   - The dead fall and stay, lying in blood (the last 24); downed 049 and
     939 lie down too.
   - The P90 is a small 3D model now, drawn over everything, with recoil,
     a walk sway, a reload dip and a star-shaped muzzle flash.
   - SCP-173 (and 049, 939): with one loose in sight or within two
     doorways, X calls the MTF: the free squads hunt it, or a squad is
     called in at Gate A (two a day), and they join the hunt when they
     arrive. The top screen shows "MTF EN ROUTE", then "MTF HOLDING
     SCP-173 n/3" as they pin it; the task line says "SCP-173 LOOSE: keep
     eyes on it, X calls MTF"; and its recontainment is announced. SCP-106
     gets advice instead: run.
   `tests/test_fp.c` checks the sounds queued, the body that stays, a guard
   and a Chaos agent firing at each other, and the MTF recontaining SCP-173
   after an X call (18 s in the test).
5. **Researcher**, then **D-Class**, then **MTF**, then **CI**, then
   **Director on foot**.
6. **Polish**: stereo 3D, saves per role, a performance pass on an
   original 3DS.

## Open questions

- In the role notes, "939, 09, 049": did "09" mean SCP-096? It is not on the
  site yet; adding it means a new model and cell.
- Should the director role also walk around in first person, or stay the
  map-and-console game it is now?
- Keycards: should doors need a clearance level by role (D-Class none,
  researcher 2, guard 3, MTF 4, CI stolen cards)?
- Dying: end the run, or respawn as a new member of the same role?
