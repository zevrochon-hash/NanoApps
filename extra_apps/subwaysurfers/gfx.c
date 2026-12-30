/*
 * gfx.c - framebuffer drawing helpers for Subway Surfers (fan clone):
 * rectangles, blended fills, rounded rectangles, ellipses, lines, polygons
 * and a compact 5x7 uppercase bitmap font.
 */
#include "hb_raw_surface.h"
#include "gfx.h"

static uint32_t *s_fb;

void gfx_init(void)
{
    s_fb = hb_raw_fb();
}

static uint32_t pack(uint32_t rgb)
{
    return rgb | 0xff000000u;
}

void gfx_fill_rect(int x, int y, int w, int h, uint32_t rgb)
{
    if (!s_fb) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    uint32_t c = pack(rgb);
    for (int yy = y; yy < y + h; yy++) {
        uint32_t *row = s_fb + yy * SCREEN_W + x;
        for (int xx = 0; xx < w; xx++) row[xx] = c;
    }
}

void gfx_blend_rect(int x, int y, int w, int h, uint32_t rgb, int a)
{
    if (!s_fb || a <= 0) return;
    if (a > 255) a = 255;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    int sr = (int)((rgb >> 16) & 255u);
    int sg = (int)((rgb >> 8) & 255u);
    int sb = (int)(rgb & 255u);
    int ia = 255 - a;
    for (int yy = y; yy < y + h; yy++) {
        uint32_t *row = s_fb + yy * SCREEN_W + x;
        for (int xx = 0; xx < w; xx++) {
            uint32_t d = row[xx];
            int dr = (int)((d >> 16) & 255u);
            int dg = (int)((d >> 8) & 255u);
            int db = (int)(d & 255u);
            int r = (sr * a + dr * ia) / 255;
            int g = (sg * a + dg * ia) / 255;
            int b = (sb * a + db * ia) / 255;
            row[xx] = 0xff000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
}

static int isqrt_u32(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (int)r;
}

static void round_span(int radius, int row, int h, int *inset)
{
    int dy;
    if (row < radius) dy = radius - 1 - row;
    else if (row >= h - radius) dy = row - (h - radius);
    else { *inset = 0; return; }
    int rr = radius * radius - dy * dy;
    if (rr < 0) rr = 0;
    *inset = radius - isqrt_u32((uint32_t)rr);
}

void gfx_fill_round_rect(int x, int y, int w, int h, int r, uint32_t rgb)
{
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) { gfx_fill_rect(x, y, w, h, rgb); return; }
    for (int row = 0; row < h; row++) {
        int inset = 0;
        round_span(r, row, h, &inset);
        gfx_fill_rect(x + inset, y + row, w - inset * 2, 1, rgb);
    }
}

void gfx_blend_round_rect(int x, int y, int w, int h, int r, uint32_t rgb, int a)
{
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) { gfx_blend_rect(x, y, w, h, rgb, a); return; }
    for (int row = 0; row < h; row++) {
        int inset = 0;
        round_span(r, row, h, &inset);
        gfx_blend_rect(x + inset, y + row, w - inset * 2, 1, rgb, a);
    }
}

void gfx_fill_ellipse(int cx, int cy, int rx, int ry, uint32_t rgb)
{
    if (rx <= 0 || ry <= 0) return;
    int ry2 = ry * ry;
    uint32_t rx2 = (uint32_t)(rx * rx);
    for (int dy = -ry; dy <= ry; dy++) {
        int rem = ry2 - dy * dy;
        if (rem < 0) continue;
        int half = isqrt_u32(((uint32_t)rem * rx2) / (uint32_t)ry2);
        gfx_fill_rect(cx - half, cy + dy, half * 2 + 1, 1, rgb);
    }
}

void gfx_blend_ellipse(int cx, int cy, int rx, int ry, uint32_t rgb, int a)
{
    if (rx <= 0 || ry <= 0) return;
    int ry2 = ry * ry;
    uint32_t rx2 = (uint32_t)(rx * rx);
    for (int dy = -ry; dy <= ry; dy++) {
        int rem = ry2 - dy * dy;
        if (rem < 0) continue;
        int half = isqrt_u32(((uint32_t)rem * rx2) / (uint32_t)ry2);
        gfx_blend_rect(cx - half, cy + dy, half * 2 + 1, 1, rgb, a);
    }
}

void gfx_circle(int cx, int cy, int r, uint32_t rgb)
{
    gfx_fill_ellipse(cx, cy, r, r, rgb);
}

