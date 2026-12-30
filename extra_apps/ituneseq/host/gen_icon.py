#!/usr/bin/env python3
"""Draw the iTunes EQ (fan clone) home icon: five blue equalizer knobs on a
light panel over a deep blue gradient. Writes extra_apps/ituneseq/icon_art.png
(192x192 RGBA); build_apps.py fits it into the glossy home icon disc. All
numbers are in icon pixels; the canvas is drawn 4x and scaled down."""
from PIL import Image, ImageDraw

K = 4
W = 192 * K


def rgb(c, a=255):
    return c + (a,)


img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
d = ImageDraw.Draw(img)

# deep blue gradient background
for y in range(192):
    t = y / 192.0
    col = tuple(int(a + (b - a) * t) for a, b in zip((24, 58, 122), (58, 122, 214)))
    d.rectangle([0, y * K, W, (y + 1) * K], fill=rgb(col))

# soft glow disc behind the panel
d.ellipse([24 * K, 24 * K, 168 * K, 168 * K], fill=rgb((92, 156, 236), 90))

# light Aqua panel
d.rounded_rectangle([30 * K, 34 * K, 162 * K, 158 * K], radius=16 * K, fill=rgb((216, 224, 236)))
d.rounded_rectangle([33 * K, 37 * K, 159 * K, 155 * K], radius=13 * K, fill=rgb((236, 241, 248)))
# title strip on the panel
d.rounded_rectangle([33 * K, 37 * K, 159 * K, 58 * K], radius=13 * K, fill=rgb((38, 52, 76)))
d.rectangle([33 * K, 52 * K, 159 * K, 58 * K], fill=rgb((38, 52, 76)))
for x in (62, 82, 102, 122, 142):
    d.rounded_rectangle([(x - 5) * K, 44 * K, (x + 5) * K, 51 * K], radius=2 * K, fill=rgb((120, 178, 244)))

# five slider tracks + blue knobs at different heights
xs = [52, 74, 96, 118, 140]
ys = [116, 86, 128, 72, 104]
for x, ky in zip(xs, ys):
    d.rounded_rectangle([(x - 4) * K, 66 * K, (x + 4) * K, 146 * K], radius=3 * K, fill=rgb((120, 132, 152)))
    d.rounded_rectangle([(x - 2) * K, 68 * K, (x + 2) * K, 144 * K], radius=2 * K, fill=rgb((74, 86, 108)))
    d.ellipse([(x - 12) * K, (ky - 12) * K, (x + 12) * K, (ky + 12) * K], fill=rgb((30, 72, 140)))
    d.ellipse([(x - 10) * K, (ky - 10) * K, (x + 10) * K, (ky + 10) * K], fill=rgb((63, 142, 232)))
    d.ellipse([(x - 8) * K, (ky - 9) * K, (x + 6) * K, (ky + 5) * K], fill=rgb((96, 170, 246)))
    d.ellipse([(x - 4) * K, (ky - 4) * K, (x + 4) * K, (ky + 4) * K], fill=rgb((244, 248, 255)))
    d.ellipse([(x - 1.5) * K, (ky - 1.5) * K, (x + 1.5) * K, (ky + 1.5) * K], fill=rgb((47, 111, 200)))

img.resize((192, 192), Image.LANCZOS).save("extra_apps/ituneseq/icon_art.png")
print("wrote extra_apps/ituneseq/icon_art.png")
