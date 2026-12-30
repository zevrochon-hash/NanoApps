#!/usr/bin/env python3
"""Draw the Hill Climb (fan clone) home icon: a red jeep climbing a green hill
under a sunny sky. Writes extra_apps/hillclimb/icon_art.png (192x192 RGBA);
build_apps.py fits it into the glossy home icon disc. All numbers are in
icon pixels; the canvas is drawn 4x and scaled down."""
from PIL import Image, ImageDraw

K = 4
W = 192 * K


def rgb(c, a=255):
    return c + (a,)


def new():
    im = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


img, d = new()

# sky gradient
for y in range(192):
    t = min(1.0, y / 120.0)
    col = tuple(int(a + (b - a) * t) for a, b in zip((62, 148, 232), (190, 233, 250)))
    d.rectangle([0, y * K, W, (y + 1) * K], fill=rgb(col))


def ell(dr, cx, cy, r, col):
    dr.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb(col))


def poly(dr, pts, col, outline=None):
    dr.polygon([(x * K, y * K) for x, y in pts], fill=rgb(col), outline=rgb(outline) if outline else None)


def line(dr, pts, col, w):
    dr.line([(x * K, y * K) for x, y in pts], fill=rgb(col), width=w * K)


# sun
ell(d, 150, 38, 21, (255, 244, 190))
ell(d, 150, 38, 15, (255, 224, 92))
# clouds
for cx, cy, r in ((44, 56, 9), (55, 50, 12), (67, 56, 9), (55, 60, 11)):
    ell(d, cx, cy, r, (255, 255, 255))

# far hills
poly(d, [(0, 128), (0, 112), (32, 98), (74, 108), (112, 90), (152, 104), (192, 92), (192, 192), (0, 192)], (150, 205, 214))

# near hill: crest line, grass band, dirt below
crest = [(0, 150), (40, 142), (86, 146), (130, 136), (176, 118), (192, 112)]
grass = crest + [(192, 126), (176, 132), (130, 150), (86, 160), (40, 156), (0, 164)]
dirt = [(0, 164), (40, 156), (86, 160), (130, 150), (176, 132), (192, 126), (192, 192), (0, 192)]
poly(d, grass, (102, 196, 92))
poly(d, dirt, (176, 106, 62))
line(d, [(x, y + 1) for x, y in crest], (140, 226, 112), 2)
line(d, [(x, y + 5) for x, y in crest], (72, 160, 72), 1)

# ---- jeep layer (130 x 92) ----
CW, CH = 130, 92
car = Image.new("RGBA", (CW * K, CH * K), (0, 0, 0, 0))
cd = ImageDraw.Draw(car)
poly(cd, [(14, 48), (15, 37), (88, 35), (106, 39), (118, 44), (118, 50), (114, 54), (17, 54)], (226, 59, 46))
poly(cd, [(17, 50), (114, 50), (112, 55), (18, 55)], (168, 38, 30))
poly(cd, [(15, 37), (88, 35), (106, 39), (118, 44), (118, 46), (106, 41), (88, 37), (15, 39)], (255, 122, 98))
poly(cd, [(40, 36), (44, 17), (70, 15), (80, 34)], (201, 48, 42))
poly(cd, [(44, 17), (70, 15), (71, 19), (46, 21)], (255, 122, 98))
poly(cd, [(48, 34), (50, 22), (66, 21), (71, 32)], (174, 226, 255))
# driver
ell(cd, 56, 26, 6, (46, 79, 143))
ell(cd, 57, 28, 4.5, (244, 199, 155))
ell(cd, 60, 28, 1.1, (42, 28, 20))
# stripe and lights
poly(cd, [(23, 42), (39, 41), (39, 45), (23, 46)], (255, 246, 224))
ell(cd, 110, 43, 4, (255, 242, 160))
ell(cd, 18, 46, 3.5, (255, 120, 60))
# wheels
for wx in (42, 98):
    ell(cd, wx, 55, 16, (21, 22, 28))
    ell(cd, wx, 55, 13, (35, 36, 44))
    ell(cd, wx, 55, 7, (120, 132, 150))
    ell(cd, wx, 55, 3, (230, 235, 242))
car = car.rotate(15, resample=Image.BICUBIC, expand=True)
img.alpha_composite(car, (36 * K, 66 * K))

# coins ahead on the slope
d = ImageDraw.Draw(img)
for cx, cy, r in ((158, 84, 11), (137, 70, 8)):
    ell(d, cx, cy, r, (227, 154, 20))
    ell(d, cx, cy, r * 0.78, (255, 200, 50))
    ell(d, cx, cy, r * 0.45, (255, 223, 98))
    ell(d, cx - r * 0.2, cy - r * 0.2, r * 0.2, (255, 246, 200))

img.resize((192, 192), Image.LANCZOS).save("extra_apps/hillclimb/icon_art.png")
print("wrote extra_apps/hillclimb/icon_art.png")
