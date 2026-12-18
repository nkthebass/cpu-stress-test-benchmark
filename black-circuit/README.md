# Black Circuit: Lockdown

An original SCP security-console survival game for Nintendo 3DS, Nintendo DS/DSi
and the PC browser, built from *Black Circuit*. You run the camera booth of
Annex 19-B through six nights. Extract D-Class personnel past roaming anomalies
using doors, a Tesla gate, a security team, audio lures, the SCP-106 recall
protocol and decontamination purges, while keeping the power grid alive.

| Build | File | Status |
|-------|------|--------|
| 3DS (homebrew) | `3ds/BlackCircuitLockdown.3dsx` | Builds clean; not yet run on an emulator or hardware |
| DS / DSi (homebrew, DSi-enhanced) | `dsi/BlackCircuitLockdown.nds` | Builds clean; tested in DeSmuME |
| PC reference | `web/Black_Circuit_Lockdown.html` | Open in any browser |

## The facility

12 cameras: Cell 173, West Hall, Relay, Tesla Junction, D-Class Intake,
Evac Lift, Cell 049, Medical, East Hall, Chamber 106, Vents and Lab 008. They
connect through corridors, ducts and the booth's own door and vent.

| Anomaly | Behaviour | Counter |
|---------|-----------|---------|
| SCP-173 | Moves when nobody watches and hunts D-Class on the extraction route | Security team on station, Tesla gate, west/exit doors |
| SCP-049 | Walks Cell 049 → Medical → Relay/East Hall, kills D-Class it reaches, knocks three times at the booth | Seal the booth door during the knock window; guards hold it |
| SCP-939 | Prowls the ducts, mimics voices on the radio ("VENT: ...") | Seal the booth vent; audio lure into Intake/Medical/Lab/Vents |
| SCP-106 | Emerges in random rooms, then corrodes into the booth | RECALL (femur-breaker protocol) before stage 3 |
| SCP-008 event | Breach in Lab 008 spreads room by room; infected D-Class become instances that walk to the booth | Doors block spread; guards, Tesla and PURGE kill instances; keep booth air sealed |

Nights 1–6 add threats in turn: Black Circuit, House Call, Voices,
Corrosion, Outbreak, and Endurance (a 6:00 total lockdown with every anomaly
loose). Winning a night unlocks the next; progress is saved.

## Controls (3DS and DS)

| Input | Action |
|-------|--------|
| L / R | Previous / next camera (pan left/right in the booth) |
| D-pad + A | Move focus, activate (every touch button has a D-pad route) |
| Touch | Tap cameras and commands on the bottom screen |
| X | Toggle booth / monitor |
| START | Pause / resume (closing the lid or opening HOME also pauses) |
| B | Back / resume |
| SELECT on the title (3DS) | Exit to the Homebrew Launcher |

## Layout

```
core/        C99 rules: bc_init / bc_select / bc_command / bc_tick (shared by all builds)
shared/      Handheld front end: screen flow, input, 2D UI, actor placement, feed geometry, sound
shared/generated/  Meshes, textures and font exported from the HTML (do not edit)
3ds/         libctru + Citro3D adapter
dsi/         BlocksDS + libnds adapter
web/         PC build; its GAME CORE mirrors core/ line for line
tools/       export_assets.mjs (HTML model builders -> C data)
tests/       core tests, C/JS parity harness, host preview renderer
```

The core uses only integers (charge in tenths of a percent, whole seconds) and
a fixed LCG, so every build plays the same game for the same seed and inputs.
One core tick runs per elapsed real second of play; pausing freezes the clock.

## Building

3DS (devkitPro):

```bash
docker run --rm -v "$PWD":/src -w /src/3ds devkitpro/devkitarm make
```

DS / DSi (BlocksDS; set the path to your install):

```bash
make -C dsi BLOCKSDS=/opt/blocksds/core
```

Tests (any C99 compiler and Node.js):

```bash
cc -std=c99 -O2 tests/test_core.c core/bc_core.c -o test_core && ./test_core
```

```bash
cc -std=c99 -O2 tests/replay.c core/bc_core.c -o replay && node tests/parity.mjs ./replay
```

After changing models in `web/Black_Circuit_Lockdown.html`, regenerate the data:

```bash
node tools/export_assets.mjs
```

## Verification

- Night 1 matches the brief's parity trace (checkpoints 883 / 668 / 551 / 506 / 141 / 72).
- C and JS cores agree on 241 fuzzed input scripts (13,868 trace lines).
- A scripted operator wins every night over 400 seeds (Night 6 about 70%); idle play loses every night.
- The DS ROM was driven in DeSmuME through splash, title, touch start, touch and
  L/R camera selection, 40 rapid camera switches, booth panning, pause/resume
  and a lost shift. It runs at about 47 fps during play, and the 3D feed stays
  under the DS's 2048-triangle limit.
- The 3DS build has not been run: no 3DS emulator was available here. Please
  test it on hardware or in Azahar/Citra, especially texture orientation and
  touch.

## Notes on hardware

- DS: the main engine draws the 256x144 feed (BG0) under a 16-bit bitmap HUD
  (BG3). The sub engine shows the console as a bitmap. VRAM A holds textures,
  F the texture palettes, and B and C the bitmaps. Actors are posed by the
  geometry engine and lit with integer math, because the ARM9 has no FPU. The
  2D screens are redrawn only when they change, at up to 10 Hz, and DMA-copied.
- 3DS: the GPU draws the feed straight from the shared int16 vertex data
  through one vertex shader. The HUD and the bottom screen are software canvases
  uploaded as textures each frame.
- Saves: `sdmc:/3ds/BlackCircuitLockdown.sav` (3DS); on DS, a `.sav` next to
  the `.nds` file.

See [CREDITS.md](CREDITS.md) for attribution and licence.
