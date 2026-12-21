"""Blank door-sign panels (bc_signb0..4) from the Black Circuit signs: same colour
and border, lettering removed. The game writes each room's name on them."""
from PIL import Image
import sys
SRC = {0: 1, 1: 6, 2: 3, 3: 7, 4: 4}   # style -> source sign
d = sys.argv[1] if len(sys.argv) > 1 else 'data/textures'
for style, i in SRC.items():
    im = Image.open('%s/bc_sign%d.tga' % (d, i)).convert('RGB')
    w, h = im.size
    bg = im.getpixel((w // 2, 5))
    for y in range(4, h - 4):
        for x in range(4, w - 4):
            im.putpixel((x, y), bg)
    im.save('%s/bc_signb%d.tga' % (d, style))
    print(style, bg)
