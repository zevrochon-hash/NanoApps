/*
 * draw.c - Tiny Tower (fan clone): all drawing into the 240x432 XRGB
 * framebuffer. Sky, title screen, the tower cutaway (lobby, shops,
 * apartments, blueprint site), elevator, neighbors, popups, HUD and hints.
 * Pure integer math.
 */
#include "hb_raw_surface.h"
#include "game.h"
#include "draw.h"

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint32_t s_sky[SCREEN_H];
static uint8_t s_init;

/* ---------- font: 5x7 glyphs, A-Z 0-9 then - ! + : . ? , $ / ( ) > ---------- */
#define FONT_N 48
static const uint8_t FONT[FONT_N][7] = {
    { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }, /* A */
    { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e }, /* B */
    { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e }, /* C */
    { 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e }, /* D */
    { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f }, /* E */
    { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 }, /* F */
    { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f }, /* G */
    { 0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }, /* H */
    { 0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e }, /* I */
    { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c }, /* J */
    { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 }, /* K */
    { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f }, /* L */
    { 0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11 }, /* M */
    { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 }, /* N */
    { 0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }, /* O */
    { 0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10 }, /* P */
    { 0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d }, /* Q */
    { 0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11 }, /* R */
    { 0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e }, /* S */
    { 0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }, /* T */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }, /* U */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04 }, /* V */
    { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a }, /* W */
    { 0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11 }, /* X */
    { 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04 }, /* Y */
    { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f }, /* Z */
    { 0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e }, /* 0 */
    { 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e }, /* 1 */
    { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f }, /* 2 */
    { 0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e }, /* 3 */
    { 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 }, /* 4 */
    { 0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e }, /* 5 */
    { 0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e }, /* 6 */
    { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 }, /* 7 */
    { 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e }, /* 8 */
    { 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c }, /* 9 */
    { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 }, /* - */
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 }, /* ! */
    { 0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00 }, /* + */
    { 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00 }, /* : */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c }, /* . */
    { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 }, /* ? */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x08 }, /* , */
    { 0x04, 0x04, 0x1f, 0x0e, 0x0e, 0x1f, 0x04 }, /* $ */
    { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 }, /* / */
    { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 }, /* ( */
    { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 }, /* ) */
    { 0x00, 0x10, 0x08, 0x04, 0x08, 0x10, 0x00 }, /* > */
};

static int glyph_index(char ch)
{
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= '0' && ch <= '9') return 26 + (ch - '0');
    switch (ch) {
    case '-': return 36;
    case '!': return 37;
    case '+': return 38;
    case ':': return 39;
    case '.': return 40;
    case '?': return 41;
    case ',': return 42;
    case '$': return 43;
    case '/': return 44;
    case '(': return 45;
    case ')': return 46;
    case '>': return 47;
    default: return -1;
    }
}

/* ---------- colors ---------- */
#define C_SHAFT     0x222839u
#define C_RAIL      0x36425cu
#define C_CABLE     0x5b6884u
#define C_SLAB      0x3c455eu
#define C_SLAB_HI   0x7382a0u
#define C_SLAB_DK   0x262d42u
#define C_WALL_DK   0x2c3448u
#define C_FLOOR_NUM 0x9fb4d8u
#define C_HUD       0x141c2eu
#define C_HUD_EDGE  0x36466au
#define C_CREAM     0xfff6e0u
#define C_GOLD      0xffd54au
#define C_GOLD_SH   0x7a4a10u
#define C_RED       0xff6a5au
#define C_SKYTEXT   0x8fd4ffu
#define C_FLASH     0xfff2b0u
#define C_COIN_EDGE 0xa86a1cu
#define C_COIN      0xffc832u
#define C_COIN_IN  0xffdf62u
#define C_COIN_HI  0xfff6c8u
#define C_SHADOW    0x1a2030u

#define CAR_X  12
#define CAR_W  18
#define CAR_CX 21

