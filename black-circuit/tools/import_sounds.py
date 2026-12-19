"""Imports sound effects from SCP - Containment Breach (CC BY-SA 3.0) for Black Circuit 3D.

Each sound is decoded with ffmpeg to 16 kHz mono 16-bit PCM, trimmed, faded out
and peak-normalised, then written as C arrays to
shared/fp/generated/bc_sfx_data.c. The order must match the BC_SFX_* list in
shared/fp/bc_sfx.h (checked here against the enum).

Usage: python tools/import_sounds.py <SCP-CB folder or its zip>
"""
import os
import re
import subprocess
import sys
import tempfile
import zipfile

RATE = 16000
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

# enum name, file under SFX/, longest kept (seconds), loudness (peak, 0-1)
SOUNDS = [
    ("GUN", "General/Gunshot.ogg", 0.55, 0.95),
    ("GUN_FAR", "General/Gunshot2.ogg", 0.9, 0.9),
    ("HIT", "General/BulletHit.ogg", 0.4, 0.8),
    ("MISS", "General/BulletMiss.ogg", 0.4, 0.6),
    ("EMPTY", "Interact/Button.ogg", 0.3, 0.7),
    ("MAG_OUT", "Interact/PickItem1.ogg", 0.5, 0.8),
    ("MAG_IN", "Interact/LeverFlip.ogg", 0.5, 0.9),
    ("STEP1", "Step/Step1.ogg", 0.45, 0.5),
    ("STEP2", "Step/Step2.ogg", 0.45, 0.5),
    ("STEP3", "Step/Step3.ogg", 0.45, 0.5),
    ("STEP4", "Step/Step4.ogg", 0.45, 0.5),
    ("DOOR_OPEN", "Door/DoorOpen1.ogg", 2.0, 0.8),
    ("DOOR_CLOSE", "Door/DoorClose1.ogg", 2.0, 0.8),
    ("DOOR_LOCKED", "Door/DoorError.ogg", 1.2, 0.7),
    ("STONE", "SCP/173/StoneDrag.ogg", 1.6, 0.95),
    ("SNAP", "SCP/173/NeckSnap1.ogg", 1.0, 1.0),
    ("HURT1", "Character/D9341/Damage1.ogg", 1.2, 0.85),
    ("HURT2", "Character/D9341/Damage2.ogg", 1.2, 0.85),
    ("HURT3", "Character/D9341/Damage3.ogg", 1.2, 0.85),
    ("FALL", "General/BodyFall.ogg", 1.2, 0.8),
    ("ALARM", "Alarm/Alarm3.ogg", 3.0, 0.7),
    ("RADIO", "Character/MTF/Beep.ogg", 0.6, 0.6),
    ("MTF_SPOTTED", "Character/MTF/173/Spotted1.ogg", 3.5, 0.9),
    ("MTF_CONTAINED", "Character/MTF/173/Cont1.ogg", 4.0, 0.9),
    ("MTF_SEARCHING", "Character/MTF/Searching1.ogg", 3.0, 0.85),
    ("S049", "SCP/049/Spotted1.ogg", 3.0, 0.9),
    ("S939", "SCP/939/0Alert1.ogg", 2.5, 0.9),
    ("S939_ATTACK", "SCP/939/0Attack1.ogg", 2.0, 0.9),
    ("S106", "SCP/106/Laugh.ogg", 2.5, 0.9),
    ("SLASH", "General/Slash1.ogg", 0.8, 0.85),
    ("AMB1", "Ambient/Zone1/Ambient3.ogg", 4.0, 0.45),
    ("AMB2", "Ambient/Zone1/Ambient11.ogg", 4.0, 0.45),
    ("AMB3", "Ambient/Zone2/Ambient11.ogg", 4.0, 0.45),
    ("AMB4", "Ambient/Zone3/Ambient9.ogg", 4.0, 0.45),
    ("AMB5", "Ambient/General/Ambient1.ogg", 4.0, 0.45),
    ("AMB6", "Ambient/General/Ambient7.ogg", 4.0, 0.45),
    ("RECALL", "Character/LureSubject/106Bait.ogg", 8.0, 0.85),
    ("MAGNET", "Room/106Chamber/MagnetUp.ogg", 4.0, 0.85),
    ("PA", "Room/Intro/PA/on.ogg", 3.0, 0.75),
    ("SIREN", "Ending/GateB/Siren.ogg", 5.0, 0.7),
]


def decode(data, seconds):
    with tempfile.NamedTemporaryFile(suffix=".ogg", delete=False) as f:
        f.write(data)
        name = f.name
    try:
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", name, "-t", str(seconds), "-ac", "1", "-ar", str(RATE),
                              "-f", "s16le", "-"], check=True, capture_output=True).stdout
    finally:
        os.unlink(name)
    return [int.from_bytes(raw[i:i + 2], "little", signed=True) for i in range(0, len(raw) - 1, 2)]


def shape(samples, peak):
    # drop the silence at the end, fade the last 30 ms, normalise
    while samples and abs(samples[-1]) < 40:
        samples.pop()
    fade = min(len(samples), RATE * 30 // 1000)
    for i in range(fade):
        samples[len(samples) - fade + i] = int(samples[len(samples) - fade + i] * (1 - (i + 1) / fade))
    top = max((abs(s) for s in samples), default=1) or 1
    k = peak * 32767 / top
    return [max(-32768, min(32767, int(s * k))) for s in samples]


def main():
    src = sys.argv[1]
    enum = re.findall(r"BC_SFX_(\w+)", open(os.path.join(ROOT, "shared/fp/bc_sfx.h")).read().split("enum {", 1)[1].split("}", 1)[0])
    enum = [e for e in enum if e != "COUNT"]
    if enum != [s[0] for s in SOUNDS]:
        sys.exit("bc_sfx.h's BC_SFX_* list does not match SOUNDS")
    if src.endswith(".zip"):
        z = zipfile.ZipFile(src)
        read = lambda p: z.read("SFX/" + p)
    else:
        read = lambda p: open(os.path.join(src, "SFX", p), "rb").read()
    out = ["/* Made by tools/import_sounds.py from SCP - Containment Breach (CC BY-SA 3.0). Do not edit. */",
           '#include "../bc_sfx.h"', ""]
    total = 0
    for name, path, seconds, peak in SOUNDS:
        pcm = shape(decode(read(path), seconds), peak)
        total += len(pcm)
        out.append("static const int16_t S_%s[%d] = {" % (name, len(pcm)))
        for i in range(0, len(pcm), 24):
            out.append("    " + ",".join(str(v) for v in pcm[i:i + 24]) + ",")
        out.append("};")
        print("%-14s %5.2f s  %s" % (name, len(pcm) / RATE, path))
    out.append("const bc_sound BC_SFX[BC_SFX_COUNT] = {")
    for name, *_ in SOUNDS:
        out.append("    {S_%s, (int)(sizeof S_%s / sizeof S_%s[0])}," % (name, name, name))
    out.append("};")
    with open(os.path.join(ROOT, "shared/fp/generated/bc_sfx_data.c"), "w") as f:
        f.write("\n".join(out) + "\n")
    print("%d sounds, %.1f s, %d KB" % (len(SOUNDS), total / RATE, total * 2 // 1024))


if __name__ == "__main__":
    main()
