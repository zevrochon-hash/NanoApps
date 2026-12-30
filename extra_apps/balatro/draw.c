/*
 * Balatro (fan clone) - all drawing. Pure integer math, draws into the
 * 240x432 XRGB framebuffer from the raw surface runtime.
 */
#include "game.h"
#include "layout.h"
#include "draw.h"
#include "hb_raw_surface.h"

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint8_t s_bg_idx[FB_W * FB_H];
static uint32_t s_bg_pal[72], s_bg_dim[72], s_bg_top[72];
static int s_bg_ok;
static char s_toast[40];
static uint32_t s_toast_until;
static uint32_t s_now;
/* last drawn frame key: a frame with the same game state and toast is skipped,
 * because the framebuffer keeps its pixels between heartbeats */
static Game s_drawn;
static char s_drawn_toast[40];
static uint8_t s_drawn_vis, s_drawn_ok;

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
static uint32_t mix_rgb(uint32_t a, uint32_t b, int t)
{
    if (t < 0) t = 0;
    if (t > 256) t = 256;
    int ar = (int)((a >> 16) & 0xff), ag = (int)((a >> 8) & 0xff), ab = (int)(a & 0xff);
    int br = (int)((b >> 16) & 0xff), bb2 = (int)((b >> 8) & 0xff), bb = (int)(b & 0xff);
    int r = ar + ((br - ar) * t >> 8);
    int g = ag + ((bb2 - ag) * t >> 8);
    int bl = ab + ((bb - ab) * t >> 8);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

static uint32_t lighten(uint32_t c, int d)
{
    int r = (int)((c >> 16) & 0xff) + d;
    int g = (int)((c >> 8) & 0xff) + d;
    int b = (int)(c & 0xff) + d;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

/* ---------- pixels ---------- */
static void put_px(int x, int y, uint32_t c)
{
    if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) s_fb[y * FB_W + x] = c | 0xff000000u;
}

static void fill_rect(int x, int y, int w, int h, uint32_t c)
{
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > FB_W ? FB_W : x + w;
    int y1 = y + h > FB_H ? FB_H : y + h;
    if (x1 <= x0 || y1 <= y0) return;
    c |= 0xff000000u;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &s_fb[yy * FB_W];
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

static void blend_rect(int x, int y, int w, int h, uint32_t c, int a)
{
    if (a <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > FB_W ? FB_W : x + w;
    int y1 = y + h > FB_H ? FB_H : y + h;
    if (x1 <= x0 || y1 <= y0) return;
    if (a >= 255) { fill_rect(x, y, w, h, c); return; }
    int cr = (int)((c >> 16) & 0xff), cg = (int)((c >> 8) & 0xff), cb = (int)(c & 0xff);
    int ia = 256 - a;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &s_fb[yy * FB_W];
        for (int xx = x0; xx < x1; xx++) {
            uint32_t d = row[xx];
            int dr = (int)((d >> 16) & 0xff), dg = (int)((d >> 8) & 0xff), db = (int)(d & 0xff);
            int r = (cr * a + dr * ia) >> 8;
            int g = (cg * a + dg * ia) >> 8;
            int b = (cb * a + db * ia) >> 8;
            row[xx] = 0xff000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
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

static void blend_round_rect(int x, int y, int w, int h, int r, uint32_t c, int a)
{
    if (w <= 0 || h <= 0 || a <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { blend_rect(x, y, w, h, c, a); return; }
    for (int i = 0; i < r; i++) {
        int b = 2 * r - 2 * i - 1;
        int j = 0;
        while (j < r) {
            int a2 = 2 * r - 2 * j - 1;
            if (a2 * a2 + b * b <= 4 * r * r) break;
            j++;
        }
        blend_rect(x + j, y + i, w - 2 * j, 1, c, a);
        blend_rect(x + j, y + h - 1 - i, w - 2 * j, 1, c, a);
    }
    blend_rect(x, y + r, w, h - 2 * r, c, a);
}

static void fill_circle(int cx, int cy, int r, uint32_t c)
{
    if (r <= 0) return;
    for (int dy = -r; dy <= r; dy++) {
        int t = r * r - dy * dy;
        int h = 0;
        while ((h + 1) * (h + 1) <= t) h++;
        int yy = cy + dy;
        if (yy < 0 || yy >= FB_H) continue;
        int x0 = cx - h, x1 = cx + h;
        if (x0 < 0) x0 = 0;
        if (x1 >= FB_W) x1 = FB_W - 1;
        uint32_t *row = &s_fb[yy * FB_W];
        for (int xx = x0; xx <= x1; xx++) row[xx] = c | 0xff000000u;
    }
}

static void fill_quad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, uint32_t c)
{
    int xs[4], ys[4];
    xs[0] = x0; ys[0] = y0; xs[1] = x1; ys[1] = y1;
    xs[2] = x2; ys[2] = y2; xs[3] = x3; ys[3] = y3;
    int ymin = ys[0], ymax = ys[0];
    for (int i = 1; i < 4; i++) {
        if (ys[i] < ymin) ymin = ys[i];
        if (ys[i] > ymax) ymax = ys[i];
    }
    if (ymin < 0) ymin = 0;
    if (ymax > FB_H - 1) ymax = FB_H - 1;
    for (int y = ymin; y <= ymax; y++) {
        int sy = 2 * y + 1;
        int ix[4];
        int n = 0;
        for (int i = 0; i < 4; i++) {
            int j = (i + 1) & 3;
            int ya = 2 * ys[i], yb = 2 * ys[j];
            if ((ya <= sy && yb > sy) || (yb <= sy && ya > sy)) {
                ix[n++] = xs[i] + (xs[j] - xs[i]) * (sy - ya) / (yb - ya);
            }
        }
        if (n < 2) continue;
        for (int a = 0; a < n - 1; a++) {
            for (int b = a + 1; b < n; b++) {
                if (ix[b] < ix[a]) { int tmp = ix[a]; ix[a] = ix[b]; ix[b] = tmp; }
            }
        }
        int xa = ix[0], xb = ix[n - 1];
        if (xa < 0) xa = 0;
        if (xb >= FB_W) xb = FB_W - 1;
        if (xb < xa) continue;
        uint32_t *row = &s_fb[y * FB_W];
        for (int x = xa; x <= xb; x++) row[x] = c | 0xff000000u;
    }
}

static void fill_tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c)
{
    int minx = x0 < x1 ? x0 : x1; if (x2 < minx) minx = x2;
    int maxx = x0 > x1 ? x0 : x1; if (x2 > maxx) maxx = x2;
    int miny = y0 < y1 ? y0 : y1; if (y2 < miny) miny = y2;
    int maxy = y0 > y1 ? y0 : y1; if (y2 > maxy) maxy = y2;
    int64_t area = (int64_t)(x1 - x0) * (y2 - y0) - (int64_t)(x2 - x0) * (y1 - y0);
    if (area == 0) return;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= FB_W) maxx = FB_W - 1;
    if (maxy >= FB_H) maxy = FB_H - 1;
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            int64_t w0 = (int64_t)(x1 - x0) * (y - y0) - (int64_t)(x - x0) * (y1 - y0);
            int64_t w1 = (int64_t)(x2 - x1) * (y - y1) - (int64_t)(x - x1) * (y2 - y1);
            int64_t w2 = (int64_t)(x0 - x2) * (y - y2) - (int64_t)(x - x2) * (y0 - y2);
            if (area > 0) {
                if (w0 >= 0 && w1 >= 0 && w2 >= 0) put_px(x, y, c);
            } else {
                if (w0 <= 0 && w1 <= 0 && w2 <= 0) put_px(x, y, c);
            }
        }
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

/* glyph pixels are written straight into the framebuffer: one clipped fill
 * call per lit pixel (the old way) was most of the draw work per frame */
static void draw_text_plain(const char *s, int x, int y, int scale, uint32_t c)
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
                        if (px >= 0 && px < FB_W && py >= 0 && py < FB_H) s_fb[py * FB_W + px] = c;
                    } else {
                        for (int sy = 0; sy < scale; sy++) {
                            int yy = py + sy;
                            if (yy < 0 || yy >= FB_H) continue;
                            uint32_t *fr = &s_fb[yy * FB_W];
                            for (int sx = 0; sx < scale; sx++) {
                                int xx = px + sx;
                                if (xx >= 0 && xx < FB_W) fr[xx] = c;
                            }
                        }
                    }
                }
            }
        }
        x += 6 * scale;
    }
}

