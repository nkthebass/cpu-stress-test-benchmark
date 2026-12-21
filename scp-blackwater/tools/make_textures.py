"""Procedural high-resolution environment textures for Blackwater: Site 09.

Writes data/textures/hd_<name>.tga next to the 64x64 bc_<name>.tga originals;
tex_load() picks the hd_ file up automatically.  Each texture's average colour is
matched to its bc_ original so the baked lighting reads the same as before.

    python3 tools/make_textures.py [--only wall,door] [--sheet preview.png]

Deterministic (fixed seeds).  Needs Pillow and numpy.  All sizes are powers of
two (GL 1.1).  Wall textures are 2.25 m wide x 3.6 m tall, image bottom = floor.
"""
import os
import sys
import zlib

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TEXDIR = os.path.join(HERE, '..', 'data', 'textures')

WALL_W, WALL_H = 256, 512
WALL_M = 3.6                          # metres covered by a wall texture, vertically


def yh(h):
    """image row of a height in metres above the floor, on a wall texture"""
    return WALL_H * (1.0 - h / WALL_M)


def C(r, g, b):
    return np.array([r, g, b], np.float32)


# ------------------------------------------------------------------ canvas
class Tex:
    """float RGB canvas, row 0 = top.  All drawing wraps around both edges."""

    def __init__(self, name, w, h, color=(128, 128, 128)):
        self.name, self.w, self.h = name, w, h
        self.rng = np.random.RandomState(zlib.crc32(name.encode()) & 0x7fffffff)
        self.a = np.empty((h, w, 3), np.float32)
        self.a[:] = color
        self.x = np.arange(w, dtype=np.float32) + 0.5
        self.y = np.arange(h, dtype=np.float32) + 0.5

    # ---- noise (periodic in both directions) ----
    def noise(self, sx, sy=None):
        """gaussian-filtered white noise, unit standard deviation; sx,sy = blur in pixels"""
        sy = sx if sy is None else sy
        f = np.fft.rfft2(self.rng.standard_normal((self.h, self.w)))
        fy = np.fft.fftfreq(self.h)[:, None]
        fx = np.fft.rfftfreq(self.w)[None, :]
        f *= np.exp(-2.0 * np.pi ** 2 * ((fx * sx) ** 2 + (fy * sy) ** 2))
        f[0, 0] = 0
        n = np.fft.irfft2(f, s=(self.h, self.w))
        return (n / (n.std() + 1e-9)).astype(np.float32)

    def fbm(self, base, octaves=4, gain=0.55):
        out, amp, s = 0, 1.0, float(base)
        for _ in range(octaves):
            out = out + self.noise(s) * amp
            amp *= gain
            s *= 0.45
        return out / out.std()

    # ---- coverage masks ----
    @staticmethod
    def _span(c, a, b, n):
        m = np.zeros(n, np.float32)
        for k in (-n, 0, n):
            m += np.clip(np.minimum(c + 0.5, b + k) - np.maximum(c - 0.5, a + k), 0, 1)
        return np.clip(m, 0, 1)

    def rect(self, x0, y0, x1, y1):
        return np.outer(self._span(self.y, y0, y1, self.h), self._span(self.x, x0, x1, self.w)).astype(np.float32)

    def _grid(self, cx, cy):
        dx = (self.x - cx + self.w / 2.0) % self.w - self.w / 2.0
        dy = (self.y - cy + self.h / 2.0) % self.h - self.h / 2.0
        return dx[None, :], dy[:, None]

    def ellipse(self, cx, cy, rx, ry=None, soft=1.0):
        ry = rx if ry is None else ry
        dx, dy = self._grid(cx, cy)
        d = np.sqrt((dx / rx) ** 2 + (dy / ry) ** 2)
        return np.clip((1.0 - d) * min(rx, ry) / soft + 0.5, 0, 1).astype(np.float32)

    def ring(self, cx, cy, r, thick):
        dx, dy = self._grid(cx, cy)
        d = np.abs(np.sqrt(dx ** 2 + dy ** 2) - r)
        return np.clip(thick / 2.0 - d + 0.5, 0, 1).astype(np.float32)

    def line(self, x0, y0, x1, y1, thick):
        mx, my = (x0 + x1) / 2.0, (y0 + y1) / 2.0
        dx, dy = self._grid(mx, my)
        vx, vy = x1 - x0, y1 - y0
        ll = vx * vx + vy * vy + 1e-9
        px, py = dx + mx - x0, dy + my - y0
        t = np.clip((px * vx + py * vy) / ll, 0, 1)
        d = np.sqrt((px - t * vx) ** 2 + (py - t * vy) ** 2)
        return np.clip(thick / 2.0 - d + 0.5, 0, 1).astype(np.float32)

    # ---- painting ----
    def paint(self, mask, color, alpha=1.0):
        m = (mask * alpha)[..., None]
        self.a += (np.asarray(color, np.float32) - self.a) * m
        return self

    def shade(self, mask, k):
        """multiply by (1 + k * mask)"""
        self.a *= (1.0 + k * mask)[..., None]
        return self

    def add(self, field):
        self.a += field[..., None]
        return self

    def box(self, x0, y0, x1, y1, color, alpha=1.0):
        return self.paint(self.rect(x0, y0, x1, y1), color, alpha)

    def tone(self, x0, y0, x1, y1, k):
        return self.shade(self.rect(x0, y0, x1, y1), k)

    def bevel(self, x0, y0, x1, y1, t=2.0, hi=0.20, lo=-0.28):
        """raised rectangle lit from above-left (swap hi/lo for a recess)"""
        self.tone(x0, y0, x1, y0 + t, hi)
        self.tone(x0, y0 + t, x0 + t, y1 - t, hi * 0.6)
        self.tone(x0, y1 - t, x1, y1, lo)
        self.tone(x1 - t, y0 + t, x1, y1 - t, lo * 0.6)
        return self

    def hgroove(self, y, t=2.0, x0=0, x1=None, depth=-0.34, lip=0.16):
        x1 = self.w if x1 is None else x1
        self.tone(x0, y - t / 2.0, x1, y + t / 2.0, depth)
        self.tone(x0, y + t / 2.0, x1, y + t / 2.0 + 1.2, lip)

    def vgroove(self, x, t=2.0, y0=0, y1=None, depth=-0.34, lip=0.14):
        y1 = self.h if y1 is None else y1
        self.tone(x - t / 2.0, y0, x + t / 2.0, y1, depth)
        self.tone(x + t / 2.0, y0, x + t / 2.0 + 1.2, y1, lip)

    def shadow_below(self, y, size, k, x0=0, x1=None):
        x1 = self.w if x1 is None else x1
        d = ((self.y - y) % self.h)
        fall = np.where(d < size, 1.0 - d / size, 0.0).astype(np.float32)
        self.shade(np.outer(fall, self._span(self.x, x0, x1, self.w)).astype(np.float32), -k)

    def bolt(self, cx, cy, r, ry=None, body=0.10):
        ry = r if ry is None else ry
        self.shade(self.ellipse(cx + 0.8, cy + 1.4, r * 1.25, ry * 1.25, 1.4), -0.34)
        self.shade(self.ellipse(cx, cy, r, ry), body)
        self.shade(self.ellipse(cx - r * 0.28, cy - ry * 0.3, r * 0.45, ry * 0.45), 0.32)

    def scratches(self, n, y0, y1, length=(4, 18), k=(-0.16, 0.14), angle=None, thick=1.0):
        for _ in range(n):
            x, y = self.rng.uniform(0, self.w), self.rng.uniform(y0, y1)
            a = self.rng.uniform(0, np.pi) if angle is None else angle + self.rng.uniform(-0.25, 0.25)
            ln = self.rng.uniform(*length)
            self.shade(self.line(x, y, x + np.cos(a) * ln, y + np.sin(a) * ln, thick), self.rng.uniform(*k))

    def crack(self, x, y, steps, k=-0.25, ang=None):
        a = self.rng.uniform(0, 2 * np.pi) if ang is None else ang
        for i in range(steps):
            a += self.rng.uniform(-0.8, 0.8)
            nx, ny = x + np.cos(a) * 6, y + np.sin(a) * 6
            self.shade(self.line(x, y, nx, ny, 1.0), k * (1.0 - 0.6 * i / steps))
            x, y = nx, ny

    def streaks(self, y_top, length, color, alpha, width=2.2, density=1.3):
        """vertical drips starting at y_top and fading downwards"""
        cols = np.clip(self.noise(width, 0.1)[0] - density, 0, None)
        ragged = self.noise(2.0, 14)
        d = self.y[:, None] - y_top
        ln = length * np.clip(1.0 + 0.45 * self.noise(5, 0.1)[0], 0.3, 2.0)
        fall = np.clip(1.0 - d / ln[None, :], 0, 1) * (d >= 0)
        m = np.clip(cols[None, :] * fall * (1.0 + 0.3 * ragged), 0, 1).astype(np.float32)
        self.paint(m, color, alpha)

    def floor_grime(self, color=(34, 30, 22), height=0.55, alpha=0.55):
        """dirt gathering where the wall meets the floor"""
        h = (self.h - self.y) / self.h * WALL_M
        fall = np.clip(1.0 - h / height, 0, 1)[:, None] ** 1.6
        m = np.clip(fall * (1.0 + 0.45 * self.fbm(9)), 0, 1).astype(np.float32)
        self.paint(m, color, alpha)

    def chips(self, mask, scale, thresh, color, alpha=1.0):
        """paint worn away: ragged flecks of another colour inside mask"""
        n = self.fbm(scale, 3)
        m = np.clip((n - thresh) * 3.0, 0, 1) * mask
        self.paint(m.astype(np.float32), color, alpha)

    def vary(self, amount, scale=26, grain=1.6):
        """low-contrast mottling plus a little fine grain"""
        self.a *= (1.0 + amount * self.fbm(scale))[..., None]
        self.add(grain * self.noise(0.6))


