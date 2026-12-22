# Blackwater: Site 09

A first-person SCP containment-breach game set in **Site-09**, a facility about the
size of an SCP - Containment Breach map (135 x 153 m: 85 rooms joined by hallways,
148 doors), with the **Black Circuit** textures. It targets **Windows XP**
on integrated graphics: plain C, Win32, OpenGL 1.1 (fixed function), waveOut audio.
The only dependencies are DLLs that ship with Windows.

## Play

Copy `Blackwater.exe` and the `data` folder to the same place and run the exe.
It works on Windows XP SP2/SP3 and on every later 32- or 64-bit Windows.

| Key | Action |
|---|---|
| WASD / Shift / Ctrl | move / run / crouch (crouching is silent) |
| Space | blink (you also blink automatically: watch the meter) |
| E | use doors, pick things up, work SCP-914 (intake, dial, key), levers and consoles |
| 1-4 | choose what to put in SCP-914's intake |
| F | flashlight |
| Left mouse / R | fire / reload the P90 |
| H | heal: first aid kit, or an SCP-500 pill when badly hurt |
| M or Tab | map (the full site map needs an S-NAV) |
| F5 | save (after the breach, when nothing dangerous is near) |
| Esc | pause: sensitivity, brightness, music, quit |
| Alt+Enter or F11 | fullscreen |

On a slow graphics chip, run `Blackwater.exe -low`: it starts in an 800x600 window without
the film grain or the darkened screen edges (the flashlight beam stays).

**How a run goes** (about 20-30 minutes; longer the first time):

1. You are D-0917, waiting in Cell 4. The PA calls you for SCP-173 testing and a guard
   walks you and two other Class-D across Light Containment to 173's chamber.
2. During the test the power fails. In the blackouts SCP-173 kills the other two,
   then the researcher and guard in the observation booth. The chamber door's maglock
   fails and lets you out. 173 is gone.
3. Take the researcher's **Level 1 keycard** in the booth. Keycards open doors up to
   their level (the reader lamp is green when yours is enough).
4. Find **SCP-914** (Lab 02, east Light Containment). Put your card in the intake,
   turn the dial to FINE (it starts on 1:1) and wind the key: the card comes back one
   level higher. Do it until you have **Level 3** for **Checkpoint A**. An **S-NAV** (full
   site map) lies somewhere in the offices, stores, archive or break room; it moves every run. 173 will find you again on the way.
5. Heavy Containment is in lockdown. The only way east is through **SCP-096's** room,
   and its doors are sealed: release them from the **Maintenance tunnel** in the far
   west, past SCP-106's pit. Then walk behind 096 and never look at its face.
6. **SCP-049** leaves its chamber when you reach the east half. Somebody who died
   there carried a **Level 4** card (a different body each run). Lift the lockdown at
   **Containment Controls**, prime the **field exciter**, then start the **Generator**
   (SCP-939 is loose in the power wing: crouch).
7. **Checkpoint B** opens into the Entrance Zone. One of the senior offices holds a
   **Level 5** card (a different one each run). Leave by **Gate A** (surface) or
   **Gate B** (rail).

Nine-Tailed Fox come in about seven minutes into the breach, and a second team later.
They search the rooms around you and shoot Class-D on sight. Once you reach the Entrance Zone with
a Level 5 card they hold the gates instead, each soldier walking a beat with gaps in between. Some guards survive the
breach and keep walking their beat. Guards and soldiers see a cone in front of them (shorter in
the dark or when you crouch, longer if your flashlight is on) and hear running and gunfire. An
eye opens on screen as they notice you. Break line of sight and they search where they last saw you.

Press **B** on the title screen to skip the opening and start at the breach, and **D** to
change the class: **Safe** (less damage, longer gaps between visits), **Euclid**, or
**Keter** (faster SCPs, sharper guards, no quicksaves).

**Saving:** the game saves by itself at milestones and every few minutes, but only when
nothing dangerous is near, and F5 saves on demand. Dying loads the last save; **C** on the title
continues it. The save is `blackwater.sav` next to the exe. A new version of the game may refuse
an old save.

**Endings:** there are two per gate. Which one you get depends on whether SCP-106 is back in its
pit (Gate A) and whether you made a deal with SCP-079 (Gate B).

**The site** has three zones, south to north:

- **Light Containment** (start): the cell block, SCP-173's chamber, SCP-914, SCP-012,
  SCP-1162, labs, offices, mess hall, clinic.
