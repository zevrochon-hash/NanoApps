/*
 * draw.c - iTunes EQ (fan clone): all drawing into the 240x432 XRGB
 * framebuffer. A light Aqua-style panel modeled on the iTunes Equalizer
 * window: dark title bar, ON box, blue preset selector, preamp and ten band
 * sliders with blue knobs, and a dark player strip with the demo songs.
 * Pure integer math.
 */
#include "hb_raw_surface.h"
#include "eq.h"
#include "draw.h"

static uint32_t *s_fb;
static uint32_t s_bg[SCREEN_H];

/* ---------- font: 5x7 glyphs, A-Z 0-9 then - ! + : . ? , $ / ( ) > < ---------- */
#define FONT_N 49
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
    { 0x00, 0x02, 0x04, 0x08, 0x04, 0x02, 0x00 }, /* < */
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
    case '<': return 48;
    default: return -1;
    }
}

/* ---------- colors ---------- */
#define C_BAR       0x26344cu
#define C_BAR_DK    0x172338u
#define C_BAR_HI    0x36486au
#define C_TEXT_DK   0x253246u
#define C_TEXT_DIM  0x67748au
#define C_WHITE     0xf4f8ffu
#define C_GOLD      0xffd54au

#define C_PANEL     0x141e2cu
#define C_PANEL_ED  0x2c4060u
#define C_BOX_TP    0x3f6396u
#define C_BOX_IN    0x1e3354u
#define C_BTN_BUSY  0x2f9a5eu
#define C_BTN_BUSY_E 0x1d6a42u
#define C_BTN_PAUS  0x2f74d8u
#define C_BTN_PAUS_E 0x1d4a92u

#define C_KNOB_EDGE 0x23528fu
#define C_KNOB      0x3f8ee8u
#define C_KNOB_TOP  0x5aa6f2u
#define C_KNOB_DOT  0xf4f8ffu
#define C_KNOB_OFF1 0x5a6474u
#define C_KNOB_OFF2 0x9aa4b2u
#define C_KNOB_OFF3 0xb4bcc8u

#define COL_LBL_COUNT 11

static const char *const COL_LBL[COL_LBL_COUNT] = {
    "PRE", "32", "64", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"
};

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
    if (!s_fb) return;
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
    if (!s_fb || r <= 0) return;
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

static void tri_left(int cx, int cy, int s, uint32_t c)
{
    /* left-pointing triangle: apex at (cx, cy), base at cx + s */
    for (int i = 0; i <= s; i++) fill_rect(cx + i, cy - i, 1, 2 * i + 1, c);
}

static void tri_right(int cx, int cy, int s, uint32_t c)
{
    /* right-pointing triangle: apex at (cx, cy), base at cx - s */
    for (int i = 0; i <= s; i++) fill_rect(cx - i, cy - i, 1, 2 * i + 1, c);
}

