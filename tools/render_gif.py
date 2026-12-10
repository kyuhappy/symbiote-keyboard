"""Render docs/symbiote.gif: a simulation of effect 32 (ORANGE_BLOB).

A line-by-line Python port of the firmware code in
firmware/keymap/rgb_matrix_user.inc (blob_update / ORANGE_BLOB), drawn at the
real LED positions of the Keychron Q6 ANSI. The script plays a short scene:
roaming, key presses, the knob (drag and poke), then the breakout event.

    py tools/render_gif.py            (needs Pillow)

On the real keyboard hue 4 shows as orange; on a screen the same number looks
red, so the drawing uses a screen orange (DISPLAY_ORANGE) instead.
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "docs", "symbiote.gif")
DISPLAY_ORANGE = (255, 96, 20)
FPS_SIM, FPS_GIF = 60, 15
rng = random.Random(7)

# LED index -> physical position (keyboards/keychron/q6/ansi_encoder/ansi_encoder.c)
ROWS = [
    [(0,0),(13,0),(24,0),(34,0),(45,0),(57,0),(68,0),(78,0),(89,0),(102,0),(112,0),(123,0),(133,0),(159,0),(169,0),(180,0),(193,0),(203,0),(214,0),(224,0)],
    [(0,15),(10,15),(21,15),(31,15),(42,15),(52,15),(63,15),(73,15),(83,15),(94,15),(104,15),(115,15),(125,15),(141,15),(159,15),(169,15),(180,15),(193,15),(203,15),(214,15),(224,15)],
    [(3,27),(16,27),(26,27),(36,27),(47,27),(57,27),(68,27),(78,27),(89,27),(99,27),(109,27),(120,27),(130,27),(143,27),(159,27),(169,27),(180,27),(193,27),(203,27),(214,27)],
    [(4,40),(18,40),(29,40),(39,40),(50,40),(60,40),(70,40),(81,40),(91,40),(102,40),(112,40),(123,40),(139,40),(193,40),(203,40),(214,40),(224,34)],
    [(7,52),(23,52),(34,52),(44,52),(55,52),(65,52),(76,52),(86,52),(96,52),(107,52),(117,52),(137,52),(169,52),(193,52),(203,52),(214,52)],
    [(1,64),(14,64),(27,64),(66,64),(105,64),(118,64),(131,64),(145,64),(159,64),(169,64),(180,64),(198,64),(214,64),(224,58)],
]
POINTS = [p for row in ROWS for p in row]
N_LED = len(POINTS)

# ---- lib8tion helpers ------------------------------------------------------
def u8(v): return int(v) & 0xFF
def scale8(a, b): return (a * (1 + b)) >> 8
def qadd8(a, b): return min(255, a + b)
def sin8(t): return max(0, min(255, int(round(128 + 127.5 * math.sin(2 * math.pi * (t & 0xFF) / 256)))))
def ease8(i):
    i &= 0xFF
    j = 255 - i if i & 0x80 else i
    jj2 = (scale8(j, j) << 1) & 0xFF
    return 255 - jj2 if i & 0x80 else jj2
def random8(): return rng.randrange(256)
def random8_max(n): return rng.randrange(n) if n > 0 else 0
def ov_hash(a, b):
    h = u8(a * 167 + b * 89 + 41)
    h ^= h >> 3
    h = u8(h * 53 + 11)
    return h ^ (h >> 5)
def bsin(a): return (sin8(u8(a)) - 128.0) / 128.0
def clampf(v, lo, hi): return lo if v < lo else hi if v > hi else v
def brand(lo, hi): return lo + (hi - lo) * random8() / 255.0

# ---- effect 32 port --------------------------------------------------------
N = 5
XL, XR, YT, YB = -3.0, 227.0, -3.0, 67.0
TRAIL_MS, CALM_MS = 650, 4000
EV_AGIT, EV_SHATTER, EV_BOLT, EV_END = 3200, 3900, 4500, 7000
HIT_MS = [500, 1150, 1750, 2300, 2800]


class Ball:
    def __init__(self):
        self.x = self.y = self.vx = self.vy = 0.0
        self.ph = self.rate = self.spin = 0
        self.reach_at = 0
        self.reach_len = 0
        self.rx = self.ry = 0.0


class Blob:
    def __init__(self):
        self.b = [Ball() for _ in range(N)]
        self.reach = [0.0] * N
        self.trail = [0] * N_LED
        self.x = self.y = self.vx = self.vy = 0.0
        self.cx = self.cy = 0.0
        self.tx = self.ty = 0.0
        self.wx = self.wy = self.z = 0.0
        self.last = self.next_at = 0
        self.dt = 0
        self.moving = False
        self.ev_on = False
        self.ev_at = 0
        self.ev_hits = 0
        self.ev_seed = 0
        self.hit = []
        self.now = 0
        self.last_input = -10**9
        # requests, as set by keymap.c
        self.touch = None
        self.knob = 0
        self.poke = False
        self.ev_req = False

    # helpers
    def ev_t(self): return self.now - self.ev_at if self.ev_on else 1 << 32
    def thrashing(self): return self.ev_t() < EV_AGIT
    def recovering(self): return EV_SHATTER <= self.ev_t() < EV_END
    def calm(self): return self.recovering() or self.now - self.last_input > CALM_MS

    def set_spring(self, w, z):
        bend = brand(-0.35, 0.35)
        self.wx, self.wy, self.z = w * (1 + bend), w * (1 - bend), z

    def pick(self):
        calm = self.calm()
        dist = brand(20, 60) if calm else brand(40, 120)
        ang = brand(0.45, 1.15)
        c = 1 - ang * ang / 2 + ang ** 4 / 24
        s = ang - ang ** 3 / 6
        sx = -1 if self.x > 112 else 1
        sy = -1 if self.y > 32 else 1
        if random8() < 80: sx = -sx
        if random8() < 60: sy = -sy
        self.tx = self.x + sx * dist * c
        self.ty = self.y + sy * dist * s * 0.7
        if random8() < (240 if calm else 190):
            self.tx, self.ty = clampf(self.tx, 55, 169), clampf(self.ty, 8, 56)
        else:
            self.tx, self.ty = clampf(self.tx, XL - 12, XR + 12), clampf(self.ty, YT - 12, YB + 12)
        if self.thrashing():
            self.tx, self.ty = brand(XL - 20, XR + 20), brand(YT - 15, YB + 15)
            self.set_spring(brand(0.018, 0.026), 0.35)
            self.moving = True
            self.next_at = self.now + 160 + random8()
            return
        if not calm and random8() < 100:
            self.set_spring(brand(0.008, 0.012), 0.55)
        else:
            self.set_spring(brand(0.0025, 0.004) * (0.7 if calm else 1.0), 0.85)
        self.moving = True
        self.next_at = self.now + 6000

    def step(self, sp, ox, oy):
        wx, wy, z = self.wx * sp, self.wy * sp, self.z
        self.vx += (self.tx - self.x) * wx * wx - 2 * z * wx * self.vx
        self.vy += (self.ty - self.y) * wy * wy - 2 * z * wy * self.vy
        self.x += self.vx
        self.y += self.vy
        if self.x < XL + 28: self.x = XL + 28; self.vx = -self.vx * 0.25 if self.vx < 0 else self.vx
        if self.x > XR - 28: self.x = XR - 28; self.vx = -self.vx * 0.25 if self.vx > 0 else self.vx
        if self.y < YT + 4: self.y = YT + 4; self.vy = -self.vy * 0.25 if self.vy < 0 else self.vy
        if self.y > YB - 4: self.y = YB - 4; self.vy = -self.vy * 0.25 if self.vy > 0 else self.vy
        for n, b in enumerate(self.b):
            tx, ty = self.x + ox[n], self.y + oy[n]
            over = XL - tx if XL - tx > 0 else tx - XR
            if over > 0: ty += (over if oy[n] >= 0 else -over) * 0.9
            over = YT - ty if YT - ty > 0 else ty - YB
            if over > 0: tx += (over if ox[n] >= 0 else -over) * 1.3
            jw, jz = 0.0075 + n * 0.0016, 0.09 + n * 0.015
            b.vx += (tx - b.x) * jw * jw - 2 * jz * jw * b.vx
            b.vy += (ty - b.y) * jw * jw - 2 * jz * jw * b.vy
            b.x += b.vx
            b.y += b.vy
            if b.x < XL: b.x = XL; b.vx = -b.vx * 0.3 if b.vx < 0 else b.vx
            if b.x > XR: b.x = XR; b.vx = -b.vx * 0.3 if b.vx > 0 else b.vx
            if b.y < YT: b.y = YT; b.vy = -b.vy * 0.3 if b.vy < 0 else b.vy
            if b.y > YB: b.y = YB; b.vy = -b.vy * 0.3 if b.vy > 0 else b.vy

    def update(self, init=False):
        now = self.now
        if init:
            self.x, self.y = 112.0, 32.0
            for n, b in enumerate(self.b):
                b.x, b.y = self.x, self.y
                b.ph = u8(n * (256 // N) + random8_max(30))
                b.rate = 3 + random8_max(5)
                b.spin = 1 if n & 1 else -1
            self.last = now
            self.pick()
        if self.ev_req:
            self.ev_req = False
            self.ev_on, self.ev_at, self.ev_hits, self.hit = True, now, 0, []
            self.ev_seed = random8()
            self.pick()
        if self.ev_on:
            et = now - self.ev_at
            if et >= EV_END:
                self.ev_on = False
            elif self.ev_hits < len(HIT_MS) and et >= HIT_MS[self.ev_hits]:
                self.hit.append((self.cx, self.cy, now))
                self.ev_hits += 1
            elif EV_AGIT <= et < EV_AGIT + 40 and self.moving:
                self.pick()
        if self.thrashing():
            self.touch = None
        if self.knob:
            k, self.knob = self.knob, 0
            if not self.thrashing():
                self.vx += k * 0.18
                self.tx = clampf(self.cx + k * 26.0, XL - 12, XR + 12)
                self.ty = clampf(self.y, 8, 56)
                self.set_spring(0.009, 0.45)
                self.moving = False
                self.next_at = now + 2500
        if self.poke:
            self.poke = False
            if not self.ev_on:
                for b in self.b:
                    dx, dy = b.x - self.cx, b.y - self.cy
                    d = math.hypot(dx, dy)
                    if d < 2:
                        a = random8()
                        dx, dy, d = bsin(a + 64), bsin(a), 1.0
                    b.rx, b.ry = dx / d, dy / d
                    b.reach_at, b.reach_len = now + random8_max(60), 320 + random8()
                    b.vx += brand(-0.35, 0.35)
                    b.vy += brand(-0.25, 0.25)
        if self.touch:
            tx, ty = self.touch
            self.touch = None
            dx, dy = tx - self.cx, ty - self.cy
            d = math.hypot(dx, dy)
            if d > 6:
                b = self.b[random8_max(N)]
                b.rx, b.ry = dx / d, dy / d
                b.reach_at, b.reach_len = now, 500
            self.tx, self.ty = tx, ty
            self.set_spring(0.012, 0.6)
            self.moving = False
            self.next_at = now + 1500
        dt = min(60, now - self.last)
        self.last = now
        self.dt = dt
        if random8() < (60 if self.thrashing() else 1 if self.calm() else 4):
            b = self.b[random8_max(N)]
            if not b.reach_len:
                a = random8()
                b.rx, b.ry = bsin(a + 64) * 1.3, bsin(a) * 0.8
                b.reach_at = now
                b.reach_len = 220 + random8() if self.thrashing() else 450 + random8() * 3
        for n, b in enumerate(self.b):
            self.reach[n] = 0.0
            if not b.reach_len or now < b.reach_at:
                continue
            e = now - b.reach_at
            if e >= b.reach_len:
                b.reach_len = 0
                continue
            ph = e * 255 // b.reach_len
            self.reach[n] = ease8(ph * 255 // 70) / 255 if ph < 70 else (255 - ease8((ph - 70) * 255 // 185)) / 255
        ox, oy = [0.0] * N, [0.0] * N
        t = u8(now >> 5)
        for n, b in enumerate(self.b):
            a = u8(b.ph + u8(b.spin * ((now // (b.rate * 7)) & 0xFF)))
            r = 20.0 + 10.0 * bsin(u8(t * b.rate // 3 + n * 50))
            ox[n] = r * bsin(a + 64) * 1.26 + self.reach[n] * 40.0 * b.rx
            oy[n] = r * bsin(a) * 0.55 + self.reach[n] * 25.0 * b.ry
        sp = 0.6 + 144 / 320.0
        for _ in range(dt):
            self.step(sp, ox, oy)
        self.cx = sum(b.x for b in self.b) / N
        self.cy = sum(b.y for b in self.b) / N
        dx, dy = self.tx - self.x, self.ty - self.y
        v2 = self.vx ** 2 + self.vy ** 2
        outside = self.tx < XL + 28 or self.tx > XR - 28 or self.ty < YT + 4 or self.ty > YB - 4
        if self.moving and ((dx * dx + dy * dy < 9 and v2 < 0.002) or (outside and v2 < 0.0006)):
            self.moving = False
            self.next_at = now + 300 + random8() * 8 + (1500 + random8() * 12 if self.calm() else 0)
        if now >= self.next_at:
            self.pick()

    def render(self):
        now, top = self.now, 255
        t = u8(now >> 6)
        s2 = []
        for n in range(N):
            s = 22.0 + 4.0 * bsin(u8(t * (n + 2) + n * 40))
            s *= 1 - 0.35 * self.reach[n]
            s2.append(s * s)
        et = self.ev_t()
        room, glow, flash, bolt = 255, 255, 0, 0
        if et < EV_END:
            dark = 45
            if et < EV_SHATTER:
                room = 255 - scale8(255 - dark, ease8(et * 255 // 500)) if et < 500 else dark
            elif et < EV_BOLT:
                room = dark
            else:
                room = dark + scale8(255 - dark, ease8((et - EV_BOLT) * 255 // (EV_END - EV_BOLT)))
            for (_, _, at) in self.hit:
                a = now - at
                if a < 90: flash = qadd8(flash, 70 - a * 70 // 90)
            if EV_AGIT <= et < EV_AGIT + 110: flash = 255
            if et >= EV_SHATTER:
                b = et - EV_SHATTER
                if b < 70 or 130 <= b < 230:
                    bolt, flash = 255, qadd8(flash, 110)
                elif 230 <= b < 600:
                    bolt = 255 - (b - 230) * 255 // 370
                if b >= 230:
                    glow = 60 if b < 600 else 60 + scale8(195, ease8((et - EV_BOLT) * 255 // (EV_END - EV_BOLT)))
        bg = scale8(top, room)
        orange = tuple(scale8(c, glow) for c in DISPLAY_ORANGE)
        bolt_x0 = self.cx + ((self.ev_seed ^ 0x55) - 256 * (((self.ev_seed ^ 0x55) & 0x80) > 0)) / 4.0
        fade = self.dt * 255 // TRAIL_MS or (1 if self.dt else 0)
        out = []
        for i, (px, py) in enumerate(POINTS):
            f = 0.0
            for n, b in enumerate(self.b):
                ex, ey = (px - b.x) * 1.11, (py - b.y) * 1.7
                f += s2[n] / (ex * ex + ey * ey + 20.0)
            k = 255 if f >= 1.8 else 0 if f <= 0.3 else ease8(int((f - 0.3) * 255 / 1.5))
            tr = max(0, self.trail[i] - fade)
            tr = max(tr, k)
            self.trail[i] = tr
            k = max(k, scale8(ease8(tr), 140))
            if k:
                k = max(0, min(255, k + ((ov_hash(i, u8(now >> 7)) & 31) - 16) * k // 200))
            w = 255 - k
            r, g, bb = (scale8(c, k) + scale8(bg, w) for c in orange)
            if et < EV_END:
                white = 0
                if et < EV_AGIT:
                    for h, (hx0, hy0, at) in enumerate(self.hit):
                        hx, hy = px - hx0, py - hy0
                        sd = u8(self.ev_seed + h * 71)
                        grow = min(1.0, (now - at) / 260.0)
                        if hx * hx + hy * hy < 30: white = 255
                        for j in range(6):
                            a = u8(sd + j * 43 + (ov_hash(h, j) & 15))
                            ux, uy = bsin(a + 64), bsin(a)
                            along = hx * ux + hy * uy
                            ln = (28.0 + (ov_hash(j, u8(h + sd)) & 31)) * grow
                            if along < 0 or along > ln: continue
                            perp = hx * uy - hy * ux
                            perp = abs(perp - 3.0 * bsin(u8(int(along * 9.0)) + sd))
                            if perp < 4.0:
                                white = max(white, int(255 * (1 - perp / 4) * (1 - 0.5 * along / (ln + 1))))
                elif et < EV_SHATTER + 300:
                    sh = et - EV_AGIT
                    if ov_hash(i, 7) < 150:
                        d = (ov_hash(i, 3) & 127) + int(py) * 4
                        if sh > d and sh - d < 380:
                            f2 = 255 - (sh - d) * 255 // 380
                            white = scale8(f2, 255 if ov_hash(i, u8(now >> 5)) & 1 else 120)
                if bolt and py <= self.cy + 4:
                    yy = max(0.0, py)
                    lx = bolt_x0 + (self.cx - bolt_x0) * yy / (self.cy + 1.0)
                    lx += 7.0 * bsin(u8(int(yy * 11.0)) + self.ev_seed)
                    dd = abs(px - lx)
                    if dd < 7:
                        lv = scale8(bolt, int(255 * (1 - dd / 7)))
                        bc = (170, 190, 255)
                        r = qadd8(scale8(r, 255 - lv), scale8(bc[0], lv))
                        g = qadd8(scale8(g, 255 - lv), scale8(bc[1], lv))
                        bb = qadd8(scale8(bb, 255 - lv), scale8(bc[2], lv))
                add = qadd8(scale8(top, white), scale8(top, flash))
                if add:
                    keep = 255 - add
                    r = scale8(r, keep) + scale8(add, 200 if bolt else 255)
                    g = scale8(g, keep) + scale8(add, 225 if bolt else 255)
                    bb = scale8(bb, keep) + add
            out.append((min(255, r), min(255, g), min(255, bb)))
        return out


# ---- drawing ---------------------------------------------------------------
S, M = 2.6, 14                                   # px per board unit, margin
W, H = int(224 * S + 2 * M + 34), int(64 * S + 2 * M + 34)


# key widths in board units for the keys wider than 1u (default 9); the two
# numpad keys on the right edge are two rows tall
WIDE = {(141, 15): 20, (3, 27): 14, (143, 27): 14, (4, 40): 17, (139, 40): 22,
        (7, 52): 23, (137, 52): 27, (66, 64): 62, (1, 64): 11, (14, 64): 11, (27, 64): 11,
        (105, 64): 10, (118, 64): 10, (131, 64): 10, (145, 64): 10, (198, 64): 20}
TALL = {(224, 34), (224, 58)}


def key_rects():
    rects = []
    for (x, y) in POINTS:
        w = WIDE.get((x, y), 9.0)
        h = 21.0 if (x, y) in TALL else 9.0
        cx, cy = M + 17 + x * S, M + 17 + y * S
        rects.append((cx - w * S / 2, cy - h * S / 2, cx + w * S / 2, cy + h * S / 2))
    return rects


RECTS = key_rects()


def draw(colors):
    img = Image.new("RGB", (W, H), (24, 24, 27))
    glow = Image.new("RGB", (W, H), (0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for rc, col in zip(RECTS, colors):
        gd.rounded_rectangle(rc, radius=4, fill=tuple(int(c * 0.75) for c in col))
    glow = glow.filter(ImageFilter.GaussianBlur(7))
    img = Image.blend(img, glow, 0.55)
    d = ImageDraw.Draw(img)
    for rc, col in zip(RECTS, colors):
        cap = tuple(int(20 + c * 0.88) for c in col)
        d.rounded_rectangle(rc, radius=4, fill=cap, outline=tuple(int(c * 0.6) for c in cap))
    return img


# ---- the scene -------------------------------------------------------------
def main():
    blob = Blob()
    typing = [(500, (24, 27)), (800, (63, 27)), (1100, (109, 40)), (1400, (159, 15)),
              (1650, (203, 40)), (1900, (214, 52)), (2300, (34, 52))]
    knobs = [(6200, -1), (6350, -1), (6500, -2), (6650, -2), (7600, 2), (7750, 3)]
    pokes = [9300]
    breakout = 11500
    end = 19500
    frames, durations = [], []
    step = 1000 / FPS_SIM
    t, n, prev_t = 0.0, 0, -1.0
    init = True
    while t < end:
        blob.now = int(t)
        for at, pos in typing:
            if n and prev_t < at <= t:
                blob.touch, blob.last_input = pos, at
        for at, d in knobs:
            if n and prev_t < at <= t:
                blob.knob += d
                blob.last_input = at
        for at in pokes:
            if n and prev_t < at <= t:
                blob.poke, blob.last_input = True, at
        if n and prev_t < breakout <= t:
            blob.ev_req = True
        blob.update(init)
        init = False
        colors = blob.render()
        if n % (FPS_SIM // FPS_GIF) == 0:
            frames.append(draw(colors).quantize(colors=48, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))
            durations.append(int(1000 / FPS_GIF))
        prev_t = t
        t += step
        n += 1
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    frames[0].save(OUT, save_all=True, append_images=frames[1:], duration=durations, loop=0, optimize=True)
    print("wrote", os.path.normpath(OUT), len(frames), "frames", os.path.getsize(OUT) // 1024, "KB")


if __name__ == "__main__":
    main()
