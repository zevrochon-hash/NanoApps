#!/usr/bin/env python3
"""Draw the Monkey Ball (fan clone) home icon: a blue ball with a monkey face
rolling down a bright green stage, with a banana in front. Writes
extra_apps/monkeyball/icon_art.png (192x192 RGBA); build_apps.py fits it into
the glossy home icon disc. All numbers are in icon pixels; the canvas is
drawn 4x and scaled down."""
from PIL import Image, ImageDraw

K = 4
W = 192 * K


def rgb(c, a=255):
    return c + (a,)


img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
d = ImageDraw.Draw(img)

# sky gradient
for y in range(192):
    t = min(1.0, y / 150.0)
    col = tuple(int(a + (b - a) * t) for a, b in zip((46, 132, 230), (176, 226, 255)))
    d.rectangle([0, y * K, W, (y + 1) * K], fill=rgb(col))
# sun + clouds
d.ellipse([140 * K, 24 * K, 176 * K, 60 * K], fill=rgb((255, 236, 150)))
d.ellipse([146 * K, 30 * K, 170 * K, 54 * K], fill=rgb((255, 214, 84)))
for cx, cy, r in ((40, 46, 9), (52, 40, 12), (64, 46, 9), (52, 50, 11)):
    d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb((250, 253, 255)))

# floating stage slab in perspective (top + front side)
top = [(18, 118), (174, 118), (192, 170), (0, 170)]
d.polygon([(x * K, y * K) for x, y in top], fill=rgb((123, 214, 96)))
# checker tiles on the stage top
for i in range(6):
    x0 = 18 + i * 26
    x1 = x0 + 26
    # trapezoid strips get wider toward the front
    if i % 2 == 0:
        d.polygon([(x0 * K, 118 * K), (x1 * K, 118 * K), ((x1 + (i + 1) * 3.0) * K), 170 * K,
                   ((x0 + i * 3.0) * K), 170 * K], fill=rgb((160, 232, 130)))
front = [(0, 170), (192, 170), (192, 184), (0, 184)]
d.polygon([(x * K, y * K) for x, y in front], fill=rgb((52, 122, 62)))
d.line([(0, 170 * K), (192 * K, 170 * K)], fill=rgb((190, 244, 160)), width=2 * K)

# banana on the stage
d.arc([118 * K, 132 * K, 166 * K, 162 * K], start=200, end=340, fill=rgb((255, 208, 52)), width=9 * K)
d.ellipse([116 * K, 133 * K, 126 * K, 141 * K], fill=rgb((120, 82, 24)))
d.ellipse([160 * K, 134 * K, 168 * K, 142 * K], fill=rgb((120, 82, 24)))


def ell(dr, cx, cy, r, col):
    dr.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb(col))


# shadow under the ball
d.ellipse([44 * K, 156 * K, 132 * K, 176 * K], fill=rgb((38, 96, 58), 170))

# ---- monkey ball layer (96 x 96) ----
S = 96
ball = Image.new("RGBA", (S * K, S * K), (0, 0, 0, 0))
bd = ImageDraw.Draw(ball)
C = 48


def bell(cx, cy, r, col):
    bd.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=rgb(col))


# sphere with glass shading
bell(C, C, 45, (30, 79, 143))
bell(C, C, 42, (63, 151, 232))
bell(C, C, 36, (88, 176, 245))
bell(C - 10, C - 12, 20, (130, 204, 252))
bell(C - 15, C - 19, 8, (214, 240, 255))
bell(C - 18, C - 22, 3.5, (255, 255, 255))
# monkey face
bell(C, C + 4, 24, (122, 68, 24))          # head outline
bell(C, C + 4, 21, (168, 100, 40))         # head
bell(C - 21, C + 1, 10, (122, 68, 24))     # left ear
bell(C - 21, C + 1, 6, (240, 192, 136))
bell(C + 21, C + 1, 10, (122, 68, 24))     # right ear
bell(C + 21, C + 1, 6, (240, 192, 136))
bell(C, C + 10, 14, (246, 207, 154))       # muzzle
bell(C - 7, C - 2, 6, (255, 255, 255))     # eyes
bell(C + 7, C - 2, 6, (255, 255, 255))
bell(C - 6, C - 2, 3, (34, 24, 16))
bell(C + 6, C - 2, 3, (34, 24, 16))
bd.arc([(C - 9) * K, (C + 6) * K, (C + 9) * K, (C + 22) * K], start=20, end=160,
       fill=rgb((92, 48, 16)), width=2 * K)
# small nadder: mouth line
img.alpha_composite(ball.rotate(-14, resample=Image.BICUBIC, expand=True), (40 * K, 62 * K))

img.resize((192, 192), Image.LANCZOS).save("extra_apps/monkeyball/icon_art.png")
print("wrote extra_apps/monkeyball/icon_art.png")