static void thick_line(int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int steps = dx > 0 ? dx : -dx;
    if (dy > steps) steps = dy;
    if (-dy > steps) steps = -dy;
    if (steps <= 0) { fill_disc(x0, y0, 1, c); return; }
    for (int i = 0; i <= steps; i++) {
        int x = x0 + (dx * i) / steps;
        int y = y0 + (dy * i) / steps;
        fill_disc(x, y, 1, c);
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
    if (!s_fb) return;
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
                        if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H)
                            s_fb[py * SCREEN_W + px] = c;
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

static void draw_text_c_sh(const char *s, int cx, int y, int scale, uint32_t c, uint32_t sh)
{
    int o = scale >= 3 ? 3 : (scale == 2 ? 2 : 1);
    draw_text_c(s, cx + o, y + o, scale, sh);
    draw_text_c(s, cx, y, scale, c);
}

/* ---------- static background ---------- */
void draw_init(void)
{
    s_fb = hb_raw_fb();
    for (int y = 0; y < SCREEN_H; y++) {
        if (y < 25) s_bg[y] = C_BAR;
        else if (y < 362) {
            int t = ((y - 25) * 256) / (362 - 25);
            s_bg[y] = mix_rgb(0xd9dee6u, 0xbac2cfu, t);
        } else s_bg[y] = C_PANEL;
    }
}

/* ---------- controls ---------- */
static void draw_checkbox(const EqState *g)
{
    if (g->on) {
        fill_round_rect(8, 32, 16, 16, 4, 0x24548f);
        fill_round_rect(9, 33, 14, 14, 3, 0x3f8ee8);
        fill_round_rect(10, 34, 12, 5, 2, 0x6fb0f4);
        thick_line(12, 41, 15, 44, 0xffffff);
        thick_line(15, 44, 21, 37, 0xffffff);
    } else {
        fill_round_rect(8, 32, 16, 16, 4, 0x8a94a3);
        fill_round_rect(9, 33, 14, 14, 3, 0xf2f5fa);
        fill_round_rect(10, 34, 12, 5, 2, 0xffffff);
    }
    draw_text("ON", 29, 37, 1, g->on ? C_TEXT_DK : C_TEXT_DIM);
}

static void draw_preset_btn(const EqState *g)
{
    const char *name = preset_name(g->preset);
    /* drop shadow, body, gloss: Aqua blue popup button */
    fill_round_rect(61, 32, 170, 22, 6, 0x7d8999);
    fill_round_rect(60, 30, 170, 22, 6, 0x27457c);
    fill_round_rect(61, 31, 168, 20, 5, 0x5b94e8);
    fill_round_rect(64, 32, 162, 8, 3, 0x7fb0f2);
    /* arrows */
    tri_left(67, 42, 5, 0x1c3c70);
    tri_left(67, 41, 5, 0xffffff);
    tri_right(223, 42, 5, 0x1c3c70);
    tri_right(223, 41, 5, 0xffffff);
    draw_text_c_sh(name, 145, 38, 1, C_WHITE, 0x1c3c70);
}

static void draw_sliders(const EqState *g)
{
    int on = g->on;
    /* grid lines at +12, +6, 0, -6, -12 dB */
    static const int grid_y[5] = { 100, 160, 220, 280, 340 };
    for (int i = 0; i < 5; i++) {
        uint32_t c;
        if (i == 2) c = on ? 0x8a96a8u : 0x9aa5b5u;
        else if (i == 0 || i == 4) c = on ? 0x9aa5b5u : 0xa9b2c0u;
        else c = on ? 0xb3bcc9u : 0xbcc4cfu;
        fill_rect(28, grid_y[i], 208, 1, c);
    }
    /* dB scale labels on the left */
    draw_text("+12", 2, 97, 1, on ? 0x39475cu : 0x667386u);
    draw_text("0", 8, 217, 1, on ? 0x39475cu : 0x667386u);
    draw_text("-12", 2, 337, 1, on ? 0x39475cu : 0x667386u);

    for (int col = 0; col <= EQ_BANDS; col++) {
        int cx = 37 + 19 * col;
        int val = col == 0 ? (int)g->pre : (int)g->band[col - 1];
        int ky = 220 - val * 10;
        /* track slot */
        fill_round_rect(cx - 3, 100, 6, 240, 3, on ? 0x8d98a9u : 0xa9b2bfu);
        fill_round_rect(cx - 2, 102, 4, 236, 2, on ? 0x4f5b70u : 0x8b96a8u);
        /* knob (gold halo while dragged) */
        if (g->drag_col == col) fill_disc(cx, ky, 10, C_GOLD);
        fill_disc(cx, ky + 1, 8, on ? 0x7b8798u : 0x8a94a3u);
        fill_disc(cx, ky, 8, on ? C_KNOB_EDGE : C_KNOB_OFF1);
        fill_disc(cx, ky, 7, on ? C_KNOB : C_KNOB_OFF2);
        fill_disc(cx, ky - 1, 5, on ? C_KNOB_TOP : C_KNOB_OFF3);
        fill_disc(cx, ky, 3, on ? C_KNOB_DOT : 0xe8ecf2u);
        fill_disc(cx, ky, 1, on ? 0x2f6fc8u : 0x9aa4b2u);
        /* band label under the track */
        draw_text_c(COL_LBL[col], cx, 353, 1, on ? 0x273346u : 0x667386u);
    }
}

static void draw_bubble(const EqState *g)
{
    int col = g->drag_col;
    char b[16], *p = b;
    const char *lbl;
    int val, tw, w, h, x, y, ky;
    if (col < 0 || col > EQ_BANDS) return;
    lbl = COL_LBL[col];
    for (int i = 0; lbl[i]; i++) *p++ = lbl[i];
    *p++ = ' ';
    val = col == 0 ? (int)g->pre : (int)g->band[col - 1];
    if (val < 0) { *p++ = '-'; val = -val; }
    else if (val > 0) *p++ = '+';
    if (val >= 10) { *p++ = (char)('0' + val / 10); val %= 10; }
    *p++ = (char)('0' + val);
    *p++ = ' ';
    *p++ = 'D';
    *p++ = 'B';
    *p = 0;
    tw = text_w(b, 1);
    w = tw + 12;
    h = 15;
    x = 37 + 19 * col;
    ky = 220 - (col == 0 ? (int)g->pre : (int)g->band[col - 1]) * 10;
    x = x - w / 2;
    if (x < 4) x = 4;
    if (x > SCREEN_W - 4 - w) x = SCREEN_W - 4 - w;
    y = ky - 24;
    if (y < 62) y = 62;
    if (y > 326) y = 326;
    fill_round_rect(x, y, w, h, 4, 0x0e1624);
    fill_round_rect(x + 1, y + 1, w - 2, h - 2, 3, 0x1e2c44);
    draw_text(b, x + 6, y + 4, 1, 0xffe9a8);
}

static void draw_player(const EqState *g)
{
    char b[20], *p = b;
    const char *tn = track_name(g->track);
    fill_round_rect(0, 362, SCREEN_W, 90, 8, C_PANEL);
    fill_rect(8, 362, 224, 1, C_PANEL_ED);
    /* track box */
    fill_round_rect(8, 370, 142, 22, 5, C_BOX_TP);
    fill_round_rect(9, 371, 140, 20, 4, C_BOX_IN);
    for (int i = 0; "DEMO: "[i]; i++) *p++ = "DEMO: "[i];
    for (int i = 0; tn[i]; i++) *p++ = tn[i];
    *p = 0;
    draw_text(b, 17, 378, 1, 0xeaf2ff);
    /* play / pause button */
    {
        uint32_t edge = g->playing ? C_BTN_BUSY_E : C_BTN_PAUS_E;
        uint32_t body = g->playing ? C_BTN_BUSY : C_BTN_PAUS;
        uint32_t gloss = g->playing ? 0x48b878u : 0x4a8cf0u;
        fill_round_rect(156, 370, 76, 22, 5, edge);
        fill_round_rect(157, 371, 74, 20, 4, body);
        fill_round_rect(160, 372, 68, 8, 3, gloss);
        draw_text_c_sh(g->playing ? "PAUSE" : "PLAY", 194, 378, 1, C_WHITE, edge);
    }
    draw_text_c("DRAG KNOBS - < > PICKS PRESET", 120, 398, 1, 0xb6c6e2);
    draw_text_c("TAP TRACK BOX FOR NEXT SONG", 120, 410, 1, 0x8fa4c8);
    draw_text_c("FAN CLONE - ORIGINAL CODE AND SOUND", 120, 421, 1, 0x6c80a2);
}

void draw_frame(const EqState *g, uint32_t now_ms)
{
    (void)now_ms;
    if (!s_fb) s_fb = hb_raw_fb();
    if (!s_fb) return;
    for (int y = 0; y < SCREEN_H; y++) fill_rect(0, y, SCREEN_W, 1, s_bg[y]);
    /* title bar */
    fill_rect(0, 23, SCREEN_W, 1, C_BAR_DK);
    fill_rect(0, 0, SCREEN_W, 1, C_BAR_HI);
    draw_text_c_sh("EQUALIZER", 120, 6, 2, 0xf2f6fc, 0x101a2c);

    draw_checkbox(g);
    draw_preset_btn(g);
    draw_sliders(g);
    draw_player(g);
    draw_bubble(g);
}