static void draw_text_sh(const char *s, int x, int y, int scale, uint32_t c, uint32_t sh)
{
    int o = scale >= 2 ? 2 : 1;
    draw_text_plain(s, x + o, y + o, scale, sh);
    draw_text_plain(s, x, y, scale, c);
}

static void draw_text_c(const char *s, int cx, int y, int scale, uint32_t c)
{
    draw_text_plain(s, cx - text_w(s, scale) / 2, y, scale, c);
}

static void draw_text_c_sh(const char *s, int cx, int y, int scale, uint32_t c, uint32_t sh)
{
    int o = scale >= 2 ? 2 : 1;
    draw_text_plain(s, cx - text_w(s, scale) / 2 + o, y + o, scale, sh);
    draw_text_plain(s, cx - text_w(s, scale) / 2, y, scale, c);
}

static void draw_text_r_sh(const char *s, int rx, int y, int scale, uint32_t c, uint32_t sh)
{
    draw_text_sh(s, rx - text_w(s, scale), y, scale, c, sh);
}

static int fit_scale(const char *s, int maxw, int maxscale)
{
    int sc = maxscale;
    while (sc > 1 && text_w(s, sc) > maxw) sc--;
    return sc;
}

/* word wrap at spaces, centered on cx; returns the y after the last line */
static int wrap_c(const char *s, int cx, int y, int max_chars, int line_h, uint32_t col)
{
    char line[48];
    int li = 0;
    const char *p = s;
    while (*p) {
        while (*p == ' ') p++;
        int wl = 0;
        while (p[wl] && p[wl] != ' ') wl++;
        if (wl == 0) break;
        if (li > 0 && li + 1 + wl > max_chars) {
            line[li] = 0;
            draw_text_c(line, cx, y, 1, col);
            y += line_h;
            li = 0;
        }
        if (li > 0) line[li++] = ' ';
        for (int i = 0; i < wl && li < 46; i++) line[li++] = p[i];
        p += wl;
    }
    if (li > 0) {
        line[li] = 0;
        draw_text_c(line, cx, y, 1, col);
        y += line_h;
    }
    return y;
}

/* ---------- number text ---------- */
static void fmt_int(char *out, int v, int commas)
{
    char tmp[16];
    int n = 0;
    int p = 0;
    unsigned int u;
    if (v < 0) { out[p++] = '-'; u = (unsigned int)(-v); } else u = (unsigned int)v;
    if (u == 0) tmp[n++] = '0';
    while (u > 0) { tmp[n++] = (char)('0' + (u % 10u)); u /= 10u; }
    for (int i = n - 1; i >= 0; i--) {
        out[p++] = tmp[i];
        if (commas && i > 0 && (i % 3) == 0) out[p++] = ',';
    }
    out[p] = 0;
}

/* append a string or a number to the end of d; returns the new end */
static char *app(char *d, const char *s)
{
    while (*s) *d++ = *s++;
    *d = 0;
    return d;
}

static char *app_num(char *d, int v, int commas)
{
    char tmp[16];
    fmt_int(tmp, v, commas);
    return app(d, tmp);
}

/* ---------- backgrounds ---------- */
#define BG_CX 120
#define BG_CY 214
#define BG_MAXD2 61200

