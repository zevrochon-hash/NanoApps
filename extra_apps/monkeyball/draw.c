/*
 * draw.c - Super Monkey Ball (fan clone): all drawing into the 240x432 XRGB
 * framebuffer. Pseudo-3D perspective view (camera behind and above the ball),
 * floating checker stages with side walls, bumper pillars, bananas, the goal
 * ring with its flag, the glass monkey ball, HUD, joystick, popups, plus the
 * title and ALL CLEAR screens. Soft-float math only, no libm.
 */
#include "hb_raw_surface.h"
#include "game.h"
#include "stage.h"
#include "draw.h"

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint32_t s_sky[SCREEN_H];
static float s_cam_x, s_cam_y;

/* ---------- camera ---------- */
#define CAM_BACK  4.6f
#define CAM_H     5.2f
#define CAM_COS   0.7660444f   /* cos(40 deg) */
#define CAM_SIN   0.6427876f   /* sin(40 deg) */
#define FOCAL     240.0f
#define HORIZON   280.0f
#define SIDE_DROP 0.55f

/* unit circle, 16 steps (22.5 deg) */
static const float CIRC[16][2] = {
    { 1.000000f, 0.000000f }, { 0.923880f, 0.382683f }, { 0.707107f, 0.707107f }, { 0.382683f, 0.923880f },
    { 0.000000f, 1.000000f }, { -0.382683f, 0.923880f }, { -0.707107f, 0.707107f }, { -0.923880f, 0.382683f },
    { -1.000000f, 0.000000f }, { -0.923880f, -0.382683f }, { -0.707107f, -0.707107f }, { -0.382683f, -0.923880f },
    { 0.000000f, -1.000000f }, { 0.382683f, -0.923880f }, { 0.707107f, -0.707107f }, { 0.923880f, -0.382683f },
};

/* stage palettes: two checker tops, two side shades, goal tile + side */
typedef struct {
    uint32_t c1, c2, s1, s2, goal, goal_side;
} TilePal;
static const TilePal PAL[5] = {
    { 0x7bd660u, 0x6cc454u, 0x3a7a40u, 0x316a38u, 0xffd23au, 0xa87a18u },  /* meadow */
    { 0x62c8e8u, 0x54b8dcu, 0x2c6a92u, 0x245a80u, 0xffd23au, 0xa87a18u },  /* ice */
    { 0xc89cf0u, 0xb888e4u, 0x60488au, 0x523c78u, 0xffd23au, 0xa87a18u },  /* candy */
    { 0xf0a050u, 0xe48e44u, 0x8a4c26u, 0x763e1eu, 0xffd23au, 0xa87a18u },  /* sunset */
    { 0x4fd0b8u, 0x40bca6u, 0x22726au, 0x1c625au, 0xffd23au, 0xa87a18u },  /* island */
};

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

/* ---------- colors and small math ---------- */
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

static int ifloor_local(float v)
{
    int i = (int)v;
    if ((float)i > v) i--;
    return i;
}

