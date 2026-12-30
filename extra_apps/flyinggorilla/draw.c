/*
 * draw.c - Flying Gorilla (fan clone): all drawing into the 240x432 XRGB
 * framebuffer. Sky, sun, clouds, far hills, jungle canopy, scrolling ground,
 * mossy stone pillars, the flying gorilla, HUD, hit flash, the title screen
 * and the GAME OVER panel. Integer math only, no libm.
 */
#include "hb_raw_surface.h"
#include "game.h"
#include "draw.h"

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint32_t s_sky[SCREEN_H];
static int s_disc_ymax = SCREEN_H;       /* discs stop at this row (hills use GROUND_Y) */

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
#define C_FUR      0x3a3f4au
#define C_FUR_SH   0x2c313bu
#define C_BELLY    0x666e7cu
#define C_BELLY_HI 0x7b8492u
#define C_FACE     0xc9b29au
#define C_DARK     0x22262eu
#define C_NOSE     0x5a4636u
#define C_SCARF    0xe8483cu
#define C_SCARF_DK 0xb8322au
#define C_SHADOW   0x1a2c48u
#define C_GOLD     0xffd54au
#define C_PULSE_A  0xfff2b0u
#define C_PULSE_B  0xffc84au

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

/* ---------- primitives ----------
 * The *_a functions do the work: alpha 256 writes the color opaque (fast
 * path), a smaller alpha blends that much toward rgb. The short wrappers
 * name the two cases at every call site. */
#define OPAQUE 256

static void fill_rect_a(int x, int y, int w, int h, uint32_t rgb, int alpha)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    if (alpha >= OPAQUE) {
        uint32_t c = rgb | 0xff000000u;
        for (int j = 0; j < h; j++) {
            uint32_t *row = &s_fb[(y + j) * SCREEN_W + x];
            for (int i = 0; i < w; i++) row[i] = c;
        }
    } else {
        for (int j = 0; j < h; j++) {
            uint32_t *row = &s_fb[(y + j) * SCREEN_W + x];
            for (int i = 0; i < w; i++)
                row[i] = 0xff000000u | mix_rgb(row[i] & 0x00ffffffu, rgb, alpha);
        }
    }
}

static void fill_rect(int x, int y, int w, int h, uint32_t c)
{
    fill_rect_a(x, y, w, h, c, OPAQUE);
}

static void fill_rect_blend(int x, int y, int w, int h, uint32_t rgb, int alpha)
{
    fill_rect_a(x, y, w, h, rgb, alpha);
}

static void fill_disc_a(int cx, int cy, int r, uint32_t rgb, int alpha)
{
    if (r <= 0) return;
    int opaque = alpha >= OPAQUE;
    uint32_t c = rgb | 0xff000000u;
    int rr = r * r + r / 2;
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < 0) continue;
        if (y >= s_disc_ymax) break;
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= rr) dx++;
        int x0 = cx - dx, x1 = cx + dx;
        if (x0 < 0) x0 = 0;
        if (x1 > SCREEN_W - 1) x1 = SCREEN_W - 1;
        uint32_t *row = &s_fb[y * SCREEN_W];
        if (opaque) {
            for (int x = x0; x <= x1; x++) row[x] = c;
        } else {
            for (int x = x0; x <= x1; x++)
                row[x] = 0xff000000u | mix_rgb(row[x] & 0x00ffffffu, rgb, alpha);
        }
    }
}

static void fill_disc(int cx, int cy, int r, uint32_t c)
{
    fill_disc_a(cx, cy, r, c, OPAQUE);
}

/* straight line of discs; r is the half thickness in pixels (>= 1) */
static void thick_line(int x0, int y0, int x1, int y1, int r, uint32_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int steps = ax > ay ? ax : ay;
    if (r < 1) r = 1;
    if (steps < 1) { fill_disc(x0, y0, r, c); return; }
    for (int i = 0; i <= steps; i++) {
        int x = x0 + dx * i / steps;
        int y = y0 + dy * i / steps;
        fill_disc(x, y, r, c);
    }
}

