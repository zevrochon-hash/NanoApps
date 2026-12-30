#!/usr/bin/env python3
"""Draw the Tiny Tower (fan clone) home icon: a small tower with a shop, an
apartment and a lobby, an elevator, and shiny coins, under a sunny sky.
Writes extra_apps/tinytower/icon_art.png (192x192 RGBA); build_apps.py fits
it into the glossy home icon disc. All numbers are in icon pixels; the canvas
is drawn 4x and scaled down."""
from PIL import Image, ImageDraw

K = 4
S = 192 * K


def rgb(c, a=255):
    return c + (a,)


img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)


def rect(x, y, w, h, c):
    d.rectangle([x * K, y * K, (x + w) * K - 1, (y + h) * K - 1], fill=rgb(c))


def ell(cx, cy, rx, ry, c):
    d.ellipse([(cx - rx) * K, (cy - ry) * K, (cx + rx) * K, (cy + ry) * K], fill=rgb(c))


def disc(cx, cy, r, c):
    ell(cx, cy, r, r, c)


def coin(cx, cy, r):
    disc(cx, cy, r, (168, 106, 28))
    disc(cx, cy, r - 1, (255, 200, 50))
    disc(cx, cy, r - 3, (255, 223, 98))
    disc(cx - r // 3, cy - r // 3, max(1, r // 4), (255, 246, 200))


def person(cx, feet, shirt, skin, hair):
    hy = feet - 12
    disc(cx, hy - 1, 5, hair)
    disc(cx, hy + 1, 4, skin)
    rect(cx - 2, hy, 1, 1, (42, 32, 24))
    rect(cx + 1, hy, 1, 1, (42, 32, 24))
    rect(cx - 5, feet - 8, 10, 6, shirt)
    rect(cx - 4, feet - 2, 3, 2, (44, 52, 72))
    rect(cx + 1, feet - 2, 3, 2, (44, 52, 72))


# sky gradient
for y in range(192):
    t = min(1.0, y / 150.0)
    col = tuple(int(a + (b - a) * t) for a, b in zip((43, 98, 196), (182, 226, 248)))
    d.rectangle([0, y * K, S, (y + 1) * K], fill=rgb(col))
# sun and cloud
disc(164, 30, 17, (255, 233, 168))
disc(164, 30, 13, (255, 216, 90))
disc(160, 26, 4, (255, 246, 204))
for cx, cy, r in ((22, 34, 7), (31, 29, 9), (41, 34, 7), (31, 37, 8)):
    ell(cx, cy, r + 2, r, (246, 251, 255))
# city silhouette
for i, h in enumerate((34, 24, 42, 28, 46, 26, 38, 30, 44, 26, 36)):
    rect(i * 18 - 2, 192 - h, 18, h, (44, 76, 128))

# ---- tower ----
TX, TY = 40, 30
SW, RW = 18, 66
SH = 138
rect(TX - 4, TY, SW + RW + 8, 6, (98, 136, 192))
rect(TX - 4, TY, SW + RW + 8, 2, (143, 180, 232))
rect(TX, TY + 6, SW, SH, (34, 40, 57))                 # shaft
rect(TX + 2, TY + 6, 2, SH, (54, 66, 92))
rect(TX + SW - 4, TY + 6, 3, SH, (54, 66, 92))
x0 = TX + SW
FH = 33
floors = [TY + 6 + i * FH for i in range(4)]           # 0=apt, 1=GAMES, 2=PIZZA, 3=lobby
for i in range(4):
    yt = floors[i]
    if i < 3:
        rect(TX, yt + FH - 3, SW + RW, 3, (60, 69, 94))
        rect(TX, yt + FH - 3, SW + RW, 1, (115, 130, 160))
# apartment (top)
yt = floors[0]
rect(x0, yt, RW, FH - 3, (207, 230, 246))
rect(x0 + 6, yt + 6, 16, 10, (255, 255, 255))
rect(x0 + 8, yt + 8, 12, 6, (168, 220, 255))
person(x0 + 32, yt + FH - 3, (232, 80, 62), (242, 199, 154), (58, 42, 30))
person(x0 + 48, yt + FH - 3, (240, 164, 40), (224, 168, 120), (138, 90, 42))
# GAMES shop
yt = floors[1]
rect(x0, yt, RW, FH - 3, (179, 154, 232))
rect(x0 + 17, yt + 2, 32, 11, (74, 47, 138))
rect(x0 + 19, yt + 2, 28, 1, (108, 80, 180))
for i, c in enumerate(((255, 92, 122), (70, 208, 224), (255, 225, 74))):
    rect(x0 + 5 + i * 11, yt + 15, 8, 8, c)
    rect(x0 + 5 + i * 11, yt + 15, 8, 1, tuple(min(255, v + 80) for v in c))
person(x0 + 50, yt + FH - 3, (255, 241, 216), (224, 168, 120), (30, 26, 22))
rect(x0 + 38, yt + 20, 26, 2, (128, 120, 150))
rect(x0 + 40, yt + 22, 22, 8, (58, 53, 80))
rect(x0 + 53, yt + 14, 11, 6, (86, 97, 120))
rect(x0 + 55, yt + 16, 7, 3, (159, 232, 160))
# PIZZA shop
yt = floors[2]
rect(x0, yt, RW, FH - 3, (242, 164, 138))
rect(x0 + 17, yt + 2, 32, 11, (138, 42, 30))
rect(x0 + 19, yt + 2, 28, 1, (180, 72, 58))
for i, c in enumerate(((255, 207, 74), (224, 72, 58), (111, 191, 79))):
    rect(x0 + 5 + i * 11, yt + 15, 8, 8, c)
    rect(x0 + 5 + i * 11, yt + 15, 8, 1, tuple(min(255, v + 80) for v in c))
person(x0 + 50, yt + FH - 3, (255, 241, 216), (242, 199, 154), (138, 90, 42))
rect(x0 + 38, yt + 20, 26, 2, (150, 108, 84))
rect(x0 + 40, yt + 22, 22, 8, (122, 74, 48))
rect(x0 + 53, yt + 14, 11, 6, (86, 97, 120))
rect(x0 + 55, yt + 16, 7, 3, (159, 232, 160))
# lobby (bottom)
yt = floors[3]
rect(x0, yt, RW, FH, (244, 224, 176))
rect(x0, yt + FH - 11, RW, 8, (217, 184, 120))
rect(x0 + 21, yt + 2, 24, 11, (90, 58, 32))
rect(x0 + 23, yt + 2, 20, 1, (138, 94, 58))
rect(x0 + 27, yt + 14, 13, 17, (90, 58, 32))
rect(x0 + 29, yt + 16, 9, 15, (138, 90, 52))
rect(x0 + 31, yt + 18, 5, 6, (191, 232, 255))
disc(x0 + 35, yt + 26, 1, (255, 213, 74))
disc(x0 + 10, yt + 22, 4, (79, 168, 74))
rect(x0 + 6, yt + 25, 8, 6, (154, 90, 52))
# base
rect(TX - 4, TY + 6 + SH, SW + RW + 8, 5, (44, 52, 72))
# elevator car between apartment and GAMES
ccy = floors[0] + FH + 14
rect(TX + SW // 2 - 1, TY + 6, 2, ccy - 12 - (TY + 6), (91, 104, 132))
d.rounded_rectangle([(TX + 2) * K, (ccy - 13) * K, (TX + SW - 2) * K, (ccy + 13) * K], radius=3 * K, fill=rgb((221, 230, 244)))
rect(TX + 6, ccy - 10, SW - 12, 2, (255, 213, 74))
rect(TX + 5, ccy - 7, SW - 10, 15, (27, 35, 51))
person(TX + SW // 2, ccy + 7, (58, 123, 213), (242, 199, 154), (30, 26, 22))

# coins
coin(158, 76, 15)
coin(170, 110, 10)
coin(150, 130, 8)
for sx, sy in ((178, 56), (142, 62), (182, 88)):
    rect(sx, sy, 5, 1.4, (255, 246, 200))
    rect(sx + 1.8, sy - 1.8, 1.4, 5, (255, 246, 200))

img.resize((192, 192), Image.LANCZOS).save("extra_apps/tinytower/icon_art.png")
print("wrote extra_apps/tinytower/icon_art.png")
