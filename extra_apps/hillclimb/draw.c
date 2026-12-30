/*
 * draw.c - Hill Climb (fan clone): all drawing into the 240x432 XRGB
 * framebuffer. Sky, sun, clouds and two ridge layers scroll with parallax;
 * the foreground is the heightfield terrain with grass, grass edge, banded
 * dirt and pebbles; the car is a small red jeep made from polygons, discs
 * and lines. Pure integer math.
 */
#include "hb_raw_surface.h"
#include "layout.h"
#include "draw.h"

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint32_t s_sky[432];
static int16_t s_ridge1[512], s_ridge2[512];
static uint8_t s_init;
static int16_t s_gy[240];            /* terrain screen y per column this frame */
static int32_t s_wx4[240];           /* world x / 16 per column this frame */
static uint32_t s_key[8];
static int s_have_key;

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
#define C_RIDGE1     0xa7cfe9u
#define C_RIDGE2     0x8bbfddu
#define C_GRASS_HI   0x8ce66cu
#define C_GRASS      0x5cc74fu
#define C_GRASS_DK   0x3fa03fu
#define C_GRASS_EDGE 0x2c7a36u
#define C_DIRT_L     0xc27b4bu
#define C_DIRT_A     0xa9633cu
#define C_DIRT_B     0x9b5935u
#define C_DIRT_DA    0x824a2fu
#define C_DIRT_DB    0x77432bu
#define C_PEBBLE     0x6c3c27u
#define C_CREAM      0xfff6e0u
#define C_DIM        0xb9c9deu
#define C_AMBER      0xffd54au
#define C_AMBER_DK   0xa86a1cu
#define C_SHADOW     0x0a1322u
#define C_CAR        0xe23b2eu
#define C_CAR_DK     0xa8261eu
#define C_CAR_HI     0xff6a52u
#define C_TIRE       0x23242cu
#define C_RIM        0x566173u
#define C_HUB        0xe6ebf2u
#define C_COIN_EDGE  0xe39a14u
#define C_COIN       0xffc832u
#define C_COIN_IN    0xffdf62u
#define C_COIN_HI    0xfff6c8u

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
    if (x + w > 240) w = 240 - x;
    if (y + h > 432) h = 432 - y;
    if (w <= 0 || h <= 0) return;
    c |= 0xff000000u;
    for (int j = 0; j < h; j++) {
        uint32_t *row = &s_fb[(y + j) * 240 + x];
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
    int rr = r * r + r / 2;                  /* dx^2 + dy^2 <= rr gives a nicer edge */
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= 432) continue;
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= rr) dx++;
        int x0 = cx - dx, x1 = cx + dx;
        if (x0 < 0) x0 = 0;
        if (x1 > 239) x1 = 239;
        uint32_t *row = &s_fb[y * 240];
        for (int x = x0; x <= x1; x++) row[x] = c;
    }
}

/* convex polygon fill (scanline, any winding) */
static void fill_poly(const int *xs, const int *ys, int n, uint32_t c)
{
    int ymin = ys[0], ymax = ys[0];
    for (int i = 1; i < n; i++) {
        if (ys[i] < ymin) ymin = ys[i];
        if (ys[i] > ymax) ymax = ys[i];
    }
    if (ymin < 0) ymin = 0;
    if (ymax > 431) ymax = 431;
    c |= 0xff000000u;
    for (int y = ymin; y <= ymax; y++) {
        int lo = 100000, hi = -100000;
        for (int i = 0; i < n; i++) {
            int j = i + 1 == n ? 0 : i + 1;
            int ya = ys[i], yb = ys[j];
            if (ya == yb) continue;
            if ((y < ya && y < yb) || (y > ya && y > yb)) continue;
            int xa = xs[i], xb = xs[j];
            int x = xa + ((xb - xa) * (y - ya)) / (yb - ya);
            if (x < lo) lo = x;
            if (x > hi) hi = x;
        }
        if (lo > hi) continue;
        if (lo < 0) lo = 0;
        if (hi > 239) hi = 239;
        uint32_t *row = &s_fb[y * 240];
        for (int x = lo; x <= hi; x++) row[x] = c;
    }
}

