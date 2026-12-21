"""Copy the Black Circuit textures (3DS/PC set) and the 5x7 font into data/textures as TGA."""
import sys, os, glob
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
for p in sorted(glob.glob(os.path.join(src, '3ds', '*.png'))):
    n = os.path.basename(p)[3:-4].lower()
    Image.open(p).convert('RGB').save(os.path.join(out, 'bc_' + n + '.tga'))
# font: white glyphs on transparent, padded to 512x256 (power of two for OpenGL 1.1)
f = Image.open(os.path.join(src, 'font5x7.png')).convert('RGB')
im = Image.new('RGBA', (512, 256), (0, 0, 0, 0)); px = f.load()
for y in range(f.size[1]):
    for x in range(f.size[0]):
        if sum(px[x, y]) > 300: im.putpixel((x, y), (255, 255, 255, 255))
im.save(os.path.join(out, 'font.tga'))
print('textures ok')