- **Heavy Containment**, behind **Checkpoint A** (Level 3): the west half has SCP-106's
  pressure pit and femur breaker, SCP-008, SCP-035 and the Vault; SCP-096's room is
  the only way into the east half, which has SCP-049, SCP-079, Containment Controls,
  the Tesla gate and the power wing with SCP-939.
- **Entrance Zone**, behind **Checkpoint B** (lockdown lifted, main power, Level 3):
  Security HQ, offices, the armory (P90) and the two gates (main power, Level 5).

## How the site behaves

- **Normal operations:** chambers are sealed and staff walk their routes. The PA
  makes routine announcements. Researchers flee once things go wrong.
- **Breach:** the power fails, the klaxon sounds and the lights drop to red emergency
  lighting. Heavy Containment locks down. Light and Heavy Containment security did
  not survive the first minutes; their bodies carry useful things.
- **SCP-173** moves only when nobody is looking. It turns up again in Light
  Containment after you use SCP-914 and may find you later. If you blink or look away
  while it is close, it snaps your neck.
- **SCP-106** comes up through the floor a few minutes into the breach and every
  few minutes after. It walks through walls. If it catches you, it drags you into
  its pocket dimension: a small maze where you slowly rot. One of two pools is the way out
  (listen for the ventilation fan), a third lies across a void, and something on a throne
  wants you to kneel. The **Femur breaker** beside its pit recontains it for good, if you
  survive the half minute it takes.
- **SCP-049** speaks when it sees you, follows you through doors, and its touch
  kills. People it reaches rise as **049-2**, which can be shot.
- **SCP-096** sits crying with its face to the wall. If its *face* is on screen, it is
  distressed for about 25 s, then charges at you through every door. Don't look.
- **SCP-939** is blind and hunts by sound; crouching is silent. It calls out in the
  voices of its victims.
- **SCP-079** is in the door system: it locks doors near you, throws them open, cuts the
  lights and talks over the PA. With main power back it will offer to lift the lockdown
  itself, which saves finding the Level 4 card.
- **One at a time:** SCP-173, SCP-106 and SCP-079 wait for each other. While one is after you, the
  others hold off, and you get a short breather afterwards.
- **They fight each other:** guards and soldiers shoot 049-2 and 939, hold 173 still by watching
  it (until they blink), and run from 049 and 106. The SCPs kill them too, and 049 raises the dead.
- **SCP-914**: ROUGH and COARSE break things down, 1:1 swaps, FINE improves (a card
  goes up one level, a first aid kit becomes two), VERY FINE is unpredictable.
  Keycards, first aid kits, P90 magazines and the S-NAV can go in. Magazines and kits it has
  already multiplied can't be multiplied again.
- **SCP-1162** gives you something for something; reach in with nothing and it takes
  blood. **SCP-012** pulls you toward it. **SCP-035** asks to be worn. Don't.
- The **Tesla gate** fires on a 4-second cycle while main power is on.

**Optional original SCP-173:** if `data/models/scp173.bwm` and
`data/textures/173texture.tga` are present, the game uses the SCP: Containment Breach
173 model instead of the built-in figure. Build them with
`python3 tools/convert_models.py <scpcb>/GFX/npcs data scp173`. That model's likeness
comes from Izumi Kato's copyrighted sculpture, so it is for private copies only and
is kept out of this repository.

## Build (from Linux)

```bash
sudo apt-get install mingw-w64
```
```bash
./build.sh
```

This produces `Blackwater.exe` (i686, XP subsystem 5.01, no runtime DLLs beyond
`msvcrt`/`opengl32`/`glu32`/`winmm`) and `build/Blackwater64.exe`, which is only for
testing under 64-bit Wine. `Blackwater.exe -test "room:L4 yaw:90 frames:3; shot:a.tga ;"`
takes scripted screenshots.

Regenerating the assets (needs Python with Pillow, plus ffmpeg and an SCP - Containment Breach checkout):

```bash
python3 tools/site_layout.py data/site09.json
```
```bash
python3 tools/gen_map.py data/site09.json src/mapdata.h
```
```bash
python3 tools/convert_textures.py path/to/BlackCircuit_Textures data/textures
```
```bash
python3 tools/convert_models.py path/to/scpcb/GFX/npcs data
```

Sounds were resampled with `ffmpeg -i in.ogg -ac 1 -ar 22050 -c:a libvorbis -q:a 2 out.ogg`.

## Licence

CC BY-SA 3.0. See [CREDITS.txt](CREDITS.txt). Models and sounds come from
SCP - Containment Breach (CC BY-SA 3.0); SCP concepts come from the SCP Wiki (CC BY-SA 3.0).
