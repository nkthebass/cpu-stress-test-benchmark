#!/usr/bin/env python3
"""Package every texture the games use as PNG files.

Reads the generated texture data (run `node tools/export_assets.mjs` first) and writes textures/:
  3ds/NN_name.png        64x64, as the 3DS and PC builds store them (RGB565, lit for light 77)
  ds/NN_name.png         64x64, the DS's 16-colour version (palette lit for light 96)
  contact_sheet.png      every surface at 2x with its number and name
  font5x7.png            the 5x7 font, ASCII 32-126
  INDEX.txt              number, name and where each texture is used
and zips the folder as textures/BlackCircuit_Textures.zip.

Usage: python3 tools/pack_textures.py   (needs Pillow)
"""
import os
import re
import sys
import zipfile

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(ROOT, "shared", "generated")
OUT = os.path.join(ROOT, "textures")

# What each named surface is for. Signs and the imported textures are described by pattern below.
USE = {
    "wall": "concrete walls", "stone": "stone walls", "wallBlue": "blue-grey concrete walls",
    "wallWarm": "warm concrete walls", "wallPale": "pale tiled walls", "floor": "floor tiles",
    "ceiling": "ceiling tiles", "dark": "dark metal: frames, racks, reader bodies", "steel": "steel: door frames, trim",
    "edge": "light metal edging, reader face plates", "lead": "lead lining (SCP-106's chamber)",
    "rubber": "rubber: boots, card slots", "amber": "amber lamps", "hazard": "yellow and black hazard stripes",
    "panel": "painted panels", "orange": "D-Class jumpsuits", "patch": "uniform patches", "skin": "skin",
    "suit": "researcher and staff suits", "visor": "visors, glass, reader displays", "green": "green lamps (reader: opens)",
    "red": "red lamps (reader: refused)", "light": "ceiling lights", "blue": "blue lamps", "desk": "desks",
    "document": "papers and files", "sheet": "bed sheets", "grate": "floor grates", "toxic": "SCP-008 samples, tanks",
    "robe": "SCP-049's robe", "mask": "SCP-049's mask", "flesh": "SCP-939's flesh", "teeth": "teeth",
    "tar": "SCP-106's corrosion", "oldskin": "SCP-106's skin", "sick": "SCP-049-2 instances",
    "stained": "stained clothes", "glow": "glowing eyes", "mtfWhite": "security uniforms (white suit)",
    "mtfBlack": "MTF straps, vest and helmet", "mtfVisor": "MTF yellow visor", "gun": "guns",
    "coat": "lab coats", "slacks": "trousers", "door": "standard sliding door leaves",
    "heavyDoor": "heavy containment door leaves", "olive": "Chaos Insurgency fatigues", "tan": "Chaos Insurgency gear",
    "mask035": "SCP-035's mask", "monitor": "CCTV monitor screen", "face079": "SCP-079's face on its monitor",
    "score012": "SCP-012's score",
    "scp173": "SCP-173 (from SCP - Containment Breach, CC BY-SA 3.0)",
    "scp914": "SCP-914 (from SCP - Containment Breach, CC BY-SA 3.0)",
}


def c_array(path, name):
    """The rows of a generated `name[..][..] = {{...},{...}}` array, as lists of ints."""
    text = open(path, encoding="utf-8").read()
    start = text.index(name)
    body = text[text.index("{", text.index("=", start)) + 1:]
    rows, depth, row = [], 0, ""
    for ch in body:
        if ch == "{":
            depth += 1
            row = ""
        elif ch == "}":
            if depth == 0:
                break
            depth -= 1
            rows.append([int(v) for v in row.split(",") if v.strip()])
        elif depth:
            row += ch
    return rows


def surface_names():
    text = open(os.path.join(GEN, "bc_assets_data.c"), encoding="utf-8").read()
    names = re.search(r"/\* surfaces: (.*?) \*/", text).group(1).split()
    return [n.split("=", 1)[1] for n in names]


def morton(x, y):
    return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3)


def image_3ds(data):
    img = Image.new("RGB", (64, 64))
    px = img.load()
    for y in range(64):
        for x in range(64):
            v = data[(((y >> 3) * 8 + (x >> 3)) << 6) + morton(x & 7, y & 7)]
            r, g, b = v >> 11, (v >> 5) & 63, v & 31
            px[x, y] = ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))
    return img


def image_ds(data, palette):
    img = Image.new("RGB", (64, 64))
    px = img.load()
    colours = []
    for c in palette:
        r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
        colours.append(((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2)))
    for i in range(4096):
        byte = data[i >> 1]
        px[i & 63, i >> 6] = colours[(byte >> 4) if i & 1 else (byte & 15)]
    return img


def describe(name):
    if name in USE:
        return USE[name]
    if name.startswith("sign"):
        return "room sign over a doorway"
    return ""


