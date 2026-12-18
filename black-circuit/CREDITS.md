# Credits and licence

**Black Circuit: Site Director** is a Foundation site-management game. Its
rules, user interface, room scenes and most 3D models (staff, guards, the MTF,
Chaos Insurgency, SCP-049, SCP-106, SCP-939, SCP-008 instances) were made for
this project. It is a private project.

## SCP - Containment Breach (CC BY-SA 3.0)

By Joonas Rikkonen ("Regalis") and contributors. https://www.scpcbgame.com

- The site layout follows SCP:CB's three zones and its room list
  (`Data/rooms.ini`): each room records the SCP:CB room it is based on.
- The SCP-173 mesh and texture come from SCP:CB's `GFX/npcs/173_2.b3d` and
  `173texture.jpg`, reduced to 520 triangles and a 64x64 texture by
  `tools/import_models.py`.
- The SCP-914 machine is cut out of SCP:CB's machine room
  (`GFX/map/machineroom_opt.rmesh`) with its textures (`dirtymetal.jpg`,
  `door.jpg`, `gears.jpg`, `914panel.jpg`, `914labels.jpg`, `crtbev.jpg`)
  packed into one 64x64 atlas and reduced to 360 triangles by
  `tools/import_models.py` (`tools/rmesh.py` reads the room format).
- Black Circuit 3D's sound effects (gunshots, footsteps, doors, SCP-173's
  scraping, the SCPs' voices, the MTF radio lines, the PA, alarms, the Gate B siren and ambience) are
  SCP:CB's `SFX/` sounds, by the sound credits in SCP:CB's list (Regalis,
  Omniary, Class401, FireFox, gmodfan11, Kevin MacLeod, phlip45, revo794,
  ENDSHN, Slagar and others), cut to 16 kHz mono by `tools/import_sounds.py`.
- SCP:CB's own credits list is kept in `tools/imported/SCPCB_Credits.txt`.

The SCP-173 design derives from the sculpture *Untitled 2004* by Izumi Kato,
which is not under a Creative Commons licence (the SCP Wiki removed that image
for this reason). It is fine for this private project; replace the model
before any public release.

## Adapted from the SCP Wiki (scpwiki.com, CC BY-SA 3.0)

- [SCP-173](https://scpwiki.com/scp-173) by Moto42
- [SCP-049](https://scpwiki.com/scp-049) by Gabriel Jade, rewritten by djkaktus and Gabriel Jade
- [SCP-106](https://scpwiki.com/scp-106) by Dr Gears
- [SCP-939](https://scpwiki.com/scp-939) by Adam Smascher and EchoFourDelta
- [SCP-008](https://scpwiki.com/scp-008) by an unknown author
- [SCP-914](https://scpwiki.com/scp-914) by Dr Gears
- [SCP-079](https://scpwiki.com/scp-079) by an unknown author
- [SCP-012](https://scpwiki.com/scp-012) and [SCP-035](https://scpwiki.com/scp-035): see each article's licensing box
- Mobile Task Force Epsilon-11, the Chaos Insurgency, D-Class and the O5
  Council: SCP Wiki community

Check each article's licensing box before sharing, in case authorship has been
updated.

## Licence

This work, including its SCP-derived content, is released under
[Creative Commons Attribution-ShareAlike 3.0](https://creativecommons.org/licenses/by-sa/3.0/)
(except the SCP-173 design noted above). Keep this attribution and licence
when you redistribute it or derivatives.

The same credits appear on the in-game CREDITS screen.

## Tools

devkitARM, libctru and Citro3D (3DS); BlocksDS and libnds (DS/DSi); clang and
wasm-ld (PC); pyfqmr, numpy and Pillow (model import).