static uint32_t mix_rgb(uint32_t a, uint32_t b, int t)
{
    if (t < 0) t = 0;
    if (t > 256) t = 256;
    int ar = (int)((a >> 16) & 0xff), ag = (int)((a >> 8) & 0xff), ab = (int)(a & 0xff);
    int br = (int)((b >> 16) & 0xff), bg = (int)((b >> 8) & 0xff), bb = (int)(b & 0xff);
    int r = ar + (((br - ar) * t) >> 8);
    int g = ag + (((bg - ag) * t) >> 8);
    int bl = ab + (((bb - ab) * t) >> 8);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

/* ---------- primitives ---------- */
static void fill_rect(int x, int y, int w, int h, uint32_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    c |= 0xff000000u;
    for (int j = 0; j < h; j++) {
        uint32_t *row = &s_fb[(y + j) * SCREEN_W + x];
        for (int i = 0; i < w; i++) row[i] = c;
    }
}

static void fill_round_rect(int x, int y, int w, int h, int r, uint32_t c)
{
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { fill_rect(x, y, w, h, c); return; }
    for (int i = 0; i < r; i++) {
        int b = 2 * r - 2 * i - 1;
        int j = 0;
        while (j < r) {
            int a = 2 * r - 2 * j - 1;
            if (a * a + b * b <= 4 * r * r) break;
            j++;
        }
        fill_rect(x + j, y + i, w - 2 * j, 1, c);
        fill_rect(x + j, y + h - 1 - i, w - 2 * j, 1, c);
    }
    fill_rect(x, y + r, w, h - 2 * r, c);
}

static void fill_disc(int cx, int cy, int r, uint32_t c)
{
    if (r <= 0) return;
    c |= 0xff000000u;
    int rr = r * r + r / 2;
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= SCREEN_H) continue;
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= rr) dx++;
        int x0 = cx - dx, x1 = cx + dx;
        if (x0 < 0) x0 = 0;
        if (x1 > SCREEN_W - 1) x1 = SCREEN_W - 1;
        uint32_t *row = &s_fb[y * SCREEN_W];
        for (int x = x0; x <= x1; x++) row[x] = c;
    }
}

static void draw_coin(int cx, int cy, int r)
{
    fill_disc(cx, cy, r, C_COIN_EDGE);
    fill_disc(cx, cy, r - 1, C_COIN);
    fill_disc(cx, cy, r - 3 > 0 ? r - 3 : 1, C_COIN_IN);
    fill_disc(cx - r / 3, cy - r / 3, r / 4 > 0 ? r / 4 : 1, C_COIN_HI);
}

/* ---------- text ---------- */
static int text_w(const char *s, int scale)
{
    int n = 0;
    while (s[n]) n++;
    if (n == 0) return 0;
    return n * 6 * scale - scale;
}

static void draw_text(const char *s, int x, int y, int scale, uint32_t c)
{
    c |= 0xff000000u;
    for (int i = 0; s[i]; i++) {
        int g = glyph_index(s[i]);
        if (g >= 0) {
            for (int row = 0; row < 7; row++) {
                uint8_t bits = FONT[g][row];
                if (!bits) continue;
                int py = y + row * scale;
                for (int col = 0; col < 5; col++) {
                    if (!(bits & (0x10 >> col))) continue;
                    int px = x + col * scale;
                    if (scale == 1) {
                        if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H) s_fb[py * SCREEN_W + px] = c;
                    } else {
                        for (int sy = 0; sy < scale; sy++) {
                            int yy = py + sy;
                            if (yy < 0 || yy >= SCREEN_H) continue;
                            uint32_t *fr = &s_fb[yy * SCREEN_W];
                            for (int sx = 0; sx < scale; sx++) {
                                int xx = px + sx;
                                if (xx >= 0 && xx < SCREEN_W) fr[xx] = c;
                            }
                        }
                    }
                }
            }
        }
        x += 6 * scale;
    }
}

static void draw_text_c(const char *s, int cx, int y, int scale, uint32_t c)
{
    draw_text(s, cx - text_w(s, scale) / 2, y, scale, c);
}

static void draw_text_r(const char *s, int rx, int y, int scale, uint32_t c)
{
    draw_text(s, rx - text_w(s, scale), y, scale, c);
}

static void draw_text_c_sh(const char *s, int cx, int y, int scale, uint32_t c, uint32_t sh)
{
    int o = scale >= 3 ? 3 : (scale == 2 ? 2 : 1);
    draw_text_c(s, cx + o, y + o, scale, sh);
    draw_text_c(s, cx, y, scale, c);
}