/* ---------- text ---------- */
static int text_w(const char *s, int scale)
{
    int n = 0;
    while (s[n]) n++;
    if (!n) return 0;
    return (n * 6 - 1) * scale;
}

static void draw_text(const char *s, int x, int y, int scale, uint32_t c)
{
    c |= 0xff000000u;
    for (int i = 0; s[i]; i++) {
        int g = glyph_index(s[i]);
        if (g < 0) continue;
        for (int row = 0; row < 7; row++) {
            uint8_t bits = FONT[g][row];
            for (int col = 0; col < 5; col++) {
                if (!(bits & (0x10 >> col))) continue;
                fill_rect(x + (i * 6 + col) * scale, y + row * scale, scale, scale, c);
            }
        }
    }
}

static void draw_text_c_sh(const char *s, int cx, int y, int scale, uint32_t c, uint32_t sh)
{
    int x = cx - text_w(s, scale) / 2;
    draw_text(s, x + scale, y + scale, scale, sh);
    draw_text(s, x, y, scale, c);
}

static void fmt_plain(char *dst, int v)
{
    char tmp[12];
    int n = 0;
    if (v < 0) v = 0;
    if (v == 0) tmp[n++] = '0';
    while (v > 0 && n < 11) {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    }
    for (int i = 0; i < n; i++) dst[i] = tmp[n - 1 - i];
    dst[n] = 0;
}

/* ---------- the flying gorilla ----------
 * Drawn around its center (cx, cy). s is the scale in percent (100 = play
 * size, 190 = title hero). k is the wing stroke: +100 arms up, -100 arms
 * down, 0 glide. wave (-2..1) flutters the scarf. dead switches to limp
 * arms and closed eyes. */
#define GS(v, s)   (((v) * (s)) / 100)
#define GSR(r, s)  ((((r) * (s) + 50) / 100) > 0 ? (((r) * (s) + 50) / 100) : 1)

