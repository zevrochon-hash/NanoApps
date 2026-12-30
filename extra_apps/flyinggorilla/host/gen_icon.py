#!/usr/bin/env python3
"""Draw the Flying Gorilla (fan clone) home icon: a gray gorilla with a red
scarf gliding on spread arms over a sunny jungle, with a golden point ring.
Writes extra_apps/flyinggorilla/icon_art.png (192x192 RGBA). The canvas is
drawn 4x and scaled down."""
from PIL import Image, ImageDraw

K = 4
S = 192


def rgb(c, a=255):
    return c + (a,)


img = Image.new("RGBA", (S * K, S * K), (0, 0, 0, 0))
d = ImageDraw.Draw(img)

# sky gradient
for y in range(S):
    t = min(1.0, y / 150.0)
    col = tuple(int(a + (b - a) * t) for a, b in zip((40, 128, 228), (176, 226, 255)))
    d.rectangle([0, y * K, S * K, (y + 1) * K], fill=rgb(col))
# sun
d.ellipse([140 * K, 20 * K, 178 * K, 58 * K], fill=rgb((255, 236, 150)))
d.ellipse([146 * K, 26 * K, 172 * K, 52 * K], fill=rgb((255, 212, 84)))
# clouds
for cx, cy, r in ((38, 42, 9), (50, 35, 12), (62, 42, 9), (50, 46, 11)):
    d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb((250, 253, 255)))

# distant hills
d.ellipse([-40 * K, 128 * K, 90 * K, 240 * K], fill=rgb((128, 182, 224)))
d.ellipse([70 * K, 136 * K, 220 * K, 260 * K], fill=rgb((116, 172, 216)))
# jungle canopy
for cx, cy, r in ((20, 162, 16), (44, 156, 14), (70, 164, 15), (98, 158, 13), (126, 164, 16),
                  (152, 158, 14), (178, 164, 15), (10, 168, 14)):
    d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb((47, 143, 82)))
for cx, cy, r in ((30, 158, 8), (86, 160, 7), (140, 160, 8), (168, 158, 7)):
    d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb((63, 168, 98)))
# ground
d.rectangle([0, 170 * K, S * K, S * K], fill=rgb((154, 106, 52)))
d.rectangle([0, 170 * K, S * K, 176 * K], fill=rgb((79, 174, 72)))
d.rectangle([0, 170 * K, S * K, 172 * K], fill=rgb((123, 214, 96)))

# ---- the flying gorilla ----
FUR = (58, 63, 74)
FUR_SH = (44, 49, 59)
BELLY = (102, 110, 124)
BELLY_HI = (123, 132, 146)
FACE = (201, 178, 154)
DARK = (34, 38, 46)
WHITE = (255, 255, 255)
SCARF = (232, 72, 60)
SCARF_DK = (184, 50, 42)

CX, CY, SC = 86.0, 102.0, 1.75


def X(u):
    return int(round((CX + u * SC) * K))


def Y(v):
    return int(round((CY + v * SC) * K))


def disc(dr, u, v, r, col):
    dr.ellipse([X(u - r), Y(v - r), X(u + r), Y(v + r)], fill=rgb(col))


def limb(dr, u0, v0, u1, v1, w, col):
    dr.line([X(u0), Y(v0), X(u1), Y(v1)], fill=rgb(col), width=int(round(w * SC * K)))
    disc(dr, u1, v1, w * 0.55, col)


# far arm (spread up and back)
limb(d, -4, -3, -17, -14, 7, FUR_SH)
disc(d, -17, -14, 4.6, FUR_SH)
# legs
limb(d, -3, 11, -9, 17, 6, FUR)
disc(d, -9, 17, 3.4, FUR_SH)
limb(d, 5, 11, 10, 17, 6, FUR)
disc(d, 10, 17, 3.4, FUR_SH)

# body
disc(d, 0, 1, 14, FUR_SH)
disc(d, 0, 1, 13, FUR)
disc(d, 3, 3, 7, BELLY)
disc(d, 4, 2, 4, BELLY_HI)

# red scarf tail streaming to the left (over the body, under the head)
d.polygon([(X(3), Y(-9)), (X(-21), Y(-17)), (X(-18), Y(-8)), (X(3), Y(-2))], fill=rgb(SCARF))
d.polygon([(X(-5), Y(-8)), (X(-18), Y(-12)), (X(-16), Y(-8)), (X(-5), Y(-5))], fill=rgb(SCARF_DK))

# head: outline, fur, ear
disc(d, 7, -10, 11.5, FUR_SH)
disc(d, 7, -10, 10, FUR)
disc(d, -1, -12, 4.2, FUR_SH)
disc(d, -1, -12, 2.2, FACE)
# muzzle
disc(d, 11, -6, 6.6, FACE)
disc(d, 10, -5, 1.0, (90, 70, 54))
disc(d, 13, -5, 1.0, (90, 70, 54))
d.line([X(9), Y(-3), X(14), Y(-3)], fill=rgb((90, 70, 54)), width=int(1.2 * SC * K))
# brow, eyes, pupils
d.line([X(4), Y(-15), X(16), Y(-15)], fill=rgb(FUR_SH), width=int(2.2 * SC * K))
disc(d, 8, -12, 2.6, WHITE)
disc(d, 14, -12, 2.6, WHITE)
disc(d, 9, -12, 1.3, DARK)
disc(d, 15, -12, 1.3, DARK)

# near arm (spread forward-up) on top, starting low on the chest so the
# muzzle stays clear
limb(d, 3, 1, 17, -11, 7, FUR)
disc(d, 17, -11, 4.6, FUR_SH)
disc(d, 17, -11, 3.0, FUR)

# golden point ring in front of the gorilla
d.ellipse([X(21), Y(-4), X(34), Y(9)], outline=rgb((255, 210, 58)), width=int(2.6 * SC * K))
d.ellipse([X(23), Y(-2), X(32), Y(7)], outline=rgb((255, 244, 176)), width=int(1.0 * SC * K))

img.resize((S, S), Image.LANCZOS).save("extra_apps/flyinggorilla/icon_art.png")
print("wrote extra_apps/flyinggorilla/icon_art.png")
