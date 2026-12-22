"""Convert SCP:CB .b3d models (CC BY-SA 3.0) into the game's .bwm format.
Animations are baked into vertex keyframes so the engine only lerps
positions (cheap on old CPUs, works with OpenGL 1.1)."""
import sys, os, struct, math
sys.path.insert(0, os.path.dirname(__file__))
import b3d
from PIL import Image

SRC = sys.argv[1]           # .../scpcb/GFX/npcs
OUT = sys.argv[2]           # data dir
os.makedirs(OUT + '/models', exist_ok=True); os.makedirs(OUT + '/textures', exist_ok=True)

# MTF2.b3d and zombie1.b3d are authored lying down (see PRE), like SCP-939.
# name: (file, target height m, clips [(name, first, last, nframes, fps, loop)], keep brushes or None, texsize)
MODELS = {
 'scp049': ('scp-049.b3d', 1.95, [('idle',269,345,6,4,1),('walk',358,393,10,9,1),('grab',537,600,8,8,0)], None, 256),
 'scp096': ('scp096.b3d', 2.38, [('idle',936,1263,8,3,1),('walk',1383,1456,10,9,1),('rage',737,906,12,5,0),('run',907,935,8,14,1)], None, 256),
 'scp106': ('106_2.b3d', 1.95, [('idle',284,284,1,1,1),('walk',284,333,10,8,1),('rise',110,259,12,6,0)], None, 256),
 'scp939': ('scp-939.b3d', 1.35, [('idle',290,405,6,3,1),('walk',644,683,10,9,1),('run',449,464,6,14,1),('attack',18,68,8,12,0)], None, 256),
 'guard':  ('guard.b3d', 1.82, [('walk',1,38,10,9,1),('run',39,76,8,12,1),('idle',77,201,6,3,1),('aim',302,344,4,4,1)], None, 256),
 'classd': ('classd.b3d', 1.78, [('idle',320,320,1,1,1),('walk',236,260,8,9,1),('run',301,319,6,12,1)], None, 256),
 'mtf':    ('MTF2.b3d', 1.86, [('idle',962,1259,5,2,1),('walk',488,522,10,11,1),('aim',346,351,1,1,1),('dead',532,532,1,1,1)], None, 512),
 'zombie': ('zombie1.b3d', 1.84, [('idle',778,926,5,2,1),('walk',936,1017,10,8,1),('attack',2,65,8,9,1),('rise',155,682,16,4,0),('dead',777,777,1,1,1)], None, 512),
 # SCP:CB's own 173 model. Private builds only: its likeness comes from Izumi Kato's
 # "Untitled 2004", so the file is kept out of git (see .gitignore).
 'scp173': ('173_2.b3d', 2.05, [('idle',None,None,1,1,1)], None, 512),
 # the P90 carried by the MTF model, posed at rest, used as the player's weapon
 'p90':    ('MTF2.b3d', None, [('rest',None,None,1,1,1)], [1], 256),
}

SCALE_REF = {'scp096': 'walk'}
PRE = {k: (lambda v: (v[0], v[2], -v[1])) for k in ('scp939', 'mtf', 'zombie')}   # CB: RotateEntity obj, pitch-90

def texfile(b, brush_id):
    if brush_id < 0 or brush_id >= len(b.brushes): return None
    t = b.brushes[brush_id]['tex'][0]
    if t < 0: return None
    return os.path.basename(b.texs[t].replace('\\', '/'))

def convert_texture(name, size):
    base = os.path.splitext(name)[0].lower()
    dst = OUT + '/textures/' + base + '.tga'
    if not os.path.exists(dst):
        src = None
        name = {'helmet.jpg': 'helmet_guard.jpg'}.get(name.lower(), name)
        for cand in os.listdir(SRC):
            if cand.lower() == name.lower(): src = SRC + '/' + cand
        if not src:
            print('  missing texture', name); return None
        im = Image.open(src).convert('RGB').resize((size, size), Image.LANCZOS)
        im.save(dst, compression='tga_rle')
    return base