static void draw_gorilla(int cx, int cy, int s, int k, int wave, int dead)
{
    int arm = -(k * 9 * s) / 10000;          /* hand lift in pixels */
    int kick = (k * 2 * s) / 10000;
    int r1 = GSR(1, s), r2 = GSR(2, s), r3 = GSR(3, s), r4 = GSR(4, s);
    int r6 = GSR(6, s), r7 = GSR(7, s), r10 = GSR(10, s), r13 = GSR(13, s);

    /* far arm (behind the body), spread back */
    thick_line(cx + GS(-4, s), cy + GS(-3, s), cx + GS(-17, s), cy + GS(-4, s) + arm, r3, C_FUR_SH);
    fill_disc(cx + GS(-17, s), cy + GS(-4, s) + arm, r4, C_FUR_SH);
    /* legs tucked back, small kick with the wing stroke */
    thick_line(cx + GS(-3, s), cy + GS(11, s), cx + GS(-9, s), cy + GS(17, s) - kick, r3, C_FUR);
    fill_disc(cx + GS(-9, s), cy + GS(17, s) - kick, r3, C_FUR_SH);
    thick_line(cx + GS(5, s), cy + GS(11, s), cx + GS(10, s), cy + GS(17, s) - kick, r3, C_FUR);
    fill_disc(cx + GS(10, s), cy + GS(17, s) - kick, r3, C_FUR_SH);
    /* body and lighter belly */
    fill_disc(cx, cy + GS(1, s), r13 + 1, C_FUR_SH);
    fill_disc(cx, cy + GS(1, s), r13, C_FUR);
    fill_disc(cx + GS(3, s), cy + GS(3, s), r7, C_BELLY);
    fill_disc(cx + GS(4, s), cy + GS(2, s), r4, C_BELLY_HI);
    /* red scarf streaming behind the neck (under the head and arm) */
    thick_line(cx + GS(0, s), cy + GS(-6, s), cx + GS(-11, s), cy + GS(-4 + wave, s), r3, C_SCARF_DK);
    thick_line(cx + GS(1, s), cy + GS(-9, s), cx + GS(-15, s), cy + GS(-11 + wave * 2, s), r3, C_SCARF);
    /* head: outline, fur, ear */
    fill_disc(cx + GS(7, s), cy + GS(-10, s), r10 + 1, C_FUR_SH);
    fill_disc(cx + GS(7, s), cy + GS(-10, s), r10, C_FUR);
    fill_disc(cx + GS(-1, s), cy + GS(-12, s), r4, C_FUR_SH);
    fill_disc(cx + GS(-1, s), cy + GS(-12, s), r2, C_FACE);
    /* muzzle, nostrils, mouth */
    fill_disc(cx + GS(11, s), cy + GS(-5, s), r6, C_FACE);
    fill_disc(cx + GS(10, s), cy + GS(-4, s), r1, C_NOSE);
    fill_disc(cx + GS(13, s), cy + GS(-4, s), r1, C_NOSE);
    {
        int mw = GS(6, s), mh = GS(1, s);
        fill_rect(cx + GS(9, s), cy + GS(-2, s), mw < 2 ? 2 : mw, mh < 1 ? 1 : mh, C_NOSE);
    }
    /* brow and eyes */
    thick_line(cx + GS(4, s), cy + GS(-16, s), cx + GS(16, s), cy + GS(-16, s), r1, C_FUR_SH);
    if (dead) {
        fill_disc(cx + GS(8, s), cy + GS(-12, s), r1 + 1, C_DARK);
        fill_disc(cx + GS(14, s), cy + GS(-12, s), r1 + 1, C_DARK);
    } else {
        fill_disc(cx + GS(8, s), cy + GS(-12, s), r2, 0xffffffu);
        fill_disc(cx + GS(14, s), cy + GS(-12, s), r2, 0xffffffu);
        fill_disc(cx + GS(9, s), cy + GS(-12, s), r1, C_DARK);
        fill_disc(cx + GS(15, s), cy + GS(-12, s), r1, C_DARK);
    }
    /* near arm (in front), spread forward */
    thick_line(cx + GS(2, s), cy + GS(-2, s), cx + GS(16, s), cy + GS(-3, s) + arm, r3, C_FUR);
    fill_disc(cx + GS(16, s), cy + GS(-3, s) + arm, r4, C_FUR_SH);
    fill_disc(cx + GS(16, s), cy + GS(-3, s) + arm, r2, C_FUR);
}

/* ---------- animation helpers ---------- */
static int wing_phase(uint32_t ms)
{
    if (ms < 90u) return 100 - (int)(ms * 200u / 90u);           /* up -> down */
    if (ms < FLAP_ANIM_MS) return -100 + (int)((ms - 90u) * 100u / (FLAP_ANIM_MS - 90u));
    return 0;                                                     /* glide */
}

static int scarf_wave(uint32_t now)
{
    uint32_t t = (now / 85u) % 8u;
    return (int)(t < 4u ? t : 7u - t) - 2;
}

static uint32_t pulse_color(uint32_t now)
{
    return (now % 900u) < 450u ? C_PULSE_A : C_PULSE_B;
}

/* ---------- scenery ---------- */
static void draw_sky_fill(void)
{
    /* the ground strip paints rows GROUND_Y..SCREEN_H-1 later */
    for (int y = 0; y < GROUND_Y; y++) {
        uint32_t *row = &s_fb[y * SCREEN_W];
        uint32_t c = s_sky[y] | 0xff000000u;
        for (int x = 0; x < SCREEN_W; x++) row[x] = c;
    }
}