static char *fmt_u(char *p, int v)
{
    char t[12];
    int n = 0;
    if (v < 0) v = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

static char *str_cat(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

/* ---------- palette tables ---------- */
typedef struct {
    uint32_t wall, dk, sign, sign_hi, counter, counter_dk, clerk;
    uint32_t item[3];
} ShopPal;

static const ShopPal SHOPS[SHOP_KINDS] = {
    /* TACOS */  { 0xf4c05a, 0xd99a3a, 0xa83a1e, 0xd0583a, 0x8a5a34, 0x6a4226, 0xfff1d8, { 0xe8502e, 0xffd23e, 0x6cc24a } },
    /* BOOKS */  { 0x9fc3f0, 0x7aa3d6, 0x2c4a8a, 0x4a6cb4, 0x6a4a34, 0x4a3224, 0xe8e2d0, { 0xd8483e, 0x2aa198, 0xe6b422 } },
    /* GAMES */  { 0xb39ae8, 0x9077cc, 0x4a2f8a, 0x6c50b4, 0x3a3550, 0x272338, 0xffe14a, { 0xff5c7a, 0x46d0e0, 0xffe14a } },
    /* PIZZA */  { 0xf2a48a, 0xd97f64, 0x8a2a1e, 0xb4483a, 0x7a4a30, 0x563220, 0xfff1d8, { 0xffcf4a, 0xe0483a, 0x6fbf4f } },
    /* FLOWERS */{ 0xf6b8d0, 0xe094b4, 0x7a2a5a, 0xa44c84, 0x5a7a4a, 0x3e5632, 0xffe8a0, { 0xe84a8a, 0xffd54a, 0xa86ae0 } },
    /* MUSIC */  { 0x8fd6d0, 0x6ab8b2, 0x1e5a6a, 0x34808e, 0x4a3a2a, 0x32261a, 0xf0f0f8, { 0x2a3a5a, 0xe8e8f0, 0xe0a030 } },
};

typedef struct {
    uint32_t wall, dk, rug;
} AptPal;

static const AptPal APTS[3] = {
    { 0xcfe6f6, 0xa9cbe4, 0x5a8fd0 },
    { 0xd8ecc8, 0xb2d2a0, 0x6aa85a },
    { 0xf6dcc0, 0xe0b896, 0xc8825a },
};

static const uint32_t SHIRTS[8] = {
    0xe8503e, 0x3a7bd5, 0x4fb85a, 0xf0a428, 0x9a5ac8, 0x2aa8a0, 0xe86a9a, 0xf2f2f2
};
static const uint32_t SKINS[4] = { 0xf2c79a, 0xe0a878, 0xc2854e, 0x8a5a3a };
static const uint32_t HAIRS[4] = { 0x3a2a1e, 0x1e1a16, 0x8a5a2a, 0xd8b060 };

/* ---------- background ---------- */
static void draw_sky_rows(int y0, int y1)
{
    for (int y = y0; y < y1; y++) fill_rect(0, y, SCREEN_W, 1, s_sky[y]);
}

static void draw_cloud(int cx, int cy)
{
    fill_disc(cx, cy, 9, 0xf6fbff);
    fill_disc(cx + 10, cy - 4, 11, 0xf6fbff);
    fill_disc(cx + 22, cy, 9, 0xf6fbff);
    fill_disc(cx + 11, cy + 4, 10, 0xf6fbff);
    fill_rect(cx - 8, cy + 3, 38, 6, 0xdceefb);
}

static void draw_sun(int cx, int cy, int r)
{
    fill_disc(cx, cy, r + 4, 0xffe9a8);
    fill_disc(cx, cy, r, 0xffd85a);
    fill_disc(cx - r / 3, cy - r / 3, r / 3, 0xfff6cc);
}

static void draw_clouds(uint32_t now, int y_base, int speed, int phase)
{
    int x = (int)((now / (uint32_t)speed + (uint32_t)phase) % 320u) - 40;
    draw_cloud(x, y_base);
    int x2 = (int)((now / (uint32_t)(speed + 40) + (uint32_t)phase + 170u) % 320u) - 40;
    draw_cloud(x2, y_base + 46);
}

/* ---------- people ---------- */
static void draw_person(int cx, int feet_y, uint32_t shirt, uint32_t skin, uint32_t hair)
{
    int hy = feet_y - 12;
    fill_disc(cx, hy - 1, 5, hair);
    fill_disc(cx, hy + 1, 4, skin);
    fill_rect(cx - 2, hy, 1, 1, 0x2a2018);
    fill_rect(cx + 1, hy, 1, 1, 0x2a2018);
    fill_rect(cx - 5, feet_y - 8, 10, 6, shirt);
    fill_rect(cx - 4, feet_y - 2, 3, 2, 0x2c3448);
    fill_rect(cx + 1, feet_y - 2, 3, 2, 0x2c3448);
}

/* ---------- floors ---------- */
static void draw_beam(int yt)
{
    fill_rect(0, yt + 41, SCREEN_W, 5, C_SLAB);
    fill_rect(0, yt + 41, SCREEN_W, 1, C_SLAB_HI);
    fill_rect(0, yt + 45, SCREEN_W, 1, C_SLAB_DK);
}

static void draw_floor_num(int f, int yt)
{
    char b[4];
    fmt_u(b, f);
    draw_text_r(b, 11, yt + 5, 1, C_FLOOR_NUM);
}

static void draw_room_base(int yt, uint32_t wall)
{
    fill_rect(ROOM_X0, yt, 2, 41, C_WALL_DK);
    fill_rect(ROOM_X0 + 2, yt, 202, 41, wall);
    fill_rect(SCREEN_W - 2, yt, 2, 41, C_WALL_DK);
}

static void draw_plate(const char *text, int yt, uint32_t bg, uint32_t fg)
{
    int w = text_w(text, 1) + 10;
    int x = ROOM_CX - w / 2;
    fill_round_rect(x, yt + 4, w, 13, 2, bg);
    fill_rect(x + 2, yt + 4, w - 4, 1, mix_rgb(bg, 0xffffff, 70));
    draw_text_c(text, ROOM_CX, yt + 7, 1, fg);
}

static void draw_lobby(int yt)
{
    draw_room_base(yt, 0xf4e0b0);
    fill_rect(ROOM_X0 + 2, yt + 31, 204, 10, 0xd9b878);
    fill_rect(ROOM_X0 + 2, yt + 31, 204, 1, 0xb89058);
    draw_plate("LOBBY", yt, 0x5a3a20, 0xffe2a0);
    /* door */
    fill_rect(113, yt + 15, 48, 26, 0x5a3a20);
    fill_rect(116, yt + 17, 42, 24, 0x8a5a34);
    fill_rect(122, yt + 20, 30, 10, 0xbfe8ff);
    fill_rect(122, yt + 20, 30, 1, 0x86b6dc);
    fill_rect(136, yt + 20, 2, 10, 0x8a5a34);
    fill_disc(152, yt + 32, 2, C_GOLD);
    fill_rect(110, yt + 38, 54, 3, 0xc8483a);
    /* plant */
    fill_disc(68, yt + 26, 6, 0x4fa84a);
    fill_disc(62, yt + 28, 4, 0x3f9142);
    fill_disc(74, yt + 28, 4, 0x3f9142);
    fill_rect(62, yt + 31, 13, 9, 0x9a5a34);
    fill_rect(61, yt + 31, 15, 2, 0xb87a4c);
    /* mailbox */
    fill_rect(190, yt + 23, 20, 17, 0x3a6ea8);
    fill_rect(190, yt + 23, 20, 2, 0x5a90cc);
    fill_rect(194, yt + 27, 12, 2, 0x1c3a60);
}

static void draw_shop(const Game *g, int f, int yt, uint32_t now)
{
    const ShopPal *p = &SHOPS[shop_index(f)];
    draw_room_base(yt, p->wall);
    fill_rect(ROOM_X0 + 2, yt + 39, 204, 2, p->dk);
    draw_plate(shop_name(f), yt, p->sign, C_CREAM);
    /* shelf with stock items */
    fill_rect(40, yt + 18, 64, 15, p->dk);
    for (int i = 0; i < STOCK_MAX; i++) {
        int x = 42 + i * 21;
        if (i < g->stock[f]) {
            uint32_t c = p->item[i];
            fill_rect(x, yt + 20, 18, 11, c);
            fill_rect(x, yt + 20, 18, 1, mix_rgb(c, 0xffffff, 130));
            fill_rect(x, yt + 20, 1, 11, mix_rgb(c, 0xffffff, 90));
            fill_rect(x, yt + 30, 18, 1, mix_rgb(c, 0x000000, 90));
        } else {
            fill_rect(x, yt + 20, 18, 11, mix_rgb(p->dk, 0x000000, 50));
            fill_rect(x, yt + 20, 18, 1, p->dk);
            fill_rect(x, yt + 30, 18, 1, mix_rgb(p->dk, 0xffffff, 40));
        }
    }
    fill_rect(40, yt + 32, 64, 3, p->counter);
    fill_rect(40, yt + 32, 64, 1, mix_rgb(p->counter, 0xffffff, 70));
    /* clerk peeks over the counter */
    draw_person(170, yt + 41, p->clerk, SKINS[(f / 2) % 4], HAIRS[(f / 2 + 1) % 4]);
    /* counter */
    fill_rect(112, yt + 30, 124, 3, mix_rgb(p->counter, 0xffffff, 60));
    fill_rect(114, yt + 33, 120, 8, p->counter);
    fill_rect(114, yt + 33, 120, 1, p->counter_dk);
    fill_rect(152, yt + 34, 2, 7, p->counter_dk);
    fill_rect(196, yt + 34, 2, 7, p->counter_dk);
    /* cash register */
    fill_rect(194, yt + 17, 26, 13, 0x566178);
    fill_rect(194, yt + 17, 26, 2, 0x76829a);
    fill_rect(198, yt + 20, 18, 6, 0x9fe8a0);
    fill_rect(198, yt + 27, 18, 2, 0x3c4558);
    /* empty shelf hint */
    if (g->stock[f] == 0 && ((now >> 8) & 1u)) {
        draw_text_c("EMPTY", ROOM_CX, yt + 20, 1, C_SHADOW);
        draw_text_c("EMPTY", ROOM_CX - 1, yt + 19, 1, C_RED);
    }
    if (g->flash_ms[f] > 0) {
        fill_rect(ROOM_X0 + 2, yt, 204, 2, C_FLASH);
        fill_rect(ROOM_X0 + 2, yt + 39, 204, 2, C_FLASH);
        fill_rect(ROOM_X0 + 2, yt, 2, 41, C_FLASH);
        fill_rect(SCREEN_W - 4, yt, 2, 41, C_FLASH);
    }
}

static void draw_window(int x, int yt)
{
    fill_rect(x, yt + 17, 30, 14, 0xffffff);
    fill_rect(x + 2, yt + 19, 26, 10, 0xa8dcff);
    fill_rect(x + 2, yt + 19, 26, 1, 0x86b6dc);
    fill_rect(x + 14, yt + 19, 2, 10, 0xffffff);
    fill_rect(x - 2, yt + 31, 34, 2, 0x9fb4cc);
}

static void draw_apt(const Game *g, int f, int yt)
{
    const AptPal *p = &APTS[((f - 3) / 2) % 3];
    draw_room_base(yt, p->wall);
    fill_rect(ROOM_X0 + 2, yt + 39, 204, 2, p->dk);
    char b[8];
    char *q = str_cat(b, "APT ");
    fmt_u(q, f);
    draw_plate(b, yt, 0x22304a, C_CREAM);
    draw_window(48, yt);
    draw_window(194, yt);
    /* plant */
    fill_disc(84, yt + 28, 5, 0x4fa84a);
    fill_disc(79, yt + 30, 3, 0x3f9142);
    fill_disc(89, yt + 30, 3, 0x3f9142);
    fill_rect(79, yt + 32, 11, 8, 0x9a5a34);
    fill_rect(78, yt + 32, 13, 2, 0xb87a4c);
    int n = g->residents[f];
    if (n == 0) {
        /* empty apartment: a small sofa */
        fill_round_rect(102, yt + 25, 42, 15, 3, mix_rgb(p->rug, 0xffffff, 60));
        fill_rect(104, yt + 31, 38, 8, p->rug);
        fill_rect(102, yt + 30, 4, 10, mix_rgb(p->rug, 0x000000, 60));
        fill_rect(140, yt + 30, 4, 10, mix_rgb(p->rug, 0x000000, 60));
    } else {
        for (int i = 0; i < n; i++) {
            int x = 108 + i * 30;
            draw_person(x, yt + 40, SHIRTS[(f / 2 + i) % 8], SKINS[(f + i * 3) % 4], HAIRS[(f / 2 + i * 2) % 4]);
        }
    }
    if (g->flash_ms[f] > 0) {
        fill_rect(ROOM_X0 + 2, yt, 204, 2, C_FLASH);
        fill_rect(ROOM_X0 + 2, yt + 39, 204, 2, C_FLASH);
        fill_rect(ROOM_X0 + 2, yt, 2, 41, C_FLASH);
        fill_rect(SCREEN_W - 4, yt, 2, 41, C_FLASH);
    }
}

static void draw_site(const Game *g, int nf, int yt)
{
    int can = g->coins >= floor_cost(nf);
    int flash = g->flash_ms[nf] > 0;
    uint32_t edge = flash ? C_RED : can ? 0x8fe0ffu : 0x5a7196u;
    fill_rect(ROOM_X0, yt, 2, 46, C_WALL_DK);
    fill_rect(SCREEN_W - 2, yt, 2, 46, C_WALL_DK);
    fill_rect(ROOM_X0 + 2, yt, 202, 46, 0x1c3252u);
    /* blueprint grid */
    for (int x = 52; x < 236; x += 16) fill_rect(x, yt, 1, 46, 0x24405fu);
    for (int y = yt + 8; y < yt + 46; y += 10) fill_rect(ROOM_X0 + 2, y, 202, 1, 0x24405fu);
    /* dashed outline */
    int bx = 38, bw = 198, by = yt + 3, bh = 39;
    for (int x = bx; x < bx + bw; x += 10) {
        int w = bx + bw - x;
        if (w > 6) w = 6;
        fill_rect(x, by, w, 2, edge);
        fill_rect(x, by + bh - 2, w, 2, edge);
    }
    for (int y = by; y < by + bh; y += 10) {
        int h = by + bh - y;
        if (h > 6) h = 6;
        fill_rect(bx, y, 2, h, edge);
        fill_rect(bx + bw - 2, y, 2, h, edge);
    }
    draw_text_c("BUILD", ROOM_CX, yt + 8, 1, can ? 0xcfeaffu : 0x8ea4c4u);
    char cs[8];
    fmt_u(cs, floor_cost(nf));
    int nw = text_w(cs, 2);
    int x0 = ROOM_CX - (14 + nw) / 2;
    draw_coin(x0 + 7, yt + 25, 7);
    draw_text(cs, x0 + 18, yt + 18, 2, can ? C_GOLD : 0xb9a172u);
}

/* ---------- elevator ---------- */
static void draw_elevator(const Game *g)
{
    int cy = VIEW_BOTTOM + g->scroll - 23 - (((g->elev_y16 - 65536) * FLOOR_H) >> 16);
    int top = cy - 16;
    int open = g->elev_pause > 0;
    if (top > VIEW_Y0) fill_rect(CAR_CX - 1, VIEW_Y0, 2, top - VIEW_Y0, C_CABLE);
    fill_round_rect(CAR_X - 1, top - 1, CAR_W + 2, 34, 4, 0x1a2233u);
    fill_round_rect(CAR_X, top, CAR_W, 32, 3, 0xdde6f4u);
    fill_rect(CAR_X + 3, top + 2, CAR_W - 6, 2, C_GOLD);
    if (open) {
        fill_rect(CAR_X + 2, top + 5, CAR_W - 4, 23, 0x1b2333u);
        if (g->elev_pass > 0) {
            draw_person(CAR_CX, top + 27, 0xe8503e, 0xf2c79a, 0x3a2a1e);
        } else {
            fill_rect(CAR_X + 2, top + 26, CAR_W - 4, 2, 0x3a4660u);
        }
    } else {
        for (int i = 0; i < 2; i++) {
            int x = CAR_X + 2 + i * 8;
            fill_rect(x, top + 5, 6, 23, 0xc3d4eeu);
            fill_rect(x, top + 8, 6, 8, 0xa8dcffu);
            fill_rect(x, top + 8, 6, 1, 0x86b6dcu);
        }
    }
    fill_rect(CAR_X + 2, top + 29, CAR_W - 4, 2, 0x8a97b0u);
}

/* ---------- popups ---------- */
static void draw_popups(const Game *g)
{
    static const uint32_t COLS[3] = { C_GOLD, 0xffffffu, C_RED };
    for (int i = 0; i < POPUP_N; i++) {
        const Popup *p = &g->popups[i];
        if (!p->active || p->age_ms >= POPUP_MS) continue;
        int yt = floor_screen_top(g, p->floor);
        int y = yt + 9 - (int)((uint32_t)p->age_ms * 16u / POPUP_MS);
        if (y < VIEW_Y0 + 2 || y > VIEW_BOTTOM - 11) continue;
        uint32_t col = COLS[p->col < 3 ? p->col : 0];
        int w = text_w(p->text, 1);
        int x = ROOM_CX - w / 2;
        fill_round_rect(x - 4, y - 2, w + 8, 11, 3, col);          /* pill with a colored rim */
        fill_round_rect(x - 3, y - 1, w + 6, 9, 2, 0x1c2438u);
        draw_text(p->text, x, y, 1, col);
    }
}

/* ---------- HUD and bottom bar ---------- */
static void draw_hud(const Game *g)
{
    fill_rect(0, 0, SCREEN_W, 30, C_HUD);
    fill_rect(0, 29, SCREEN_W, 1, C_HUD_EDGE);
    draw_coin(14, 15, 8);
    char b[16];
    fmt_u(b, g->coins);
    draw_text(b, 29, 9, 2, C_GOLD_SH);
    draw_text(b, 28, 8, 2, C_GOLD);
    char r[16];
    char *q = str_cat(r, "FLOOR ");
    fmt_u(q, g->floors);
    draw_text_r(r, 233, 6, 1, C_CREAM);
    q = str_cat(r, "POP ");
    fmt_u(q, game_pop(g));
    draw_text_r(r, 233, 17, 1, C_SKYTEXT);
}

static void draw_bar(const Game *g)
{
    fill_rect(0, VIEW_BOTTOM, SCREEN_W, SCREEN_H - VIEW_BOTTOM, C_HUD);
    fill_rect(0, VIEW_BOTTOM, SCREEN_W, 1, C_HUD_EDGE);
    if (g->floors >= MAX_FLOORS) {
        draw_text_c("TOWER FULL!", SCREEN_W / 2, 405, 1, C_GOLD);
        draw_text_c("KEEP SELLING AND STACK COINS", SCREEN_W / 2, 418, 1, 0x9fb4d8u);
    } else {
        draw_text_c("TAP SHOP: SELL OR RESTOCK", SCREEN_W / 2, 405, 1, C_CREAM);
        draw_text_c("TAP BLUEPRINT: BUILD  -  DRAG: SCROLL", SCREEN_W / 2, 418, 1, 0x9fb4d8u);
    }
}

/* ---------- play scene ---------- */
static void draw_play(const Game *g, uint32_t now)
{
    draw_sky_rows(VIEW_Y0, VIEW_BOTTOM);
    draw_sun(204, 58, 11);
    draw_clouds(now, 46, 130, 10);
    /* shaft */
    fill_rect(0, VIEW_Y0, ROOM_X0, VIEW_BOTTOM - VIEW_Y0, C_SHAFT);
    fill_rect(2, VIEW_Y0, 2, VIEW_BOTTOM - VIEW_Y0, C_RAIL);
    fill_rect(31, VIEW_Y0, 3, VIEW_BOTTOM - VIEW_Y0, 0x2c3750u);
    for (int f = 1; f <= g->floors; f++) {
        int yt = floor_screen_top(g, f);
        if (yt + FLOOR_H <= VIEW_Y0 || yt >= VIEW_BOTTOM) continue;
        draw_floor_num(f, yt);
        int k = floor_kind(f);
        if (k == FT_LOBBY) draw_lobby(yt);
        else if (k == FT_SHOP) draw_shop(g, f, yt, now);
        else draw_apt(g, f, yt);
        draw_beam(yt);
    }
    if (g->floors < MAX_FLOORS) {
        int yt = floor_screen_top(g, g->floors + 1);
        if (yt + FLOOR_H > VIEW_Y0 && yt < VIEW_BOTTOM) draw_site(g, g->floors + 1, yt);
    }
    draw_elevator(g);
    draw_popups(g);
    draw_hud(g);
    draw_bar(g);
}

/* ---------- title screen ---------- */
static void draw_mini_tower(void)
{
    const int TX = 64, TW = 112, SX = 18;     /* tower left x, width, shaft width */
    const int TY = 124, FH = 34;              /* roof y, mini floor height */
    /* roof */
    fill_rect(TX - 4, TY, TW + 8, 5, 0x6288c0u);
    fill_rect(TX - 4, TY, TW + 8, 1, 0x8fb4e8u);
    /* shaft background */
    fill_rect(TX, TY + 5, SX, FH * 3, C_SHAFT);
    fill_rect(TX + 2, TY + 5, 1, FH * 3, C_RAIL);
    fill_rect(TX + SX - 3, TY + 5, 2, FH * 3, C_RAIL);
    int x0 = TX + SX, w = TW - SX, cx = x0 + w / 2;
    for (int i = 0; i < 3; i++) {
        int yt = TY + 5 + i * FH;
        /* slab between floors */
        if (i < 2) fill_rect(TX, yt + FH - 3, TW, 3, C_SLAB);
    }
    /* floor 3 (top): apartment */
    {
        int yt = TY + 5;
        fill_rect(x0, yt, w, FH - 3, APTS[0].wall);
        fill_rect(x0 + 6, yt + 6, 22, 11, 0xffffff);
        fill_rect(x0 + 8, yt + 8, 18, 7, 0xa8dcff);
        draw_person(x0 + 24, yt + FH - 3, SHIRTS[0], SKINS[0], HAIRS[0]);
        draw_person(x0 + 44, yt + FH - 3, SHIRTS[3], SKINS[1], HAIRS[2]);
        fill_rect(x0 + w - 22, yt + 8, 14, 10, 0xffffff);
        fill_rect(x0 + w - 20, yt + 10, 10, 6, 0xa8dcff);
    }
    /* floor 2: GAMES shop */
    {
        int yt = TY + 5 + FH;
        const ShopPal *p = &SHOPS[2];
        fill_rect(x0, yt, w, FH - 3, p->wall);
        int sw = text_w("GAMES", 1) + 8;
        fill_round_rect(cx - sw / 2, yt + 2, sw, 11, 2, p->sign);
        draw_text_c("GAMES", cx, yt + 4, 1, C_CREAM);
        for (int i = 0; i < 3; i++) {
            fill_rect(x0 + 6 + i * 12, yt + 16, 9, 9, p->item[i]);
            fill_rect(x0 + 6 + i * 12, yt + 16, 9, 1, mix_rgb(p->item[i], 0xffffff, 130));
        }
        draw_person(x0 + 52, yt + FH - 3, p->clerk, SKINS[1], HAIRS[1]);
        fill_rect(x0 + 48, yt + 21, 46, 2, mix_rgb(p->counter, 0xffffff, 60));
        fill_rect(x0 + 50, yt + 23, 42, 8, p->counter);
        fill_rect(x0 + 74, yt + 15, 14, 7, 0x566178);
        fill_rect(x0 + 77, yt + 17, 8, 3, 0x9fe8a0);
    }
    /* floor 1: lobby */
    {
        int yt = TY + 5 + 2 * FH;
        fill_rect(x0, yt, w, FH, 0xf4e0b0);
        fill_rect(x0, yt + FH - 11, w, 8, 0xd9b878);
        int sw = text_w("LOBBY", 1) + 8;
        fill_round_rect(cx - sw / 2, yt + 2, sw, 11, 2, 0x5a3a20);
        draw_text_c("LOBBY", cx, yt + 4, 1, 0xffe2a0);
        fill_rect(cx - 8, yt + 14, 17, 17, 0x5a3a20);
        fill_rect(cx - 6, yt + 16, 13, 15, 0x8a5a34);
        fill_rect(cx - 4, yt + 18, 9, 6, 0xbfe8ff);
        fill_rect(cx - 18, yt + 26, 10, 5, 0x9a5a34);
        fill_disc(cx - 13, yt + 23, 4, 0x4fa84a);
    }
    /* base */
    fill_rect(TX - 4, TY + 5 + FH * 3, TW + 8, 4, C_WALL_DK);
    /* elevator car at floor 2 */
    {
        int cy = TY + 5 + FH + FH / 2;
        fill_rect(TX + SX / 2 - 1, TY + 5, 2, cy - 11 - (TY + 5), C_CABLE);
        fill_round_rect(TX + 3, cy - 11, SX - 6, 23, 3, 0x1a2233u);
        fill_round_rect(TX + 4, cy - 10, SX - 8, 21, 2, 0xdde6f4u);
        fill_rect(TX + 6, cy - 8, SX - 12, 2, C_GOLD);
        fill_rect(TX + 5, cy - 5, SX - 10, 13, 0x1b2333u);
        draw_person(TX + SX / 2, cy + 6, 0x3a7bd5, SKINS[0], HAIRS[0]);
    }
}

static void draw_title(const Game *g, uint32_t now)
{
    draw_sky_rows(0, SCREEN_H);
    draw_sun(30, 34, 11);
    draw_clouds(now, 34, 150, 40);
    /* skyline */
    static const uint8_t H[10] = { 46, 30, 58, 38, 66, 34, 52, 42, 60, 36 };
    for (int i = 0; i < 10; i++) {
        int x = i * 24, h = H[i];
        fill_rect(x, 366 - h, 24, h, 0x2c4c80u);
        for (int wy = 366 - h + 6; wy < 358; wy += 10)
            for (int wx = x + 4; wx < x + 21; wx += 8)
                fill_rect(wx, wy, 3, 4, 0x3e64a0u);
    }
    draw_text_c_sh("TINY", SCREEN_W / 2, 22, 5, C_GOLD, C_GOLD_SH);
    draw_text_c_sh("TOWER", SCREEN_W / 2, 64, 5, C_CREAM, 0x1c2a4a);
    draw_text_c_sh("FAN CLONE", SCREEN_W / 2, 108, 1, 0xd6e8ffu, 0x1c2a4a);
    draw_mini_tower();
    draw_coin(190, 146, 9);
    draw_coin(199, 176, 6);
    /* stats card */
    fill_round_rect(24, 250, 192, 62, 8, 0x3c527eu);
    fill_round_rect(25, 251, 190, 60, 7, 0x16223cu);
    draw_text_c("YOUR TOWER", SCREEN_W / 2, 257, 1, C_GOLD);
    char b[32];
    char *q = str_cat(b, "FLOOR ");
    q = fmt_u(q, g->floors);
    q = str_cat(q, "/16   POP ");
    fmt_u(q, game_pop(g));
    draw_text_c(b, SCREEN_W / 2, 271, 1, C_CREAM);
    q = str_cat(b, "COINS ");
    fmt_u(q, g->coins);
    draw_text_c(b, SCREEN_W / 2, 285, 1, 0x9fe8a0u);
    /* start button */
    int pulse = (int)((now >> 9) & 1u);
    fill_round_rect(40, 322, 160, 34, 12, 0x1e6a34u);
    fill_round_rect(41, 323, 158, 32, 11, pulse ? 0x3cc45eu : 0x2fa84eu);
    fill_rect(56, 326, 128, 2, pulse ? 0x9cf0acu : 0x86e89au);
    draw_text_c_sh("TAP TO PLAY", SCREEN_W / 2, 332, 2, 0xffffffu, 0x14501fu);
    /* hints panel */
    fill_rect(0, 366, SCREEN_W, SCREEN_H - 366, 0x14203au);
    fill_rect(0, 366, SCREEN_W, 1, C_HUD_EDGE);
    draw_text_c("TAP A SHOP: SELL OR RESTOCK", SCREEN_W / 2, 372, 1, 0xe6eefcu);
    draw_text_c("TAP THE BLUEPRINT: BUILD A FLOOR", SCREEN_W / 2, 384, 1, 0xc5d4eeu);
    draw_text_c("HOLD AND DRAG: SCROLL THE TOWER", SCREEN_W / 2, 396, 1, 0xc5d4eeu);
    draw_text_c("FAN CLONE - ORIGINAL CODE AND ART", SCREEN_W / 2, 412, 1, 0x7f95bcu);
}

/* ---------- public ---------- */
void draw_init(void)
{
    s_fb = hb_raw_fb();
    if (!s_init) {
        for (int y = 0; y < SCREEN_H; y++) {
            int t = y * 256 / (SCREEN_H - 1);
            s_sky[y] = mix_rgb(0x2b62c4u, 0xb6e2f8u, t);
        }
        s_init = 1;
    }
}

void draw_frame(const Game *g, uint32_t now_ms)
{
    if (!s_fb) draw_init();
    if (g->state == G_TITLE) draw_title(g, now_ms);
    else draw_play(g, now_ms);
}