/* 0..1 triangle wave over a 720 unit period */
static float tri_wave(uint32_t v)
{
    uint32_t t = v % 720u;
    return t < 360u ? (float)t / 360.0f : (float)(720u - t) / 360.0f;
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
        if (y < 0 || y >= SCREEN_H) continue;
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

static void fill_disc_blend(int cx, int cy, int r, uint32_t rgb, int alpha)
{
    fill_disc_a(cx, cy, r, rgb, alpha);
}

/* even-odd scanline polygon fill; xs/ys hold n points (n <= 16) */
static void fill_poly_a(const float *xs, const float *ys, int n, uint32_t rgb, int alpha)
{
    if (n < 3) return;
    float ymin = ys[0], ymax = ys[0];
    for (int i = 1; i < n; i++) {
        if (ys[i] < ymin) ymin = ys[i];
        if (ys[i] > ymax) ymax = ys[i];
    }
    int y0 = ifloor_local(ymin);
    int y1 = ifloor_local(ymax);
    if ((float)y1 < ymax) y1++;
    if (y0 < 0) y0 = 0;
    if (y1 > SCREEN_H - 1) y1 = SCREEN_H - 1;
    if (y0 > y1) return;
    int opaque = alpha >= OPAQUE;
    uint32_t c = rgb | 0xff000000u;
    for (int y = y0; y <= y1; y++) {
        float yc = (float)y + 0.5f;
        float xi[16];
        int cnt = 0;
        for (int i = 0; i < n; i++) {
            int j = i + 1 == n ? 0 : i + 1;
            float ya = ys[i], yb = ys[j];
            if ((ya <= yc && yb > yc) || (yb <= yc && ya > yc)) {
                float t = (yc - ya) / (yb - ya);
                xi[cnt++] = xs[i] + (xs[j] - xs[i]) * t;
            }
        }
        for (int a = 1; a < cnt; a++) {
            float v = xi[a];
            int b = a - 1;
            while (b >= 0 && xi[b] > v) { xi[b + 1] = xi[b]; b--; }
            xi[b + 1] = v;
        }
        uint32_t *row = &s_fb[y * SCREEN_W];
        for (int k = 0; k + 1 < cnt; k += 2) {
            int xa = ifloor_local(xi[k]);
            int xb = ifloor_local(xi[k + 1]);
            if ((float)xb < xi[k + 1]) xb++;
            if (xa < 0) xa = 0;
            if (xb > SCREEN_W - 1) xb = SCREEN_W - 1;
            if (opaque) {
                for (int x = xa; x <= xb; x++) row[x] = c;
            } else {
                for (int x = xa; x <= xb; x++)
                    row[x] = 0xff000000u | mix_rgb(row[x] & 0x00ffffffu, rgb, alpha);
            }
        }
    }
}

static void fill_poly(const float *xs, const float *ys, int n, uint32_t c)
{
    fill_poly_a(xs, ys, n, c, OPAQUE);
}

static void fill_poly_blend(const float *xs, const float *ys, int n, uint32_t rgb, int alpha)
{
    fill_poly_a(xs, ys, n, rgb, alpha);
}

/* thick line made of discs; r is the half thickness in pixels (>= 1) */
static void draw_line(float x0, float y0, float x1, float y1, float r, uint32_t c)
{
    int steps = (int)(x1 > x0 ? x1 - x0 : x0 - x1);
    int dy = (int)(y1 > y0 ? y1 - y0 : y0 - y1);
    if (dy > steps) steps = dy;
    if (steps < 1) steps = 1;
    int ri = (int)(r + 0.5f);
    if (ri < 1) ri = 1;
    float dx = x1 - x0, dyy = y1 - y0;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        fill_disc((int)(x0 + dx * t + 0.5f), (int)(y0 + dyy * t + 0.5f), ri, c);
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

static void draw_text_r(const char *s, int rx, int y, int scale, uint32_t c)
{
    draw_text(s, rx - text_w(s, scale), y, scale, c);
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

/* "TIME M:SS" (minutes print in full, so long runs keep the right value) */
static void fmt_time(char *dst, uint32_t ms)
{
    uint32_t s = ms / 1000u;
    uint32_t ss = s % 60u;
    dst[0] = 'T';
    dst[1] = 'I';
    dst[2] = 'M';
    dst[3] = 'E';
    dst[4] = ' ';
    fmt_plain(dst + 5, (int)(s / 60u));
    int n = 5;
    while (dst[n]) n++;
    dst[n++] = ':';
    dst[n++] = (char)('0' + (int)(ss / 10u));
    dst[n++] = (char)('0' + (int)(ss % 10u));
    dst[n] = 0;
}

/* ---------- projection ---------- */
static int proj(float wx, float wy, float wz, float *sx, float *sy, float *pd)
{
    float dx = wx - s_cam_x;
    float dy = wy - s_cam_y;
    float dz = wz - CAM_H;
    float d = dy * CAM_COS - dz * CAM_SIN;
    if (d < 0.4f) return 0;
    float u = dy * CAM_SIN + dz * CAM_COS;
    *sx = 120.0f + dx * FOCAL / d;
    *sy = HORIZON - u * FOCAL / d;
    if (pd) *pd = d;
    return 1;
}

/* ---------- the monkey ball ---------- */
static void draw_ear(int cx, int cy, int r, uint32_t ring, uint32_t inner)
{
    fill_disc(cx, cy, r, ring);
    fill_disc(cx, cy, r * 58 / 100 > 1 ? r * 58 / 100 : 1, inner);
}

void draw_monkey_ball(int cx, int cy, int r, float lx, float ly)
{
    int R = r;
    if (R < 6) R = 6;
    /* glass sphere from dark rim to bright body */
    fill_disc(cx, cy + (R >> 5) + 1, R, 0x173f73u);
    fill_disc(cx, cy, R, 0x2f7fd0u);
    {
        int in = R - (R >> 4) - 1;
        if (in < 2) in = 2;
        fill_disc(cx, cy - (R >> 5), in, 0x3f97e4u);
    }
    /* big glass shine at the top left */
    {
        int hx = cx - R * 42 / 100, hy = cy - R * 46 / 100;
        int r1 = R * 34 / 100 > 1 ? R * 34 / 100 : 1;
        int r2 = R * 19 / 100 > 1 ? R * 19 / 100 : 1;
        int r3 = R * 8 / 100 > 1 ? R * 8 / 100 : 1;
        fill_disc(hx, hy, r1, 0x6cc0ffu);
        fill_disc(hx - R * 10 / 100, hy - R * 8 / 100, r2, 0xd6f0ffu);
        fill_disc(hx - R * 12 / 100, hy - R * 12 / 100, r3, 0xffffffu);
    }
    /* monkey face, shifted a little in the roll direction */
    int fx = cx + (int)(lx * (float)R * 0.10f);
    int fy = cy + (int)(ly * (float)R * 0.10f) + R * 6 / 100;
    int hr = R * 52 / 100;
    if (hr < 4) hr = 4;
    int er = hr * 34 / 100 > 2 ? hr * 34 / 100 : 2;
    int ex = hr * 95 / 100;
    int ey = fy - hr * 18 / 100;
    draw_ear(fx - ex, ey, er, 0x7a4418u, 0xf0c088u);
    draw_ear(fx + ex, ey, er, 0x7a4418u, 0xf0c088u);
    fill_disc(fx, fy, hr + 1, 0x7a4418u);
    fill_disc(fx, fy, hr, 0xa86428u);
    /* muzzle, eyes, nostrils */
    int my = fy + hr * 30 / 100;
    int mr = hr * 60 / 100 > 3 ? hr * 60 / 100 : 3;
    fill_disc(fx, my, mr, 0xf6cf9au);
    int ew = hr * 27 / 100 > 1 ? hr * 27 / 100 : 1;
    int px = hr * 38 / 100;
    int eyy = fy - hr * 10 / 100;
    fill_disc(fx - px, eyy, ew, 0xffffffu);
    fill_disc(fx + px, eyy, ew, 0xffffffu);
    int pr = ew * 52 / 100 > 1 ? ew * 52 / 100 : 1;
    int sx = (int)(lx * (float)ew * 0.45f), sy = (int)(ly * (float)ew * 0.45f);
    fill_disc(fx - px + sx, eyy + sy, pr, 0x241810u);
    fill_disc(fx + px + sx, eyy + sy, pr, 0x241810u);
    int nr = hr * 7 / 100 > 1 ? hr * 7 / 100 : 1;
    fill_disc(fx - hr * 11 / 100, my + hr * 2 / 100, nr, 0x6a3c14u);
    fill_disc(fx + hr * 11 / 100, my + hr * 2 / 100, nr, 0x6a3c14u);
    /* smile */
    float mw = (float)hr * 0.34f, mw2 = (float)hr * 0.13f;
    float bx = (float)fx, by = (float)(fy + hr * 42 / 100);
    float sw = hr >= 20 ? 1.6f : 1.0f;
    draw_line(bx - mw, by - mw2 * 0.4f, bx - mw2, by + mw2, sw, 0x5a3010u);
    draw_line(bx - mw2, by + mw2, bx + mw2, by + mw2, sw, 0x5a3010u);
    draw_line(bx + mw2, by + mw2, bx + mw, by - mw2 * 0.4f, sw, 0x5a3010u);
}

/* ---------- sky ---------- */
static void draw_cloud(int cx, int cy)
{
    fill_disc(cx, cy + 4, 12, 0xe8f5ffu);
    fill_disc(cx + 14, cy, 14, 0xf8fcffu);
    fill_disc(cx + 30, cy + 4, 12, 0xf8fcffu);
    fill_disc(cx + 15, cy + 6, 12, 0xf8fcffu);
    fill_disc(cx, cy + 2, 10, 0xf8fcffu);
    fill_rect(cx - 6, cy + 8, 48, 7, 0xe8f5ffu);
}

static void draw_sky(uint32_t now)
{
    for (int y = 0; y < SCREEN_H; y++) {
        uint32_t *row = &s_fb[y * SCREEN_W];
        uint32_t c = s_sky[y] | 0xff000000u;
        for (int x = 0; x < SCREEN_W; x++) row[x] = c;
    }
    static const int CLOUDS[4][3] = {
        { 12, 48, 0 }, { 148, 86, 70 }, { 56, 136, 150 }, { 196, 118, 215 },
    };
    for (int i = 0; i < 4; i++) {
        int x = (CLOUDS[i][0] + (int)(now / 110u) + CLOUDS[i][2]) % 320 - 40;
        draw_cloud(x, CLOUDS[i][1]);
    }
}

/* ---------- stage pieces ---------- */
static void side_face(float wax, float way, float wbx, float wby, uint32_t c)
{
    float ax, ay, bx, by, cx, cy, dx, dy;
    if (!proj(wax, way, 0.0f, &ax, &ay, 0)) return;
    if (!proj(wbx, wby, 0.0f, &bx, &by, 0)) return;
    if (!proj(wbx, wby, -SIDE_DROP, &cx, &cy, 0)) return;
    if (!proj(wax, way, -SIDE_DROP, &dx, &dy, 0)) return;
    float xs[4] = { ax, bx, cx, dx }, ys[4] = { ay, by, cy, dy };
    fill_poly(xs, ys, 4, c);
}

static void draw_tile(const MbStage *s, int gx, int gy, const TilePal *pal)
{
    char ch = stage_cell(s, gx, gy);
    if (!stage_floor(ch)) return;
    float wx = stage_cx(s, gx), wy = (float)gy;
    uint32_t top, sd;
    if (ch == 'G') {
        top = pal->goal;
        sd = pal->goal_side;
    } else if (((gx + gy) & 1) == 0) {
        top = pal->c1;
        sd = pal->s1;
    } else {
        top = pal->c2;
        sd = pal->s2;
    }
    /* side walls on edges that face open sky */
    if (!stage_floor(stage_cell(s, gx, gy - 1)))
        side_face(wx - 0.5f, wy - 0.5f, wx + 0.5f, wy - 0.5f, sd);
    if (!stage_floor(stage_cell(s, gx - 1, gy)))
        side_face(wx - 0.5f, wy + 0.5f, wx - 0.5f, wy - 0.5f, sd);
    if (!stage_floor(stage_cell(s, gx + 1, gy)))
        side_face(wx + 0.5f, wy - 0.5f, wx + 0.5f, wy + 0.5f, sd);
    /* top face, a hair oversized to hide seams between tiles */
    float ax, ay, bx, by, cx, cy, dx, dy;
    if (!proj(wx - 0.505f, wy - 0.505f, 0.0f, &ax, &ay, 0)) return;
    if (!proj(wx + 0.505f, wy - 0.505f, 0.0f, &bx, &by, 0)) return;
    if (!proj(wx + 0.505f, wy + 0.505f, 0.0f, &cx, &cy, 0)) return;
    if (!proj(wx - 0.505f, wy + 0.505f, 0.0f, &dx, &dy, 0)) return;
    float xs[4] = { ax, bx, cx, dx }, ys[4] = { ay, by, cy, dy };
    fill_poly(xs, ys, 4, top);
}

static int proj_ring(float gx, float gy, float z, float rad, float *xs, float *ys)
{
    for (int i = 0; i < 16; i++)
        if (!proj(gx + CIRC[i][0] * rad, gy + CIRC[i][1] * rad, z, &xs[i], &ys[i], 0)) return 0;
    return 1;
}

static void draw_goal(float gx, float gy)
{
    float xs[16], ys[16];
    if (proj_ring(gx, gy, 0.02f, 0.46f, xs, ys)) fill_poly(xs, ys, 16, 0xffc832u);
    if (proj_ring(gx, gy, 0.02f, 0.40f, xs, ys)) fill_poly(xs, ys, 16, 0xffe066u);
    if (proj_ring(gx, gy, 0.02f, 0.35f, xs, ys)) fill_poly(xs, ys, 16, 0xfff4b0u);
    if (proj_ring(gx, gy, 0.02f, 0.31f, xs, ys)) fill_poly(xs, ys, 16, 0x1c2c52u);
    if (proj_ring(gx, gy, 0.02f, 0.24f, xs, ys)) fill_poly(xs, ys, 16, 0x2a4a80u);
    if (proj_ring(gx, gy, 0.02f, 0.15f, xs, ys)) fill_poly(xs, ys, 16, 0x16305cu);
    /* flag behind the ring */
    float bx, by, tx, ty, db, dt;
    if (!proj(gx, gy + 0.40f, 0.0f, &bx, &by, &db)) return;
    if (!proj(gx, gy + 0.40f, 1.45f, &tx, &ty, &dt)) return;
    draw_line(bx, by, tx, ty, 1.2f, 0xf8fbffu);
    float fw = 0.44f * FOCAL / dt;
    if (fw < 8.0f) fw = 8.0f;
    float fh = fw * 0.62f;
    float fx[3] = { tx + 1.0f, tx + 1.0f + fw, tx + 1.0f };
    float fy[3] = { ty, ty + fh * 0.5f, ty + fh };
    fill_poly(fx, fy, 3, 0xff5a48u);
    {
        int dr = (int)(fw * 0.14f);
        if (dr < 1) dr = 1;
        fill_disc((int)(tx + 1.0f + fw * 0.34f), (int)(ty + fh * 0.44f), dr, 0xffe066u);
    }
}

static void draw_pillar(float wx, float wy)
{
    float bx, by, tx, ty, db, dt;
    if (!proj(wx, wy, 0.0f, &bx, &by, &db)) return;
    if (!proj(wx, wy, 0.95f, &tx, &ty, &dt)) return;
    float wb = PILLAR_R * FOCAL / db;
    float wt = PILLAR_R * FOCAL / dt;
    float sx[16], sy[16];
    int ok = 1;
    for (int i = 0; i < 16; i++) {
        if (!proj(wx + CIRC[i][0] * 0.46f, wy + CIRC[i][1] * 0.46f, 0.01f, &sx[i], &sy[i], 0)) { ok = 0; break; }
    }
    if (ok) fill_poly_blend(sx, sy, 16, 0x102030u, 70);
    /* body: red cylinder with a bright left side and a white band */
    float xs[4] = { bx - wb, bx + wb, tx + wt, tx - wt };
    float ys[4] = { by, by, ty, ty };
    fill_poly(xs, ys, 4, 0xcf4a3eu);
    float hx[4] = { bx - wb * 0.85f, bx - wb * 0.45f, tx - wt * 0.45f, tx - wt * 0.85f };
    float hy[4] = { by, by, ty, ty };
    fill_poly(hx, hy, 4, 0xf07a5eu);
    {
        float t1 = 0.40f, t2 = 0.58f;
        float qx[4], qy[4];
        float lbx = bx - wb, rbx = bx + wb, ltx = tx - wt, rtx = tx + wt;
        qx[0] = lbx + (ltx - lbx) * t1; qy[0] = by + (ty - by) * t1;
        qx[1] = rbx + (rtx - rbx) * t1; qy[1] = qy[0];
        qx[2] = rbx + (rtx - rbx) * t2; qy[2] = by + (ty - by) * t2;
        qx[3] = lbx + (ltx - lbx) * t2; qy[3] = qy[2];
        fill_poly(qx, qy, 4, 0xfff4e6u);
    }
    /* top cap and its highlight */
    for (int i = 0; i < 16; i++) {
        sx[i] = tx + CIRC[i][0] * wt * 1.06f;
        sy[i] = ty + CIRC[i][1] * wt * 0.42f;
    }
    fill_poly(sx, sy, 16, 0x92302au);
    for (int i = 0; i < 16; i++) {
        sx[i] = tx + CIRC[i][0] * wt * 0.86f;
        sy[i] = ty + CIRC[i][1] * wt * 0.34f;
    }
    fill_poly(sx, sy, 16, 0xff8c5eu);
    {
        int hr2 = (int)(wt * 0.22f);
        if (hr2 < 1) hr2 = 1;
        fill_disc((int)(tx - wt * 0.28f), (int)(ty - wt * 0.05f), hr2, 0xffd0a8u);
    }
}

static void draw_banana(int idx, float wx, float wy, uint32_t now)
{
    float tri = tri_wave(now / 7u + (uint32_t)idx * 190u);
    float z = 0.34f + 0.12f * tri;
    float sx, sy, d;
    if (!proj(wx, wy, z, &sx, &sy, &d)) return;
    float sc = FOCAL / d;
    float rx = 0.26f * sc, ry = 0.115f * sc;
    const float cr = 0.900f, sr = -0.420f;
    float xs[16], ys[16];
    for (int i = 0; i < 16; i++) {
        float u = CIRC[i][0] * rx, v = CIRC[i][1] * ry;
        xs[i] = sx + u * cr - v * sr;
        ys[i] = sy + u * sr + v * cr;
    }
    fill_poly(xs, ys, 16, 0xffd23au);
    for (int i = 0; i < 16; i++) {
        float u = CIRC[i][0] * rx * 0.62f, v = CIRC[i][1] * ry * 0.50f;
        xs[i] = sx - rx * 0.08f * cr + u * cr - v * sr;
        ys[i] = sy - ry * 0.22f + u * sr + v * cr;
    }
    fill_poly(xs, ys, 16, 0xffe884u);
    {
        int tr = (int)(0.06f * sc + 0.5f);
        if (tr < 1) tr = 1;
        fill_disc((int)(sx + rx * cr + 0.5f), (int)(sy + rx * sr + 0.5f), tr, 0x7a5218u);
        fill_disc((int)(sx - rx * cr + 0.5f), (int)(sy - rx * sr + 0.5f), tr, 0x7a5218u);
    }
}

static void draw_ball(const MbGame *g)
{
    if (stage_floor(stage_cell(stage_get(g->stage), stage_col(g->px), stage_row(g->py)))) {
        float xs[16], ys[16];
        int ok = 1;
        for (int i = 0; i < 16; i++) {
            if (!proj(g->px + CIRC[i][0] * BALL_R * 1.02f, g->py + CIRC[i][1] * BALL_R * 1.02f,
                      0.01f, &xs[i], &ys[i], 0)) { ok = 0; break; }
        }
        int alpha = 88 + (int)(g->z * 22.0f);
        if (alpha > 96) alpha = 96;
        if (alpha < 20) alpha = 20;
        if (ok) fill_poly_blend(xs, ys, 16, 0x102030u, alpha);
    }
    float sx, sy, d;
    if (!proj(g->px, g->py, g->z + BALL_R, &sx, &sy, &d)) return;
    float r = BALL_R * FOCAL / d;
    float lx = g->vx * 0.22f, ly = -g->vy * 0.22f;
    if (lx < -1.0f) lx = -1.0f;
    if (lx > 1.0f) lx = 1.0f;
    if (ly < -1.0f) ly = -1.0f;
    if (ly > 1.0f) ly = 1.0f;
    draw_monkey_ball((int)(sx + 0.5f), (int)(sy + 0.5f), (int)(r + 0.5f), lx, ly);
}

/* ---------- HUD, popups, joystick ---------- */
static void draw_hud(const MbGame *g)
{
    fill_rect_blend(0, 0, SCREEN_W, 18, 0x0e1a2eu, 165);
    fill_rect(0, 18, SCREEN_W, 1, 0x2a4268u);
    char b[24];
    /* STAGE n/5 */
    b[0] = 'S'; b[1] = 'T'; b[2] = 'A'; b[3] = 'G'; b[4] = 'E'; b[5] = ' ';
    b[6] = (char)('1' + g->stage);
    b[7] = '/'; b[8] = '5'; b[9] = 0;
    draw_text(b, 6, 6, 1, 0xffffffu);
    /* tiny banana icon */
    fill_disc(94, 10, 2, 0xffd23au);
    fill_disc(98, 8, 2, 0xffd23au);
    fill_disc(102, 9, 2, 0xffd23au);
    fill_disc(97, 11, 2, 0xffe066u);
    /* bananas taken / total */
    b[0] = (char)('0' + g->bananas_taken);
    b[1] = '/';
    b[2] = (char)('0' + g->banana_total);
    b[3] = 0;
    draw_text(b, 108, 6, 1, 0xfff2b0u);
    /* SCORE at the right */
    b[0] = 'S'; b[1] = 'C'; b[2] = 'O'; b[3] = 'R'; b[4] = 'E'; b[5] = ' ';
    fmt_plain(b + 6, g->score);
    draw_text_r(b, 234, 6, 1, 0xffe9a8u);
}

static void draw_popup(const MbGame *g, uint32_t now)
{
    if (!g->popup[0] || now >= g->popup_until) return;
    int len = 0;
    while (g->popup[len]) len++;
    int scale = len <= 5 ? 3 : 2;
    int w = text_w(g->popup, scale);
    int y = 196;
    fill_rect_blend(120 - w / 2 - 10, y - 8, w + 20, 7 * scale + 16, 0x101c34u, 170);
    fill_rect_blend(120 - w / 2 - 10, y - 8, w + 20, 1, 0xffd23au, 230);
    fill_rect_blend(120 - w / 2 - 10, y + 7 * scale + 7, w + 20, 1, 0xffd23au, 230);
    draw_text_c_sh(g->popup, 120, y, scale, 0xfff2b0u, 0x1a2c48u);
}

static void draw_toast(const MbGame *g, uint32_t now)
{
    if (!g->toast[0] || now >= g->toast_until) return;
    draw_text_c_sh(g->toast, 120, 30, 2, 0xff8a6au, 0x2a1210u);
}

static void draw_joy(const MbGame *g)
{
    if (!g->joy_active) return;
    fill_disc_blend(g->joy_x0, g->joy_y0, JOY_R, 0xffffffu, 30);
    for (int i = 0; i < 16; i++) {
        fill_disc_blend(g->joy_x0 + (int)(CIRC[i][0] * (float)JOY_R + 0.5f),
                        g->joy_y0 + (int)(CIRC[i][1] * (float)JOY_R + 0.5f), 2, 0xffffffu, 120);
    }
    int kx = g->joy_x0 + g->joy_dx, ky = g->joy_y0 + g->joy_dy;
    fill_disc_blend(kx, ky, 15, 0xffffffu, 70);
    fill_disc_blend(kx, ky, 12, 0x9fd4ffu, 190);
    for (int i = 0; i < 16; i++) {
        fill_disc_blend(kx + (int)(CIRC[i][0] * 12.0f + 0.5f),
                        ky + (int)(CIRC[i][1] * 12.0f + 0.5f), 1, 0xffffffu, 210);
    }
}

/* ---------- title and ALL CLEAR screens ---------- */
static void draw_title_platform(void)
{
    /* floating stage slab under the hero ball (perspective trapezoid) */
    float tx[4] = { 44.0f, 196.0f, 232.0f, 8.0f };
    float ty[4] = { 250.0f, 250.0f, 308.0f, 308.0f };
    fill_rect(8, 308, 224, 18, 0x3a7a40u);
    fill_rect(8, 308, 224, 2, 0x316a38u);
    fill_poly(tx, ty, 4, 0x7bd660u);
    /* two lighter checker strips on top */
    float c1x[4] = { 82.0f, 120.0f, 122.0f, 70.0f };
    float c1y[4] = { 250.0f, 250.0f, 270.0f, 270.0f };
    fill_poly(c1x, c1y, 4, 0x92e274u);
    fill_rect(8, 308, 224, 1, 0x9bea7cu);
    /* shadow of the ball on the slab */
    float sx[16], sy[16];
    for (int i = 0; i < 16; i++) {
        sx[i] = 120.0f + CIRC[i][0] * 50.0f;
        sy[i] = 268.0f + CIRC[i][1] * 9.0f;
    }
    fill_poly_blend(sx, sy, 16, 0x1c3a28u, 90);
    /* a banana waiting on the stage */
    float bx[16], by[16];
    for (int i = 0; i < 16; i++) {
        float u = CIRC[i][0] * 13.0f, v = CIRC[i][1] * 5.0f;
        bx[i] = 180.0f + u * 0.9f - v * -0.42f;
        by[i] = 287.0f + u * -0.42f + v * 0.9f;
    }
    fill_poly(bx, by, 16, 0xffd23au);
    for (int i = 0; i < 16; i++) {
        float u = CIRC[i][0] * 8.0f, v = CIRC[i][1] * 2.5f;
        bx[i] = 179.0f + u * 0.9f - v * -0.42f;
        by[i] = 285.4f + u * -0.42f + v * 0.9f;
    }
    fill_poly(bx, by, 16, 0xffe884u);
    fill_disc(193, 282, 2, 0x7a5218u);
    fill_disc(168, 292, 2, 0x7a5218u);
}

static void draw_title(const MbGame *g, uint32_t now)
{
    draw_sky(now);
    /* sun */
    fill_disc(198, 104, 27, 0xfff0a8u);
    fill_disc(198, 104, 21, 0xffd854u);
    draw_title_platform();
    int bob = (int)(tri_wave(now / 7u) * 8.0f) - 4;
    draw_monkey_ball(120, 188 + bob, 44, 0.0f, 0.0f);
    draw_text_c_sh("SUPER", 120, 18, 2, 0xffd54au, 0x1a2c48u);
    draw_text_c_sh("MONKEY BALL", 120, 36, 3, 0xffffffu, 0x1a2c48u);
    draw_text_c_sh("ROLL - COLLECT - REACH THE GOAL", 120, 68, 1, 0xeaf6ffu, 0x1a2c48u);
    /* TAP TO START pulses */
    {
        uint32_t ph = now % 900u;
        uint32_t c = ph < 450u ? 0xfff2b0u : 0xffc84au;
        draw_text_c_sh("TAP TO START", 120, 338, 2, c, 0x1a2c48u);
    }
    {
        char b[24];
        b[0] = 'B'; b[1] = 'E'; b[2] = 'S'; b[3] = 'T'; b[4] = ' ';
        fmt_plain(b + 5, g->best);
        draw_text_c_sh(b, 120, 366, 1, 0xffe9a8u, 0x1a2c48u);
    }
    draw_text_c_sh("FAN CLONE - ORIGINAL CODE AND ART", 120, 418, 1, 0xd6ecffu, 0x1a2c48u);
}

static void draw_done(const MbGame *g, uint32_t now)
{
    draw_sky(now);
    int bob = (int)(tri_wave(now / 9u) * 6.0f) - 3;
    draw_monkey_ball(120, 130 + bob, 38, 0.0f, 0.0f);
    draw_text_c_sh("ALL CLEAR!", 120, 22, 3, 0xffe066u, 0x1a2c48u);
    {
        char b[24];
        b[0] = 'S'; b[1] = 'C'; b[2] = 'O'; b[3] = 'R'; b[4] = 'E'; b[5] = ' ';
        fmt_plain(b + 6, g->score);
        draw_text_c_sh(b, 120, 186, 2, 0xffffffu, 0x1a2c48u);
        b[0] = 'B'; b[1] = 'E'; b[2] = 'S'; b[3] = 'T'; b[4] = ' ';
        fmt_plain(b + 5, g->best);
        draw_text_c_sh(b, 120, 208, 1, 0xbfe8ffu, 0x1a2c48u);
    }
    if (g->new_best) {
        uint32_t ph = (now / 350u) & 1u;
        draw_text_c_sh("NEW BEST!", 120, 222, 2, ph ? 0xffe066u : 0xff8a5au, 0x1a2c48u);
    }
    {
        char t[16];
        fmt_time(t, g->run_ms);
        if (g->new_best) draw_text_c_sh(t, 120, 244, 1, 0xeaf6ffu, 0x1a2c48u);
        else draw_text_c_sh(t, 120, 222, 2, 0xeaf6ffu, 0x1a2c48u);
    }
    {
        uint32_t ph = now % 900u;
        uint32_t c = ph < 450u ? 0xfff2b0u : 0xffc84au;
        draw_text_c_sh("TAP TO PLAY AGAIN", 120, 348, 2, c, 0x1a2c48u);
    }
    draw_text_c_sh("FAN CLONE - ORIGINAL CODE AND ART", 120, 418, 1, 0xd6ecffu, 0x1a2c48u);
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

void draw_frame(const MbGame *g, uint32_t now_ms)
{
    if (!s_fb) s_fb = hb_raw_fb();
    if (!s_fb) return;
    if (g->state == G_TITLE) {
        draw_title(g, now_ms);
        return;
    }
    if (g->state == G_DONE) {
        draw_done(g, now_ms);
        return;
    }
    draw_sky(now_ms);
    s_cam_x = g->px;
    s_cam_y = g->py - CAM_BACK;
    const MbStage *st = stage_get(g->stage);
    const TilePal *pal = &PAL[g->stage % 5];
    for (int gy = st->rows - 1; gy >= 0; gy--) {
        for (int gx = 0; gx < STAGE_COLS; gx++) draw_tile(st, gx, gy, pal);
        if (g->has_goal && (int)(g->goal_y + 0.5f) == gy) draw_goal(g->goal_x, g->goal_y);
        for (int i = 0; i < g->np; i++)
            if ((int)(g->pillar[i].y + 0.5f) == gy) draw_pillar(g->pillar[i].x, g->pillar[i].y);
        for (int i = 0; i < g->nb; i++)
            if (!g->banana[i].taken && (int)(g->banana[i].y + 0.5f) == gy)
                draw_banana(i, g->banana[i].x, g->banana[i].y, now_ms);
    }
    draw_ball(g);
    draw_hud(g);
    draw_popup(g, now_ms);
    draw_toast(g, now_ms);
    draw_joy(g);
}