static void draw_cloud(int cx, int cy)
{
    fill_disc(cx, cy + 4, 11, 0xe8f5ffu);
    fill_disc(cx + 13, cy, 13, 0xf8fcffu);
    fill_disc(cx + 28, cy + 4, 11, 0xf8fcffu);
    fill_disc(cx + 14, cy + 6, 11, 0xf8fcffu);
    fill_disc(cx, cy + 2, 9, 0xf8fcffu);
    fill_rect(cx - 5, cy + 8, 44, 6, 0xe8f5ffu);
}

static void draw_hills(int off)
{
    /* rolling far hills in soft blue-green; off = 0..95. Only the part above
       the ground shows, so the discs stop at GROUND_Y. */
    s_disc_ymax = GROUND_Y;
    for (int k = -1; k < 4; k++) {
        int cx = k * 96 - off + 48;
        int r = (k & 1) ? 58 : 80;
        fill_disc(cx, GROUND_Y + 22, r, 0x86b6dcu);
        fill_disc(cx + 10, GROUND_Y + 22, r - 18, 0x9ac4e4u);
    }
    s_disc_ymax = SCREEN_H;
}

static void draw_canopy(int off)
{
    /* jungle tree crowns along the horizon; off = 0..55 (k = -1 is off screen) */
    for (int k = 0; k < 6; k++) {
        int cx = k * 56 - off + 20;
        fill_rect(cx - 3, GROUND_Y - 26, 7, 26, 0x2f6a3au);
        fill_disc(cx, GROUND_Y - 32, 17, 0x2f8f52u);
        fill_disc(cx - 10, GROUND_Y - 24, 12, 0x2f8f52u);
        fill_disc(cx + 10, GROUND_Y - 24, 12, 0x2f8f52u);
        fill_disc(cx - 3, GROUND_Y - 38, 11, 0x3fa862u);
        fill_disc(cx + 6, GROUND_Y - 32, 8, 0x3fa862u);
    }
}

static void draw_ground(int off)
{
    /* dirt: dark base, then the light tile halves and pebbles; off = 0..23 */
    fill_rect(0, GROUND_Y + 8, SCREEN_W, SCREEN_H - GROUND_Y - 8, 0x8a5c2cu);
    for (int i = -1; i < 12; i++) {
        int x = i * 24 - off;
        fill_rect(x + 12, GROUND_Y + 8, 12, SCREEN_H - GROUND_Y - 8, 0x9a6a34u);
        fill_disc(x + 18, GROUND_Y + 22, 2, 0x7a4e24u);
        fill_disc(x + 6, GROUND_Y + 34, 2, 0x7a4e24u);
    }
    /* grass top with moving tufts */
    fill_rect(0, GROUND_Y, SCREEN_W, 8, 0x4fae48u);
    fill_rect(0, GROUND_Y, SCREEN_W, 2, 0x7bd660u);
    fill_rect(0, GROUND_Y + 7, SCREEN_W, 1, 0x2f7a3cu);
    for (int i = -1; i < 12; i++) {
        int x = i * 24 - off;
        fill_rect(x + 14, GROUND_Y - 3, 2, 4, 0x3fa862u);
        fill_rect(x + 19, GROUND_Y - 2, 2, 3, 0x3fa862u);
    }
}

