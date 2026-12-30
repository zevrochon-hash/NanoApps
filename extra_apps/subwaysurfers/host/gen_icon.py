#!/usr/bin/env python3
"""Draw the Subway Surfers (fan clone) home icon: a red and yellow subway
train rushing down three rails toward the viewer, with flying gold coins over
a city skyline. Writes extra_apps/subwaysurfers/icon_art.png (192x192 RGBA).
Draws at 4x and scales down. Run from the repo root."""
from PIL import Image, ImageDraw

K = 4
S = 192
W = S * K
img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
d = ImageDraw.Draw(img)


def R(c, a=255):
    return (c[0], c[1], c[2], a)


def rect(x0, y0, x1, y1, c):
    d.rectangle([x0 * K, y0 * K, x1 * K, y1 * K], fill=R(c))


def rrect(x0, y0, x1, y1, r, c, outline=None, ow=0):
    box = [x0 * K, y0 * K, x1 * K, y1 * K]
    if outline is not None:
        d.rounded_rectangle(box, radius=r * K, fill=R(outline))
        d.rounded_rectangle([(x0 + ow) * K, (y0 + ow) * K, (x1 - ow) * K, (y1 - ow) * K],
                            radius=max(1, r - ow) * K, fill=R(c))
    else:
        d.rounded_rectangle(box, radius=r * K, fill=R(c))


def ell(cx, cy, rx, ry, c):
    d.ellipse([(cx - rx) * K, (cy - ry) * K, (cx + rx) * K, (cy + ry) * K], fill=R(c))


def poly(pts, c):
    d.polygon([(x * K, y * K) for x, y in pts], fill=R(c))


def line(x0, y0, x1, y1, w, c):
    d.line([x0 * K, y0 * K, x1 * K, y1 * K], fill=R(c), width=int(w * K))


# ---- sky: bright blue with a warm glow near the horizon ----
for y in range(S):
    t = min(1.0, y / 110.0)
    col = tuple(int(a + (b - a) * t) for a, b in zip((28, 116, 224), (170, 228, 255)))
    rect(0, y, S, y + 1, col)

# sun
for rr, cc in ((30, (255, 246, 190)), (22, (255, 224, 110)), (15, (255, 204, 64))):
    ell(146, 44, rr, rr, cc)

# clouds
for cx, cy, rr in ((36, 38, 10), (48, 33, 13), (62, 38, 10), (46, 42, 11)):
    ell(cx, cy, rr, rr * 0.8, (255, 255, 255))
for cx, cy, rr in ((150, 72, 8), (160, 68, 10), (171, 72, 8)):
    ell(cx, cy, rr, rr * 0.8, (245, 252, 255))

# ---- city skyline in two layers ----
far = [(0, 98), (0, 78), (14, 78), (14, 66), (30, 66), (30, 82), (44, 82), (44, 72),
       (62, 72), (62, 86), (78, 86), (78, 74), (96, 74), (96, 84), (112, 84),
       (112, 68), (130, 68), (130, 80), (148, 80), (148, 64), (166, 64), (166, 76),
       (180, 76), (180, 70), (192, 70), (192, 98)]
poly([(x, y) for x, y in far] + [(192, 110), (0, 110)], (126, 178, 232))
near = [(0, 108), (0, 90), (18, 90), (18, 80), (36, 80), (36, 94), (54, 94),
        (54, 84), (74, 84), (74, 96), (92, 96), (92, 86), (112, 86), (112, 98),
        (128, 98), (128, 88), (146, 88), (146, 100), (162, 100), (162, 84),
        (182, 84), (182, 96), (192, 96), (192, 110)]
poly(near + [(192, 118), (0, 118)], (42, 74, 128))

# ---- ground + converging rails ----
rect(0, 106, S, S, (48, 62, 88))
poly([(0, S), (70, 110), (122, 110), (192, S)], (126, 116, 106))
# sleepers, shrinking toward the vanishing point
for i, (yy, half) in enumerate(((184, 96), (166, 76), (150, 58), (136, 44), (124, 32), (115, 22))):
    rect(96 - half, yy, 96 + half, yy + 5 - i * 0.4, (92, 68, 54))