def convert(name, spec):
    fname, height, clips, keep, tsize = spec
    b = b3d.B3D(SRC + '/' + fname)
    mn = [n for n in b.nodes() if n.mesh][0]; m = mn.mesh
    tris = [t for t in m.tris if keep is None or t[0] in keep]
    tris = [t for t in tris if b.brushes and t[0] < len(b.brushes) and b.brushes[t[0]]['fx'] & 0 == 0]
    used = sorted({i for t in tris for i in t[1:]})
    remap = {v: i for i, v in enumerate(used)}
    # bake frames
    frames = []
    for cname, a, z, nf, fps, loop in clips:
        fl = []
        for k in range(nf):
            fr = None if a is None else (a + (z - a) * k / max(1, (nf if loop else nf - 1)))
            _, vs, ns = b3d.posed(b, fr)[0]
            fl.append(([vs[i] for i in used], [ns[i] for i in used]))
        frames.append((cname, fps, loop, fl))
    # some rigs are authored lying down and rotated in-engine by CB (939: pitch -90)
    if name in PRE:
        f_ = PRE[name]
        for c in frames:
            for vs, ns in c[3]:
                for i in range(len(vs)):
                    vs[i] = f_(vs[i]); ns[i] = f_(ns[i])
    # left-handed -> right-handed: negate z
    for c in frames:
        for vs, ns in c[3]:
            for i in range(len(vs)):
                vs[i] = (vs[i][0], vs[i][1], -vs[i][2]); ns[i] = (ns[i][0], ns[i][1], -ns[i][2])
    # measure height on a standing pose (096's first clip is it sitting on the floor)
    ref = SCALE_REF.get(name)
    rv = ([c for c in frames if c[0] == ref] or frames)[0][3][0][0]
    xs = [v[0] for v in rv]; ys = [v[1] for v in rv]; zs = [v[2] for v in rv]
    if height:
        s = height / (max(ys) - min(ys)); ox = (max(xs) + min(xs)) / 2; oz = (max(zs) + min(zs)) / 2; oy = min(ys)
    else:  # weapon: normalise to 0.5 m long, centred
        L = max(max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs)); s = 0.62 / L
        ox = (max(xs) + min(xs)) / 2; oy = (max(ys) + min(ys)) / 2; oz = (max(zs) + min(zs)) / 2
    for c in frames:
        for vs, ns in c[3]:
            for i in range(len(vs)):
                vs[i] = ((vs[i][0] - ox) * s, (vs[i][1] - oy) * s, (vs[i][2] - oz) * s)
    if not height:
        # weapon: the MTF bind pose holds it tilted in the x/z plane. Level it along its
        # principal axis, then turn it so the muzzle points down -Z and the top faces +Y.
        vs0 = frames[0][3][0][0]
        sxx = sum(v[0] * v[0] for v in vs0); szz = sum(v[2] * v[2] for v in vs0); sxz = sum(v[0] * v[2] for v in vs0)
        th = 0.5 * math.atan2(2 * sxz, sxx - szz)
        ct, st = math.cos(-th), math.sin(-th)
        def orient(v):
            x, y, z = v[0] * ct - v[2] * st, v[1], v[0] * st + v[2] * ct
            return (-y, z, -x)
        for c in frames:
            for vs, ns in c[3]:
                for i in range(len(vs)):
                    vs[i] = orient(vs[i]); ns[i] = orient(ns[i])
    # submeshes by brush
    subs = []
    idx = []
    for br in sorted({t[0] for t in tris}):
        tn = texfile(b, br); tex = convert_texture(tn, tsize) if tn else None
        start = len(idx)
        for t in tris:
            if t[0] == br: idx += [remap[t[1]], remap[t[3]], remap[t[2]]]  # flip winding (z mirrored)
        subs.append((tex or '', start, len(idx) - start, b.brushes[br]['color']))
    Q = 8000.0
    with open(OUT + '/models/' + name + '.bwm', 'wb') as f:
        f.write(b'BWM1' + struct.pack('<5i', len(used), len(idx), len(subs), len(frames), 0))
        for i in used:
            u, v = m.uvs[i]; f.write(struct.pack('<2f', u, 1.0 - v))
        f.write(struct.pack('<%dH' % len(idx), *idx))
        for tex, st, cnt, col in subs:
            f.write(struct.pack('<32s2i4f', tex.encode(), st, cnt, *col))
        for cname, fps, loop, fl in frames:
            f.write(struct.pack('<16s2if', cname.encode(), len(fl), loop, fps))
            for vs, ns in fl:
                buf = bytearray()
                for v, n in zip(vs, ns):
                    buf += struct.pack('<3h3bx', *[max(-32767, min(32767, int(round(c * Q)))) for c in v],
                                       *[max(-127, min(127, int(round(c * 127)))) for c in n])
                f.write(buf)
    print(name, len(used), 'verts', len(idx) // 3, 'tris', [c[0] for c in frames], [s[0] for s in subs],
          'size %.0fKB' % (os.path.getsize(OUT + '/models/' + name + '.bwm') / 1024))

for n in (sys.argv[3:] or MODELS):
    convert(n, MODELS[n])
