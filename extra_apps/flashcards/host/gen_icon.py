#!/usr/bin/env python3
"""Draw the Flash Cards home icon: a stack of study cards on a violet
background. The front card shows a question and two answer rows, one
marked green, with a gold star badge on its corner. Writes
extra_apps/flashcards/icon_art.png (192x192 RGBA). The canvas is drawn
4x and scaled down. Run from the repo root."""
from PIL import Image, ImageDraw, ImageFilter

K = 4
S = 192
W = S * K


def rgba(c, a=255):
    return (c[0], c[1], c[2], a)


def lerp(c0, c1, t):
    return tuple(int(round(a + (b - a) * t)) for a, b in zip(c0, c1))


# ---------- background: indigo gradient with a soft top-left glow ----------
img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
top = (126, 108, 238)
bot = (74, 58, 168)
for y in range(S):
    col = lerp(top, bot, y / 165.0)
    d.rectangle([0, y * K, W, (y + 1) * K], fill=rgba(col))
glow = Image.new("RGBA", (W, W), (0, 0, 0, 0))
gd = ImageDraw.Draw(glow)
gd.ellipse([-40 * K, -48 * K, 140 * K, 110 * K], fill=(255, 255, 255, 42))
gd.ellipse([110 * K, 120 * K, 250 * K, 260 * K], fill=(30, 18, 96, 60))
glow = glow.filter(ImageFilter.GaussianBlur(22 * K))
img.alpha_composite(glow)

# faint math doodles on the backdrop
d = ImageDraw.Draw(img)
doodle = (255, 255, 255, 30)
wd = int(2.4 * K)
for cx, cy, r in ((34, 46, 6), (158, 44, 5), (40, 150, 5)):
    d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], outline=doodle, width=int(2.0 * K))
d.line([27 * K, 46 * K, 41 * K, 46 * K], fill=doodle, width=wd)
d.line([34 * K, 39 * K, 34 * K, 53 * K], fill=doodle, width=wd)
d.line([153 * K, 39 * K, 163 * K, 49 * K], fill=doodle, width=wd)
d.line([163 * K, 39 * K, 153 * K, 49 * K], fill=doodle, width=wd)
d.line([40 * K, 145 * K, 40 * K, 155 * K], fill=doodle, width=wd)
d.line([35 * K, 150 * K, 45 * K, 150 * K], fill=doodle, width=wd)


def card_layer(cx, cy, w, h, r, angle, fill, edge=None, edge_w=0, inner=None):
    """Draw a rounded card on its own transparent layer, turn it about
    (cx, cy) and return the layer (in canvas pixels)."""
    layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    box = [(cx - w / 2) * K, (cy - h / 2) * K, (cx + w / 2) * K, (cy + h / 2) * K]
    if edge is not None and edge_w > 0:
        ld.rounded_rectangle(box, radius=int(r * K), fill=rgba(edge))
        inset = edge_w
        box2 = [(cx - w / 2 + inset) * K, (cy - h / 2 + inset) * K,
                (cx + w / 2 - inset) * K, (cy + h / 2 - inset) * K]
        ld.rounded_rectangle(box2, radius=int((r - inset) * K), fill=rgba(fill))
    else:
        ld.rounded_rectangle(box, radius=int(r * K), fill=rgba(fill))
    if inner is not None:
        inner(ld)
    return layer.rotate(angle, resample=Image.BICUBIC, center=(cx * K, cy * K))


