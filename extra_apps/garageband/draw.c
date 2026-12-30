/*
 * Garage Band (fan clone) - all drawing. Pure integer math into the 240x432
 * XRGB framebuffer from the raw surface runtime.
 */
#include "layout.h"
#include "draw.h"
#include "hb_raw_surface.h"

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint32_t s_row[GB_FB_H];
static int s_bg_ok;
static Ui s_drawn;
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
    int br = (int)((b >> 16) & 0xff), bg = (int)((b >> 8) & 0xff), bb = (int)(b & 0xff);
    int r = ar + (((br - ar) * t) >> 8);
    int g = ag + (((bg - ag) * t) >> 8);
    int bl = ab + (((bb - ab) * t) >> 8);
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

#define C_CREAM   0xfff3d6u
#define C_DIM     0x9aa3b8u
#define C_DIM2    0x6b7488u
#define C_AMBER   0xf5b63cu
#define C_AMBER_D 0xa86a1cu
#define C_SHADOW  0x070a11u

static const uint32_t TRACK_COL[NUM_TRACKS] = {
    0xf0933au,      /* DRUMS */
    0x36c4b2u,      /* BASS  */
    0x9d88ffu,      /* CHORDS */
    0xe86d8eu,      /* LEAD  */
};

/* ---------- primitives ---------- */
static void fill_rect(int x, int y, int w, int h, uint32_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > GB_FB_W) w = GB_FB_W - x;
    if (y + h > GB_FB_H) h = GB_FB_H - y;
    if (w <= 0 || h <= 0) return;
    c |= 0xff000000u;
    for (int j = 0; j < h; j++) {
        uint32_t *row = &s_fb[(y + j) * GB_FB_W + x];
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
                        if (px >= 0 && px < GB_FB_W && py >= 0 && py < GB_FB_H)
                            s_fb[py * GB_FB_W + px] = c;
                    } else {
                        for (int sy = 0; sy < scale; sy++) {
                            int yy = py + sy;
                            if (yy < 0 || yy >= GB_FB_H) continue;
                            uint32_t *fr = &s_fb[yy * GB_FB_W];
                            for (int sx = 0; sx < scale; sx++) {
                                int xx = px + sx;
                                if (xx >= 0 && xx < GB_FB_W) fr[xx] = c;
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
    int o = scale >= 2 ? 2 : 1;
    draw_text_c(s, cx + o, y + o, scale, sh);
    draw_text_c(s, cx, y, scale, c);
}

/* ---------- background ---------- */
static void bg_build(void)
{
    for (int y = 0; y < GB_FB_H; y++) {
        int t = (y * 256) / (GB_FB_H - 1);
        s_row[y] = mix_rgb(0x1b2334, 0x0e1119, t) | 0xff000000u;
    }
    s_bg_ok = 1;
}

static void blit_bg(void)
{
    for (int y = 0; y < GB_FB_H; y++) {
        uint32_t *row = &s_fb[y * GB_FB_W];
        uint32_t c = s_row[y];
        for (int x = 0; x < GB_FB_W; x++) row[x] = c;
    }
}

/* ---------- widgets ---------- */
static void button(int x, int y, int w, int h, const char *label, int scale,
                   uint32_t fill, uint32_t hi, uint32_t txt)
{
    fill_round_rect(x, y + 3, w, h, 8, C_SHADOW);
    fill_round_rect(x, y, w, h, 8, hi);
    fill_round_rect(x + 2, y + 2, w - 4, h - 4, 7, fill);
    draw_text_c(label, x + w / 2, y + (h - 7 * scale) / 2, scale, txt);
}

static void draw_header(void)
{
    fill_rect(0, 0, GB_FB_W, HD_H, 0x0c0f18);
    fill_rect(0, HD_H, GB_FB_W, 1, 0x4a3418);
    draw_text_c_sh("GARAGE BAND", 120, 6, 2, 0xffd27a, 0x06080f);
}

static void draw_transport(const Ui *ui)
{
    if (ui->playing)
        button(PL_X, PL_Y, PL_W, PL_H, "STOP", 2, 0xa8323e, 0xe05862, C_CREAM);
    else
        button(PL_X, PL_Y, PL_W, PL_H, "PLAY", 2, C_AMBER_D, C_AMBER, 0x2a1608);

    char bpm[12];
    const char *pre = "BPM ";
    int i = 0;
    while (pre[i]) { bpm[i] = pre[i]; i++; }
    int v = GB_BPM[ui->song.tempo];
    if (v >= 100) bpm[i++] = (char)('0' + v / 100);
    bpm[i++] = (char)('0' + (v / 10) % 10);
    bpm[i++] = (char)('0' + v % 10);
    bpm[i] = 0;
    button(BPM_X, BPM_Y, BPM_W, BPM_H, bpm, 2, 0x222b42, 0x3d4c74, C_CREAM);
}

static void draw_tabs(const Ui *ui)
{
    static const char *const LBL[2] = { "BAR 1", "BAR 2" };
    for (int i = 0; i < 2; i++) {
        int x = i == 0 ? TB0_X : TB1_X;
        int sel = (ui->page == i);
        fill_round_rect(x, TB_Y + 2, TB_W, TB_H, 6, C_SHADOW);
        fill_round_rect(x, TB_Y, TB_W, TB_H, 6, sel ? C_AMBER : 0x333e5c);
        fill_round_rect(x + 1, TB_Y + 1, TB_W - 2, TB_H - 2, 5, sel ? 0x2c3a5c : 0x161c2b);
        draw_text_c(LBL[i], x + TB_W / 2, TB_Y + (TB_H - 14) / 2, 2, sel ? 0xffe6a8 : C_DIM);
        if (ui->playing && ui->step >= 0 && (ui->step / PAGE_STEPS) == i) {
            int prog = ui->step % PAGE_STEPS + 1;
            fill_rect(x + 4, TB_Y + TB_H - 4, ((TB_W - 8) * prog) / PAGE_STEPS, 2, C_AMBER);
        }
    }
}

/* one step cell: off = dark, on = track colour, here = bright frame for the
 * step that is sounding now */
static void draw_cell(int cx, int y, int on, uint32_t col, int here, const char *lbl)
{
    int ty = y + (CELL_H - 7) / 2;
    if (on) {
        if (here) {
            fill_round_rect(cx, y, CELL_W, CELL_H, 5, 0xfff8dc);
            fill_round_rect(cx + 2, y + 2, CELL_W - 4, CELL_H - 4, 4, col);
        } else {
            fill_round_rect(cx, y + 2, CELL_W, CELL_H, 5, C_SHADOW);
            fill_round_rect(cx, y, CELL_W, CELL_H, 5, lighten(col, 36));
            fill_round_rect(cx + 1, y + 1, CELL_W - 2, CELL_H - 2, 4, col);
        }
        draw_text_c(lbl, cx + CELL_W / 2, ty, 1, 0x131722);
    } else {
        if (here) {
            fill_round_rect(cx, y, CELL_W, CELL_H, 5, 0xcfd6e6);
            fill_round_rect(cx + 2, y + 2, CELL_W - 4, CELL_H - 4, 4, 0x222b40);
        } else {
            fill_round_rect(cx, y + 2, CELL_W, CELL_H, 5, C_SHADOW);
            fill_round_rect(cx, y, CELL_W, CELL_H, 5, 0x35405e);
            fill_round_rect(cx + 1, y + 1, CELL_W - 2, CELL_H - 2, 4, 0x1c2334);
        }
        draw_text_c(lbl, cx + CELL_W / 2, ty, 1, mix_rgb(col, 0x1c2334, 150));
    }
}

static void draw_grid(const Ui *ui)
{
    for (int tr = 0; tr < NUM_TRACKS; tr++) {
        int y = GRID_Y + tr * ROW_PITCH;
        uint32_t col = TRACK_COL[tr];
        uint32_t frame_c = mix_rgb(col, 0x10131c, 90);

        /* track label (tap to swap the riff) */
        fill_round_rect(GRID_LABEL_X, y + 2, GRID_LABEL_W, CELL_H, 6, C_SHADOW);
        fill_round_rect(GRID_LABEL_X, y, GRID_LABEL_W, CELL_H, 6, frame_c);
        fill_round_rect(GRID_LABEL_X + 1, y + 1, GRID_LABEL_W - 2, CELL_H - 2, 5, 0x1a2030);
        draw_text_c(GB_TRACKS[tr].name, GRID_LABEL_X + GRID_LABEL_W / 2, y + 6, 1, lighten(col, 24));
        draw_text_c(GB_TRACKS[tr].ph[ui->song.phrase[tr]].name,
                    GRID_LABEL_X + GRID_LABEL_W / 2, y + 18, 1, C_CREAM);
        draw_text_c("SWAP", GRID_LABEL_X + GRID_LABEL_W / 2, y + 31, 1, C_DIM2);

        for (int c = 0; c < PAGE_STEPS; c++) {
            int step = (int)ui->page * PAGE_STEPS + c;
            int cx = GRID_X + c * CELL_PITCH;
            char lbl[6];
            song_cell_label(tr, ui->song.phrase[tr], step, lbl);
            draw_cell(cx, y, (ui->song.on[tr] >> step) & 1, col, ui->step == step, lbl);
        }
    }
}

static void draw_toast_pill(const char *msg)
{
    int w = text_w(msg, 1) + 22;
    int x = 120 - w / 2;
    fill_round_rect(x, TOAST_Y + 2, w, 22, 8, C_SHADOW);
    fill_round_rect(x, TOAST_Y, w, 22, 8, 0x8a6424);
    fill_round_rect(x + 1, TOAST_Y + 1, w - 2, 20, 7, 0x2f2612);
    draw_text_c(msg, 120, TOAST_Y + 8, 1, 0xffe08a);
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
    s_drawn_ok = 0;
}

void draw_frame(const Ui *ui, uint32_t now_ms)
{
    if (!s_fb) s_fb = hb_raw_fb();
    if (!s_bg_ok) bg_build();
    int vis = (ui->toast[0] && (int32_t)(ui->toast_until - now_ms) > 0) ? 1 : 0;
    if (s_drawn_ok && vis == s_drawn_vis && mem_same(ui, &s_drawn, (int)sizeof(Ui))) return;

    blit_bg();
    draw_header();
    draw_transport(ui);
    draw_tabs(ui);
    draw_grid(ui);
    draw_text_c("TAP A STEP: ON/OFF  TAP TRACK: RIFF", 120, HINT1_Y, 1, C_DIM);
    draw_text_c("TAP BPM: SPEED  TAP A BAR TAB: PAGE", 120, HINT2_Y, 1, C_DIM);
    button(SAVE_X, BTN_Y, BTN_W, BTN_H, "SAVE", 2, 0x1e3a2c, 0x3f7a5a, C_CREAM);
    button(DEMO_X, BTN_Y, BTN_W, BTN_H, "DEMO", 2, 0x222b42, 0x3d4c74, C_CREAM);
    draw_text_c("FAN CLONE - ORIGINAL SYNTH LOOPS", 120, FOOT_Y, 1, C_DIM2);
    if (vis) draw_toast_pill(ui->toast);

    s_drawn = *ui;
    s_drawn_vis = (uint8_t)vis;
    s_drawn_ok = 1;
}