def font_sheet():
    text = open(os.path.join(GEN, "bc_font_data.h"), encoding="utf-8").read()
    data = [int(v) for v in re.search(r"\{(.*?)\}", text, re.S).group(1).replace("\n", "").split(",") if v.strip()]
    chars = len(data) // 5
    cols = 19
    img = Image.new("RGB", (cols * 6 * 4, ((chars + cols - 1) // cols) * 9 * 4), (16, 24, 22))
    draw = ImageDraw.Draw(img)
    for c in range(chars):
        ox, oy = (c % cols) * 6, (c // cols) * 9
        for col in range(5):
            bits = data[c * 5 + col]
            for b in range(7):
                if bits & (1 << b):
                    x, y = (ox + col) * 4, (oy + 1 + b) * 4
                    draw.rectangle([x, y, x + 3, y + 3], fill=(200, 230, 205))
    return img


def label(draw, x, y, text, colour):
    draw.text((x, y), text, fill=colour)


def main():
    names = surface_names()
    tex3 = c_array(os.path.join(GEN, "bc_tex_3ds.c"), "BC_TEX_3DS")
    texd = c_array(os.path.join(GEN, "bc_tex_nds.c"), "BC_TEX_NDS")
    pal = c_array(os.path.join(GEN, "bc_tex_nds.c"), "BC_PAL_NDS")
    if not (len(names) == len(tex3) == len(texd) == len(pal)):
        sys.exit(f"surface count mismatch: {len(names)} names, {len(tex3)} 3DS, {len(texd)} DS, {len(pal)} palettes")
    for sub in ("3ds", "ds"):
        os.makedirs(os.path.join(OUT, sub), exist_ok=True)
        for f in os.listdir(os.path.join(OUT, sub)):
            if f.endswith(".png"):
                os.remove(os.path.join(OUT, sub, f))

    cols, cell_w, cell_h = 8, 64 * 2 * 2 + 12, 64 * 2 + 30
    rows = (len(names) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell_w + 8, rows * cell_h + 40), (14, 20, 19))
    draw = ImageDraw.Draw(sheet)
    label(draw, 8, 8, f"BLACK CIRCUIT TEXTURES: {len(names)} surfaces. Left: 3DS / PC. Right: DS (16 colours).", (220, 214, 170))
    index = ["Black Circuit textures", "", "Every surface the games draw, 64x64 pixels each.",
             "  3ds/  as the 3DS and PC builds store them (RGB565, the light they show at full brightness)",
             "  ds/   the Nintendo DS version: 16 colours a texture, palette lit a little brighter",
             "Signs are two-colour; scp173 and scp914 are photo textures converted from SCP - Containment Breach.",
             "Regenerate: node tools/export_assets.mjs && python3 tools/pack_textures.py", "",
             "No.  Name         Used for"]
    for i, name in enumerate(names):
        a, b = image_3ds(tex3[i]), image_ds(texd[i], pal[i])
        file = f"{i:02d}_{name}.png"
        a.save(os.path.join(OUT, "3ds", file))
        b.save(os.path.join(OUT, "ds", file))
        x, y = 8 + (i % cols) * cell_w, 32 + (i // cols) * cell_h
        sheet.paste(a.resize((128, 128), Image.NEAREST), (x, y))
        sheet.paste(b.resize((128, 128), Image.NEAREST), (x + 132, y))
        label(draw, x, y + 132, f"{i:02d} {name}", (200, 230, 205))
        index.append(f"{i:3d}  {name:<12} {describe(name)}")
    sheet.save(os.path.join(OUT, "contact_sheet.png"))
    font_sheet().save(os.path.join(OUT, "font5x7.png"))
    index += ["", "font5x7.png: the 5x7 pixel font of both games' text, ASCII 32-126.", "",
              "Credits: SCP-173 and SCP-914 textures from SCP - Containment Breach (Undertow Games and",
              "contributors), CC BY-SA 3.0; see tools/imported/SCPCB_Credits.txt. The SCP Foundation",
              "concepts are from the SCP Wiki, CC BY-SA 3.0. Everything else is generated by tools/models.js."]
    with open(os.path.join(OUT, "INDEX.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(index) + "\n")

    zpath = os.path.join(OUT, "BlackCircuit_Textures.zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for top, _, files in os.walk(OUT):
            for f in sorted(files):
                if f.endswith(".zip"):
                    continue
                full = os.path.join(top, f)
                # fixed timestamps so the zip only changes when a texture does
                info = zipfile.ZipInfo(os.path.join("BlackCircuit_Textures", os.path.relpath(full, OUT)), (2026, 1, 1, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(info, open(full, "rb").read())
    print(f"textures: {len(names)} surfaces, 3ds/ and ds/ PNGs, contact sheet, font -> {os.path.relpath(zpath, ROOT)}")


if __name__ == "__main__":
    main()