# ------------------------------------------------------------------ 5x7 lettering
GLYPHS = {
    'A': '01110 10001 10001 11111 10001 10001 10001', 'B': '11110 10001 11110 10001 10001 10001 11110',
    'C': '01110 10001 10000 10000 10000 10001 01110', 'D': '11110 10001 10001 10001 10001 10001 11110',
    'E': '11111 10000 10000 11110 10000 10000 11111', 'F': '11111 10000 10000 11110 10000 10000 10000',
    'G': '01110 10001 10000 10111 10001 10001 01110',
    'I': '11111 00100 00100 00100 00100 00100 11111', 'K': '10001 10010 10100 11000 10100 10010 10001',
    'L': '10000 10000 10000 10000 10000 10000 11111', 'N': '10001 11001 10101 10011 10001 10001 10001',
    'O': '01110 10001 10001 10001 10001 10001 01110', 'P': '11110 10001 10001 11110 10000 10000 10000',
    'S': '01111 10000 10000 01110 00001 00001 11110', 'T': '11111 00100 00100 00100 00100 00100 00100',
    'V': '10001 10001 10001 10001 10001 01010 00100', 'W': '10001 10001 10001 10101 10101 11011 10001',
    'X': '10001 10001 01010 00100 01010 10001 10001', '0': '01110 10001 10011 10101 11001 10001 01110',
    '1': '00100 01100 00100 00100 00100 00100 01110', '4': '00010 00110 01010 10010 11111 00010 00010',
    '9': '01110 10001 10001 01111 00001 00010 01100', '-': '00000 00000 00000 11111 00000 00000 00000',
    ' ': '00000 00000 00000 00000 00000 00000 00000',
}


def text_mask(t, s, cx, y, scale):
    """mask of string s centred on cx, top at y"""
    m = np.zeros((t.h, t.w), np.float32)
    x = cx - (len(s) * 6 - 1) * scale / 2.0
    for ch in s:
        rows = GLYPHS[ch].split()
        for j, row in enumerate(rows):
            for i, bit in enumerate(row):
                if bit == '1':
                    m += t.rect(x + i * scale, y + j * scale, x + (i + 1) * scale, y + (j + 1) * scale)
        x += 6 * scale
    return np.clip(m, 0, 1)   # neighbouring cells add up, so there are no seams


# ------------------------------------------------------------------ walls
def kick_plate(t, y0, color):
    """brushed steel strip along the floor"""
    W = t.w
    t.box(0, y0, W, t.h, color)
    brush = t.noise(9, 0.6)
    t.shade(t.rect(0, y0, W, t.h) * brush, 0.055)
    t.tone(0, y0, W, y0 + 2, 0.35)
    t.tone(0, y0 + 2, W, y0 + 4, -0.18)
    for x in range(32, W, 64):
        t.bolt(x, y0 + 10, 2.6, 3.2)
    for x in range(0, W, 128):
        t.vgroove(x + 1, 1.4, y0 + 3, t.h)


def wallwarm():
    """Light Containment: warm composite panels, wainscot, bumper rail, faded orange band."""
    t = Tex('wallwarm', WALL_W, WALL_H, (152, 132, 108))
    t.vary(0.035, 30, 1.4)
    # upper panels, 1.125 m wide
    for x in (0, 128):
        for (a, b) in ((36, yh(2.45)), (yh(2.45), 307)):
            t.tone(x, a, x + 128, b, t.rng.uniform(-0.025, 0.025))
            t.bevel(x + 2, a + 2, x + 126, b - 2, 2.0, 0.11, -0.13)
            for bx in (x + 10, x + 118):
                for by in (a + 11, b - 11):
                    t.bolt(bx, by, 2.4, 3.0)
    for x in (0, 128):
        t.vgroove(x, 2.6, 36, 348)
    t.hgroove(yh(2.45), 2.6)
    # ceiling trim
    t.box(0, 0, 256, 34, C(92, 76, 60))
    t.tone(0, 0, 256, 8, -0.3)
    t.tone(0, 30, 256, 34, 0.22)
    t.shadow_below(34, 14, 0.24)
    for x in range(16, 256, 64):
        t.bolt(x, 19, 2.2, 2.8)
    t.streaks(36, 110, (86, 68, 46), 0.28)
    t.streaks(yh(2.45) + 4, 80, (80, 64, 44), 0.25, 1.6, 1.6)
    # zone band
    t.box(0, 312, 256, 327, C(170, 104, 52))
    t.tone(0, 312, 256, 313.5, 0.2)
    t.box(0, 330, 256, 332, C(170, 104, 52), 0.75)
    t.chips(t.rect(0, 312, 256, 332), 5, 1.15, C(150, 131, 108), 0.9)
    # bumper rail
    t.box(0, 340, 256, 354, C(126, 122, 112))
    t.tone(0, 340, 256, 343, 0.38)
    t.tone(0, 350, 256, 354, -0.35)
    t.shadow_below(354, 12, 0.34)
    for x in (32, 160):
        t.bolt(x, 347, 3.0, 3.6)
    # wainscot
    t.box(0, 354, 256, yh(0.36), C(116, 94, 74), 0.93)
    for x in (0, 128):
        t.bevel(x + 9, 366, x + 119, yh(0.36) - 8, 3.0, 0.16, -0.22)
        t.tone(x + 14, 371, x + 114, yh(0.36) - 13, t.rng.uniform(-0.035, 0.01))
        t.vgroove(x, 2.6, 354, yh(0.36))
    # a small return-air grille in every other bay
    gx0, gy0 = 164, yh(0.78)
    t.box(gx0, gy0, gx0 + 56, gy0 + 34, C(96, 88, 76))
    t.bevel(gx0, gy0, gx0 + 56, gy0 + 34, 2.0, 0.3, -0.35)
    for k in range(4):
        t.box(gx0 + 6, gy0 + 6 + k * 6.5, gx0 + 50, gy0 + 9 + k * 6.5, C(38, 32, 26))
        t.tone(gx0 + 6, gy0 + 9 + k * 6.5, gx0 + 50, gy0 + 10.5 + k * 6.5, 0.22)
    kick_plate(t, yh(0.36), C(94, 88, 78))
    t.hgroove(yh(0.36), 2.0)
    t.scratches(70, yh(0.95), 505, (4, 22), (-0.17, 0.12), angle=0.1)
    t.streaks(355, 55, (60, 46, 32), 0.22)
    t.floor_grime((48, 36, 24), 0.62, 0.55)
    return t


def wall():
    """Heavy Containment: poured concrete, tie holes, conduit run, steel bumper, ochre line."""
    t = Tex('wall', WALL_W, WALL_H, (122, 128, 120))
    t.vary(0.055, 34, 2.0)
    t.a *= (1.0 + 0.030 * t.noise(5))[..., None]
    pores = np.clip((t.noise(1.1) - 2.0) * 1.4, 0, 1)
    t.shade(pores.astype(np.float32), -0.28)
    # formwork
    t.tone(0, yh(2.4), 128, yh(1.2), 0.025)
    t.tone(128, 0, 256, yh(2.4), -0.025)
    for x in (0, 128):
        t.vgroove(x, 2.2, depth=-0.26, lip=0.12)
    for h in (1.2, 2.4):
        t.hgroove(yh(h), 2.2, depth=-0.26, lip=0.14)
    for h in (0.72, 1.62, 2.18, 2.78):
        for x in (22, 106, 150, 234):
            t.shade(t.ellipse(x, yh(h), 4.2, 5.2), -0.34)
            t.shade(t.ellipse(x, yh(h) + 1.6, 2.8, 3.0), 0.22)
    # conduit run under the ceiling
    t.box(0, 0, 256, 20, C(70, 76, 74), 0.8)
    t.shadow_below(20, 12, 0.3)
    for (y, th, col) in ((28, 7, C(96, 104, 104)), (40, 5, C(84, 88, 82))):
        t.box(0, y, 256, y + th, col)
        t.tone(0, y + 1, 256, y + 2.5, 0.4)
        t.tone(0, y + th - 2, 256, y + th, -0.35)
        t.shadow_below(y + th, 6, 0.28)
    for x in (58, 186):
        t.box(x, 24, x + 7, 49, C(62, 66, 66))
        t.bevel(x, 24, x + 7, 49, 1.5, 0.35, -0.35)
    t.streaks(48, 170, (60, 66, 56), 0.36, 2.6, 1.15)
    t.streaks(yh(2.4) + 3, 90, (80, 70, 52), 0.26, 1.5, 1.7)
    # painted lower course with a worn ochre line
    low = yh(0.52)
    t.box(0, low, 256, 512, C(76, 84, 82), 0.82)
    t.box(0, low - 9, 256, low, C(158, 128, 56), 0.9)
    t.chips(t.rect(0, low - 9, 256, low), 4.0, 0.8, C(112, 116, 108))
    t.chips(t.rect(0, low, 256, 512), 5.0, 1.5, C(118, 122, 112), 0.7)
    t.hgroove(low, 1.6)
    # steel bumper rail
    r0, r1 = yh(1.08), yh(0.92)
    t.box(0, r0, 256, r1, C(72, 80, 82))
    t.tone(0, r0, 256, r0 + 3, 0.5)
    t.tone(0, r0 + 3, 256, r0 + 5, 0.18)
    t.tone(0, r1 - 4, 256, r1, -0.4)
    t.shadow_below(r1, 12, 0.36)
    for x in range(20, 256, 64):
        t.bolt(x, (r0 + r1) / 2 + 1, 3.2, 3.8, 0.25)
    t.crack(70, yh(2.95), 14, -0.22, 1.9)
    t.crack(205, yh(1.95), 9, -0.18, 1.2)
    t.scratches(50, yh(0.9), 505, (4, 20), (-0.18, 0.13), angle=0.05)
    t.streaks(r1 + 2, 50, (56, 48, 36), 0.22)
    t.floor_grime((36, 34, 26), 0.6, 0.6)
    return t