static void draw_line(int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    int err = dx - dy;
    c |= 0xff000000u;
    for (;;) {
        if (x0 >= 0 && x0 < 240 && y0 >= 0 && y0 < 432) s_fb[y0 * 240 + x0] = c;
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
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
                        if (px >= 0 && px < 240 && py >= 0 && py < 432) s_fb[py * 240 + px] = c;
                    } else {
                        for (int sy = 0; sy < scale; sy++) {
                            int yy = py + sy;
                            if (yy < 0 || yy >= 432) continue;
                            uint32_t *fr = &s_fb[yy * 240];
                            for (int sx = 0; sx < scale; sx++) {
                                int xx = px + sx;
                                if (xx >= 0 && xx < 240) fr[xx] = c;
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

/* "123 M" */
static void meters_str(char *out, int m)
{
    char *p = fmt_u(out, m);
    p[0] = ' ';
    p[1] = 'M';
    p[2] = 0;
}

/* ---------- background pieces ---------- */
static uint32_t h32(uint32_t x, uint32_t s)
{
    uint32_t h = x * 0x9e3779b1u ^ (s * 0x85ebca6bu);
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

/* seamless value-noise ridge: 512 samples, `cells` cells per loop */
static void build_ridge(int16_t *out, int cells, int amp_px, uint32_t salt)
{
    int len = 512 / cells;
    int shift = 0;
    while ((1 << shift) < len) shift++;
    for (int i = 0; i < 512; i++) {
        int n = i >> shift;
        int f = i & (len - 1);
        int64_t fq = (int64_t)f * 65536 / len;
        int64_t f2 = (fq * fq) >> 16;
        int64_t sm = 3 * f2 - 2 * ((f2 * fq) >> 16);
        int v0 = (int)(h32((uint32_t)n & (uint32_t)(cells - 1), salt) & 0xffffu);
        int v1 = (int)(h32((uint32_t)(n + 1) & (uint32_t)(cells - 1), salt) & 0xffffu);
        int64_t v = v0 + (((int64_t)(v1 - v0) * sm) >> 16);
        out[i] = (int16_t)((v * amp_px) >> 16);
    }
}

static void build_background(void)
{
    for (int y = 0; y < 432; y++) {
        uint32_t c;
        if (y < 250) c = mix_rgb(0x2f86dd, 0xaee2fa, (y * 256) / 250);
        else c = mix_rgb(0xaee2fa, 0xd8f3ff, ((y - 250) * 256) / 182);
        s_sky[y] = c | 0xff000000u;
    }
    /* two ridge layers: sums of two value-noise scales each */
    static int16_t t1[512], t2[512];
    build_ridge(t1, 16, 40, 0x11u);
    build_ridge(t2, 32, 14, 0x22u);
    for (int i = 0; i < 512; i++) s_ridge1[i] = (int16_t)(t1[i] + t2[i]);
    build_ridge(t1, 12 * 2, 32, 0x33u);
    build_ridge(t2, 32, 12, 0x44u);
    for (int i = 0; i < 512; i++) s_ridge2[i] = (int16_t)(t1[i] + t2[i]);
    s_init = 1;
}

static void draw_sun(const Game *g)
{
    /* on the title screen the sun sits lower, clear of the logo text */
    int cx = g->state == G_TITLE ? 208 : 194;
    int cy = g->state == G_TITLE ? 100 : 54;
    fill_disc(cx, cy, 25, 0xfff3b8);
    fill_disc(cx, cy, 17, 0xffe15c);
}

static void draw_cloud(int x, int y, int w)
{
    fill_round_rect(x + 4, y + 10, w - 8, 12, 6, 0xd6ecfa);
    fill_disc(x + 14, y + 12, 10, 0xffffff);
    fill_disc(x + w / 2, y + 6, 13, 0xffffff);
    fill_disc(x + w - 15, y + 12, 9, 0xffffff);
    fill_round_rect(x + 8, y + 10, w - 16, 9, 4, 0xffffff);
}

static void draw_clouds(fx cam_x)
{
    int off = (int)((fmul(cam_x, FX(0.16)) >> 16) % 780);
    if (off < 0) off += 780;
    static const int8_t CW[4] = { 62, 46, 70, 52 };
    for (int k = 0; k < 4; k++) {
        int x = k * 195 + 30 - off;
        x %= 780;
        if (x < 0) x += 780;
        x -= 90;
        int y = 34 + ((k * 53) % 66);
        if (x > -90 && x < 240) draw_cloud(x, y, CW[k]);
    }
}

/* ---------- scene: sky, hills, terrain, pebbles ---------- */
/* One pass per column: sky above the hill line, the two ridge layers below it,
 * then the terrain with its grass, dirt bands and pebbles. Every pixel of the
 * scene is written exactly once (no layer paints over another). */
static void draw_scene(const Game *g)
{
    fx cam_x = g->cam_x, cam_y = g->cam_y;
    for (int x = 0; x < 240; x++) {
        fx wx = (fx)((uint32_t)cam_x + ((uint32_t)x << 16));
        int gy = (terrain_height(wx) - cam_y) >> 16;
        if (gy < -140) gy = -140;
        if (gy > 600) gy = 600;
        s_gy[x] = (int16_t)gy;
        s_wx4[x] = (int32_t)(wx >> 20);                  /* world x / 16 px */
    }
    int off1 = (int)((fmul(cam_x, FX(0.20)) >> 16) % 512);
    if (off1 < 0) off1 += 512;
    int off2 = (int)((fmul(cam_x, FX(0.42)) >> 16) % 512);
    if (off2 < 0) off2 += 512;
    for (int x = 0; x < 240; x++) {
        int gy = s_gy[x];                                /* terrain top (may be off screen) */
        int gyl = gy < 0 ? 0 : (gy > 432 ? 432 : gy);    /* first terrain row on screen */
        int t1 = 300 - s_ridge1[(off1 + x) & 511];
        int t2 = 326 - s_ridge2[(off2 + x) & 511];
        if (t1 < 0) t1 = 0; else if (t1 > 432) t1 = 432;
        if (t2 < 0) t2 = 0; else if (t2 > 432) t2 = 432;
        int top = t1 < t2 ? t1 : t2;
        if (top > gyl) top = gyl;
        int y = 0;
        for (; y < top; y++) s_fb[y * 240 + x] = s_sky[y];
        if (t1 < t2) {                                   /* ridge 1 shows above ridge 2 */
            int e = t2 < gyl ? t2 : gyl;
            for (; y < e; y++) s_fb[y * 240 + x] = C_RIDGE1;
        }
        if (t2 < gyl) {
            for (; y < gyl; y++) s_fb[y * 240 + x] = C_RIDGE2;
        }
        for (; y < 432; y++) {
            int d = y - gy;
            uint32_t c;
            if (d == 0) c = C_GRASS_HI;
            else if (d <= 4) c = C_GRASS;
            else if (d <= 6) c = C_GRASS_DK;
            else if (d <= 8) c = C_GRASS_EDGE;
            else {
                int dd = d - 8;
                if (dd < 6) c = C_DIRT_L;
                else {
                    int band = dd >> 4;
                    int stripe = (s_wx4[x] + band) & 1;
                    c = dd > 96 ? (stripe ? C_DIRT_DA : C_DIRT_DB) : (stripe ? C_DIRT_A : C_DIRT_B);
                }
            }
            s_fb[y * 240 + x] = c | 0xff000000u;
        }
    }
    /* pebbles: fixed to the dirt below the surface, one per 24 px column cell
       and 16 px depth row where the hash says so */
    int col0 = (int)((uint32_t)cam_x / (24u << 16)) - 1;
    for (int cx = col0; cx < col0 + 12; cx++) {
        fx wcx = (fx)((uint32_t)cx * (24u << 16));
        int sx0 = (int)(fx_diff(wcx, cam_x) >> 16);
        for (int row = 0; row < 18; row++) {
            uint32_t hs = h32((uint32_t)cx * 977u + (uint32_t)row * 131u, 0x77u);
            if (hs % 3u) continue;
            int sx = sx0 + (int)((hs >> 8) % 16u);
            if (sx < 0 || sx > 235) continue;
            int sy = s_gy[sx] + 26 + row * 16 + (int)((hs >> 16) % 8u);
            if (sy > s_gy[sx] + 24 && sy < 426) {
                fill_rect(sx, sy, 4, 3, C_PEBBLE);
                fill_rect(sx + 1, sy, 2, 1, 0x8a5136u);
            }
        }
    }
}

/* ---------- items ---------- */
static void draw_items(const Game *g, uint32_t now_ms)
{
    int cell = terrain_cell(g->car.x);
    int span = 9;                                        /* +-9 cells = +-288 px */
    for (int k = -span; k <= span; k++) {
        uint32_t cj = (uint32_t)(cell + k) & (ITEM_CELLS - 1);
        if ((g->taken[cj >> 3] >> (cj & 7u)) & 1) continue;
        int type = terrain_item_type((int32_t)cj);
        if (type == ITEM_NONE) continue;
        fx ix = (fx)(cj << 21);
        int sx = (int)(fx_diff(ix, g->cam_x) >> 16);
        if (sx < -16 || sx > 256) continue;
        int sy = (int)((terrain_item_y((int32_t)cj) - g->cam_y) >> 16);
        int bob = (int)((now_ms >> 7) + cj * 3u) & 7;
        static const int8_t BOB[8] = { 0, -1, -1, 0, 1, 1, 0, -1 };
        sy += BOB[bob];
        if (type == ITEM_COIN) {
            fill_disc(sx, sy, 8, C_COIN_EDGE);
            fill_disc(sx, sy, 6, C_COIN);
            fill_disc(sx - 1, sy - 1, 4, C_COIN_IN);
            fill_disc(sx - 2, sy - 2, 2, C_COIN_HI);
        } else {
            fill_round_rect(sx - 8, sy - 6, 16, 18, 3, 0x7e1b14);
            fill_round_rect(sx - 6, sy - 4, 12, 14, 2, 0xe03a2c);
            fill_rect(sx - 3, sy - 9, 6, 4, 0x7e1b14);
            fill_rect(sx - 3, sy - 9, 4, 2, 0xb32a20);
            fill_rect(sx - 1, sy - 2, 2, 8, 0xffffff);
            fill_rect(sx - 4, sy + 1, 8, 2, 0xffffff);
        }
    }
}

/* ---------- car ---------- */
/* local car coordinates: +x along the facing vector, +y up (roof side) */
static void car_pt(int cx, int cy, fx ux, fx uy, fx lx, fx ly, int *ox, int *oy)
{
    fx dx = fmul(ux, lx) + fmul(uy, ly);
    fx dy = fmul(uy, lx) - fmul(ux, ly);
    *ox = cx + (dx >> 16);
    *oy = cy + (dy >> 16);
}

static void car_poly(int cx, int cy, fx ux, fx uy, const int8_t *pts, int n, uint32_t c)
{
    int xs[8], ys[8];
    for (int i = 0; i < n; i++) {
        car_pt(cx, cy, ux, uy, FX(pts[i * 2]), FX(pts[i * 2 + 1]), &xs[i], &ys[i]);
    }
    fill_poly(xs, ys, n, c);
}

static void car_disc(int cx, int cy, fx ux, fx uy, fx lx, fx ly, int r, uint32_t c)
{
    int x, y;
    car_pt(cx, cy, ux, uy, lx, ly, &x, &y);
    fill_disc(x, y, r, c);
}

static void draw_wheel(int cx, int cy, uint32_t roll_idx)
{
    static const int8_t DX[16] = { 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38, 0, 38, 71, 92 };
    static const int8_t DY[16] = { 0, 38, 71, 92, 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38 };
    int i = (int)(roll_idx & 15u);
    int dx = DX[i], dy = DY[i];
    fill_disc(cx, cy, 10, 0x15161cu);
    fill_disc(cx, cy, 9, C_TIRE);
    fill_disc(cx, cy, 5, C_RIM);
    draw_line(cx - dx * 4 / 100, cy - dy * 4 / 100, cx + dx * 4 / 100, cy + dy * 4 / 100, 0x2c3340u);
    fill_disc(cx, cy, 2, C_HUB);
}

static void draw_car(const Game *g)
{
    const Car *c = &g->car;
    int sx = (int)(fx_diff(c->x, g->cam_x) >> 16);
    int sy = (int)((c->y - g->cam_y) >> 16);
    fx ux = c->ux, uy = c->uy;
    if (sx < -50 || sx > 290 || sy < -60 || sy > 480) return;

    /* shadow on the ground under the wheels */
    int gy1 = (terrain_height(c->x - FX(14)) - g->cam_y) >> 16;
    int gy2 = (terrain_height(c->x + FX(14)) - g->cam_y) >> 16;
    fill_round_rect(sx - 20, (gy1 < gy2 ? gy1 : gy2) - 1, 40, 4, 2, 0x1f4a2a);

    /* lower body: main red box with a sloped nose, dark sill */
    static const int8_t BODY[10] = { -22, 4, 24, 4, 24, 9, 19, 13, -22, 13 };
    static const int8_t SILL[8] = { -22, 4, 24, 4, 24, 6, -22, 6 };
    car_poly(sx, sy, ux, uy, BODY, 5, C_CAR);
    car_poly(sx, sy, ux, uy, SILL, 4, C_CAR_DK);
    /* cabin with window */
    static const int8_t CABIN[8] = { -13, 13, 8, 13, 3, 25, -9, 25 };
    static const int8_t WIN[8] = { -8, 15, 5, 15, 2, 23, -6, 23 };
    static const int8_t ROOF[8] = { -9, 25, 3, 25, 2, 26, -8, 26 };
    car_poly(sx, sy, ux, uy, CABIN, 4, 0xc9302au);
    car_poly(sx, sy, ux, uy, ROOF, 4, C_CAR_HI);
    car_poly(sx, sy, ux, uy, WIN, 4, 0xaee2ffu);
    /* white stripe and lights */
    static const int8_t STRIPE[8] = { -18, 8, -8, 8, -8, 10, -18, 10 };
    car_poly(sx, sy, ux, uy, STRIPE, 4, C_CREAM);
    car_disc(sx, sy, ux, uy, FX(21), FX(8), 2, 0xfff2a0u);
    car_disc(sx, sy, ux, uy, FX(-21), FX(9), 2, 0xff9a4au);
    /* driver: cap, face, eye */
    car_disc(sx, sy, ux, uy, FX(-1), FX(20), 5, 0x2e4f8fu);
    car_disc(sx, sy, ux, uy, FX(-1), FX(19), 4, 0xf4c79bu);
    int ex, ey;
    car_pt(sx, sy, ux, uy, FX(1), FX(20), &ex, &ey);
    fill_rect(ex, ey, 2, 2, 0x2a1c14u);
    /* wheels on top */
    uint32_t roll = (g->odo / 905u) & 15u;
    int wx, wy;
    car_pt(sx, sy, ux, uy, FX(-17), 0, &wx, &wy);
    draw_wheel(wx, wy, roll);
    car_pt(sx, sy, ux, uy, FX(17), 0, &wx, &wy);
    draw_wheel(wx, wy, roll);
}

/* ---------- HUD, pedals, popups ---------- */
static void draw_hud(const Game *g, uint32_t now_ms)
{
    fill_round_rect(HUD_X, HUD_Y + 2, HUD_W, HUD_H, 9, 0x0a1a2e);
    fill_round_rect(HUD_X, HUD_Y, HUD_W, HUD_H, 9, 0x3c5c8c);
    fill_round_rect(HUD_X + 1, HUD_Y + 1, HUD_W - 2, HUD_H - 2, 8, 0x10203a);

    /* fuel drop + bar */
    fill_disc(19, 22, 6, 0xff5a48u);
    {
        int pts_x[3] = { 14, 24, 19 }, pts_y[3] = { 20, 20, 10 };
        fill_poly(pts_x, pts_y, 3, 0xff5a48u);
    }
    fill_disc(17, 20, 2, 0xffb0a0u);
    fill_round_rect(30, 12, 62, 14, 4, 0x3c5c8c);
    fill_round_rect(31, 13, 60, 12, 3, 0x0a1526);
    int fl = g->fuel;
    if (fl > FUEL_FULL) fl = FUEL_FULL;
    int fw = (fl * 56) / FUEL_FULL;
    uint32_t fc = 0x4ad45au;
    if (fl < FUEL_WARN) fc = 0xff5a48u;
    else if (fl < FUEL_FULL * 40 / 100) fc = 0xffc23cu;
    if (fl >= FUEL_WARN || ((now_ms / 250u) & 1u) == 0) {
        if (fw > 0) fill_round_rect(33, 15, fw, 8, 2, fc);
    }

    /* coin counter */
    fill_disc(112, 21, 8, C_COIN_EDGE);
    fill_disc(112, 21, 6, C_COIN);
    fill_disc(111, 20, 3, C_COIN_IN);
    char buf[16];
    fmt_u(buf, g->coins);
    draw_text(buf, 123, 14, 2, C_CREAM);

    /* distance, right aligned */
    meters_str(buf, game_meters(g));
    draw_text_r(buf, HUD_X + HUD_W - 6, 14, 2, C_CREAM);
}

static void draw_pedals(const Game *g)
{
    int pressed = g->brake;
    fill_round_rect(BRAKE_X, PED_Y + 3, PED_W, PED_H, 14, 0x0a1a2e);
    fill_round_rect(BRAKE_X, PED_Y, PED_W, PED_H, 14, pressed ? 0xff9275u : 0x44659au);
    fill_round_rect(BRAKE_X + 2, PED_Y + 2, PED_W - 4, PED_H - 4, 12, pressed ? 0xc23c2au : 0x1b2f4a);
    {
        int cx = BRAKE_X + PED_W / 2, cy = PED_Y + 34;
        int ax[3] = { cx + 12, cx - 12, cx + 12 }, ay[3] = { cy - 13, cy, cy + 13 };
        fill_poly(ax, ay, 3, pressed ? 0xffffffu : 0xff8a70u);
    }
    draw_text_c("BRAKE", BRAKE_X + PED_W / 2, PED_Y + PED_H - 22, 2, pressed ? 0xffffffu : C_CREAM);

    pressed = g->gas;
    fill_round_rect(GAS_X, PED_Y + 3, PED_W, PED_H, 14, 0x0a1a2e);
    fill_round_rect(GAS_X, PED_Y, PED_W, PED_H, 14, pressed ? 0x7df08fu : 0x44659au);
    fill_round_rect(GAS_X + 2, PED_Y + 2, PED_W - 4, PED_H - 4, 12, pressed ? 0x2f9a46u : 0x1b2f4a);
    {
        int cx = GAS_X + PED_W / 2, cy = PED_Y + 34;
        int ax[3] = { cx - 12, cx + 12, cx - 12 }, ay[3] = { cy - 13, cy, cy + 13 };
        fill_poly(ax, ay, 3, pressed ? 0xffffffu : 0x8df09au);
    }
    draw_text_c("GAS", GAS_X + PED_W / 2, PED_Y + PED_H - 22, 2, pressed ? 0xffffffu : C_CREAM);
}

static void draw_popup(const Game *g, uint32_t now_ms)
{
    if (!g->popup[0]) return;
    int32_t left = (int32_t)(g->popup_until - now_ms);
    if (left <= 0) return;
    int age = 900 - (int)left;
    int sx = (int)(fx_diff(g->popup_x, g->cam_x) >> 16);
    int sy = (int)((g->popup_y - g->cam_y) >> 16) - age / 14;
    if (sx < 80) sx = 80;
    if (sx > 160) sx = 160;
    if (sy < 46) sy = 46;
    draw_text_c_sh(g->popup, sx, sy, 2, 0xffe066u, 0x2a1608u);
}

static void draw_toast(const Game *g, uint32_t now_ms)
{
    if (!g->toast[0]) return;
    if ((int32_t)(g->toast_until - now_ms) <= 0) return;
    int w = text_w(g->toast, 2) + 22;
    int x = 120 - w / 2;
    fill_round_rect(x, 44, w, 28, 10, C_SHADOW);
    fill_round_rect(x, 42, w, 28, 10, C_AMBER);
    fill_round_rect(x + 1, 43, w - 2, 26, 9, 0x2b2410);
    draw_text_c(g->toast, 120, 49, 2, 0xffe9a0u);
}

/* ---------- title and game over screens ---------- */
static void draw_title(const Game *g)
{
    draw_text_c_sh("HILL CLIMB", 120, LOGO_Y, 3, 0xffffffu, 0x14355e);
    draw_text_c_sh("FAN CLONE", 120, SUB_Y, 1, 0xffe9a0u, 0x2a3a52);

    fill_round_rect(CARD_X, CARD_Y + 3, CARD_W, CARD_H, 10, 0x0a1a2e);
    fill_round_rect(CARD_X, CARD_Y, CARD_W, CARD_H, 10, C_AMBER);
    fill_round_rect(CARD_X + 2, CARD_Y + 2, CARD_W - 4, CARD_H - 4, 8, 0x10203a);
    char buf[32], m[16];
    meters_str(m, g->best_m);
    str_cat(str_cat(buf, "BEST "), m);
    draw_text_c(buf, 120, CARD_Y + 8, 2, C_CREAM);
    fmt_u(str_cat(buf, "BEST COINS "), g->best_coins);
    draw_text_c(buf, 120, CARD_Y + 29, 1, 0xbfd4eeu);

    fill_round_rect(START_X, START_Y + 4, START_W, START_H, 12, 0x0a1a2e);
    fill_round_rect(START_X, START_Y, START_W, START_H, 12, C_AMBER_DK);
    fill_round_rect(START_X + 2, START_Y + 2, START_W - 4, START_H - 4, 10, 0xf0a92eu);
    fill_round_rect(START_X + 4, START_Y + 4, START_W - 8, START_H / 2 - 3, 8, 0xf8bd48u);
    draw_text_c("TAP TO START", 120, START_Y + 13, 2, 0x2a1608u);

    draw_text_c_sh("HOLD GAS: GO  HOLD BRAKE: REVERSE", 120, HINT1_Y, 1, 0xffffffu, 0x12325a);
    draw_text_c_sh("GAS IN AIR: BACKFLIP", 120, HINT2_Y, 1, 0xffffffu, 0x12325a);
    draw_text_c_sh("BRAKE IN AIR: FRONTFLIP", 120, HINT3_Y, 1, 0xffffffu, 0x12325a);
    draw_text_c_sh("FAN CLONE - ORIGINAL CODE AND ART", 120, FOOT_Y, 1, 0xffe9c9u, 0x3a2414);
}

static void draw_over(const Game *g)
{
    fill_round_rect(OVER_X, OVER_Y + 4, OVER_W, OVER_H, 14, 0x081220);
    fill_round_rect(OVER_X, OVER_Y, OVER_W, OVER_H, 14, 0x3f5f92);
    fill_round_rect(OVER_X + 2, OVER_Y + 2, OVER_W - 4, OVER_H - 4, 12, 0x101d33);

    const char *title = g->over_reason == OVER_FUEL ? "OUT OF FUEL" : "CRASHED!";
    uint32_t tc = g->over_reason == OVER_FUEL ? C_AMBER : 0xff8a66u;
    draw_text_c_sh(title, 120, OVER_Y + 14, 2, tc, 0x060c16);

    char buf[32], m[16];
    draw_text_c("DISTANCE", 120, OVER_Y + 40, 1, C_DIM);
    meters_str(buf, game_meters(g));
    draw_text_c(buf, 120, OVER_Y + 52, 2, C_CREAM);

    draw_text_c("COINS", 120, OVER_Y + 80, 1, C_DIM);
    fmt_u(buf, g->coins);
    draw_text_c(buf, 120, OVER_Y + 92, 2, C_COIN);

    meters_str(m, g->best_m);
    char *bp = str_cat(str_cat(buf, "BEST "), m);
    fmt_u(str_cat(bp, "  COINS "), g->best_coins);
    draw_text_c(buf, 120, OVER_Y + 118, 1, 0xbfd4eeu);

    if (g->new_best) draw_text_c_sh("NEW BEST!", 120, OVER_Y + 130, 2, C_AMBER, 0x060c16);

    fill_round_rect(RETRY_X, RETRY_Y + 3, RETRY_W, RETRY_H, 10, 0x0a1322);
    fill_round_rect(RETRY_X, RETRY_Y, RETRY_W, RETRY_H, 10, C_AMBER_DK);
    fill_round_rect(RETRY_X + 2, RETRY_Y + 2, RETRY_W - 4, RETRY_H - 4, 8, 0xf0a92eu);
    draw_text_c("RETRY", 120, RETRY_Y + 11, 2, 0x2a1608u);
    draw_text_c("TAP ANYWHERE", 120, OVER_Y + OVER_H - 22, 1, C_DIM);
}

/* ---------- API ---------- */
void draw_init(void)
{
    s_fb = hb_raw_fb();
    if (!s_init) build_background();
    s_have_key = 0;
}

void draw_frame(const Game *g, uint32_t now_ms)
{
    if (!s_fb) s_fb = hb_raw_fb();
    if (!s_init) build_background();

    if (g->state != G_PLAY) {
        int toast_vis = g->toast[0] && (int32_t)(g->toast_until - now_ms) > 0;
        int popup_vis = g->state == G_OVER ? 0 : (g->popup[0] && (int32_t)(g->popup_until - now_ms) > 0);
        uint32_t key[8] = {
            g->state, (uint32_t)game_meters(g), (uint32_t)g->coins, (uint32_t)g->best_m,
            (uint32_t)g->best_coins, (uint32_t)(g->new_best | (g->over_reason << 8)),
            (uint32_t)toast_vis, (uint32_t)popup_vis,
        };
        if (s_have_key) {
            int same = 1;
            for (int i = 0; i < 8; i++) if (key[i] != s_key[i]) { same = 0; break; }
            if (same) return;
        }
        for (int i = 0; i < 8; i++) s_key[i] = key[i];
        s_have_key = 1;
    } else {
        s_have_key = 0;
    }

    draw_scene(g);                 /* sky, ridges and terrain in one pass */
    draw_sun(g);                   /* the sun and clouds never reach the ridges */
    draw_clouds(g->cam_x);
    draw_items(g, now_ms);
    draw_car(g);

    if (g->state == G_TITLE) {
        draw_title(g);
    } else if (g->state == G_PLAY) {
        draw_hud(g, now_ms);
        draw_pedals(g);
        draw_popup(g, now_ms);
        draw_toast(g, now_ms);
    } else {
        draw_over(g);
        draw_toast(g, now_ms);
    }
}