void gfx_line(int x0, int y0, int x1, int y1, int t, uint32_t rgb)
{
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int steps = ax > ay ? ax : ay;
    if (t < 1) t = 1;
    if (steps < 1) { gfx_fill_rect(x0 - t / 2, y0 - t / 2, t, t, rgb); return; }
    for (int i = 0; i <= steps; i++) {
        int x = x0 + dx * i / steps;
        int y = y0 + dy * i / steps;
        gfx_fill_rect(x - t / 2, y - t / 2, t, t, rgb);
    }
}

/* Scanline fill for convex polygons up to 6 vertices. */
void gfx_poly(int n, const int *px, const int *py, uint32_t rgb)
{
    if (n < 3) return;
    int ymin = py[0], ymax = py[0];
    for (int i = 1; i < n; i++) {
        if (py[i] < ymin) ymin = py[i];
        if (py[i] > ymax) ymax = py[i];
    }
    if (ymin < 0) ymin = 0;
    if (ymax > SCREEN_H - 1) ymax = SCREEN_H - 1;
    for (int y = ymin; y <= ymax; y++) {
        int xmin = SCREEN_W, xmax = -1;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            int yi = py[i], yj = py[j];
            if ((yi <= y && yj > y) || (yj <= y && yi > y)) {
                int xi = px[i], xj = px[j];
                int x = xi + (xj - xi) * (y - yi) / (yj - yi);
                if (x < xmin) xmin = x;
                if (x > xmax) xmax = x;
            }
        }
        if (xmax >= xmin) {
            if (xmin < 0) xmin = 0;
            if (xmax > SCREEN_W - 1) xmax = SCREEN_W - 1;
            if (xmax >= xmin) gfx_fill_rect(xmin, y, xmax - xmin + 1, 1, rgb);
        }
    }
}

/* ---------------- 5x7 uppercase font ---------------- */
static const uint8_t FONT[45][7] = {
    { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }, /* A */
    { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e }, /* B */
    { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e }, /* C */
    { 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e }, /* D */
    { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f }, /* E */
    { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 }, /* F */
    { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0e }, /* G */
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
    { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1b, 0x11 }, /* W */
    { 0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11 }, /* X */
    { 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04 }, /* Y */
    { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f }, /* Z */
    { 0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }, /* 0 */
    { 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e }, /* 1 */
    { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f }, /* 2 */
    { 0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e }, /* 3 */
    { 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 }, /* 4 */
    { 0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e }, /* 5 */
    { 0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e }, /* 6 */
    { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 }, /* 7 */
    { 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e }, /* 8 */
    { 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c }, /* 9 */
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 }, /* ! */
    { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 }, /* ? */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04 }, /* . */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x08 }, /* , */
    { 0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00 }, /* : */
    { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 }, /* - */
    { 0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00 }, /* + */
    { 0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10 }, /* / */
};

static int glyph_index(char ch)
{
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= '0' && ch <= '9') return 26 + (ch - '0');
    switch (ch) {
    case '!': return 36;
    case '?': return 37;
    case '.': return 38;
    case ',': return 39;
    case ':': return 40;
    case '-': return 41;
    case '+': return 42;
    case '/': return 43;
    default: return -1;
    }
}

int gfx_text_w(const char *s, int scale)
{
    int n = 0;
    while (s && s[n]) n++;
    if (n == 0) return 0;
    return (n * 6 - 1) * scale;
}

void gfx_text(int x, int y, const char *s, int scale, uint32_t rgb)
{
    if (!s) return;
    if (scale < 1) scale = 1;
    for (int i = 0; s[i]; i++) {
        int gi = glyph_index(s[i]);
        if (gi < 0) continue;
        const uint8_t *g = FONT[gi];
        int gx = x + i * 6 * scale;
        for (int r = 0; r < 7; r++) {
            uint8_t bits = g[r];
            if (!bits) continue;
            for (int c = 0; c < 5; c++) {
                if (!(bits & (0x10u >> c))) continue;
                gfx_fill_rect(gx + c * scale, y + r * scale, scale, scale, rgb);
            }
        }
    }
}

void gfx_text_center(int cx, int y, const char *s, int scale, uint32_t rgb)
{
    gfx_text(cx - gfx_text_w(s, scale) / 2, y, s, scale, rgb);
}

void gfx_text_shadow(int x, int y, const char *s, int scale, uint32_t rgb, uint32_t shadow)
{
    gfx_text(x + scale, y + scale, s, scale, shadow);
    gfx_text(x, y, s, scale, rgb);
}

void gfx_text_center_shadow(int cx, int y, const char *s, int scale, uint32_t rgb, uint32_t shadow)
{
    int x = cx - gfx_text_w(s, scale) / 2;
    gfx_text_shadow(x, y, s, scale, rgb, shadow);
}