def wallpale():
    """Labs / medical: glazed wall tiles, one teal course, plaster above, cove base."""
    t = Tex('wallpale', WALL_W, WALL_H, (156, 170, 162))
    t.vary(0.018, 30, 1.0)
    top, base = 144, 464
    tw, th = 32, 32
    grout = C(96, 108, 102)
    for j in range((base - top) // th):
        y = top + j * th
        for i in range(256 // tw):
            x = i * tw
            accent = (j == 5)
            col = C(74, 128, 124) if accent else C(160, 175, 167)
            col = col * (1.0 + t.rng.uniform(-0.035, 0.035))
            t.box(x, y, x + tw, y + th, col, 0.95 if accent else 0.85)
            # soft glaze highlight across the upper left of each tile
            t.shade(t.ellipse(x + 10, y + 8, 14, 9, 8.0), 0.055)
            t.bevel(x + 1, y + 1, x + tw - 1, y + th - 1, 1.6, 0.15, -0.14)
    for j in range((base - top) // th + 1):
        t.box(0, top + j * th - 1, 256, top + j * th + 1, grout, 0.85)
    for i in range(256 // tw):
        t.box(i * tw - 1, top, i * tw + 1, base, grout, 0.85)
    t.streaks(top, 75, (112, 108, 80), 0.20, 1.5, 1.7)
    # plaster above the tiles
    t.box(0, 0, 256, top - 6, C(150, 160, 150), 0.7)
    t.add((t.fbm(3.5, 2) * 2.2 * (t.y < top - 6)[:, None]).astype(np.float32))
    t.vgroove(0, 2.0, 16, top - 6, -0.16, 0.1)
    t.vgroove(128, 2.0, 16, top - 6, -0.16, 0.1)
    t.box(0, top - 6, 256, top, C(120, 134, 134))
    t.tone(0, top - 6, 256, top - 4, 0.35)
    t.shadow_below(top, 7, 0.2)
    t.box(0, 0, 256, 14, C(118, 130, 128))
    t.tone(0, 11, 256, 14, 0.2)
    t.shadow_below(14, 9, 0.18)
    t.streaks(16, 70, (106, 110, 88), 0.18)
    # cove base
    t.box(0, base, 256, 512, C(80, 94, 90))
    t.tone(0, base, 256, base + 3, 0.35)
    t.tone(0, base + 3, 256, base + 6, -0.12)
    for x in range(0, 256, 128):
        t.vgroove(x + 64, 1.4, base + 3, 512)
    t.scratches(30, yh(0.9), 505, (4, 16), (-0.12, 0.08), angle=0.08)
    t.floor_grime((60, 62, 46), 0.42, 0.45)
    return t


def wallblue():
    """Entrance Zone offices: painted board, acoustic panels, aluminium chair rail, wainscot."""
    t = Tex('wallblue', WALL_W, WALL_H, (90, 110, 118))
    t.vary(0.022, 28, 1.3)
    # crown moulding
    t.box(0, 0, 256, 20, C(132, 142, 142))
    t.tone(0, 14, 256, 17, -0.25)
    t.tone(0, 17, 256, 20, 0.2)
    t.shadow_below(20, 12, 0.22)
    # fabric acoustic panels, one per 1.125 m bay
    weave = t.noise(0.8, 2.0)
    for x in (0, 128):
        px0, px1, py0, py1 = x + 14, x + 114, yh(3.02), yh(1.52)
        t.shade(t.rect(px0 - 3, py0 - 3, px1 + 3, py1 + 3), -0.22)
        t.box(px0, py0, px1, py1, C(100, 118, 130) * (1.0 + t.rng.uniform(-0.02, 0.02)))
        t.shade(t.rect(px0, py0, px1, py1) * weave, 0.035)
        t.bevel(px0, py0, px1, py1, 3.0, 0.14, -0.18)
        t.shadow_below(py1 + 3, 6, 0.16, px0, px1)
        t.vgroove(x, 2.0, 20, yh(1.08), -0.24, 0.13)
    t.streaks(22, 80, (58, 70, 68), 0.18)
    # pin stripes
    t.box(0, yh(1.36), 256, yh(1.29), C(48, 66, 92))
    t.box(0, yh(1.26), 256, yh(1.235), C(134, 156, 162))
    # chair rail
    r0, r1 = yh(1.08), yh(0.96)
    t.box(0, r0, 256, r1, C(140, 148, 150))
    t.shade(t.rect(0, r0, 256, r1) * t.noise(10, 0.5), 0.05)
    t.tone(0, r0, 256, r0 + 2.5, 0.38)
    t.tone(0, r1 - 3, 256, r1, -0.3)
    t.shadow_below(r1, 11, 0.34)
    # wainscot
    t.box(0, r1, 256, 512, C(62, 76, 90), 0.9)
    for x in range(0, 256, 64):
        t.bevel(x + 5, r1 + 12, x + 59, yh(0.3) - 6, 2.5, -0.22, 0.2)
        t.bevel(x + 11, r1 + 18, x + 53, yh(0.3) - 12, 2.0, 0.14, -0.16)
    # skirting
    s = yh(0.26)
    t.box(0, s, 256, 512, C(38, 46, 54))
    t.tone(0, s, 256, s + 3, 0.6)
    t.scratches(40, yh(0.9), 505, (4, 16), (-0.14, 0.14), angle=0.1)
    t.floor_grime((30, 32, 30), 0.55, 0.45)
    return t


def stone():
    """Service areas: painted concrete block with a dark dado and rust runs."""
    t = Tex('stone', WALL_W, WALL_H, (174, 172, 150))
    t.vary(0.04, 24, 1.8)
    bw, bh = 64, 32
    mortar = C(122, 118, 100)
    grain = t.noise(1.6)
    for j in range(WALL_H // bh):
        off = (j % 2) * (bw // 2)
        y = j * bh
        for i in range(WALL_W // bw):
            x = i * bw + off
            t.tone(x, y, x + bw, y + bh, t.rng.uniform(-0.05, 0.045))
            t.bevel(x + 1.5, y + 1.5, x + bw - 1.5, y + bh - 1.5, 2.0, 0.10, -0.13)
            t.box(x - 1.2, y, x + 1.2, y + bh, mortar, 0.85)
        t.box(0, y - 1.2, WALL_W, y + 1.2, mortar, 0.85)
    t.shade(np.clip(grain - 1.6, 0, 1.5).astype(np.float32), -0.14)
    t.streaks(0, 190, (116, 82, 48), 0.30, 2.4, 1.3)
    t.streaks(yh(2.26), 100, (112, 76, 44), 0.34, 1.3, 1.9)
    # dado paint over the lower courses
    d = yh(1.2)
    dado = t.rect(0, d, 256, 512)
    t.paint(dado, C(112, 118, 96), 0.84)
    t.chips(dado * np.clip((t.y - yh(0.9)) / 80.0, 0, 1)[:, None].astype(np.float32), 4, 1.7, C(146, 144, 124), 0.65)
    t.box(0, d - 8, 256, d + 1, C(172, 134, 58), 0.92)
    t.chips(t.rect(0, d - 8, 256, d + 1), 3.5, 1.0, C(150, 146, 126))
    t.tone(0, d + 1, 256, d + 3, -0.22)
    # fixing plates left behind by old equipment
    for x in (40, 168):
        t.box(x, yh(2.34), x + 14, yh(2.26), C(104, 100, 88))
        t.bevel(x, yh(2.34), x + 14, yh(2.26), 1.5, 0.3, -0.35)
        t.bolt(x + 7, yh(2.30), 2.0, 2.4)
    t.crack(96, yh(2.9), 11, -0.2, 1.4)
    t.scratches(80, yh(1.1), 505, (4, 22), (-0.2, 0.16), angle=0.1)
    t.streaks(d + 3, 60, (70, 62, 42), 0.20)
    t.floor_grime((54, 46, 30), 0.6, 0.55)
    return t


def rivet_panel(t, x0, y0, x1, y1, step=26):
    t.bevel(x0 + 1.5, y0 + 1.5, x1 - 1.5, y1 - 1.5, 2.5, 0.22, -0.28)
    nx = max(1, int(round((x1 - x0 - 18) / step)))
    ny = max(1, int(round((y1 - y0 - 18) / (step * 1.25))))
    for i in range(nx + 1):
        x = x0 + 9 + i * (x1 - x0 - 18) / float(nx)
        t.bolt(x, y0 + 10, 2.1, 2.6)
        t.bolt(x, y1 - 10, 2.1, 2.6)
    for j in range(1, ny):
        y = y0 + 10 + j * (y1 - y0 - 20) / float(ny)
        t.bolt(x0 + 9, y, 2.1, 2.6)
        t.bolt(x1 - 9, y, 2.1, 2.6)


def panel():
    """Power wing: tall riveted cladding sheets, louvres, rating plates and a cable run.
    The game also squeezes this to 0.5 m on lockers, so the horizontal features are
    kept quiet and the vertical joints strong: there it reads as narrow locker doors."""
    t = Tex('panel', WALL_W, WALL_H, (86, 94, 87))
    t.vary(0.035, 22, 1.6)
    t.add((t.noise(0.7, 9) * 1.6).astype(np.float32))
    rows = (44, yh(2.3), yh(1.25), yh(0.32))
    for x in (0, 128):
        for a, b in zip(rows[:-1], rows[1:]):
            t.tone(x, a, x + 128, b, t.rng.uniform(-0.035, 0.035))
            rivet_panel(t, x, a, x + 128, b)
        t.tone(x + 8, 44, x + 30, yh(0.32), 0.035)
        t.vgroove(x, 3.0, 30, yh(0.32), -0.48, 0.22)
    for y in rows[1:-1]:
        t.hgroove(y, 2.0, depth=-0.24, lip=0.14)
    # cable run under the ceiling
    t.box(0, 0, 256, 36, C(64, 70, 66))
    for y, th, col in ((8, 6, C(84, 72, 54)), (18, 7, C(52, 68, 74))):
        t.box(0, y, 256, y + th, col)
        t.tone(0, y + 1, 256, y + 2.5, 0.38)
        t.tone(0, y + th - 1.5, 256, y + th, -0.3)
    for x in range(16, 256, 64):
        t.box(x, 5, x + 5, 29, C(96, 102, 96))
        t.tone(x, 5, x + 1.5, 29, 0.3)
    t.shadow_below(36, 12, 0.3)
    # louvres
    for k in range(7):
        y = yh(1.05) + k * 9.0
        t.box(32, y, 96, y + 5, C(28, 32, 32))
        t.tone(32, y + 5, 96, y + 7, 0.36)
    # rating plate
    t.box(172, yh(1.80), 214, yh(1.64), C(142, 134, 98))
    t.bevel(172, yh(1.80), 214, yh(1.64), 2.0, 0.3, -0.35)
    for k, w in enumerate((28, 20, 32)):
        t.box(177, yh(1.80) + 5 + k * 6, 177 + w, yh(1.80) + 8 + k * 6, C(46, 42, 30), 0.8)
    kick_plate(t, yh(0.32), C(60, 66, 62))
    t.hgroove(yh(0.32), 2.0)
    t.streaks(rows[1] + 4, 90, (104, 70, 40), 0.36, 1.5, 1.45)
    t.streaks(rows[2] + 4, 80, (104, 70, 40), 0.30, 1.5, 1.6)
    t.streaks(yh(1.05) + 62, 60, (24, 24, 20), 0.35, 1.8, 1.2)
    t.scratches(50, yh(1.1), 505, (4, 18), (-0.18, 0.2), angle=0.3)
    t.floor_grime((36, 30, 18), 0.55, 0.55)
    return t


def lead():
    """SCP-106 room: overlapping lead sheet, nailed laps, dull oxide and black seepage."""
    t = Tex('lead', WALL_W, WALL_H, (50, 56, 58))
    t.vary(0.07, 30, 1.2)
    t.a *= (1.0 + 0.045 * t.noise(3.0, 9.0))[..., None]
    ox = np.clip(t.fbm(14, 4) - 0.6, 0, 1.6)
    t.paint(ox.astype(np.float32), C(84, 92, 94), 0.26)
    laps = (0, yh(2.7), yh(1.8), yh(0.9), 512)
    for r, (a, b) in enumerate(zip(laps[:-1], laps[1:])):
        for x in ((40, 168) if r % 2 else (104, 232)):
            t.box(x - 7, a, x + 7, b, C(62, 70, 72), 0.55)
            t.tone(x + 7, a, x + 10, b, -0.35)
            t.tone(x - 7, a, x - 5.5, b, 0.25)
            y = a + 10
            while y < b - 6:
                t.bolt(x, y, 2.0, 2.4, 0.2)
                y += 22
        t.tone(0, a, 256, b, t.rng.uniform(-0.06, 0.06))
    for a in laps[:-1]:
        t.box(0, a - 2, 256, a + 8, C(66, 74, 76), 0.65)
        t.tone(0, a - 2, 256, a, 0.3)
        t.tone(0, a + 8, 256, a + 11, -0.45)
        t.shadow_below(a + 11, 10, 0.25)
        for x in range(8, 256, 24):
            t.bolt(x, a + 3, 2.2, 2.6, 0.25)
    t.streaks(yh(2.7) + 11, 130, (14, 14, 10), 0.6, 2.0, 1.4)
    t.streaks(yh(1.8) + 11, 100, (14, 14, 10), 0.5, 1.6, 1.6)
    t.streaks(14, 90, (92, 76, 52), 0.22, 1.5, 1.7)
    t.scratches(60, 0, 505, (3, 16), (-0.2, 0.3))
    t.floor_grime((14, 12, 8), 0.8, 0.7)
    return t


# ------------------------------------------------------------------ floors, ceiling
def floor():
    """2.25 m square: four by four 56 cm composite tiles, speckled and scuffed."""
    t = Tex('floor', 256, 256, (68, 74, 70))
    t.vary(0.035, 20, 1.3)
    fleck = t.noise(1.0)
    t.shade(np.clip(fleck - 1.5, 0, 1.4).astype(np.float32), 0.14)
    t.shade(np.clip(-fleck - 1.5, 0, 1.4).astype(np.float32), -0.13)
    for j in range(4):
        for i in range(4):
            x, y = i * 64, j * 64
            t.tone(x, y, x + 64, y + 64, (0.028 if (i + j) % 2 else -0.028) + t.rng.uniform(-0.022, 0.022))
            t.bevel(x + 1, y + 1, x + 63, y + 63, 1.5, 0.10, -0.12)
    for k in range(4):
        t.box(0, k * 64 - 1.3, 256, k * 64 + 1.3, C(32, 35, 32), 0.85)
        t.box(k * 64 - 1.3, 0, k * 64 + 1.3, 256, C(32, 35, 32), 0.85)
    dirt = np.clip(t.fbm(12, 3) - 0.7, 0, 1.5)
    t.paint(dirt.astype(np.float32), C(44, 42, 32), 0.22)
    t.scratches(46, 0, 256, (4, 20), (-0.14, 0.18))
    t.scratches(14, 0, 256, (8, 24), (-0.2, -0.1), thick=2.2)
    return t


def ceiling():
    """2.25 m square: suspended grid of 1.125 m perforated panels."""
    t = Tex('ceiling', 256, 256, (82, 89, 84))
    t.vary(0.03, 26, 1.6)
    for j in range(2):
        for i in range(2):
            x, y = i * 128, j * 128
            t.tone(x, y, x + 128, y + 128, t.rng.uniform(-0.035, 0.035))
            for v in range(9):
                for u in range(9):
                    t.shade(t.ellipse(x + 16 + u * 12, y + 16 + v * 12, 1.7), -0.22)
    # an old leak, faint so that the repeat does not shout
    n = t.fbm(5, 3)
    blot = np.clip(t.ellipse(182, 66, 30, 24, 14.0) * (0.8 + 0.35 * n), 0, 1).astype(np.float32)
    edge = np.clip(1.0 - np.abs(blot - 0.45) * 5.0, 0, 1).astype(np.float32)
    t.paint(blot, C(98, 82, 52), 0.16)
    t.paint(edge, C(88, 70, 42), 0.20)
    for k in (0, 128):
        t.shadow_below(k + 4, 7, 0.3)
        t.box(0, k - 4, 256, k + 4, C(112, 120, 116))
        t.tone(0, k - 4, 256, k - 2.5, 0.25)
        t.tone(0, k + 2.5, 256, k + 4, -0.3)
    for k in (0, 128):
        t.box(k - 4, 0, k + 4, 256, C(112, 120, 116))
        t.tone(k - 4, 0, k - 2.5, 256, 0.2)
        t.tone(k + 2.5, 0, k + 4, 256, -0.3)
        t.tone(k + 4, 0, k + 7, 256, -0.2)
    for k in (0, 128):
        for m in (0, 128):
            t.bolt(k, m, 2.2)
    return t


def grate():
    """Power wing floor: open steel grating over dark pipework."""
    t = Tex('grate', 256, 256, (26, 39, 40))
    t.vary(0.12, 16, 1.0)
    for (x, w, col) in ((40, 26, C(44, 46, 38)), (156, 14, C(52, 34, 24)), (196, 30, C(30, 44, 48))):
        t.box(x, 0, x + w, 256, col, 0.85)
        t.box(x + w * 0.2, 0, x + w * 0.4, 256, col * 1.6, 0.6)
        t.tone(x + w * 0.75, 0, x + w, 256, -0.45)
    bar = C(68, 87, 88)
    # shadows of the bars on what is underneath
    for k in range(8):
        t.tone(0, k * 32 + 4, 256, k * 32 + 10, -0.36)
        t.tone(k * 32 + 4, 0, k * 32 + 10, 256, -0.36)
    for k in range(8):
        v = k * 32
        t.box(v - 3, 0, v + 3, 256, bar * 0.86)
        t.tone(v - 3, 0, v - 1.5, 256, 0.3)
        t.tone(v + 1.5, 0, v + 3, 256, -0.3)
    for k in range(8):
        v = k * 32
        t.box(0, v - 3, 256, v + 3, bar)
        t.tone(0, v - 3, 256, v - 1.5, 0.25)
        t.tone(0, v + 1.5, 256, v + 3, -0.3)
    for k in (0, 128):   # frames of the removable sections
        t.box(k - 5, 0, k + 5, 256, bar * 1.04)
        t.tone(k - 5, 0, k - 3, 256, 0.3)
        t.tone(k + 3, 0, k + 5, 256, -0.4)
        t.box(0, k - 5, 256, k + 5, bar * 1.1)
        t.tone(0, k - 5, 256, k - 3, 0.3)
        t.tone(0, k + 3, 256, k + 5, -0.4)
        t.vgroove(k, 1.4)
    for k in range(4):
        for m in (0, 128):
            t.bolt(k * 64 + 32, m, 2.4)
    rust = np.clip(t.fbm(11, 3) - 0.8, 0, 1.4) * (t.a[..., 1] > 55)
    t.paint(rust.astype(np.float32), C(88, 66, 44), 0.35)
    t.scratches(30, 0, 256, (4, 14), (-0.2, 0.3))
    return t


def dark():
    """Lead-room floor and every dark housing: blued steel plate, one per repeat."""
    t = Tex('dark', 256, 256, (28, 43, 46))
    t.vary(0.075, 26, 1.2)
    t.add((t.noise(8, 0.6) * 0.8).astype(np.float32))
    t.box(0, -1.2, 256, 1.2, C(14, 22, 25), 0.75)
    t.box(-1.2, 0, 1.2, 256, C(14, 22, 25), 0.75)
    t.bevel(2, 2, 254, 254, 2.0, 0.18, -0.22)
    for x in (13, 243):
        for y in (13, 243):
            t.bolt(x, y, 3.2, body=0.3)
    t.scratches(46, 0, 256, (4, 20), (0.1, 0.4))
    return t


# ------------------------------------------------------------------ doors
def rubber_seals(t):
    for x0 in (0, t.w - 6):
        t.box(x0, 0, x0 + 6, t.h, C(24, 28, 28))
        t.tone(x0 + 2, 0, x0 + 3.5, t.h, 0.7)


def door():
    """One sliding leaf, 0.88 x 2.5 m.  Symmetric: both leaves and both faces share it."""
    t = Tex('door', 256, 512, (126, 138, 138))

    def y(h):
        return 512 * (1 - h / 2.5)
    t.vary(0.03, 40, 1.0)
    t.add((t.noise(0.6, 24) * 2.4).astype(np.float32))
    t.bevel(14, 8, 242, 506, 3.0, 0.2, -0.26)
    # recessed fields above and below the window
    for (h0, h1) in ((2.34, 2.00), (1.22, 0.46)):
        t.tone(48, y(h0), 208, y(h1), -0.07)
        t.bevel(48, y(h0), 208, y(h1), 4.0, -0.3, 0.26)
        t.bevel(58, y(h0) + 11, 198, y(h1) - 11, 2.0, 0.18, -0.2)
    # vision slot
    wx0, wy0, wx1, wy1 = 98, y(1.88), 158, y(1.44)
    t.box(wx0 - 10, wy0 - 10, wx1 + 10, wy1 + 10, C(78, 88, 90))
    t.bevel(wx0 - 10, wy0 - 10, wx1 + 10, wy1 + 10, 2.5, 0.35, -0.35)
    t.box(wx0 - 3, wy0 - 3, wx1 + 3, wy1 + 3, C(16, 20, 20))
    t.box(wx0, wy0, wx1, wy1, C(34, 52, 58))
    glass = t.rect(wx0, wy0, wx1, wy1)
    t.paint(glass * t.line(wx0 - 6, wy0 + 62, wx1, wy0 - 2, 13), C(120, 160, 168), 0.30)
    t.paint(glass * t.line(wx0, wy1 - 12, wx1 + 6, wy0 + 44, 5), C(120, 160, 168), 0.22)
    for k in range(1, 4):
        t.box(wx0 + k * 15 - 0.6, wy0, wx0 + k * 15 + 0.6, wy1, C(92, 110, 112), 0.55)
    for bx in (wx0 - 6, wx1 + 6):
        for by in (wy0 - 6, wy1 + 6):
            t.bolt(bx, by, 2.4, 2.0)
    # push band
    a, b = y(1.36), y(1.25)
    t.box(14, a, 242, b, C(154, 162, 160))
    t.tone(14, a, 242, a + 3, 0.3)
    t.tone(14, b - 3, 242, b, -0.35)
    t.shadow_below(b, 8, 0.3, 14, 242)
    # kick plate
    k0 = y(0.34)
    t.box(14, k0, 242, 506, C(92, 100, 100))
    t.shade(t.rect(14, k0, 242, 506) * t.noise(12, 0.6), 0.07)
    t.tone(14, k0, 242, k0 + 3, 0.35)
    t.shadow_below(k0 - 1, 1, 0.3, 14, 242)
    for bx in (30, 78, 128, 178, 226):
        t.bolt(bx, k0 + 12, 3.0, 2.4)
        t.bolt(bx, 494, 3.0, 2.4)
    for by in (24, y(1.9), y(1.45), y(0.85), y(0.48)):
        t.bolt(30, by, 3.2, 2.4)
        t.bolt(226, by, 3.2, 2.4)
    t.scratches(70, y(1.2), 505, (5, 24), (-0.2, 0.2), angle=0.25)
    t.streaks(b + 2, 90, (70, 72, 60), 0.2, 1.8, 1.4)
    t.floor_grime((44, 42, 32), 0.75, 0.45)
    rubber_seals(t)
    return t


def heavydoor():
    """One leaf of a blast door, 1.33 x 3.1 m, symmetric."""
    t = Tex('heavydoor', 256, 512, (74, 84, 83))

    def y(h):
        return 512 * (1 - h / 3.1)
    t.vary(0.05, 30, 1.6)
    t.add((t.noise(0.7, 14) * 1.3).astype(np.float32))
    t.bevel(12, 6, 244, 508, 5.0, 0.3, -0.36)
    t.bevel(46, 24, 210, 490, 4.0, -0.34, 0.26)
    fields = ((2.90, 2.46), (2.22, 1.68), (1.44, 0.86), (0.66, 0.40))
    for (h0, h1) in fields:
        t.bevel(58, y(h0), 198, y(h1), 3.0, 0.2, -0.26)
        t.tone(58, y(h0), 198, y(h1), t.rng.uniform(-0.06, 0.02))
    # porthole
    cy = y(1.95)
    t.shade(t.ellipse(129.5, cy + 3, 31, 27, 2.0), -0.38)
    t.paint(t.ellipse(128, cy, 30, 26), C(96, 108, 108))
    t.paint(t.ellipse(128, cy, 20, 17), C(14, 18, 18))
    t.paint(t.ellipse(128, cy, 17, 14.5), C(34, 54, 58))
    t.paint(t.ellipse(122, cy - 5, 7, 4, 2.0), C(130, 170, 176), 0.5)
    for k in range(8):
        a = k * np.pi / 4 + np.pi / 8
        t.bolt(128 + 25 * np.cos(a), cy + 21.5 * np.sin(a), 2.6, 2.3, 0.3)
    # lifting chevrons pressed into the middle field
    for k in range(2):
        yy = y(1.34) + k * 26
        for (xa, ya, xb, yb) in ((92, yy, 128, yy + 24), (128, yy + 24, 164, yy)):
            t.paint(t.line(xa, ya, xb, yb, 9), C(150, 120, 50), 0.8)
    # ribs
    for h in (2.35, 1.56, 0.76):
        a, b = y(h) - 13, y(h) + 13
        t.box(36, a, 220, b, C(90, 102, 102))
        t.tone(36, a, 220, a + 4, 0.34)
        t.tone(36, a + 4, 220, a + 7, 0.12)
        t.tone(36, b - 5, 220, b, -0.42)
        t.shadow_below(b, 11, 0.36, 36, 220)
        for bx in (50, 90, 128, 166, 206):
            t.bolt(bx, (a + b) / 2, 4.6, 4.0, 0.25)
    for x in (28, 228):
        for k in range(14):
            t.bolt(x, 22 + k * 36, 3.2, 2.8, 0.2)
    # warning chevrons along the foot
    a, b = y(0.32), y(0.07)
    xx, yy = np.meshgrid(t.x, t.y)
    u = (np.abs(xx - 128.0) * 0.8 + yy) % 36.0
    chev = np.clip((9.0 - np.abs(u - 18.0)) + 0.5, 0, 1).astype(np.float32)
    band = t.rect(14, a, 242, b)
    t.paint(band, C(30, 30, 26), 0.95)
    t.paint(band * chev, C(166, 132, 46), 0.9)
    t.chips(band, 5, 0.95, C(80, 88, 86))
    t.tone(14, a, 242, a + 2, 0.4)
    t.scratches(80, y(1.6), 505, (5, 26), (-0.2, 0.35), angle=0.3)
    t.streaks(y(2.35) + 15, 90, (110, 72, 40), 0.28, 1.5, 1.6)
    t.streaks(y(0.76) + 15, 50, (20, 18, 14), 0.35, 1.8, 1.3)
    t.floor_grime((34, 30, 20), 0.7, 0.5)
    rubber_seals(t)
    return t


# ------------------------------------------------------------------ props and details
def steel():
    """Brushed steel: door frames, table legs, pipes, counters."""
    t = Tex('steel', 256, 256, (94, 116, 118))
    t.vary(0.035, 40, 0.8)
    t.add((t.noise(16, 0.6) * 4.2 + t.noise(5, 1.6) * 2.0).astype(np.float32))
    t.shade((np.cos(t.y / 256.0 * 4 * np.pi)[:, None] * np.ones((1, 256))).astype(np.float32), 0.055)
    t.scratches(34, 0, 256, (6, 30), (-0.18, 0.28), angle=0.0)
    t.scratches(14, 0, 256, (4, 16), (-0.14, 0.2))
    t.hgroove(0.5, 2.0, depth=-0.24, lip=0.16)
    t.vgroove(0.5, 2.0, depth=-0.24, lip=0.16)
    for x in (12, 244):
        for y in (12, 244):
            t.bolt(x, y, 3.0)
    return t


def hazard():
    """45 degree warning stripes, chipped."""
    t = Tex('hazard', 256, 256, (212, 158, 56))
    t.vary(0.04, 24, 1.6)
    xx, yy = np.meshgrid(t.x, t.y)
    u = (xx + yy) % 128.0
    dk = np.clip((32.0 - np.abs(u - 64.0)) * 0.7 + 0.5, 0, 1).astype(np.float32)
    t.paint(dk, C(62, 44, 14), 0.90)
    edge = np.clip(1.0 - np.abs(np.abs(u - 64.0) - 34.0) / 2.0, 0, 1).astype(np.float32)
    t.shade(edge, -0.18)
    t.chips(np.ones((256, 256), np.float32), 6, 1.55, C(118, 118, 106))
    dirt = np.clip(t.fbm(14, 3) - 0.5, 0, 1.5)
    t.paint(dirt.astype(np.float32), C(70, 52, 28), 0.24)
    t.scratches(46, 0, 256, (4, 20), (-0.25, 0.25))
    return t


def desk():
    """Desk laminate."""
    t = Tex('desk', 256, 256, (116, 101, 76))
    warp = t.noise(30, 8) * 3.0
    xx, yy = np.meshgrid(t.x, t.y)
    g = np.sin((yy + warp) / 256.0 * 2 * np.pi * 23) * 0.5 + np.sin((yy + warp * 1.7) / 256.0 * 2 * np.pi * 9) * 0.5
    t.shade(g.astype(np.float32), 0.055)
    t.add((t.noise(10, 0.5) * 3.5).astype(np.float32))
    t.vary(0.03, 30, 0.8)
    t.scratches(30, 0, 256, (4, 18), (-0.12, 0.2))
    t.paint(t.ring(70, 180, 17, 2.0), C(70, 56, 36), 0.22)
    return t


def tan():
    """Wooden crate side (one per face): frame, planks, brace, stencil."""
    t = Tex('tan', 256, 256, (140, 122, 84))
    xx, yy = np.meshgrid(t.x, t.y)
    vgrain = (t.noise(0.7, 22) * 0.6 + t.noise(2.0, 40) * 0.6).astype(np.float32)
    hgrain = (t.noise(22, 0.7) * 0.6 + t.noise(40, 2.0) * 0.6).astype(np.float32)
    t.shade(vgrain, 0.065)
    for i in range(5):
        x = 26 + i * 40.8
        t.tone(x, 0, x + 40.8, 256, t.rng.uniform(-0.09, 0.06))
        t.vgroove(x, 3.0, depth=-0.5, lip=0.16)
    # diagonal brace
    br = t.rect(26, 26, 230, 230) * np.clip(19.0 - np.abs(yy - xx) / 1.414 + 0.5, 0, 1).astype(np.float32)
    sh = t.rect(26, 26, 230, 230) * np.clip(25.0 - np.abs(yy - xx - 10) / 1.414 + 0.5, 0, 1).astype(np.float32)
    t.shade(sh, -0.25)
    t.paint(br, C(150, 130, 90))
    t.shade(br * np.clip(t.noise(1.0) * 0.3 + np.sin((xx - yy) * 0.55 + t.noise(9) * 2.0), -1, 1).astype(np.float32), 0.06)
    edge = np.clip(1.6 - np.abs((yy - xx) / 1.414 + 17.5), 0, 1) * t.rect(26, 26, 230, 230)
    t.shade(edge.astype(np.float32), 0.25)
    # frame
    for (x0, y0, x1, y1, gr) in ((0, 0, 256, 28, hgrain), (0, 228, 256, 256, hgrain), (0, 28, 28, 228, vgrain), (228, 28, 256, 228, vgrain)):
        m = t.rect(x0, y0, x1, y1)
        t.paint(m, C(128, 110, 74))
        t.shade(m * gr, 0.08)
        t.bevel(x0, y0, x1, y1, 2.5, 0.26, -0.36)
    for x in (14, 242):
        for y in (14, 242):
            t.bolt(x - 5, y, 2.8, body=-0.4)
            t.bolt(x + 5, y, 2.8, body=-0.4)
    for x in (108, 190):
        t.bolt(x, 14, 2.6, body=-0.4)
        t.bolt(x - 40, 242, 2.6, body=-0.4)
    t.paint(text_mask(t, 'SITE-09', 156, 62, 3), C(40, 30, 16), 0.72)
    t.paint(text_mask(t, 'D-4', 92, 180, 3), C(40, 30, 16), 0.6)
    t.chips(np.ones((256, 256), np.float32), 8, 1.9, C(96, 80, 52), 0.55)
    t.scratches(40, 0, 256, (4, 22), (-0.22, 0.22))
    return t


def sheet():
    """Bedding cloth with soft creases."""
    t = Tex('sheet', 256, 256, (218, 218, 208))
    h = t.noise(22, 9) * 0.7 + t.noise(9, 18) * 0.45
    slope = (h - np.roll(np.roll(h, 4, 0), 3, 1))
    t.shade(np.clip(slope, -2, 2).astype(np.float32), 0.075)
    t.add((t.noise(0.6) * 1.8).astype(np.float32))
    for k in (64, 192):
        t.hgroove(k, 1.4, depth=-0.07, lip=0.05)
    t.paint(np.clip(t.fbm(16, 3) - 0.9, 0, 1).astype(np.float32), C(170, 160, 130), 0.22)
    return t


def olive():
    """Painted machine casing."""
    t = Tex('olive', 256, 256, (88, 100, 62))
    t.vary(0.04, 18, 1.8)
    for k in (0, 128):
        t.vgroove(k, 2.4, depth=-0.45, lip=0.25)
        t.hgroove(k, 2.4, depth=-0.45, lip=0.25)
        for m in (14, 114, 142, 242):
            t.bolt(k + 12, m, 3.0, body=0.2)
            t.bolt(k + 116, m, 3.0, body=0.2)
    for k in range(6):
        y = 158 + k * 12
        t.box(34, y, 96, y + 6, C(24, 28, 16))
        t.tone(34, y + 6, 96, y + 8, 0.35)
    t.box(166, 40, 222, 66, C(150, 146, 120))
    t.bevel(166, 40, 222, 66, 2.0, 0.3, -0.35)
    for k in range(3):
        t.box(172, 46 + k * 6, 214 - k * 9, 48.5 + k * 6, C(44, 44, 34), 0.85)
    t.streaks(130, 80, (96, 66, 32), 0.3, 1.6, 1.6)
    t.chips(np.ones((256, 256), np.float32), 6, 1.9, C(128, 122, 100), 0.7)
    t.scratches(34, 0, 256, (4, 18), (-0.2, 0.3))
    return t


def rubber():
    """Conveyor belt / ribbed bar."""
    t = Tex('rubber', 256, 256, (38, 44, 38))
    t.vary(0.07, 18, 1.5)
    for k in range(8):
        x = k * 32
        t.tone(x + 4, 0, x + 10, 256, 0.34)
        t.tone(x + 10, 0, x + 16, 256, 0.12)
        t.tone(x + 16, 0, x + 21, 256, -0.42)
    t.scratches(50, 0, 256, (4, 24), (0.1, 0.45), angle=0.0)
    t.paint(np.clip(t.fbm(10, 3) - 0.7, 0, 1).astype(np.float32), C(70, 66, 50), 0.3)
    return t


def toxic():
    """SCP-008 tank: lit green fluid behind glass."""
    t = Tex('toxic', 256, 256, (186, 255, 104))
    swirl = t.fbm(20, 3)
    t.shade(swirl.astype(np.float32), 0.085)
    t.paint(np.clip(t.noise(9, 26) - 0.6, 0, 1.4).astype(np.float32), C(120, 190, 50), 0.4)
    for _ in range(46):
        x, y, r = t.rng.uniform(0, 256), t.rng.uniform(0, 256), t.rng.uniform(1.6, 5.5)
        t.paint(t.ring(x, y, r, 1.4), C(236, 255, 190), 0.75)
        t.paint(t.ellipse(x - r * 0.3, y - r * 0.3, r * 0.3), C(250, 255, 230), 0.9)
    for (x, w, a) in ((34, 16, 0.42), (58, 5, 0.3), (208, 8, 0.25)):
        t.box(x, 0, x + w, 256, C(246, 255, 224), a)
    for x in (0, 128):
        t.tone(x - 10, 0, x + 10, 256, -0.14)
        t.tone(x - 4, 0, x + 4, 256, -0.14)
    t.box(0, 124, 256, 132, C(84, 120, 70), 0.75)
    t.tone(0, 124, 256, 126, 0.3)
    return t


def gun():
    """Armory rack of rifles.  The gun slab only shows the lower 70 percent."""
    t = Tex('gun', 256, 256, (30, 34, 35))
    t.vary(0.06, 22, 1.2)
    for x in range(0, 256, 16):
        for y in range(8, 256, 16):
            t.shade(t.ellipse(x + 8, y, 2.2), -0.45)
    for y in (100, 214):
        t.box(0, y, 256, y + 9, C(66, 72, 72))
        t.tone(0, y, 256, y + 2, 0.4)
        t.shadow_below(y + 9, 6, 0.4)
    body, hi, wood = C(14, 16, 17), C(96, 104, 106), C(48, 38, 28)
    for k in range(4):
        cx = 32 + k * 64
        t.box(cx - 3, 82, cx + 3, 122, body)          # barrel
        t.box(cx - 5, 80, cx + 5, 88, body)
        t.box(cx - 9, 118, cx + 9, 150, wood)         # handguard
        t.box(cx - 10, 150, cx + 10, 196, body)       # receiver
        t.box(cx + 10, 166, cx + 22, 180, body)       # magazine
        t.paint(t.line(cx + 19, 172, cx + 24, 194, 10), body)
        t.paint(t.line(cx - 4, 198, cx - 10, 244, 17), wood)   # stock
        t.box(cx - 19, 238, cx - 1, 248, body)
        t.box(cx - 3, 82, cx - 1.5, 118, hi, 0.8)
        t.box(cx - 9, 118, cx - 7, 196, hi, 0.6)
        t.paint(t.line(cx - 10, 200, cx - 16, 240, 1.6), hi, 0.5)
        t.box(cx - 2, 154, cx + 6, 158, hi, 0.7)
    t.scratches(20, 80, 250, (3, 10), (0.15, 0.4))
    return t


def paper_lines(t, x0, y0, x1, n, pitch, color, alpha):
    for j in range(n):
        x = x0 + (14 if t.rng.rand() < 0.2 else 0)
        end = x1 - t.rng.uniform(0, 60) if t.rng.rand() < 0.35 else x1
        while x < end - 10:
            w = min(t.rng.uniform(9, 30), end - x)
            t.box(x, y0 + j * pitch, x + w, y0 + j * pitch + 4.5, color, alpha)
            x += w + 6


def document():
    """A typed site memo with a stamp and redactions."""
    t = Tex('document', 256, 256, (188, 177, 142))
    t.vary(0.02, 30, 1.2)
    ink = C(52, 48, 40)
    t.bevel(1, 1, 255, 255, 3.0, 0.12, -0.2)
    t.paint(t.ring(42, 40, 17, 3.0), ink, 0.8)
    for a in (-np.pi / 2, np.pi / 6, 5 * np.pi / 6):
        t.paint(t.line(42 + 6 * np.cos(a), 40 + 6 * np.sin(a), 42 + 22 * np.cos(a), 40 + 22 * np.sin(a), 4.0), ink, 0.8)
    t.paint(text_mask(t, 'SITE-09', 154, 24, 4), ink, 0.85)
    t.box(70, 60, 236, 63, ink, 0.6)
    paper_lines(t, 22, 80, 234, 10, 15, ink, 0.66)
    t.box(70, 110, 170, 119, C(20, 18, 16), 0.95)
    t.box(128, 170, 214, 179, C(20, 18, 16), 0.95)
    stamp = text_mask(t, 'CLASSIFIED', 150, 224, 3)
    box = np.clip(t.rect(54, 214, 246, 254) - t.rect(58, 218, 242, 250), 0, 1)
    wear = np.clip(1.0 - 0.35 * np.clip(t.fbm(4, 2), 0, 2), 0, 1).astype(np.float32)
    t.paint(np.maximum(stamp, box) * wear, C(158, 44, 34), 0.85)
    return t


def score012():
    """SCP-012: an unfinished score written in red."""
    t = Tex('score012', 256, 256, (214, 192, 170))
    t.vary(0.04, 26, 1.6)
    t.bevel(1, 1, 255, 255, 3.0, 0.1, -0.22)
    red = C(128, 22, 14)
    for s in range(4):
        y = 34 + s * 58
        for k in range(5):
            t.box(16, y + k * 8, 240, y + k * 8 + 1.6, red, 0.7)
        t.paint(t.line(16, y, 16, y + 33, 2.4), red)
        t.paint(t.ring(28, y + 20, 6, 2.6), red)
        t.paint(t.line(30, y - 5, 28, y + 38, 2.4), red)
        x = 52
        while x < 232 - s * 14:
            ny = y + t.rng.randint(0, 9) * 4
            t.paint(t.ellipse(x, ny, 5.6, 4.2), red)
            t.paint(t.line(x + 5, ny, x + 5, ny - 24, 1.8), red)
            if t.rng.rand() < 0.4:
                t.paint(t.line(x + 5, ny - 24, x + 13, ny - 16, 2.2), red)
            if t.rng.rand() < 0.22:
                t.paint(t.line(x, ny, x + t.rng.uniform(-2, 2), ny + t.rng.uniform(16, 46), 2.0), red, 0.75)
            x += t.rng.uniform(18, 30)
    for _ in range(12):
        x, y, r = t.rng.uniform(20, 236), t.rng.uniform(140, 246), t.rng.uniform(1.5, 6)
        t.paint(t.ellipse(x, y, r, r * 1.1), red, 0.85)
    return t


def mask035():
    """SCP-035: a porcelain comedy mask."""
    t = Tex('mask035', 256, 256, (250, 228, 182))
    t.vary(0.018, 34, 0.8)
    t.shade(1.0 - t.ellipse(128, 118, 150, 165, 60.0), -0.2)
    t.shade(t.ellipse(104, 70, 46, 30, 26.0), 0.08)
    ink = C(30, 18, 12)
    for side in (-1, 1):
        ex = 128 + side * 46
        t.shade(t.ellipse(ex, 100, 38, 28, 12.0), -0.16)
        t.paint(t.ellipse(ex, 102, 26, 15), ink)
        t.paint(t.ellipse(ex, 113, 30, 12), C(246, 224, 178))     # laughing lower lid
        t.paint(t.line(ex - side * 24, 78, ex + side * 4, 66, 7), C(120, 92, 60), 0.85)
        t.paint(t.line(ex + side * 4, 66, ex + side * 30, 76, 6), C(120, 92, 60), 0.85)
        t.paint(t.line(ex + side * 6, 108, ex + side * 10, 186 - side * 14, 5), ink, 0.62)
    t.shade(t.ellipse(136, 138, 9, 24, 6.0), -0.14)
    t.shade(t.ellipse(122, 132, 6, 22, 5.0), 0.09)
    mouth = np.clip(t.ellipse(128, 164, 64, 48) - t.ellipse(128, 142, 76, 46), 0, 1)
    t.shade(t.ellipse(128, 176, 66, 34, 14.0), -0.12)
    t.paint(mouth, ink)
    for side in (-1, 1):
        t.paint(t.line(128 + side * 60, 170, 128 + side * 76, 158, 5), C(120, 92, 60), 0.8)
    t.crack(176, 24, 17, -0.45, 2.0)
    t.crack(62, 196, 7, -0.35, 4.3)
    return t


def face079():
    """SCP-079's avatar on an old CRT."""
    t = Tex('face079', 256, 256, (22, 5, 2))
    t.shade(t.ellipse(128, 128, 150, 140, 70.0), 0.55)
    face = np.zeros((256, 256), np.float32)

    def stroke(m):
        np.maximum(face, m, out=face)
    stroke(np.clip(t.rect(20, 28, 236, 228) - t.rect(25, 33, 231, 223), 0, 1))
    for ex in (84, 172):
        stroke(np.clip(t.ellipse(ex, 92, 16, 21) - t.ellipse(ex, 92, 10, 15), 0, 1))
    for (a, b, c, d) in ((68, 158, 90, 182), (90, 182, 166, 182), (166, 182, 188, 158)):
        stroke(t.line(a, b, c, d, 7))
    glow = np.zeros_like(face)
    for dx, dy in ((5, 0), (-5, 0), (0, 5), (0, -5), (3, 3), (-3, -3), (3, -3), (-3, 3)):
        glow += np.roll(np.roll(face, dx, 1), dy, 0) / 8.0
    t.paint(glow, C(190, 40, 14), 0.45)
    t.paint(face, C(255, 92, 48))
    scan = (0.5 + 0.5 * np.cos(t.y * 2 * np.pi / 8.0))[:, None] * np.ones((1, 256))
    t.shade(scan.astype(np.float32), -0.2)
    t.add((t.noise(0.7) * 2.0).astype(np.float32))
    return t


def monitor():
    """Green CCTV screen."""
    t = Tex('monitor', 256, 128, (20, 58, 43))
    t.vary(0.05, 18, 1.0)
    lit = C(150, 236, 170)
    fr = np.clip(t.rect(4, 4, 252, 124) - t.rect(7, 7, 249, 121), 0, 1)
    m = np.maximum(fr, text_mask(t, 'ANNEX 19-B', 128, 14, 4))
    m = np.maximum(m, text_mask(t, 'CCTV', 128, 52, 4))
    m = np.maximum(m, text_mask(t, 'LOCKDOWN', 128, 90, 4))
    for k in range(5):
        m = np.maximum(m, t.rect(16, 52 + k * 6, 16 + t.rng.uniform(14, 42), 55 + k * 6) * 0.55)
        m = np.maximum(m, t.rect(240 - t.rng.uniform(14, 42), 52 + k * 6, 240, 55 + k * 6) * 0.55)
    glow = (np.roll(m, 2, 0) + np.roll(m, -2, 0) + np.roll(m, 2, 1) + np.roll(m, -2, 1)) / 4.0
    t.paint(glow, C(70, 170, 100), 0.5)
    t.paint(m, lit)
    scan = (0.5 + 0.5 * np.cos(t.y * 2 * np.pi / 4.0))[:, None] * np.ones((1, 256))
    t.shade(scan.astype(np.float32), -0.16)
    t.shade(1.0 - t.ellipse(128, 64, 170, 100, 50.0), -0.3)
    return t


def light():
    """Ceiling luminaire, drawn at full brightness."""
    t = Tex('light', 256, 128, (232, 236, 232))
    for cy in (40, 88):
        g = np.exp(-((t.y - cy) / 15.0) ** 2)[:, None] * np.ones((1, 256))
        t.paint(g.astype(np.float32), C(255, 255, 252))
    t.shade(1.0 - t.ellipse(128, 64, 175, 105, 55.0), -0.14)
    for x in range(32, 256, 32):
        t.box(x - 1, 8, x + 1, 120, C(188, 194, 192), 0.6)
    t.box(8, 63, 248, 65, C(196, 202, 198), 0.6)
    frame = 1.0 - t.rect(9, 9, 247, 119)
    t.paint(frame, C(150, 156, 152))
    t.bevel(0, 0, 256, 128, 3.0, 0.25, -0.3)
    t.bevel(8, 8, 248, 120, 2.0, -0.35, 0.2)
    for x in (5, 251):
        for y in (5, 123):
            t.bolt(x, y, 2.0)
    return t


def patch():
    """Keycard (tinted per clearance level by the game)."""
    t = Tex('patch', 256, 128, (255, 232, 172))
    t.vary(0.012, 20, 0.6)
    t.bevel(2, 2, 254, 126, 5.0, 0.08, -0.3)
    t.box(2, 18, 254, 40, C(48, 40, 26), 0.92)
    t.box(22, 56, 62, 88, C(198, 156, 72))
    t.bevel(22, 56, 62, 88, 2.0, 0.3, -0.35)
    for k in (64, 72, 80):
        t.box(22, k, 62, k + 1.4, C(110, 82, 34))
    t.box(41, 56, 43, 88, C(110, 82, 34))
    t.paint(text_mask(t, 'SITE-09', 150, 52, 3), C(70, 52, 24), 0.9)
    t.paint(text_mask(t, 'ACCESS', 135, 82, 2), C(70, 52, 24), 0.7)
    x = 74.0
    while x < 232:
        w = t.rng.uniform(1.5, 5)
        t.box(x, 102, x + w, 118, C(56, 44, 26), 0.85)
        x += w + t.rng.uniform(1.5, 4)
    return t


def scp914():
    """SCP-914's casing: brass and iron plate around a gear window."""
    t = Tex('scp914', 512, 512, (150, 134, 112))
    t.vary(0.07, 40, 2.0)
    t.add((t.noise(1.0, 30) * 2.5).astype(np.float32))
    iron, brass = C(92, 90, 88), C(186, 148, 82)
    # plates
    for (x0, y0, x1, y1) in ((0, 0, 512, 64), (0, 64, 96, 416), (96, 64, 416, 384), (416, 64, 512, 416), (96, 384, 416, 416), (0, 416, 512, 512)):
        t.tone(x0, y0, x1, y1, t.rng.uniform(-0.1, 0.06))
        t.bevel(x0 + 2, y0 + 2, x1 - 2, y1 - 2, 4.0, 0.3, -0.38)
        for x in np.arange(x0 + 16, x1 - 10, 40):
            t.bolt(x, y0 + 14, 5.0, body=0.2)
            t.bolt(x, y1 - 14, 5.0, body=0.2)
    # gear window
    cx, cy = 256, 222
    t.shade(t.ellipse(cx + 6, cy + 10, 140, 140, 8.0), -0.4)
    t.paint(t.ellipse(cx, cy, 136), brass)
    t.shade(t.ring(cx, cy, 132, 6), 0.3)
    t.shade(t.ring(cx, cy, 116, 6), -0.45)
    t.paint(t.ellipse(cx, cy, 112), C(30, 26, 22))
    window = t.ellipse(cx, cy, 110)
    xx, yy = np.meshgrid(t.x, t.y)

    def gear(gx, gy, r, teeth, col, phase):
        d = np.sqrt((xx - gx) ** 2 + (yy - gy) ** 2)
        a = np.arctan2(yy - gy, xx - gx)
        rr = r + np.clip(np.sin(a * teeth + phase) * 3.0, -1, 1) * r * 0.09
        body = np.clip(rr - d + 0.5, 0, 1).astype(np.float32)
        t.shade(np.clip(rr + 4 - np.sqrt((xx - gx - 6) ** 2 + (yy - gy - 9) ** 2), 0, 1).astype(np.float32) * window, -0.45)
        t.paint(body * window, col)
        t.shade(t.ring(gx, gy, r * 0.76, 4) * window, -0.35)
        t.shade(t.ring(gx, gy, r * 0.76 - 4, 2) * window, 0.3)
        for k in range(5):
            b = k * 2 * np.pi / 5 + phase
            t.paint(t.ellipse(gx + r * 0.46 * np.cos(b), gy + r * 0.46 * np.sin(b), r * 0.17) * window, C(34, 29, 24))
        t.paint(t.ellipse(gx, gy, r * 0.2) * window, col * 0.55)
        t.bolt(gx, gy, r * 0.09, body=0.3)
    gear(cx - 36, cy - 22, 62, 16, C(176, 138, 76), 0.3)
    gear(cx + 54, cy + 14, 46, 12, C(128, 122, 114), 1.9)
    gear(cx - 14, cy + 66, 36, 10, C(150, 104, 62), 0.8)
    gear(cx + 36, cy - 66, 28, 9, C(196, 164, 98), 2.6)
    t.paint(t.line(cx - 100, cy - 20, cx - 20, cy - 96, 16) * window, C(220, 232, 228), 0.14)
    for k in range(12):
        a = k * np.pi / 6 + 0.26
        t.bolt(cx + 124 * np.cos(a), cy + 124 * np.sin(a), 6.0, body=0.25)
    # side pipes
    for x in (30, 452):
        for dx, w in ((0, 16), (22, 10)):
            px = x + dx
            t.shade(t.rect(px + 5, 80, px + w + 9, 404), -0.3)
            t.box(px, 80, px + w, 404, brass * (0.9 if dx else 1.0))
            t.tone(px + 2, 80, px + 5, 404, 0.4)
            t.tone(px + w - 4, 80, px + w, 404, -0.42)
            for y in (96, 240, 386):
                t.box(px - 3, y, px + w + 3, y + 10, iron)
                t.bevel(px - 3, y, px + w + 3, y + 10, 2.0, 0.35, -0.35)
    # gauges
    for gx, ang in ((150, -2.3), (362, -0.7)):
        t.shade(t.ellipse(gx + 3, 374, 30, 30, 3.0), -0.35)
        t.paint(t.ellipse(gx, 370, 28), brass)
        t.paint(t.ellipse(gx, 370, 22), C(222, 212, 184))
        for k in range(7):
            a = np.pi * (0.8 + k * 0.233)
            t.paint(t.line(gx + 15 * np.cos(a), 370 + 15 * np.sin(a), gx + 20 * np.cos(a), 370 + 20 * np.sin(a), 2.0), C(50, 40, 30))
        t.paint(t.line(gx, 370, gx + 18 * np.cos(ang), 370 + 18 * np.sin(ang), 3.0), C(150, 34, 24))
        t.bolt(gx, 370, 3.5)
    # name plate
    t.box(192, 14, 320, 56, brass)
    t.bevel(192, 14, 320, 56, 3.0, 0.3, -0.4)
    t.paint(text_mask(t, '914', 256, 21, 4), C(40, 30, 16), 0.95)
    # vents in the plinth
    for i in range(14):
        x = 74 + i * 27
        t.box(x, 444, x + 13, 488, C(30, 27, 24))
        t.tone(x + 13, 444, x + 16, 488, 0.35)
    t.streaks(64, 120, (84, 56, 34), 0.34, 3.0, 1.35)
    t.streaks(416, 70, (50, 36, 22), 0.4, 3.0, 1.2)
    t.scratches(90, 0, 512, (6, 30), (-0.2, 0.3))
    n = np.clip(t.fbm(30, 4) - 0.6, 0, 1.5)
    t.paint(n.astype(np.float32), C(78, 92, 72), 0.16)
    return t


# ------------------------------------------------------------------ signs
def sign_plate(name, bg):
    """Blank door plate.  The game writes over nearly the whole width between about
    13 and 84 percent of the height, so only the rim is decorated."""
    t = Tex(name, 256, 128, bg)
    t.vary(0.035, 20, 0.9)
    t.add((t.noise(12, 0.5) * 0.9).astype(np.float32))
    accent = np.clip(C(*bg) * 2.2 + 22, 0, 255)
    t.box(0, 4, 256, 9, accent, 0.75)
    t.bevel(0, 0, 256, 128, 3.0, 0.55, -0.5)
    cream = C(214, 196, 150)
    for x0, x1 in ((4, 12), (244, 252)):
        xa = x0 if x0 < 128 else x1 - 2.6
        t.box(xa, 16, xa + 2.6, 112, cream, 0.8)
        t.box(x0, 16, x1, 18.6, cream, 0.8)
        t.box(x0, 109.4, x1, 112, cream, 0.8)
    for x in (10, 246):
        for y in (13 - 4, 119):
            t.bolt(x, y, 3.0, body=0.5)
    t.scratches(12, 0, 128, (4, 14), (-0.2, 0.35))
    return t


def sign5():
    """The gate exit sign (not overwritten by the game).  Exit doors are heavy, and
    their frame hides the bottom quarter of the plate, so the words sit high."""
    t = Tex('sign5', 256, 128, (28, 58, 47))
    t.vary(0.035, 20, 0.9)
    t.bevel(0, 0, 256, 128, 3.0, 0.5, -0.5)
    ink = C(206, 228, 204)
    t.paint(np.clip(t.rect(7, 6, 249, 93) - t.rect(10, 9, 246, 90), 0, 1), ink, 0.9)
    m = np.maximum(text_mask(t, 'GATE', 96, 17, 4.5), text_mask(t, 'EXIT', 96, 55, 4.5))
    for (a, b, c, d) in ((182, 49, 224, 49), (206, 29, 228, 49), (206, 69, 228, 49)):
        m = np.maximum(m, t.line(a, b, c, d, 10))
    t.paint(m, ink)
    return t


TEXTURES = {
    'wall': wall, 'wallwarm': wallwarm, 'wallpale': wallpale, 'wallblue': wallblue,
    'stone': stone, 'panel': panel, 'lead': lead,
    'floor': floor, 'ceiling': ceiling, 'grate': grate, 'dark': dark,
    'door': door, 'heavydoor': heavydoor,
    'steel': steel, 'hazard': hazard, 'desk': desk, 'tan': tan, 'sheet': sheet,
    'olive': olive, 'rubber': rubber, 'toxic': toxic, 'gun': gun,
    'document': document, 'score012': score012, 'mask035': mask035, 'face079': face079,
    'monitor': monitor, 'light': light, 'patch': patch, 'scp914': scp914,
    'sign5': sign5,
    'signb0': lambda: sign_plate('signb0', (41, 56, 49)),
    'signb1': lambda: sign_plate('signb1', (57, 40, 41)),
    'signb2': lambda: sign_plate('signb2', (74, 52, 23)),
    'signb3': lambda: sign_plate('signb3', (57, 40, 41)),
    'signb4': lambda: sign_plate('signb4', (67, 48, 32)),
}

# these are designed pictures whose colours should not be pushed to the original average
# brightness relative to the original's average, where the game draws it unlit
GAIN = {'scp914': 0.84, 'stone': 0.92}

KEEP_COLOURS = {'light', 'sign5', 'signb0', 'signb1', 'signb2', 'signb3', 'signb4', 'gun'}


def finish(t):
    """match the average colour of the 64x64 original, then quantise"""
    a = np.clip(t.a, 0, 255)
    src = os.path.join(TEXDIR, 'bc_%s.tga' % t.name)
    if t.name not in KEEP_COLOURS and os.path.exists(src):
        want = np.asarray(Image.open(src).convert('RGB'), np.float32).reshape(-1, 3).mean(0) * GAIN.get(t.name, 1.0)
        for _ in range(3):
            have = a.reshape(-1, 3).mean(0)
            a = np.clip(a * (want / np.maximum(have, 1.0)), 0, 255)
    return Image.fromarray(np.floor(a + 0.5).astype(np.uint8), 'RGB')


def contact_sheet(images, path):
    """each texture as it repeats in game: walls 3x1, everything else 3x3"""
    from PIL import ImageDraw
    cells = []
    for name, im in images:
        nx, ny = (3, 1) if im.size == (WALL_W, WALL_H) and 'door' not in name else (3, 3)
        if name.startswith('sign') or name in ('monitor', 'face079', 'mask035', 'scp914', 'document', 'score012', 'patch'):
            nx, ny = 1, 1
        tile = Image.new('RGB', (im.width * nx, im.height * ny))
        for j in range(ny):
            for i in range(nx):
                tile.paste(im, (i * im.width, j * im.height))
        s = min(384.0 / tile.width, 384.0 / tile.height, 1.5)
        cells.append((name, tile.resize((int(tile.width * s), int(tile.height * s)), Image.LANCZOS)))
    cols = 4
    rows = (len(cells) + cols - 1) // cols
    out = Image.new('RGB', (cols * 392, rows * 400), (60, 0, 60))
    d = ImageDraw.Draw(out)
    for k, (name, im) in enumerate(cells):
        x, y = (k % cols) * 392, (k // cols) * 400
        d.text((x + 4, y + 2), name, fill=(255, 255, 255))
        out.paste(im, (x + 4, y + 14))
    out.save(path)


def main(argv):
    only = None
    sheet_path = None
    i = 0
    while i < len(argv):
        if argv[i] == '--only':
            only = argv[i + 1].split(',')
            i += 2
        elif argv[i] == '--sheet':
            sheet_path = argv[i + 1]
            i += 2
        else:
            sys.exit('usage: make_textures.py [--only a,b] [--sheet out.png]')
    images, total = [], 0
    for name, fn in TEXTURES.items():
        if only and name not in only:
            continue
        t = fn()
        assert t.name == name
        im = finish(t)
        path = os.path.join(TEXDIR, 'hd_%s.tga' % name)
        im.save(path, compression='tga_rle')
        total += os.path.getsize(path)
        images.append((name, im))
    print('%d textures, %.2f MB' % (len(images), total / 1048576.0))
    if sheet_path:
        contact_sheet(images, sheet_path)


if __name__ == '__main__':
    main(sys.argv[1:])