/* ---------- obstacles ---------- */
static void draw_pillar_part(int x, int y0, int y1, int moss_bottom)
{
    if (y1 <= y0) return;
    /* stone body with highlight and shade bands */
    fill_rect(x, y0, PILLAR_W, y1 - y0, 0x9a8a6au);
    fill_rect(x, y0, 5, y1 - y0, 0xb8a888u);
    fill_rect(x + 5, y0, 1, y1 - y0, 0x8a7c5eu);
    fill_rect(x + PILLAR_W - 6, y0, 6, y1 - y0, 0x7c6e52u);
    /* mortar lines on fixed rows so they stay put while the pillar scrolls */
    for (int yy = ((y0 + 17) / 18) * 18; yy < y1 - 1; yy += 18) {
        if (yy - y0 < 8 || y1 - yy < 12) continue;
        fill_rect(x + 6, yy, PILLAR_W - 12, 1, 0x7c6e52u);
    }
    /* carved green gem near the gap edge */
    {
        int gy = moss_bottom ? y1 - 25 : y0 + 23;
        if (gy > y0 + 9 && gy < y1 - 13) {
            fill_disc(x + PILLAR_W / 2, gy, 5, 0x6e6048u);
            fill_disc(x + PILLAR_W / 2, gy, 3, 0x4fae48u);
            fill_disc(x + PILLAR_W / 2 - 1, gy - 1, 1, 0x7bd660u);
        }
    }
    /* leafy moss cap on the gap edge */
    if (moss_bottom) {
        fill_rect(x - 2, y1 - 8, PILLAR_W + 4, 8, 0x4fae48u);
        fill_rect(x - 2, y1 - 8, PILLAR_W + 4, 2, 0x7bd660u);
        fill_disc(x + 6, y1 - 8, 6, 0x4fae48u);
        fill_disc(x + PILLAR_W - 8, y1 - 7, 5, 0x4fae48u);
        fill_disc(x + 6, y1 - 10, 2, 0x7bd660u);
        fill_disc(x + PILLAR_W - 10, y1 - 9, 2, 0x7bd660u);
    } else {
        fill_rect(x - 2, y0, PILLAR_W + 4, 8, 0x4fae48u);
        fill_rect(x - 2, y0, PILLAR_W + 4, 2, 0x7bd660u);
        fill_disc(x + 6, y0 + 2, 6, 0x4fae48u);
        fill_disc(x + PILLAR_W - 8, y0 + 3, 5, 0x4fae48u);
        fill_disc(x + 8, y0, 2, 0x7bd660u);
    }
}

static void draw_obstacle(const FgObstacle *o)
{
    int x = (int)(o->x + 0.5f);
    if (x > SCREEN_W + 4 || x + PILLAR_W < -4) return;
    int top = (int)(o->gap_y - o->gap * 0.5f + 0.5f);
    int bot = (int)(o->gap_y + o->gap * 0.5f + 0.5f);
    draw_pillar_part(x, -8, top, 1);
    draw_pillar_part(x, bot, GROUND_Y, 0);
}

/* ---------- backdrop, HUD, panels ---------- */
static void draw_backdrop(const FgGame *g)
{
    draw_sky_fill();
    fill_disc(200, 88, 26, 0xfff0a8u);
    fill_disc(200, 88, 20, 0xffd854u);
    int sc = (int)g->scroll;
    {
        int off = (sc / 9) % 320;                    /* wrap here so the operand stays positive */
        static const int CL[3][2] = { { 40, 56 }, { 168, 92 }, { 104, 132 } };
        for (int i = 0; i < 3; i++) {
            int x = (CL[i][0] - off + 1200) % 320 - 40;
            draw_cloud(x, CL[i][1]);
        }
    }
    draw_hills((sc / 5) % 96);
    draw_canopy(((sc * 2) / 5) % 56);
    draw_ground(sc % 24);
}

static void draw_hud(const FgGame *g)
{
    char b[24];
    fmt_plain(b, g->score);
    draw_text_c_sh(b, 120, 24, 3, 0xffffffu, C_SHADOW);
    b[0] = 'B'; b[1] = 'E'; b[2] = 'S'; b[3] = 'T'; b[4] = ' ';
    fmt_plain(b + 5, g->best);
    draw_text(b, 7, 9, 1, C_SHADOW);
    draw_text(b, 6, 8, 1, 0xffe9a8u);
}

