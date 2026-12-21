# Black Circuit: Site Director

An SCP Foundation site-management game for Nintendo 3DS, Nintendo DS/DSi and
the PC (browser). You are the Site Director. Day by day you staff the site,
take in D-Class, book research tests and containment upkeep from a task board,
schedule them through the day, move guards, MTF and researchers around, and
answer containment breaches, SCP-008 outbreaks, power cuts, D-Class riots,
Chaos Insurgency raids and CI moles among your own hires. Hold the site for 30
days and keep the O5 Council's weekly research quota.

| Build | File | Status |
|-------|------|--------|
| PC | `web/Black_Circuit_Director.html` | One self-contained file: open it in any modern browser |
| DS / DSi (homebrew, DSi-enhanced) | `dsi/BlackCircuitDirector.nds` | Builds clean; tested in DeSmuME |
| 3DS (homebrew) | `3ds/BlackCircuitDirector.3dsx` | Builds clean; not yet run on an emulator or hardware |

## The site

40 rooms in three zones, laid out after the Light Containment, Heavy
Containment and Entrance zones of *SCP - Containment Breach* (CC BY-SA 3.0):
Gate A and B, offices, the Director's office, cafeteria, medical bay, MTF
barracks, server farm, electrical, security, three tesla gates, two
checkpoints, warheads, testing rooms, the D-Class cells, storage and the
containment cells of SCP-173, 049, 106, 939, 008, 914, 079, 012 and 035
(SCP-914 is the machine from SCP:CB's 914 room, shown in its chamber).

| SCP | When it breaches | How to handle it |
|-----|------------------|------------------|
| SCP-173 | Moves between rooms; kills a lone person, freezes while two or more are watching | Keep people in pairs; RECONTAIN sends MTF to hunt it, 2+ watching for three ticks recontain it |
| SCP-049 | Walks the halls and "cures" people | Guards and MTF shoot it down (it is knocked out, not killed), then two of them carry it back to its cell before it comes round |
| SCP-106 | Teleports, takes a victim, rests | LURE starts the Recall Protocol (SCP:CB's femur breaker): guards escort a D-Class to its chamber, the lure goes on the PA every 20 minutes until 106 comes, and the chamber seals |
| SCP-939 | Hunts, and mimics staff on the radio | Shoot it down, then carry it back to storage, as with SCP-049 |
| SCP-008 | Contaminates rooms; the infected turn into hostile instances six hours later | Kill every instance, BURN the rooms (incineration: clear them first) or call MTF Beta-7 |
| SCP-079 | Locks and unlocks checkpoints, disables teslas | A researcher in the Server Farm reboots it; the checkpoints it seized open again |
| SCP-035 | Possesses a host who wanders the site | Guards and MTF |

Tests earn research points and funding but wear containment integrity down;
upkeep jobs restore it. Low integrity makes breaches likely.

Every object has its own upkeep job, on the schedule and with the crew its
documents ask for (see docs/SITE_OPERATIONS.md):

| SCP | Job | Every | Crew |
|-----|-----|-------|------|
| SCP-173 | Cell cleaning, 3-person rule | 2 days | three D-Class go in (one cleans, two watch it), a guard covers them from the door. Anyone lost mid-job aborts it; down to two in the cell, 173 kills someone and may get out |
| SCP-049 | Carcass delivery | 2 days | a specialist, two guards |
| SCP-106 | Chamber review | 6 days, and after any breach | a researcher, a specialist, a guard (Level 3 door) |
| SCP-939 | Cell rotation 1163-A/B | 2 days | two specialists, two guards. A botched move takes a specialist (pulse monitors flat) and declares the breach |
| SCP-008 | Seal inspection | 2 days | a researcher, a specialist, a guard (Level 3 door) |
| SCP-914 | Machine upkeep | 5 days | a researcher |
| SCP-079 | Isolation check | daily | a researcher |
| SCP-035 | Glass case replacement | 2 days | a specialist, two guards |

Due jobs head the task board each morning (DUE, or LATE in red). A job left
undone costs integrity every day on top of the usual wear: 5 for a Safe
object, 10 for Euclid, 18 for Keter. A job that is called off or cancelled goes
back on the board. Containment specialists (hired on the STAFF tab, $80K,
purple on the map) work in hazmat suits: the Keter and SCP-008 jobs need
them, and SCP-008 contamination doesn't take them. Every death and
breach costs reputation; at zero the O5 Council relieves you.

## Keycards

Every room's door has a keycard level, shown by the room's name on the SITE
tab (L1-L4): offices and the D-Class cells 1; labs, test rooms, servers,
electrical, storage and the Safe and Euclid cells 2; the Keter chambers (106,
939, 035), SCP-008's biohazard lab and the armories (Security, Surveillance,
MTF Barracks) 3; the Director's office and the warheads 4. Halls,
checkpoints, gates, the cafeteria and the Medical Bay are open.

Researchers and containment specialists carry Level 2, guards 3, MTF teams 4
(a commander's card). D-Class carry none: they go where a guard takes them.
You can only post staff where their card opens (the SITE buttons say "need
L3" when it doesn't). A test crew goes in on its senior member's card, so the
106 and 008 upkeep jobs take a guard along, and every SCP-914 test has a Level
3 card, as its article asks. Doors decide who works in a room, not who walks
through it, and an alarm opens every door to the response team. A CI mole can
only sabotage a cell its card opens, and a CI raid stops for a tick to blow a
Level 3 chamber door. The STAFF tab shows each kind's card.

### Doors and keycard readers

Doors are steel pairs that part in the middle and slide into the wall. The
doors of the SCP cells are heavy containment doors, darker and banded with
hazard stripes. Every door frame carries a keycard reader on the right-hand
post on each side: a card slot, a small display and a status light. On the
CCTV feeds the light is red while a cell door is shut and green when it is
open. In Black Circuit 3D each reader shows whether it will let you through
from its side: green when your card opens the door (or someone in the room can
badge you through), red when it needs a higher card, is locked down or leads
out of the site. A higher-level door you open says "LEVEL N CARD ACCEPTED".

## Class E

Staff exposed to an anomaly are Class E until the Medical Bay clears them.
That happens to everyone on staff in the room when certain tests finish:
SCP-012 exposure observation, the SCP-035 host compatibility test, 939's
amnestic exhalation test, the 008 exposure trial, the 106 pocket-dimension
probe and 914 Very Fine with a live subject. It also happens to anyone in
contact with SCP-035's host, and to anyone in SCP-012's cell when the power
fails and the emergency lights come on. Class E staff stop work and walk to
the Medical Bay, where four beds screen them: an hour, or two with a
psychological evaluation after SCP-012 or SCP-035. Some fail that (15% after
012, 25% after 035) and are given amnestics and transferred off the site.
That isn't a death, but you lose them. The ALERT tab lists Class E staff, the
Medical Bay's panel shows the beds, and the day report counts exposures. In
the 3D game an exposed guard gets "CLASS E: REPORT TO THE MEDICAL BAY" and is
cleared after the screening there.

## SCP-008

SCP-008 follows its article, sped up. A breach contaminates the lab and the
next room, and the lab's own incinerators fire 20 minutes later if the power
is on (anyone still in the lab dies). Contamination then spreads a room an
hour. Anyone without protection in a contaminated room may breathe it in
(MTF, containment specialists and CI wear hazmat gear), and an instance's
bite can infect instead of kill. Infection is a clock: symptoms after three
hours and turning after six. Infected staff are Class E: Medical finds the
infection when it screens them and holds them in isolation, where they die
at the turn instead of rising. There is no cure on site. Infected D-Class
aren't screened; the ALERT tab counts down to their turn.

- BURN ($35) incinerates a room: the contamination and the instances in it,
  and everyone else still inside. The button says how many it would kill.
- BETA-7 ($150, once a day) calls MTF Beta-7 "Maz Hatters", the biohazard
  task force: four hazmat MTF arrive at Gate B 30 minutes later, hunt
  instances, clean each contaminated room in half an hour without burning
  anyone, and leave when the site is clean.
- If the power is out for eight hours, the lab burns by itself.
- In the 3D game the HUD shows "INFECTED (SCP-008): N min".

## Task forces and incident reports

The O5 send three task forces on call, one call of each a day. They take no
orders and draw no pay, and leave when their job is done:

- **Beta-7** "Maz Hatters" ($150): SCP-008 (above).
- **Nu-7** "Hammer Down" ($500, RED alert only): eight MTF an hour out. They
  fight every hostile and hold every loose SCP. Calling them costs 2
  reputation.
- **Alpha-45** "Janitors" ($180, from a cell under 60% integrity): three
  specialists who rebuild the weakest cells to 90%, cell by cell.

Every breach, riot, CI raid, exposure, and staff death outside those gets an
incident report. A report is bad if two or more staff died, it ran over
three hours, it was still open at the end of the day, a D-Class escaped, or
an SCP was lost. Three bad reports in a week bring an O5 review (reputation
-4); a week with none brings a commendation (+3). The end of the day lists
the reports on the top screen; in the 3D game the death screen does.

## Security and recontainment

- D-Class never walk anywhere alone. When a test needs them, or you send one
  somewhere, the nearest free guard (or the test's own guard, or a free MTF
  if no guard is near) collects them from the cells and walks them there,
  and walks them back after. During a riot, escorted D-Class may break away.
- Two guards and two researchers walk patrol routes all day. Patrols still
  take orders and answer threats, and go back to their route after.
- SCP-049 and SCP-939 have health. Guards and MTF respond to them on their
  own; once knocked out, guards come to carry them home (four hours before
  they come round). SCP-173 and SCP-106 cannot be shot.

- Guards answer hostiles (CI, SCP-008 instances, rioting D-Class) within two
  rooms of where they stand, without orders, and go back to their post when
  it is over. CI teams are pinned down while armed staff are in the room, and
  hold off at their target while it is defended. Wounded CI may surrender to
  two or more armed staff: each capture gives research points.
- Guards and MTF on their way somewhere stop for a fight they walk into and
  carry on after. Rioters and instances are held while armed staff are in
  their room, and a hostile and a guard walking at each other meet in the
  doorway instead of passing.
- Room orders (hold a room on the minimap, press SELECT, or right-click on
  PC) add RESPOND (up to six of the nearest free guards go to fight there),
  RECONTAIN for a loose SCP (every free MTF hunts it, following it room to
  room, until it is recontained) and, in Security, two armory upgrades
  (rifles, then body armour).
- Every breach posts a one-line recontainment hint, also shown in the room's
  details and orders.
- ALERT tab: every active threat (loose SCPs, CI teams, infected, riots,
  power failure, failing containment), major ones first. Tap one to open that
  room's orders.
- Alert levels: the site goes YELLOW for CI, riots, infected or a loose
  Safe or Euclid object, ORANGE for a loose Keter, SCP-008, contamination or
  a power failure, and RED for two Keters or three objects loose. At orange
  the nearest checkpoints seal (staff cards still open them, D-Class and
  anomalies stay out), researchers go to their quarters, the MTF go after
  every loose object, and tests in that zone are held. The level drops after
  half an hour of calm. The header shows it; the ALERT tab gives the reason.
- MTF call-ins: the O5 Council sends two squads a day; a squad lands at
  Gate A 30 minutes after the call.
- Tests on camera: the people booked for a test act it out in four phases
  (briefing, approach, the test itself, withdrawal and notes), with the test,
  phase and time left on the feed. Guards cover the anomaly from both sides,
  researchers take notes, and cleaning crews work around SCP-173 under an
  EYES ON warning.
- Wounded staff heal overnight, or an hour at a time in the Medical Bay.
- Map: muzzle flashes mark rooms with a firefight.

## Screens

- **Top screen:** the site map, with every person as a moving dot (D-Class
  orange, researchers white, guards blue (white suits and yellow visors on camera), MTF yellow (dark tactical gear), containment specialists purple (yellow hazmat suits), CI pink, infected green),
  loose SCPs, sealed checkpoints, tesla gates, contamination and running tests.
  Press X (or the CCTV button) for the selected room's 3D camera feed.
  Every cell shows its SCP while it is contained: 173, 049 and 939 in
  person, 106's sealed vessel, the 008 sample, 079's computer, 012's score,
  914 and 035's mask in its case. The 3D game shows them too.
- **Bottom screen**, six tabs (ALERT is described above):
  - SITE: a minimap to pick a room, its occupants and status, and orders:
    send D-Class, researchers, guards or MTF; recall; background check; lock a
    checkpoint; arm a tesla; decontaminate; LURE (SCP-106's Recall Protocol, in
    its chamber or wherever 106 is); site lockdown.
  - TESTS: the task board. Pick a test, set its start time, book it. Who
    signs a test off follows the object's class: Safe tests and upkeep jobs
    are signed by a senior researcher, Euclid tests by you (booking them).
    Keter tests need the O5 Council too: ASK O5 files the request, the
    Council sits at 12:00 and 18:00 and needs 7 of 13 votes (OK 9-4 or
    NO 5-8 on the board). Tests the object's article forbids (049's cure
    procedure, 914 on Very Fine with a live subject, a probe into 106's
    pocket dimension) are O5 ONLY: 9 of 13 votes, and a grant costs 5
    reputation. The votes lean on your reputation. A booked test that never
    runs goes back on the board, approval kept. Each test's crew follows its
    object's rules (three in 173's cell, a guard covering them, a guard at
    every 914 test, two armed guards and a specialist's sedation for 939).
  - PLAN: today's schedule, with staff gathering and running tests; stop a test.
  - STAFF: hire staff (MTF Epsilon-11 come in squads of four; containment
    specialists one at a time), payroll, the integrity of every SCP (! when
    its upkeep is due, !! when late), research against the quota, reputation.
  - LOG: the site radio.

## Controls

| 3DS / DS | PC | Action |
|----------|----|--------|
| Touch | Mouse on the bottom screen | Everything on the console |
| D-pad, A | Arrow keys, Z or Space | Move the cursor, select |
| B | X or Esc | Back (clears a task board pick) |
| L / R | Q / W | Previous / next tab |
| X | C or M | Site map / CCTV |
| Y | V or Tab | Speed: paused, 1x, 2x, 4x |
| Hold a room on the minimap, or SELECT | Right click, or E | Room orders menu |
| START | Enter or P | Pause menu (closing the lid or HOME also pauses) |
| SELECT on the title (3DS) | | Exit to the Homebrew Launcher |

Orders still work while the game is paused.

## Layout

```
core/        C99 rules: bc_init / bc_tick / bc_order (shared by every build)
shared/      Front end: screens and input (bc_app), room actors (bc_scene),
             feed geometry (bc_render), sound cues (bc_sound)
shared/generated/  Meshes, textures and font made by tools/export_assets.mjs (do not edit)
3ds/         libctru + Citro3D adapter
dsi/         BlocksDS + libnds adapter
shared/fp/   Black Circuit 3D (first person, 3DS): walkable site (bc_walk), people and
             SCPs walking it (bc_life), front end and the guard's P90 (bc_fp),
             the P90 in 3D (bc_gun), sound list (bc_sfx; PCM in generated/),
             software renderer for the PC preview and tests (bc_soft)
3ds_fp/      Black Circuit 3D 3DS adapter (libctru + Citro3D, with fog; ndsp sound)
pc/          WebAssembly adapters, software 3D renderer, tiny libc, page shells
web/         The packed PC builds (the director game, and the 3D preview)
tools/       models.js (model builders), export_assets.mjs, import_models.py + b3d.py
             (SCP:CB model import), import_sounds.py (SCP:CB sounds; needs ffmpeg),
             pack_textures.py (the texture pack), imported/ (converted SCP-173, SCP:CB credits)
textures/    Every texture as PNG: 3ds/ (3DS and PC), ds/ (16-colour DS), a contact
             sheet, the font, INDEX.txt, and all of it in BlackCircuit_Textures.zip
tests/       core tests with a scripted director, UI fuzzer, host screen preview,
             walk tests, first-person game tests and a first-person fuzzer
```

The core uses only integers and a fixed LCG, so every build plays the same
game for the same seed and orders. One tick is ten game minutes.

## Building

The texture pack (textures/) is made from the generated data:
`node tools/export_assets.mjs && python3 tools/pack_textures.py` (needs Pillow).

3DS (devkitPro):

```bash
docker run --rm -v "$PWD":/src -w /src/3ds devkitpro/devkitarm make
```

DS / DSi (BlocksDS; set the path to your install):

```bash
make -C dsi BLOCKSDS=/opt/blocksds/core
```

PC (clang 15+ with wasm-ld, and Node.js):

```bash
pc/build_web.sh
```

Black Circuit 3D, the first-person game (see docs/3DS_FIRST_PERSON_PLAN.md),
for the 3DS and as a PC preview. You play a security guard: Circle Pad walks
(B runs), the stylus, D-Pad or C-Stick looks, R fires the P90, L aims, Y
reloads, X radios (guards as backup, the MTF on a loose SCP near you, or the
Recall Protocol while SCP-106 is loose), A
opens doors (your card opens a checkpoint sealed by an alert). Your keycard is
Level 3: it opens everything but the Level 4 doors of the Director's office and
the warheads ("LEVEL 4 CARD REQUIRED"; on the pause map they show orange),
unless someone with a Level 4 card is in the room to badge you through. START pauses on
the map. The site's alert level sits by the clock, and the PA, alarm and siren
announce every change. Containment books the day's upkeep jobs itself, so
crews (with specialists in yellow hazmat suits) work the cells during your
shift; standing in a room where one is under way shows the job on the HUD.
Sound on the 3DS needs the DSP firmware dumped once (sdmc:/3ds/dspfirm.cdc,
with the DSP1 tool); without it the game runs silent:

```bash
docker run --rm -v "$PWD":/src -w /src/3ds_fp devkitpro/devkitarm make
```

```bash
pc/build_3d.sh
```

An installable .cia of Black Circuit 3D (after the 3DS build above; needs
makerom from Project_CTR and bannertool):

```bash
3ds_fp/make_cia.sh
```

Tests:

```bash
cc -std=c99 -O2 tests/test_core.c core/bc_core.c -o test_core && ./test_core
```

```bash
cc -std=c99 -g -fsanitize=address,undefined tests/fuzz_app.c shared/bc_app.c shared/bc_scene.c shared/bc_render.c core/bc_core.c shared/generated/*.c -lm -o fuzz_app && ./fuzz_app
```

Walk tests (collision, doors, every room of the site reached on foot, the
triangle budget, sight lines; give a folder to also write PPM shots of the
views), the first-person game tests (people walking, the P90, reloading,
SCP-173, death and a new shift; a folder writes shots), and the
first-person fuzzer:

```bash
cc -std=c99 -O2 tests/test_walk.c shared/fp/bc_walk.c shared/fp/bc_soft.c shared/fp/generated/bc_walk_data.c core/bc_core.c shared/generated/bc_assets_data.c shared/generated/bc_tex_3ds.c -lm -o test_walk && ./test_walk
```

```bash
cc -std=c99 -O2 tests/test_fp.c shared/fp/*.c shared/fp/generated/*.c shared/bc_app.c shared/bc_scene.c core/bc_core.c shared/generated/bc_assets_data.c shared/generated/bc_tex_3ds.c -lm -o test_fp && ./test_fp
```

```bash
cc -std=c99 -g -fsanitize=address,undefined tests/fuzz_fp.c shared/fp/*.c shared/fp/generated/*.c shared/bc_app.c shared/bc_scene.c core/bc_core.c shared/generated/bc_assets_data.c shared/generated/bc_tex_3ds.c -lm -o fuzz_fp && ./fuzz_fp
```

Screen previews (writes PPM images of every screen):

```bash
cc -std=c99 -O1 tests/preview.c shared/bc_app.c shared/bc_scene.c shared/bc_render.c core/bc_core.c shared/generated/*.c -lm -o preview && ./preview out
```

After changing `tools/models.js`, regenerate the data:

```bash
node tools/export_assets.mjs
```

To re-import SCP-173 from an SCP:CB install (needs numpy, pillow and pyfqmr):

```bash
python3 tools/import_models.py /path/to/SCP-Containment-Breach
```

## Verification

- A scripted director wins about half of its thirty-day campaigns (97 of 200); an idle director
  loses every one. Replays of the same seed and orders are identical.
- The UI fuzzer drives both screen sizes through 300,000 random frames
  under AddressSanitizer and UBSan without errors.
- The DS ROM was driven in DeSmuME: title, new campaign, site map, CCTV,
  minimap taps, task board, plan, staff, log, speed and pause. It runs at
  36-49 fps, and the 3D feed stays under the DS's 2048-triangle limit.
- The PC page was driven in headless Chromium: 60 fps, saving and loading
  work, no console errors.
- Black Circuit 3D: the walk and game tests pass under AddressSanitizer and
  UBSan, and the PC preview was driven in headless Chromium (title, firing,
  aiming, reloading, the radio, walking through a door, the pause map) with
  no console errors; firing and reloading start Web Audio sounds there. On a real 3DS the empty walk test (step 2) ran at
  29-30 fps; the living site with the P90 has not been on hardware yet. Getting there needed a pass-through vertex
  shader with the transforms on the CPU and float-only vertices (the GPU
  hung otherwise), and every texture's t turned (t = 1 - row / height).
- The 3DS build has not been run: no 3DS emulator was available here. Please
  test it on hardware or in Azahar, especially texture orientation and touch.

## Notes on hardware

- DS: the site map and the CCTV strips are a 16-bit bitmap (BG3) over the 3D
  feed (BG0). Actors are posed by the geometry engine and lit with integer
  math, because the ARM9 has no FPU. The 2D screens are redrawn only when they
  change, at up to 10 Hz, and DMA-copied.
- 3DS: the GPU draws the feed from the shared int16 vertex data through one
  vertex shader; the 2D screens are uploaded as textures each frame.
- PC: the same C code compiled to WebAssembly; the feed is drawn by a small
  software rasterizer from the 3DS textures.
- Saves hold the whole campaign: `sdmc:/3ds/BlackCircuitDirector.sav` (3DS),
  a `.sav` next to the `.nds` file (DS), browser local storage (PC). The game
  saves at the end of each day and on SAVE AND QUIT.

See [CREDITS.md](CREDITS.md) for attribution and licence.