# rails
for off in (-26, -12, 12, 26):
    if off in (-12, 12):
        line(96 + off * 1.6, 184, 96 + off * 0.7, 116, 3.2, (226, 232, 240))
        line(96 + off * 1.6, 184, 96 + off * 0.7, 116, 1.2, (150, 162, 178))
    else:
        line(96 + off * 2.4, 186, 96 + off * 0.9, 116, 3.6, (226, 232, 240))
        line(96 + off * 2.4, 186, 96 + off * 0.9, 116, 1.3, (150, 162, 178))

# ---- subway train front ----
TX0, TX1, TY0, TY1 = 42, 150, 58, 158
# drop shadow
ell(96, 160, 58, 9, (24, 34, 52))
# body: white roof cap, red top, yellow lower band
rrect(TX0, TY0, TX1, TY1, 12, (226, 66, 54))
rrect(TX0 + 3, TY0 + 3, TX1 - 3, TY0 + 16, 8, (255, 118, 90))
rrect(TX0, TY0 + 14, TX1, TY0 + 26, 5, (255, 210, 63))
rrect(TX0, TY0 + 52, TX1, TY1, 10, (250, 190, 45))
rect(TX0 + 4, TY0 + 50, TX1 - 4, TY0 + 53, (40, 46, 62))
# roof highlight
rrect(TX0 + 10, TY0 - 5, TX1 - 10, TY0 + 7, 5, (246, 250, 255))
rrect(TX0 + 16, TY0 - 3, TX0 + 52, TY0 + 3, 3, (214, 224, 238))
# windshield
rrect(TX0 + 9, TY0 + 12, TX1 - 9, TY0 + 42, 7, (34, 78, 128))
rrect(TX0 + 12, TY0 + 15, TX1 - 12, TY0 + 26, 4, (88, 160, 214))
line(TX0 + 52, TY0 + 14, TX0 + 52, TY0 + 41, 2.5, (226, 66, 54))
# headlights
for hx in (TX0 + 13, TX1 - 13):
    ell(hx, TY0 + 59, 7, 7, (44, 52, 70))
    ell(hx, TY0 + 59, 5, 5, (255, 246, 180))
    ell(hx, TY0 + 59, 2.5, 2.5, (255, 255, 255))
# destination board + number
rrect(70, TY0 + 43, 122, TY0 + 50, 2, (40, 46, 62))
rect(78, TY0 + 45, 114, TY0 + 48, (255, 210, 63))
# bumper
rrect(46, TY1 - 6, 146, TY1 + 2, 4, (38, 46, 64))

# ---- flying coins ----
for cx, cy, rr, tilt in ((30, 64, 14, 0), (164, 82, 12, 1), (28, 106, 9, 0)):
    if tilt:
        d.ellipse([(cx - rr * 0.7) * K, (cy - rr) * K, (cx + rr * 0.7) * K, (cy + rr) * K],
                  fill=R((186, 122, 16)))
        d.ellipse([(cx - rr * 0.55) * K, (cy - rr * 0.82) * K, (cx + rr * 0.55) * K, (cy + rr * 0.82) * K],
                  fill=R((255, 206, 60)))
    else:
        ell(cx, cy, rr, rr, (186, 122, 16))
        ell(cx, cy, rr - 2, rr - 2, (255, 210, 63))
        ell(cx - rr * 0.28, cy - rr * 0.28, rr * 0.28, rr * 0.28, (255, 244, 170))
        ell(cx, cy, rr * 0.42, rr * 0.42, (224, 158, 30))
        ell(cx, cy, rr * 0.26, rr * 0.26, (255, 210, 63))

img.resize((S, S), Image.LANCZOS).save("extra_apps/subwaysurfers/icon_art.png")
print("wrote extra_apps/subwaysurfers/icon_art.png")