def shadow_layer(layer, dx, dy, blur, alpha):
    a = layer.split()[3].filter(ImageFilter.GaussianBlur(blur * K))
    a = a.point(lambda v: v * alpha // 255)
    sh = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    sh.putalpha(a)
    dark = Image.new("RGBA", (W, W), (24, 14, 72, 255))
    dark.putalpha(a)
    sh = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    sh.paste(dark, (int(dx * K), int(dy * K)))
    return sh


def place(layer, dx=0.0, dy=0.0, sh_blur=3.0, sh_a=105):
    img.alpha_composite(shadow_layer(layer, dx, dy, sh_blur, sh_a))
    img.alpha_composite(layer)


# ---------- the deck: two cards behind, one clean card in front ----------
# back card (lavender), turned left
back2 = card_layer(100, 92, 94, 112, 13, -13, (196, 188, 246), (150, 138, 224), 1.6)
place(back2, 2.5, 4.0, 3.0, 95)
# middle card (cream), turned right
back1 = card_layer(98, 92, 94, 112, 13, 7, (255, 216, 128), (226, 172, 66), 1.8)
place(back1, 2.0, 3.5, 2.6, 85)


# front card details are drawn in its own frame before rotation
def inner_front(ld):
    cx, cy = 94, 93

    def rect(x0, y0, x1, y1, r, col, outline=None, ow=0):
        box = [(cx + x0) * K, (cy + y0) * K, (cx + x1) * K, (cy + y1) * K]
        if outline is not None:
            ld.rounded_rectangle(box, radius=int(r * K), fill=rgba(outline))
            b2 = [(cx + x0 + ow) * K, (cy + y0 + ow) * K, (cx + x1 - ow) * K, (cy + y1 - ow) * K]
            ld.rounded_rectangle(b2, radius=int(max(1, r - ow) * K), fill=rgba(col))
        else:
            ld.rounded_rectangle(box, radius=int(r * K), fill=rgba(col))

    # top accent tab (like the deck label)
    rect(-38, -47, 8, -35, 6, (107, 91, 214))
    rect(14, -44, 38, -38, 3, (207, 203, 238))
    # question lines
    rect(-38, -24, 38, -15, 4, (63, 68, 104))
    rect(-38, -9, 12, 0, 4, (150, 155, 182))
    # answer row A: plain
    rect(-38, 12, 38, 30, 9, (243, 242, 252), (203, 198, 232), 1.8)
    ld.ellipse([(cx - 29) * K, (cy + 17) * K, (cx - 19) * K, (cy + 27) * K], fill=rgba((188, 182, 228)))
    rect(-14, 18, 26, 24, 3, (176, 171, 214))
    # answer row B: marked correct (green)
    rect(-38, 35, 38, 53, 9, (52, 166, 104), (38, 128, 79), 1.8)
    ld.ellipse([(cx - 29) * K, (cy + 40) * K, (cx - 19) * K, (cy + 50) * K], fill=rgba((255, 255, 255)))
    # small green check inside the white bullet
    chk = [(cx - 27.0) * K, (cy + 45.0) * K, (cx - 24.8) * K, (cy + 47.4) * K, (cx - 20.6) * K, (cy + 42.4) * K]
    ld.line(chk, fill=rgba((44, 150, 92)), width=int(1.7 * K), joint="curve")
    rect(-14, 41, 22, 47, 3, (255, 255, 255))


front = card_layer(94, 93, 96, 114, 13, -6, (255, 253, 246), (222, 216, 236), 1.6,
                   inner=inner_front)
front = front.filter(ImageFilter.GaussianBlur(0))  # keep crisp
place(front, 2.5, 4.5, 3.2, 120)

# ---------- gold star badge on the front card corner ----------
bx, by, br = 143, 137, 17
badge = Image.new("RGBA", (W, W), (0, 0, 0, 0))
bd = ImageDraw.Draw(badge)
bd.ellipse([(bx - br - 2.2) * K, (by - br - 2.2) * K, (bx + br + 2.2) * K, (by + br + 2.2) * K],
           fill=rgba((255, 253, 246)))
bd.ellipse([(bx - br) * K, (by - br) * K, (bx + br) * K, (by + br) * K], fill=rgba((240, 166, 58)))
bd.ellipse([(bx - br + 2.4) * K, (by - br + 2.4) * K, (bx + br - 2.4) * K, (by + br - 2.4) * K],
           fill=rgba((255, 196, 84)))
# five-point star
import math
pts = []
for i in range(10):
    ang = -math.pi / 2 + i * math.pi / 5
    rad = 10.2 if i % 2 == 0 else 4.4
    pts.append(((bx + rad * math.cos(ang)) * K, (by + 0.6 + rad * math.sin(ang)) * K))
bd.polygon(pts, fill=rgba((255, 253, 244)))
place(badge, 1.6, 2.4, 2.2, 105)

img.resize((S, S), Image.LANCZOS).save("extra_apps/flashcards/icon_art.png")
print("wrote extra_apps/flashcards/icon_art.png")
