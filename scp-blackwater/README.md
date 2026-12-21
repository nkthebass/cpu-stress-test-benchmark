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
| E | use doors, pick things up, start the generator, turn SCP-914's dial |
| Q | run SCP-914 (in Lab 02) |
| F | flashlight |
| Left mouse / R | fire / reload the P90 |
| H | first aid kit |
| M or Tab | site map |
| Esc | pause (+/- change mouse sensitivity) |
| Alt+Enter or F11 | fullscreen |

**How a run goes:** you are D-0917 and the site starts on a normal morning. The power
is on, every SCP is in its chamber, and guards, researchers and other Class-D are
going about their routines. The line at the top of the screen always says what to do
next, and the arrow under it points to the room you need (it is also highlighted on
the map). Report to Roll call, fetch the supply crate from Stores and carry it to
the Kitchen. Soon after that, the turbine fails and the breach starts.
(If you dawdle, it fails on its own after about six minutes. Press **B** on the title
screen to skip straight to the breach.)

**The site** has three zones, south to north:

- **Light Containment** (start): the D-class block (cells, roll call, mess, kitchen,
  showers), the Watch desk, SCP-173's chamber, SCP-012 and SCP-914 in Lab 02.
- **Heavy Containment**, behind **Checkpoint A** (needs ID): SCP-049, SCP-096,
  SCP-106's pressure pit and femur breaker, SCP-939 cold storage, SCP-008, SCP-035,
  SCP-079's scan room, the Vault, a Tesla gate, and the power plant with the Generator.
- **Entrance Zone**, behind **Checkpoint B** (needs ID and main power): Security HQ,
  offices, the armory, and the two exits, **Gate A** (surface) and **Gate B** (rail).

**After the breach**, get the **ID card** (the Watch desk guard drops it), the
**override** (Vault) and **power** (Generator), then leave by Gate A or Gate B. Both
gates need power and the override. While the power is out, a maintenance crawlway
joins Heavy Containment to the Entrance Zone. A drop shaft by the Generator leads
one way back down into Light Containment.

## How the site behaves

- **Normal operations:** chambers are sealed and staff walk their routes. The PA
  makes routine announcements. Researchers flee once things go wrong.
- **Breach:** the power fails, the alarm sounds, the PA orders an evacuation and the
  lighting drops to emergency red. The magnetic locks release, so chamber and
  cell-block doors open. The SCPs get out over the next minute or so. They don't
  all appear at once.
- **SCP-173** leaves its chamber about 40 s into the breach and kills staff it
  catches unobserved. It moves only when nobody is looking at it. If you blink or look away
  while it is close, it snaps your neck. It opens ordinary doors but not keycard doors.
- **SCP-106** breaks out every few minutes, rises out of the floor near you and
  walks straight through walls. If it catches you, it drags you into its pocket
  dimension, and you come out hurt somewhere else in the site.
- **SCP-049** speaks when it sees you ("I sense the disease in you"), follows you
  through doors (including ID doors), and its touch kills. Bullets do nothing.
  People it reaches become **049-2** a little later. They shamble after you and can be shot.
- **SCP-096** sits crying in its cell in Heavy Containment. If its *face* is on screen, it is
  distressed for about 25 s, then charges at you through every door. Don't look.
- **SCP-939** is blind and hunts by sound. Running and gunfire carry far, and
  crouching is silent. It calls out in the voices of its victims to lure you.
- **SCP-079** is in the door system. Every minute or two it locks a door near you,
  flickers the lights and talks over the PA.
- **SCP-914** (Lab 02): put your ID card through on VERY FINE for a 50/50 chance of
  an override chip, or of slag.
- **SCP-012** pulls you toward it if you look at it; **SCP-035** is not something to wear.
- **Security** in Egress shoots Class-D on sight. When power returns, **MTF
  Epsilon-11 "Nine-Tailed Fox"** is announced, enters at the Surface and sweeps toward you.
- A **Tesla gate** in a Heavy Containment hallway fires on a 4-second cycle once the power is on.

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
