/*
 * gfx.c - framebuffer drawing helpers for Flash Cards. Pixels are XRGB8888;
 * every draw call respects one clip rectangle.
 */
#include "hb_raw_surface.h"
#include "font.h"
#include "gfx.h"

static uint32_t *s_fb;
static int s_cx0, s_cy0, s_cx1, s_cy1;      /* clip rect, exclusive end */

void gfx_init(void)
{
    s_fb = hb_raw_fb();
    gfx_clip_reset();
}

static void clip_to_screen(void)
{
    if (s_cx0 < 0) s_cx0 = 0;
    if (s_cy0 < 0) s_cy0 = 0;
    if (s_cx1 > SCREEN_W) s_cx1 = SCREEN_W;
    if (s_cy1 > SCREEN_H) s_cy1 = SCREEN_H;
}

void gfx_clip_set(int x, int y, int w, int h)
{
    s_cx0 = x;
    s_cy0 = y;
    s_cx1 = x + w;
    s_cy1 = y + h;
    clip_to_screen();
}

void gfx_clip_reset(void)
{
    s_cx0 = 0;
    s_cy0 = 0;
    s_cx1 = SCREEN_W;
    s_cy1 = SCREEN_H;
}

void gfx_fill_rect(int x, int y, int w, int h, uint32_t rgb)
{
    if (!s_fb) return;
    int x0 = x < s_cx0 ? s_cx0 : x;
    int y0 = y < s_cy0 ? s_cy0 : y;
    int x1 = x + w > s_cx1 ? s_cx1 : x + w;
    int y1 = y + h > s_cy1 ? s_cy1 : y + h;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t c = rgb | 0xff000000u;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &s_fb[yy * SCREEN_W + x0];
        for (int xx = x0; xx < x1; xx++) row[xx - x0] = c;
    }
}

void gfx_clear(uint32_t rgb)
{
    gfx_clip_reset();
    gfx_fill_rect(0, 0, SCREEN_W, SCREEN_H, rgb);
}

void gfx_circle(int cx, int cy, int r, uint32_t rgb)
{
    if (r <= 0) return;
    int rr = r * r + r / 2;
    for (int dy = -r; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= rr) dx++;
        gfx_fill_rect(cx - dx, cy + dy, dx * 2 + 1, 1, rgb);
    }
}

void gfx_fill_round_rect(int x, int y, int w, int h, int radius, uint32_t rgb)
{
    if (w <= 0 || h <= 0) return;
    if (radius < 1) { gfx_fill_rect(x, y, w, h, rgb); return; }
    if (radius > w / 2) radius = w / 2;
    if (radius > h / 2) radius = h / 2;
    gfx_fill_rect(x, y + radius, w, h - 2 * radius, rgb);
    for (int dy = 0; dy < radius; dy++) {
        /* inset of the corner arc on this row: the widest span whose
           end pixels stay inside the corner circle of radius `radius` */
        int v = radius - dy;
        int hmax = 0;
        for (int h = 1; h <= radius; h++) {
            if (h * h + v * v <= radius * radius) hmax = h;
            else break;
        }
        int inset = radius - hmax;
        gfx_fill_rect(x + inset, y + dy, w - 2 * inset, 1, rgb);
        gfx_fill_rect(x + inset, y + h - 1 - dy, w - 2 * inset, 1, rgb);
    }
}

void gfx_line(int x0, int y0, int x1, int y1, int t, uint32_t rgb)
{
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int steps = ax > ay ? ax : ay;
    if (t < 1) t = 1;
    if (steps < 1) { gfx_fill_rect(x0, y0, t, t, rgb); return; }
    for (int i = 0; i <= steps; i++) {
        int x = x0 + dx * i / steps;
        int y = y0 + dy * i / steps;
        gfx_fill_rect(x, y, t, t, rgb);
    }
}

void gfx_glyph(int x, int y, int gid, int scale, uint32_t rgb, int bold)
{
    const uint8_t *g = font_glyph(gid);
    if (!g || gid == 0) return;
    if (scale < 1) scale = 1;
    for (int row = 0; row < FC_GLYPH_H; row++) {
        uint8_t bits = g[row];
        if (!bits) continue;
        for (int col = 0; col < FC_GLYPH_W; col++) {
            if (!(bits & (0x10 >> col))) continue;
            gfx_fill_rect(x + col * scale, y + row * scale, scale, scale, rgb);
            if (bold) gfx_fill_rect(x + col * scale + 1, y + row * scale, scale, scale, rgb);
        }
    }
}