static void bg_build(void)
{
    for (int q = 0; q < 24; q++) {
        uint32_t base = mix_rgb(0x266e59, 0x0a211a, q * 256 / 23);
        for (int cls = 0; cls < 3; cls++) {
            uint32_t col = base;
            if (cls == 1) col = lighten(base, 9);
            else if (cls == 2) col = lighten(base, 20);
            int idx = q * 3 + cls;
            s_bg_pal[idx] = col | 0xff000000u;
            s_bg_dim[idx] = mix_rgb(col, 0x07131a, 150) | 0xff000000u;
            /* exact result of blend_rect over col with colour 0x061410, alpha 110 */
            int r = ((int)((col >> 16) & 0xff) * 146 + 0x06 * 110) >> 8;
            int g = ((int)((col >> 8) & 0xff) * 146 + 0x14 * 110) >> 8;
            int b = ((int)(col & 0xff) * 146 + 0x10 * 110) >> 8;
            s_bg_top[idx] = 0xff000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
    for (int y = 0; y < FB_H; y++) {
        int dy = y - BG_CY;
        for (int x = 0; x < FB_W; x++) {
            int dx = x - BG_CX;
            int d2 = dx * dx + dy * dy;
            int q = d2 * 24 / BG_MAXD2;
            if (q > 23) q = 23;
            int cls = 0;
            if (((x + y) & 15) == 0) cls++;
            if (((x - y + 1600) & 15) == 0) cls++;
            s_bg_idx[y * FB_W + x] = (uint8_t)(q * 3 + cls);
        }
    }
    s_bg_ok = 1;
}

static void blit_bg_rows(int y0, int y1, const uint32_t *pal)
{
    const uint8_t *idx = &s_bg_idx[y0 * FB_W];
    uint32_t *dst = &s_fb[y0 * FB_W];
    int n = (y1 - y0) * FB_W;
    for (int i = 0; i < n; i++) dst[i] = pal[idx[i]];
}

static void blit_bg(int dim)
{
    blit_bg_rows(0, FB_H, dim ? s_bg_dim : s_bg_pal);
}

/* ---------- widgets ---------- */
static void panel(int x, int y, int w, int h, uint32_t fill, uint32_t border)
{
    fill_round_rect(x + 1, y + 2, w, h, 8, 0x05120e);
    fill_round_rect(x, y, w, h, 8, border);
    fill_round_rect(x + 2, y + 2, w - 4, h - 4, 7, fill);
}

static void button(int x, int y, int w, int h, const char *label, int scale,
                   int enabled, uint32_t fill, uint32_t hi, uint32_t txt)
{
    if (!enabled) { fill = 0x1c332d; hi = 0x2c4a42; txt = 0x6f8a80; }
    fill_round_rect(x, y + 3, w, h, 8, 0x05120e);
    fill_round_rect(x, y, w, h, 8, hi);
    fill_round_rect(x + 2, y + 2, w - 4, h - 4, 7, fill);
    fill_rect(x + 8, y + 3, w - 16, 1, lighten(fill, 36));
    int ty = y + (h - 7 * scale) / 2;
    draw_text_c_sh(label, x + w / 2, ty, scale, txt, 0x05120e);
}

/* ---------- cards ---------- */
static const uint32_t SUIT_COL[4] = { 0x2d3277, 0xd42f4a, 0x1e8b52, 0xe08a1a };
#define CF_SEL 1
#define CF_DEAD 2
#define CF_POP 4

static void draw_pip(int suit, int cx, int cy, int r, uint32_t col)
{
    if (r < 2) r = 2;
    switch (suit) {
    case SUIT_HEART:
        fill_tri(cx - r * 96 / 100, cy - r * 8 / 100, cx, cy + r, cx + r * 96 / 100, cy - r * 8 / 100, col);
        fill_circle(cx - r * 46 / 100, cy - r * 28 / 100, r * 54 / 100, col);
        fill_circle(cx + r * 46 / 100, cy - r * 28 / 100, r * 54 / 100, col);
        break;
    case SUIT_DIAMOND:
        fill_quad(cx, cy - r, cx + r * 78 / 100, cy, cx, cy + r, cx - r * 78 / 100, cy, col);
        break;
    case SUIT_SPADE:
        fill_tri(cx, cy - r, cx + r, cy + r * 30 / 100, cx - r, cy + r * 30 / 100, col);
        fill_circle(cx - r * 50 / 100, cy + r * 20 / 100, r * 48 / 100, col);
        fill_circle(cx + r * 50 / 100, cy + r * 20 / 100, r * 48 / 100, col);
        fill_tri(cx, cy + r * 10 / 100, cx + r * 34 / 100, cy + r, cx - r * 34 / 100, cy + r, col);
        break;
    case SUIT_CLUB:
        fill_circle(cx, cy - r * 46 / 100, r * 50 / 100, col);
        fill_circle(cx - r * 50 / 100, cy + r * 18 / 100, r * 50 / 100, col);
        fill_circle(cx + r * 50 / 100, cy + r * 18 / 100, r * 50 / 100, col);
        fill_tri(cx, cy + r * 10 / 100, cx + r * 38 / 100, cy + r, cx - r * 38 / 100, cy + r, col);
        break;
    default:
        break;
    }
}

static void draw_card_back(int x, int y, int w, int h, int sel)
{
    fill_round_rect(x + 2, y + 2, w, h, 5, 0x06130f);
    fill_round_rect(x, y, w, h, 5, sel ? C_GOLD : 0xf3ecd8);
    fill_round_rect(x + 3, y + 3, w - 6, h - 6, 4, 0x24407c);
    for (int gy = y + 9; gy < y + h - 8; gy += 8) {
        int row = (gy - y) / 8;
        for (int gx = x + 9 + (row & 1) * 4; gx < x + w - 8; gx += 8) {
            fill_quad(gx, gy - 3, gx + 3, gy, gx, gy + 3, gx - 3, gy, 0x3a62b0);
        }
    }
    int cx = x + w / 2, cy = y + h / 2;
    fill_quad(cx, cy - 9, cx + 8, cy, cx, cy + 9, cx - 8, cy, 0xe0b84a);
}

static void draw_card(int x, int y, int w, int h, int id, int flags)
{
    int sel = (flags & CF_SEL) != 0;
    int pop = (flags & CF_POP) != 0;
    int dead = (flags & CF_DEAD) != 0;
    uint32_t frame = pop ? 0xffe066u : (sel ? C_GOLD : C_INK);
    fill_round_rect(x + 2, y + 2, w, h, 5, 0x06130f);
    fill_round_rect(x, y, w, h, 5, frame);
    fill_round_rect(x + 2, y + 2, w - 4, h - 4, 4, 0xfdf9ec);
    /* soft top shading */
    fill_round_rect(x + 3, y + 3, w - 6, 7, 3, 0xffffff);
    int suit = card_suit(id);
    int rank = card_rank(id);
    uint32_t scol = SUIT_COL[suit];
    /* face cards and aces get a thin gold inner frame, drawn before the index
     * so the rank text stays visible on top of it */
    if (rank >= RANK_JACK) {
        int fx = x + 4, fy = y + 4, fw = w - 8, fh = h - 8;
        fill_round_rect(fx, fy, fw, fh, 3, 0xe0b85a);
        fill_round_rect(fx + 1, fy + 1, fw - 2, fh - 2, 2, 0xfdf9ec);
    }
    const char *rt = rank_text(id);
    int rs = w >= 40 ? 2 : 1;
    draw_text_plain(rt, x + 5, y + 4, rs, scol);
    draw_pip(suit, x + 5 + (rs == 2 ? 7 : 4), y + (rs == 2 ? 25 : 17), w >= 40 ? 4 : 3, scol);
    int pr = w >= 40 ? 11 : 8;
    draw_pip(suit, x + (w * 62) / 100, y + (h * 64) / 100, pr, scol);
    if (dead) blend_round_rect(x, y, w, h, 5, 0x0a1512, 150);
}

/* ---------- joker tiles ---------- */
static const uint32_t JOK_COL[6] = { 0xf2a73a, 0xe2564a, 0x4f9fe0, 0x9a6fe0, 0x4fbf7a, 0xe6739f };
static const uint32_t RAR_COL[3] = { 0x9fb6ac, 0x58a8e8, 0xf2c14e };

static void draw_joker_tile(int x, int y, int id, int selected)
{
    if (id < 0) {
        fill_round_rect(x, y, JOK_W, JOK_H, 5, 0x0d241e);
        fill_round_rect(x + 2, y + 2, JOK_W - 4, JOK_H - 4, 4, 0x0a1c17);
        draw_text_c("+", x + JOK_W / 2, y + 12, 1, 0x35594e);
        return;
    }
    const JokerDef *d = &JOKERS[id];
    uint32_t border = selected ? 0xffe066u : RAR_COL[d->rar];
    fill_round_rect(x + 1, y + 2, JOK_W, JOK_H, 5, 0x05120e);
    fill_round_rect(x, y, JOK_W, JOK_H, 5, border);
    fill_round_rect(x + 2, y + 2, JOK_W - 4, JOK_H - 4, 4, 0x16261f);
    fill_round_rect(x + 3, y + 3, 4, JOK_H - 6, 2, JOK_COL[d->col]);
    int cx = x + 25;
    if (d->tag2) {
        draw_text_c(d->tag1, cx, y + 7, 1, C_CREAM);
        draw_text_c(d->tag2, cx, y + 17, 1, C_CREAM);
    } else {
        draw_text_c(d->tag1, cx, y + 12, 1, C_CREAM);
    }
}

static void draw_jokers_row(const Game *g, int highlight_slot)
{
    for (int i = 0; i < JOKER_SLOTS; i++) {
        int x = JOK_X0 + i * JOK_STEP;
        int sel = (i == highlight_slot) || (g->stage == ST_SHOP && g->sel_joker == i);
        draw_joker_tile(x, JOK_Y, g->joker[i], sel);
    }
}

/* ---------- top bar ---------- */
static void draw_topbar(const Game *g)
{
    blit_bg_rows(0, 19, s_bg_top);
    fill_rect(0, 19, FB_W, 1, 0x2c5246);
    char buf[24];
    /* ante */
    char *p = app(buf, "ANTE ");
    p = app_num(p, (int)g->ante, 0);
    if (g->ante <= NUM_ANTES) app(p, "/8");
    draw_text_sh(buf, 6, 6, 1, C_CREAM, 0x05120e);
    /* center label */
    const char *lbl;
    uint32_t lcol;
    if (g->stage == ST_SHOP) { lbl = "SHOP"; lcol = C_GOLD; }
    else if (g->blind_idx == BL_BOSS) { lbl = BOSSES[game_boss_for_ante(g, g->ante)].name; lcol = C_RED; }
    else if (g->blind_idx == BL_BIG) { lbl = "BIG BLIND"; lcol = C_GOLD; }
    else { lbl = "SMALL BLIND"; lcol = C_BLUE; }
    draw_text_c_sh(lbl, 122, 6, 1, lcol, 0x05120e);
    /* money */
    p = app(buf, "$");
    app_num(p, (int)g->money, 0);
    draw_text_r_sh(buf, 234, 6, 1, C_GOLD, 0x05120e);
}

/* ---------- joker detail popup ---------- */
static int joker_ctr_by_id(const Game *g, int id)
{
    for (int i = 0; i < JOKER_SLOTS; i++) if (g->joker[i] == id) return g->joker_ctr[i];
    return 0;
}

static void draw_info_popup(const Game *g)
{
    int id = g->info_joker;
    if (id < 0 || id >= NUM_JOKERS) return;
    const JokerDef *d = &JOKERS[id];
    blend_rect(0, 0, FB_W, FB_H, 0x04100c, 160);
    int px = 14, py = 128, pw = 212, ph = 168;
    panel(px, py, pw, ph, 0x142822, RAR_COL[d->rar]);
    int scale = fit_scale(d->name, pw - 20, 2);
    draw_text_c_sh(d->name, 120, py + 12, scale, C_CREAM, 0x05120e);
    char buf[24];
    char *p = app(buf, d->rar == 0 ? "COMMON JOKER" : d->rar == 1 ? "UNCOMMON JOKER" : "RARE JOKER");
    p = app(p, " - $");
    app_num(p, d->cost, 0);
    draw_text_c(buf, 120, py + 32, 1, RAR_COL[d->rar]);
    /* description, word wrapped */
    wrap_c(d->desc, 120, py + 50, 30, 12, C_CREAM);
    int by = py + ph - 40;
    if (d->kind == JK_GROW || d->kind == JK_MONEY || d->kind == JK_DISCARD) {
        int v = 0;
        if (d->kind == JK_GROW) v = joker_ctr_by_id(g, id);
        else if (d->kind == JK_MONEY) v = (int)(g->money / 5);
        else v = g->discards_left;
        char b2[28];
        char *p = app_num(app(b2, "NOW +"), v, 0);
        app(p, " MULT");
        draw_text_c(b2, 120, by - 14, 1, C_GOLD);
    }
    draw_text_c("TAP TO CLOSE", 120, py + ph - 16, 1, C_DIM);
}

/* ---------- screen: title ---------- */
static void draw_title(const Game *g)
{
    blit_bg(1);
    /* sparkles */
    fill_quad(31, 122, 35, 130, 31, 138, 27, 130, 0xffd35a);
    fill_quad(208, 136, 212, 143, 208, 150, 204, 143, 0x8fd0ff);
    fill_quad(199, 222, 202, 228, 199, 234, 196, 228, 0xffd35a);
    draw_text_c_sh("BALATRO", 120, 52, 5, C_GOLD, 0x6b1f12);
    draw_text_c("POKER ROGUELIKE", 120, 96, 2, C_BLUE);
    /* fan of cards */
    draw_card_back(34, 152, 56, 80, 0);
    draw_card_back(150, 152, 56, 80, 0);
    draw_card(90, 132, 60, 86, SUIT_HEART * 13 + RANK_ACE, 0);
    draw_text_c("FAN CLONE - NOT AFFILIATED", 120, 412, 1, C_DIM2);
    button(T_NEW_X, T_NEW_Y, T_NEW_W, T_NEW_H, "NEW RUN", 2, 1, C_GOLD_D, C_GOLD_L, 0x2a1608);
    button(T_HELP_X, T_HELP_Y, T_HELP_W, T_HELP_H, "HOW TO PLAY", 2, 1, C_BLUE_D, 0x8fd0ff, 0x0a1c30);
    /* stats */
    {
        char buf[40];
        char *p = app_num(app(buf, "BEST ANTE "), (int)g->best_ante, 0);
        app_num(app(p, "   WINS "), (int)g->wins, 0);
        draw_text_c(buf, 120, 376, 1, C_CREAM);
    }
}

/* ---------- screen: help ---------- */
static const char *HELP_LINES[] = {
    "BEAT 3 BLINDS IN EACH ANTE.",
    "BEAT THE ANTE 8 BOSS TO WIN.",
    "PLAY POKER HANDS TO REACH THE TARGET.",
    "TAP UP TO 5 CARDS, THEN PRESS PLAY.",
    "",
    "HAND VALUES (CHIPS X MULT):",
    "HIGH CARD 5X1    PAIR 10X2",
    "TWO PAIR 20X2    THREE KIND 30X3",
    "STRAIGHT 30X4    FLUSH 35X4",
    "FULL HOUSE 40X4  FOUR KIND 60X7",
    "STRAIGHT FLUSH 100X8",
    "",
    "DISCARD TO DRAW NEW CARDS.",
    "WIN ROUNDS FOR CASH. IN THE SHOP,",
    "BUY JOKERS AND HAND UPGRADES.",
    "TAP A JOKER TO READ IT.",
    "SKIP A BLIND FOR QUICK CASH.",
    "BOSS BLINDS HAVE EXTRA RULES!",
};

static void draw_help(void)
{
    blit_bg(1);
    panel(8, 14, 224, 358, 0x122a24, C_GOLD_D);
    draw_text_c_sh("HOW TO PLAY", 120, 28, 2, C_GOLD, 0x05120e);
    int y = 56;
    int nl = (int)(sizeof(HELP_LINES) / sizeof(HELP_LINES[0]));
    for (int i = 0; i < nl; i++) {
        if (HELP_LINES[i][0] == 0) { y += 6; continue; }
        draw_text_c(HELP_LINES[i], 120, y, 1, (i == 5 || i == 11) ? C_GOLD : C_CREAM);
        y += 12;
    }
    button(H_BACK_X, H_BACK_Y, H_BACK_W, H_BACK_H, "BACK", 2, 1, C_GOLD_D, C_GOLD_L, 0x2a1608);
}

/* ---------- screen: blind select ---------- */
static void draw_blind(const Game *g)
{
    blit_bg(0);
    draw_topbar(g);
    draw_jokers_row(g, -1);
    int is_boss = g->blind_idx == BL_BOSS;
    const BossDef *bd = game_blind_boss(g);
    uint32_t border = is_boss ? C_RED : (g->blind_idx == BL_BIG ? C_GOLD_D : C_BLUE_D);
    panel(10, 60, 220, 214, 0x122a24, border);
    const char *head = is_boss ? "BOSS BLIND" : (g->blind_idx == BL_BIG ? "BIG BLIND" : "SMALL BLIND");
    uint32_t hcol = is_boss ? C_RED : (g->blind_idx == BL_BIG ? C_GOLD : C_BLUE);
    draw_text_c_sh(head, 120, 72, 2, hcol, 0x05120e);
    if (is_boss && bd) {
        int sc = fit_scale(bd->name, 200, 2);
        draw_text_c_sh(bd->name, 120, 98, sc, C_CREAM, 0x05120e);
    } else {
        draw_text_c("SCORE TO BEAT", 120, 102, 1, C_DIM);
    }
    uint32_t tgt = game_target(g);
    char buf[24];
    buf[0] = 0;
    fmt_int(buf, (int)tgt, 1);
    int ts = fit_scale(buf, 200, 3);
    draw_text_c_sh(buf, 120, 126, ts, C_GOLD, 0x05120e);
    /* reward */
    {
        char rb[24];
        char *p = app(rb, "REWARD $");
        app_num(p, game_reward(g->blind_idx), 0);
        draw_text_c(rb, 120, 158, 1, C_CREAM);
    }
    fill_rect(24, 174, 192, 1, 0x2b574a);
    if (is_boss && bd) {
        wrap_c(bd->desc, 120, 182, 28, 12, 0xffc2b6);
    } else {
        /* preview of the next blind */
        char nb[32];
        app(app(nb, "NEXT: "), g->blind_idx == BL_SMALL ? "BIG BLIND" : "A BOSS BLIND");
        draw_text_c(nb, 120, 190, 1, C_DIM);
    }
    fill_rect(24, 218, 192, 1, 0x2b574a);
    if (g->blind_idx == BL_BOSS) {
        draw_text_c("A BOSS BLIND CANNOT BE SKIPPED", 120, 230, 1, C_DIM);
    } else {
        char sb[24];
        char *p = app(sb, "OR SKIP FOR +$");
        p = app_num(p, game_skip_bonus(g->blind_idx), 0);
        app(p, " CASH");
        draw_text_c(sb, 120, 230, 1, C_DIM);
    }
    draw_text_c("TAP A JOKER TO READ IT", 120, 252, 1, C_DIM2);

    button(B_PLAY_X, B_PLAY_Y, B_PLAY_W, B_PLAY_H, "PLAY BLIND", 2, 1, C_GOLD_D, C_GOLD_L, 0x2a1608);
    if (g->blind_idx == BL_BOSS) {
        button(B_SKIP_X, B_SKIP_Y, B_SKIP_W, B_SKIP_H, "NO SKIP ON BOSS", 2, 0, C_BLUE_D, 0x8fd0ff, 0x0a1c30);
    } else {
        char sb[20];
        char *p = app(sb, "SKIP FOR +$");
        app_num(p, game_skip_bonus(g->blind_idx), 0);
        button(B_SKIP_X, B_SKIP_Y, B_SKIP_W, B_SKIP_H, sb, 2, 1, C_BLUE_D, 0x8fd0ff, 0x0a1c30);
    }
    button(B_ABANDON_X, B_ABANDON_Y, B_ABANDON_W, B_ABANDON_H, "ABANDON RUN", 1, 1, 0x1c3a32, 0x3f6a5c, C_DIM);
}

/* ---------- screen: play ---------- */
static void draw_played_cards(const Game *g)
{
    int cur = -1;
    if (!g->anim_void && g->anim_show < g->anim_nsteps && g->anim_steps[g->anim_show].kind == STEP_CARD)
        cur = g->anim_steps[g->anim_show].idx;
    for (int i = 0; i < g->anim_nplayed; i++) {
        int x = PZ_CARD_X0 + i * PZ_CARD_STEP;
        int y = PZ_CARD_Y;
        int flags = 0;
        if (g->anim_void) {
            flags = CF_DEAD;
        } else if (g->anim_score_mask & (1u << i)) {
            if (i == cur) { flags = CF_POP; y -= 4; }
        } else {
            flags = CF_DEAD;
        }
        draw_card(x, y, PZ_CARD_W, PZ_CARD_H, g->anim_played[i], flags);
    }
}

static void draw_box_value(const char *label, int v, int bx, int by, int bw, int bh,
                           uint32_t fill, uint32_t border, uint32_t lcol)
{
    fill_round_rect(bx, by, bw, bh, 7, border);
    fill_round_rect(bx + 2, by + 2, bw - 4, bh - 4, 6, fill);
    draw_text_c(label, bx + bw / 2, by + 4, 1, lcol);
    char buf[16];
    fmt_int(buf, v, 1);
    int sc = fit_scale(buf, bw - 12, 3);
    draw_text_c_sh(buf, bx + bw / 2, by + 14 + (26 - 7 * sc) / 2, sc, 0xffffff, 0x05120e);
}

static void draw_scoring_popup(const Game *g)
{
    if (g->anim_void) return;
    if (g->anim_show >= g->anim_nsteps) return;
    const ScoreStep *s = &g->anim_steps[g->anim_show];
    int rise = (int)g->anim_t / 22;
    if (rise > 12) rise = 12;
    if (s->kind == STEP_CARD) {
        int cxp = PZ_CARD_X0 + s->idx * PZ_CARD_STEP + PZ_CARD_W / 2;
        char buf[16];
        buf[0] = '+';
        fmt_int(buf + 1, s->chips, 0);
        int w = text_w(buf, 2) + 10;
        int x = cxp - w / 2;
        int y = PZ_CARD_Y - 8 - rise;
        if (x < 2) x = 2;
        if (x + w > FB_W - 2) x = FB_W - 2 - w;
        fill_round_rect(x, y, w, 20, 6, 0x0c2a4a);
        fill_round_rect(x + 1, y + 1, w - 2, 18, 5, 0x1f4f8f);
        draw_text_c(buf, x + w / 2, y + 3, 2, 0xffffff);
    } else if (s->kind == STEP_JOKER) {
        int cx = JOK_X0 + s->idx * JOK_STEP + JOK_W / 2;
        char l1[20], l2[20];
        l1[0] = 0; l2[0] = 0;
        int nl = 0;
        if (s->chips != 0) {
            char *p = app_num(app(l1, "+"), s->chips, 0);
            app(p, " CHIPS");
            nl = 1;
        }
        char *dst = nl ? l2 : l1;
        if (s->mult != 0) {
            char *p = app_num(app(dst, "+"), s->mult, 0);
            app(p, " MULT");
        } else if (s->x10 != 10) {
            char *p = app_num(app(dst, "X"), s->x10 / 10, 0);
            app(p, " MULT");
        }
        if (dst[0]) nl++;
        if (nl == 0) return;
        int w1 = l1[0] ? text_w(l1, 1) : 0;
        int w2 = l2[0] ? text_w(l2, 1) : 0;
        int w = (w1 > w2 ? w1 : w2) + 8;
        if (w < 24) w = 24;
        int x = cx - w / 2;
        if (x < 2) x = 2;
        if (x + w > FB_W - 2) x = FB_W - 2 - w;
        int h = 6 + nl * 11;
        int y = 56 + (rise > 0 ? (6 - rise / 3) : 6);
        if (y < 54) y = 54;
        fill_round_rect(x, y, w, h, 5, 0x05120e);
        fill_round_rect(x + 1, y + 1, w - 2, h - 2, 4, 0x3a1714);
        if (l1[0]) draw_text_c(l1, x + w / 2, y + 4, 1, 0x9fd8ff);
        if (l2[0]) draw_text_c(l2, x + w / 2, y + 4 + (l1[0] ? 11 : 0), 1, 0xffc2b6);
    } else if (s->kind == STEP_TOTAL) {
        char buf[20];
        buf[0] = '+';
        fmt_int(buf + 1, s->gain, 1);
        int sc = fit_scale(buf, 220, 4);
        int w = text_w(buf, sc);
        int x = 120 - w / 2;
        int y = 122 - sc * 2;
        draw_text_sh(buf, x + 2, y + 2, sc, 0xffe066, 0x3a1208);
        draw_text_plain(buf, x, y, sc, 0xffe066);
    }
}

static void draw_anim_zone(const Game *g)
{
    draw_played_cards(g);
    if (g->anim_void) {
        draw_text_c_sh("NO SCORE", 120, 176, 2, C_RED, 0x05120e);
        int bk = game_boss_kind(g);
        const char *why = "HAND VOIDED";
        if (bk == BE_STRICT) why = HINT_STRICT;
        else if (bk == BE_ECHO) why = HINT_ECHO;
        int sc = fit_scale(why, 228, 1);
        draw_text_c(why, 120, 200, sc, 0xffc2b6);
        return;
    }
    const char *hn = hand_name(g->anim_type);
    int hs = fit_scale(hn, 228, 2);
    draw_text_c_sh(hn, 120, 168, hs, C_GOLD, 0x05120e);
    draw_box_value("CHIPS", (int)g->anim_chips, CBOX_X, CBOX_Y, CBOX_W, CBOX_H, 0x1d4a86, 0x63b0ff, 0xbfe0ff);
    draw_box_value("MULT", (int)g->anim_mult, MBOX_X, MBOX_Y, MBOX_W, MBOX_H, 0x9a322c, 0xff8a7a, 0xffd0c8);
    draw_text_c_sh("X", 120, 205, 3, C_GOLD, 0x05120e);
    draw_scoring_popup(g);
}

static void draw_idle_zone(const Game *g)
{
    int sel = game_sel_count(g);
    int bk = game_boss_kind(g);
    if (sel == 0) {
        const BossDef *bd = game_blind_boss(g);
        if (bd) {
            wrap_c(bd->desc, 120, 174, 34, 12, 0xffc2b6);
            draw_text_c("TAP UP TO 5 CARDS, THEN PLAY", 120, 214, 1, C_DIM2);
        } else {
            draw_text_c_sh("PICK YOUR HAND", 120, 180, 2, 0x4f8f7a, 0x05120e);
            draw_text_c("TAP UP TO 5 CARDS, THEN PLAY", 120, 204, 1, C_DIM);
            draw_text_c("DISCARD UNUSED CARDS TO REDRAW", 120, 218, 1, C_DIM2);
        }
        return;
    }
    int type = -1;
    const char *why = 0;
    game_preview(g, &type, &why);
    if (why) {
        draw_text_c_sh(why, 120, 178, 1, C_RED, 0x05120e);
        draw_text_c("THIS HAND SCORES 0", 120, 196, 1, 0xffc2b6);
        return;
    }
    const char *hn = hand_name(type);
    int hs = fit_scale(hn, 228, 2);
    draw_text_c_sh(hn, 120, 176, hs, C_GOLD, 0x05120e);
    int c, m;
    hand_base(g, type, bk == BE_SHARD, &c, &m);
    char buf[40];
    char *p = app_num(app(buf, "LEVEL "), (int)g->lvl[type], 0);
    p = app_num(app(p, "   BASE "), c, 0);
    app_num(app(p, " X "), m, 0);
    draw_text_c(buf, 120, 200, 1, C_DIM);
    draw_text_c("JOKERS ADD TO THIS WHEN YOU PLAY", 120, 218, 1, C_DIM2);
}

static void draw_play(const Game *g)
{
    blit_bg(0);
    draw_topbar(g);
    int hl = -1;
    if (g->anim && !g->anim_void && g->anim_show < g->anim_nsteps && g->anim_steps[g->anim_show].kind == STEP_JOKER)
        hl = g->anim_steps[g->anim_show].idx;
    draw_jokers_row(g, hl);
    /* score panel */
    panel(S_PANEL_X, S_PANEL_Y, S_PANEL_W, S_PANEL_H, C_PANEL, C_BORDER);
    draw_text_c("HANDS", 36, S_PANEL_Y + 5, 1, C_DIM);
    {
        char num[8];
        fmt_int(num, (int)g->hands_left, 0);
        draw_text_c_sh(num, 36, S_PANEL_Y + 16, 3, g->hands_left ? C_GOLD : C_RED, 0x05120e);
    }
    draw_text_c("DISCARDS", 204, S_PANEL_Y + 5, 1, C_DIM);
    {
        char num[8];
        fmt_int(num, (int)g->discards_left, 0);
        draw_text_c_sh(num, 204, S_PANEL_Y + 16, 3, g->discards_left ? C_BLUE : C_RED, 0x05120e);
    }
    {
        char num[20];
        fmt_int(num, game_score_shown(g), 1);
        int sc = fit_scale(num, 100, 3);
        draw_text_c_sh(num, 120, S_PANEL_Y + (sc == 3 ? 3 : 7), sc, C_CREAM, 0x05120e);
        char tb[24];
        app_num(app(tb, "OF "), (int)g->target, 1);
        draw_text_c(tb, 120, S_PANEL_Y + 32, 1, C_DIM);
    }
    if (g->anim) draw_anim_zone(g); else draw_idle_zone(g);
    /* hand */
    for (int i = 0; i < g->hand_n; i++) {
        int col = i % 4, row = i / 4;
        int x = HX + col * HSTEP;
        int y = (row ? HY1 : HY0) - (g->sel[i] ? HLIFT : 0);
        draw_card(x, y, HW, HH, g->hand[i], g->sel[i] ? CF_SEL : 0);
    }
    /* buttons */
    int sel = game_sel_count(g);
    int can_act = !g->anim && sel > 0;
    button(PL_PLAY_X, PL_PLAY_Y, PL_PLAY_W, PL_PLAY_H, "PLAY", 2, can_act, C_GOLD_D, C_GOLD_L, 0x2a1608);
    button(PL_DISC_X, PL_DISC_Y, PL_DISC_W, PL_DISC_H, "DISCARD", 1, can_act && g->discards_left > 0, C_BLUE_D, 0x8fd0ff, 0xffffff);
    button(PL_SORT_X, PL_SORT_Y, PL_SORT_W, PL_SORT_H, "SORT", 1, !g->anim, 0x1c3a32, 0x3f6a5c, C_CREAM);
}

/* ---------- screen: cashout ---------- */
static void draw_cashout(const Game *g)
{
    blit_bg(1);
    panel(16, 66, 208, 262, 0x122a24, C_GOLD_D);
    draw_text_c_sh("ROUND WON", 120, 80, 3, C_GOLD, 0x05120e);
    {
        char buf[40];
        char *p = app_num(app(buf, "SCORE "), (int)g->round_score, 1);
        app_num(app(p, " / "), (int)g->target, 1);
        draw_text_c(buf, 120, 108, 1, C_DIM);
    }
    fill_rect(28, 124, 184, 1, 0x2b574a);
    struct { const char *lbl; int val; } rows[3];
    rows[0].lbl = "BLIND REWARD"; rows[0].val = g->cash_reward;
    rows[1].lbl = "HANDS LEFT"; rows[1].val = g->cash_hands;
    rows[2].lbl = "INTEREST"; rows[2].val = g->cash_interest;
    for (int i = 0; i < 3; i++) {
        int y = 136 + i * 22;
        draw_text_plain(rows[i].lbl, 30, y, 1, C_CREAM);
        char num[12];
        num[0] = '$';
        fmt_int(num + 1, rows[i].val, 0);
        draw_text_r_sh(num, 210, y, 1, C_GOLD, 0x05120e);
    }
    fill_rect(28, 204, 184, 1, 0x2b574a);
    draw_text_sh("TOTAL", 30, 216, 2, C_CREAM, 0x05120e);
    {
        char num[12];
        num[0] = '$';
        fmt_int(num + 1, (int)g->cash_total, 0);
        draw_text_r_sh(num, 210, 216, 2, C_GOLD, 0x05120e);
    }
    {
        char buf[32];
        app_num(app(buf, "YOU NOW HAVE $"), (int)g->money, 0);
        draw_text_c(buf, 120, 248, 1, C_DIM);
    }
    if (g->ante == NUM_ANTES && g->blind_idx == BL_BOSS)
        draw_text_c("FINAL BOSS DEFEATED!", 120, 270, 1, C_GOLD);
    else
        draw_text_c("INTEREST IS $1 PER $5 HELD, MAX $5", 120, 270, 1, C_DIM2);
    button(CO_BTN_X, CO_BTN_Y, CO_BTN_W, CO_BTN_H, "COLLECT", 2, 1, C_GOLD_D, C_GOLD_L, 0x2a1608);
}

/* ---------- screen: shop ---------- */
static void shop_button(int x, int y, int w, int h, const char *l1, const char *l2,
                        int enabled, uint32_t fill, uint32_t hi, uint32_t col2)
{
    if (!enabled) { fill = 0x1c332d; hi = 0x2c4a42; }
    fill_round_rect(x, y + 3, w, h, 8, 0x05120e);
    fill_round_rect(x, y, w, h, 8, hi);
    fill_round_rect(x + 2, y + 2, w - 4, h - 4, 7, fill);
    draw_text_c(l1, x + w / 2, y + 6, 1, enabled ? C_CREAM : 0x6f8a80);
    draw_text_c(l2, x + w / 2, y + 19, 1, enabled ? col2 : 0x6f8a80);
}

static void draw_shop(const Game *g)
{
    blit_bg(0);
    draw_topbar(g);
    draw_jokers_row(g, -1);
    /* two joker offers */
    for (int k = 0; k < SHOP_JOKERS; k++) {
        int x = k == 0 ? SH_OFF0_X : SH_OFF1_X;
        int id = g->shop_j[k];
        uint32_t border = (id >= 0) ? RAR_COL[JOKERS[id].rar] : C_BORDER;
        panel(x, SH_OFF_Y, SH_OFF_W, SH_OFF_H, 0x122822, border);
        if (id < 0 || g->shop_j_sold[k]) {
            draw_text_c_sh("SOLD", x + SH_OFF_W / 2, SH_OFF_Y + 46, 2, C_DIM, 0x05120e);
            continue;
        }
        const JokerDef *d = &JOKERS[id];
        int nsc = fit_scale(d->name, SH_OFF_W - 14, 2);
        if (nsc < 2) nsc = 1;
        draw_text_c(d->name, x + SH_OFF_W / 2, SH_OFF_Y + 8, nsc, C_CREAM);
        draw_text_c(d->rar == 0 ? "COMMON" : d->rar == 1 ? "UNCOMMON" : "RARE",
                    x + SH_OFF_W / 2, SH_OFF_Y + (nsc == 2 ? 26 : 20), 1, RAR_COL[d->rar]);
        fill_rect(x + 10, SH_OFF_Y + 38, SH_OFF_W - 20, 1, 0x2b574a);
        /* description wrapped to 15 chars */
        wrap_c(d->desc, x + SH_OFF_W / 2, SH_OFF_Y + 44, 15, 11, C_CREAM);
        {
            char num[8];
            num[0] = '$';
            fmt_int(num + 1, d->cost, 0);
            draw_text_c_sh(num, x + SH_OFF_W / 2, SH_OFF_Y + 98, 2,
                          (int)g->money >= d->cost ? C_GOLD : C_RED, 0x05120e);
        }
    }
    /* upgrade offer */
    panel(SH_UP_X, SH_UP_Y, SH_UP_W, SH_UP_H, 0x122822, 0x58a8e8);
    if (g->shop_up < 0 || g->shop_up_sold) {
        draw_text_c_sh("SOLD", 120, SH_UP_Y + 18, 2, C_DIM, 0x05120e);
    } else {
        int t = g->shop_up;
        char buf[48];
        char *p = app(buf, "UPGRADE: ");
        app(p, HANDS[t].name);
        draw_text_plain(buf, SH_UP_X + 10, SH_UP_Y + 8, 1, C_BLUE);
        int lv = g->lvl[t];
        if (lv >= 99) {
            app(buf, "LEVEL MAX");
        } else {
            /* line 2: LV.x > LV.y  +a CHIPS +b MULT */
            p = app_num(app(buf, "LV."), lv, 0);
            p = app_num(app(p, " > LV."), lv + 1, 0);
            p = app_num(app(p, " +"), HANDS[t].lvl_chips, 0);
            p = app_num(app(p, " CHIPS +"), HANDS[t].lvl_mult, 0);
            app(p, " MULT");
        }
        draw_text_plain(buf, SH_UP_X + 10, SH_UP_Y + 22, 1, C_CREAM);
        draw_text_plain("LEVEL UP THIS POKER HAND", SH_UP_X + 10, SH_UP_Y + 38, 1, C_DIM2);
        {
            char pr[8];
            pr[0] = '$';
            fmt_int(pr + 1, UPGRADE_COST, 0);
            draw_text_r_sh(pr, SH_UP_X + SH_UP_W - 8, SH_UP_Y + 17, 2,
                           (int)g->money >= UPGRADE_COST ? C_GOLD : C_RED, 0x05120e);
        }
    }
    /* selection / hints */
    if (g->sel_joker >= 0 && g->joker[g->sel_joker] >= 0) {
        int id = g->joker[g->sel_joker];
        const JokerDef *d = &JOKERS[id];
        panel(8, 246, 224, 94, 0x142822, C_GOLD_D);
        int sc = fit_scale(d->name, 208, 2);
        draw_text_c_sh(d->name, 120, 254, sc, C_CREAM, 0x05120e);
        wrap_c(d->desc, 120, 276, 30, 11, C_CREAM);
        char buf[32];
        app_num(app(buf, "PRESS SELL TO GET $"), game_sell_value(id), 0);
        draw_text_c(buf, 120, 312, 1, C_GOLD);
    } else {
        draw_text_c("TAP AN OFFER TO BUY IT", 120, 264, 1, C_DIM);
        draw_text_c("TAP YOUR JOKER, THEN SELL", 120, 280, 1, C_DIM);
        draw_text_c("REROLL FOR NEW OFFERS", 120, 296, 1, C_DIM2);
    }
    int sell_ok = g->sel_joker >= 0 && g->joker[g->sel_joker] >= 0;
    {
        char pr[8];
        pr[0] = '$';
        fmt_int(pr + 1, (int)g->reroll_cost, 0);
        shop_button(SH_REROLL_X, SH_REROLL_Y, SH_REROLL_W, SH_REROLL_H, "REROLL", pr,
                    (int)g->money >= (int)g->reroll_cost, C_BLUE_D, 0x8fd0ff, C_GOLD);
    }
    {
        /* two-line sell button: SELL / price */
        char sp[10];
        if (sell_ok) app_num(app(sp, "$"), game_sell_value(g->joker[g->sel_joker]), 0);
        else app(sp, "--");
        shop_button(SH_SELL_X, SH_SELL_Y, SH_SELL_W, SH_SELL_H, "SELL", sp, sell_ok, C_GOLD_D, C_GOLD_L, 0x2a1608);
    }
    shop_button(SH_NEXT_X, SH_NEXT_Y, SH_NEXT_W, SH_NEXT_H, "NEXT", "BLIND", 1, C_GREEN_D, C_GREEN, C_DIM);
}

/* ---------- screen: win ---------- */
static void draw_win(const Game *g)
{
    blit_bg(1);
    panel(16, 66, 208, 232, 0x122a24, C_GOLD);
    draw_text_c_sh("YOU WIN!", 120, 84, 4, C_GOLD, 0x6b1f12);
    draw_text_c("ANTE 8 BEATEN", 120, 130, 2, C_CREAM);
    fill_rect(28, 154, 184, 1, 0x2b574a);
    {
        char buf[40];
        char *p = app_num(app(buf, "RUNS "), (int)g->runs, 0);
        app_num(app(p, "   WINS "), (int)g->wins, 0);
        draw_text_c(buf, 120, 166, 1, C_CREAM);
    }
    {
        char buf[32];
        app_num(app(buf, "BANK $"), (int)g->money, 0);
        draw_text_c(buf, 120, 184, 2, C_GOLD);
    }
    draw_text_c("KEEP GOING FOR ENDLESS MODE", 120, 216, 1, C_DIM);
    draw_text_c("OR START A NEW RUN FROM THE TITLE", 120, 230, 1, C_DIM2);
    draw_text_c("THANK YOU FOR PLAYING!", 120, 258, 1, C_DIM);
    button(W_ENDLESS_X, W_ENDLESS_Y, W_ENDLESS_W, W_ENDLESS_H, "ENDLESS", 2, 1, C_GOLD_D, C_GOLD_L, 0x2a1608);
    button(W_TITLE_X, W_TITLE_Y, W_TITLE_W, W_TITLE_H, "TITLE", 2, 1, 0x1c3a32, 0x3f6a5c, C_CREAM);
}

/* ---------- screen: game over ---------- */
static void draw_over(const Game *g)
{
    blit_bg(1);
    panel(16, 66, 208, 232, 0x122a24, C_RED_D);
    draw_text_c_sh("GAME OVER", 120, 84, 3, C_RED, 0x3a0c08);
    draw_text_c("YOU REACHED", 120, 122, 1, C_DIM);
    {
        char buf[24];
        app_num(app(buf, "ANTE "), (int)g->ante, 0);
        draw_text_c_sh(buf, 120, 136, 3, C_GOLD, 0x05120e);
    }
    const char *bl = g->blind_idx == BL_BOSS ? BOSSES[game_boss_for_ante(g, g->ante)].name :
                     (g->blind_idx == BL_BIG ? "BIG BLIND" : "SMALL BLIND");
    draw_text_c(bl, 120, 170, 1, C_CREAM);
    {
        char buf[32];
        char *p = app_num(app(buf, "SCORE "), (int)g->round_score, 1);
        app_num(app(p, " / "), (int)g->target, 1);
        draw_text_c(buf, 120, 186, 1, C_DIM);
    }
    fill_rect(28, 204, 184, 1, 0x2b574a);
    {
        char buf[40];
        char *p = app_num(app(buf, "BEST ANTE "), (int)g->best_ante, 0);
        app_num(app(p, "   WINS "), (int)g->wins, 0);
        draw_text_c(buf, 120, 220, 1, C_CREAM);
    }
    {
        char buf[24];
        app_num(app(buf, "RUNS PLAYED "), (int)g->runs, 0);
        draw_text_c(buf, 120, 238, 1, C_DIM);
    }
    draw_text_c("THE HOUSE ALWAYS WINS. TRY AGAIN!", 120, 266, 1, C_DIM2);
    button(O_NEW_X, O_NEW_Y, O_NEW_W, O_NEW_H, "NEW RUN", 2, 1, C_GOLD_D, C_GOLD_L, 0x2a1608);
    button(O_TITLE_X, O_TITLE_Y, O_TITLE_W, O_TITLE_H, "TITLE", 2, 1, 0x1c3a32, 0x3f6a5c, C_CREAM);
}

/* ---------- toast ---------- */
static void draw_toast_pill(void)
{
    if (!s_toast[0]) return;
    if ((int32_t)(s_toast_until - s_now) <= 0) return;
    int w = text_w(s_toast, 1) + 22;
    int x = 120 - w / 2;
    fill_round_rect(x, 112, w, 22, 8, 0x05120e);
    fill_round_rect(x + 1, 113, w - 2, 20, 7, 0x2b1f0c);
    fill_round_rect(x + 2, 114, w - 4, 18, 6, 0x3a2a10);
    draw_text_c(s_toast, 120, 120, 1, 0xffe08a);
}

/* ---------- API ---------- */
static int mem_same(const void *a, const void *b, int n)
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    for (int i = 0; i < n; i++) if (x[i] != y[i]) return 0;
    return 1;
}

void draw_init(void)
{
    s_fb = hb_raw_fb();
    if (!s_bg_ok) bg_build();
    s_toast[0] = 0;
    s_toast_until = 0;
    s_drawn_ok = 0;
}

void draw_toast(const char *msg)
{
    int i = 0;
    while (msg[i] && i < (int)sizeof(s_toast) - 1) { s_toast[i] = msg[i]; i++; }
    s_toast[i] = 0;
    s_toast_until = s_now + 1400u;
}

void draw_frame(const Game *g, uint32_t now_ms)
{
    s_now = now_ms;
    if (!s_fb) s_fb = hb_raw_fb();
    if (!s_bg_ok) bg_build();
    /* The framebuffer keeps its pixels between heartbeats, and the image only
     * depends on the game state and the toast. Skip the redraw when neither
     * changed: static screens then cost nothing per frame. */
    int vis = (s_toast[0] && (int32_t)(s_toast_until - s_now) > 0) ? 1 : 0;
    if (s_drawn_ok && vis == s_drawn_vis &&
        (!vis || mem_same(s_toast, s_drawn_toast, (int)sizeof(s_toast))) &&
        mem_same(&s_drawn, g, (int)sizeof(Game))) return;
    switch (g->stage) {
    case ST_TITLE: draw_title(g); break;
    case ST_HELP: draw_help(); break;
    case ST_BLIND: draw_blind(g); break;
    case ST_PLAY: draw_play(g); break;
    case ST_CASHOUT: draw_cashout(g); break;
    case ST_SHOP: draw_shop(g); break;
    case ST_WIN: draw_win(g); break;
    case ST_OVER: draw_over(g); break;
    default: blit_bg(1); break;
    }
    if (g->info_joker >= 0 && (g->stage == ST_BLIND || g->stage == ST_PLAY)) draw_info_popup(g);
    draw_toast_pill();
    s_drawn = *g;
    for (int i = 0; i < (int)sizeof(s_toast); i++) s_drawn_toast[i] = s_toast[i];
    s_drawn_vis = (uint8_t)vis;
    s_drawn_ok = 1;
}