static void draw_dead_panel(const FgGame *g, uint32_t now)
{
    fill_rect_blend(44, 122, 152, 196, 0x101c34u, 205);
    fill_rect_blend(44, 122, 152, 2, 0xffd23au, 230);
    fill_rect_blend(44, 316, 152, 2, 0xffd23au, 230);
    fill_rect_blend(44, 122, 2, 196, 0xffd23au, 230);
    fill_rect_blend(194, 122, 2, 196, 0xffd23au, 230);
    draw_text_c_sh("GAME OVER", 120, 136, 2, C_GOLD, C_SHADOW);
    char b[24];
    fmt_plain(b, g->score);
    draw_text_c_sh(b, 120, 164, 4, 0xffffffu, C_SHADOW);
    b[0] = 'B'; b[1] = 'E'; b[2] = 'S'; b[3] = 'T'; b[4] = ' ';
    fmt_plain(b + 5, g->best);
    draw_text_c_sh(b, 120, 204, 1, 0xbfe8ffu, C_SHADOW);
    if (g->new_best) {
        uint32_t ph = (now / 350u) & 1u;
        draw_text_c_sh("NEW BEST!", 120, 218, 2, ph ? 0xffe066u : 0xff8a5au, C_SHADOW);
    }
    draw_text_c_sh("TAP TO RETRY", 120, 288, 2, pulse_color(now), C_SHADOW);
}

static void draw_title(const FgGame *g, uint32_t now)
{
    draw_backdrop(g);
    /* hero gorilla flaps once every 800 ms while bobbing */
    uint32_t ph = now % 800u;
    int k = ph < FLAP_ANIM_MS ? wing_phase(ph) : 0;
    uint32_t bt = (now / 12u) % 8u;
    int bob = (int)(bt < 4u ? bt : 7u - bt) - 2;
    draw_gorilla(100, 206 + bob, 190, k, scarf_wave(now), 0);
    draw_text_c_sh("FLYING", 120, 14, 2, C_GOLD, C_SHADOW);
    draw_text_c_sh("GORILLA", 120, 31, 3, 0xffffffu, C_SHADOW);
    draw_text_c_sh("TAP TO FLAP", 120, 298, 2, pulse_color(now), C_SHADOW);
    char b[24];
    b[0] = 'B'; b[1] = 'E'; b[2] = 'S'; b[3] = 'T'; b[4] = ' ';
    fmt_plain(b + 5, g->best);
    draw_text_c_sh(b, 120, 320, 1, 0xffe9a8u, C_SHADOW);
    draw_text_c_sh("FAN CLONE - ORIGINAL CODE AND ART", 120, 418, 1, 0xd6ecffu, C_SHADOW);
}

/* ---------- frame ---------- */
void draw_init(void)
{
    s_fb = hb_raw_fb();
    for (int y = 0; y < SCREEN_H; y++) {
        int t = y * 256 / 300;
        if (t > 256) t = 256;
        s_sky[y] = mix_rgb(0x2f7fe0u, 0xbfe6ffu, t);
    }
}

void draw_frame(const FgGame *g, uint32_t now_ms)
{
    if (!s_fb) s_fb = hb_raw_fb();
    if (!s_fb) return;
    if (g->state == G_TITLE) {
        draw_title(g, now_ms);
        return;
    }
    draw_backdrop(g);
    for (int i = 0; i < MAX_OBST; i++)
        if (g->ob[i].active) draw_obstacle(&g->ob[i]);
    int cy = (int)(g->gy + 0.5f);
    int wave = scarf_wave(now_ms);
    if (g->state == G_PLAY) {
        draw_gorilla(GORILLA_X, cy, 100, wing_phase(g->flap_ms), wave, 0);
    } else {
        draw_gorilla(GORILLA_X, cy, 100, -35, wave, 1);
    }
    if (g->state == G_PLAY || g->dead_ms < DEAD_PANEL_MS) draw_hud(g);
    if (g->flash_ms > 0) {
        int a = (int)(g->flash_ms * 150u / HIT_FLASH_MS);
        fill_rect_blend(0, 0, SCREEN_W, SCREEN_H, 0xffffffu, a);
    }
    if (g->state == G_DEAD && g->dead_ms >= DEAD_PANEL_MS) draw_dead_panel(g, now_ms);
}