int gfx_text_w(const char *s, int scale)
{
    int n = 0;
    while (s && s[n]) n++;
    if (!n) return 0;
    return (n * 6 - 1) * scale;
}

void gfx_text(int x, int y, const char *s, int scale, uint32_t rgb)
{
    if (!s) return;
    for (int i = 0; s[i]; i++) {
        gfx_glyph(x + i * 6 * scale, y, font_ascii_gid((unsigned char)s[i]), scale, rgb, 0);
    }
}

void gfx_text_center(int cx, int y, const char *s, int scale, uint32_t rgb)
{
    gfx_text(cx - gfx_text_w(s, scale) / 2, y, s, scale, rgb);
}

/* Map a UTF-8 code point to a glyph id. Unknown or unsupported sequences
   return -1 (the caller skips the bytes). Common math symbols and Greek
   letters map to the symbol glyphs so pasted text still reads. */
int gfx_utf8_gid(const char *s, int *gid)
{
    const unsigned char *p = (const unsigned char *)s;
    unsigned char c = p[0];
    if (c < 0x80) {
        *gid = font_ascii_gid(c);
        return 1;
    }
    uint32_t cp = 0;
    int len = 0;
    if ((c & 0xe0) == 0xc0) { cp = c & 0x1f; len = 2; }
    else if ((c & 0xf0) == 0xe0) { cp = c & 0x0f; len = 3; }
    else if ((c & 0xf8) == 0xf0) { cp = c & 0x07; len = 4; }
    else { *gid = -1; return 1; }
    for (int i = 1; i < len; i++) {
        if ((p[i] & 0xc0) != 0x80) { *gid = -1; return 1; }
        cp = (cp << 6) | (p[i] & 0x3f);
    }
    switch (cp) {
    case 0x2018: case 0x2019: *gid = font_ascii_gid('\''); return len;
    case 0x201c: case 0x201d: *gid = font_ascii_gid('"'); return len;
    case 0x2013: case 0x2014: *gid = font_ascii_gid('-'); return len;
    case 0x2026: *gid = FC_SYM_DOTS; return len;
    case 0x00b0: *gid = FC_SYM_DEG; return len;
    case 0x00d7: *gid = FC_SYM_TIMES; return len;
    case 0x00f7: *gid = FC_SYM_DIV; return len;
    case 0x00b1: *gid = FC_SYM_PM; return len;
    case 0x2264: *gid = FC_SYM_LE; return len;
    case 0x2265: *gid = FC_SYM_GE; return len;
    case 0x2260: *gid = FC_SYM_NE; return len;
    case 0x2248: *gid = FC_SYM_APPROX; return len;
    case 0x2261: *gid = FC_SYM_EQUIV; return len;
    case 0x2192: *gid = FC_SYM_TO; return len;
    case 0x2190: *gid = FC_SYM_LARR; return len;
    case 0x221e: *gid = FC_SYM_INF; return len;
    case 0x03c0: *gid = FC_SYM_PI; return len;
    case 0x03b8: *gid = FC_SYM_THETA; return len;
    case 0x03b1: *gid = FC_SYM_ALPHA; return len;
    case 0x03b2: *gid = FC_SYM_BETA; return len;
    case 0x03b3: *gid = FC_SYM_GAMMA; return len;
    case 0x0394: *gid = FC_SYM_DELTA; return len;
    case 0x03bb: *gid = FC_SYM_LAMBDA; return len;
    case 0x03bc: *gid = FC_SYM_MU; return len;
    case 0x03c1: *gid = FC_SYM_RHO; return len;
    case 0x03c3: *gid = FC_SYM_SIGMA; return len;
    case 0x03c4: *gid = FC_SYM_TAU; return len;
    case 0x03c6: *gid = FC_SYM_PHI; return len;
    case 0x03c9: case 0x03a9: *gid = FC_SYM_OMEGA; return len;
    case 0x2211: *gid = FC_SYM_SUM; return len;
    case 0x222b: *gid = FC_SYM_INT; return len;
    case 0x2208: *gid = FC_SYM_IN; return len;
    case 0x2202: *gid = FC_SYM_PARTIAL; return len;
    case 0x00b7: *gid = FC_SYM_DOT; return len;
    case 0x2713: *gid = FC_SYM_CHECK; return len;
    case 0x2717: *gid = FC_SYM_CROSS; return len;
    case 0x221a: *gid = FC_SYM_SQRT; return len;
    default: *gid = -1; return len;
    }
}
