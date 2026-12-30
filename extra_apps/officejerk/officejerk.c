/* Office Jerk - a fan clone for NanoApps (iPod nano 7).
 * First-person cubicle flick game: swipe up to throw office items at a smug
 * coworker. Original code, art, sounds and music; not a copy of any existing
 * game. RAW_SURFACE app, 240x432.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "sfx_data.h"
#include "music.h"

#define FB_W 240
#define FB_H 432
#define HUD_H 34
#define TRAY_Y 364
#define DATA_DIR "/Data/OfficeJerk"
#define PROGRESS_PATH DATA_DIR "/progress"

/* world / camera */
#define CX 120.0f
#define HORIZON 132.0f
#define FOCAL 420.0f
#define CAM_Y 128.0f
#define CAM_Z -100.0f
#define BACK_Z 350.0f
#define SIDE_X 72.0f
#define SIDE_TOP 152.0f
#define SIDE_Z0 140.0f
#define JERK_Z 248.0f
#define HEAD_Y 150.0f
#define HEAD_R 19.0f
#define TORSO_X0 -27.0f
#define TORSO_X1 27.0f
#define TORSO_Y0 80.0f
#define TORSO_Y1 136.0f
#define TORSO_Z0 248.0f
#define TORSO_Z1 262.0f
#define DESK_X0 -64.0f
#define DESK_X1 64.0f
#define DESK_Y1 72.0f
#define DESK_Z0 196.0f
#define DESK_Z1 238.0f
#define MON_X0 26.0f
#define MON_X1 66.0f
#define MON_Y0 72.0f
#define MON_Y1 118.0f
#define MON_Z0 230.0f
#define MON_Z1 248.0f

/* throwing */
#define HAND_X 0.0f
#define HAND_Y 52.0f
#define HAND_Z 20.0f
#define GRAV 700.0f
#define THROW_VY 0.4067f
#define THROW_VZ 0.9135f
#define SWIPE_MIN 18
#define SWIPE_FULL 150.0f
#define SWIPE_BASE 12.0f
#define THROW_BASE_S 300.0f
#define THROW_ADD_S 850.0f
#define DRAG_VX 2.0f
#define HAND_DELAY 0.22f

/* game rules */
#define ITEM_COUNT 12
#define MAX_PROJS 6
#define MAX_PARTS 72
#define MAX_POPS 6
#define TEMPER_MAX 100
#define TEMPER_BODY 20
#define TEMPER_HEAD 32
#define KO_TIME 2.0f
#define KO_BONUS 100
#define HURT_BODY 0.5f
#define HURT_HEAD 0.65f
#define ANGRY_TIME 0.7f
#define COMBO_TIME 4.0f
#define COMBO_MAX_MULT 5
#define PROJ_LIVE_TIME 2.2f
#define PROJ_DEAD_TIME 1.3f
#define TOAST_TIME 2.4f
#define BUBBLE_TIME 1.15f
#define POINT_CAP 50000000
#define TXT_MAX 48

/* title screen layout */
#define T_PLAY_X 36
#define T_PLAY_Y 256
#define T_PLAY_W 168
#define T_PLAY_H 46
#define T_ITEMS_X 62
#define T_ITEMS_Y 314
#define T_ITEMS_W 116
#define T_ITEMS_H 34

/* items screen layout */
#define I_BACK_X 64
#define I_BACK_Y 352
#define I_BACK_W 112
#define I_BACK_H 34
#define I_GRID_X 10
#define I_GRID_Y 50
#define I_CELL_W 70
#define I_CELL_H 68
#define I_STEP_X 75
#define I_STEP_Y 73

/* pause card layout */
#define P_CARD_X 26
#define P_CARD_Y 104
#define P_CARD_W 188
#define P_CARD_H 224
#define P_RES_X 46
#define P_RES_Y 192
#define P_RES_W 148
#define P_RES_H 42
#define P_MENU_X 46
#define P_MENU_Y 248
#define P_MENU_W 148
#define P_MENU_H 36
#define PAUSE_LOCK_MS 90u

enum { ST_TITLE = 0, ST_ITEMS = 1, ST_PLAY = 2, ST_PAUSE = 3 };
enum { EXPR_SMUG = 0, EXPR_HURT, EXPR_ANGRY, EXPR_KO, EXPR_LAUGH, EXPR_SIP };
enum { IDLE_TYPE = 0, IDLE_COFFEE, IDLE_PHONE };
enum { ITEM_PAPER = 0, ITEM_PENCIL, ITEM_ERASER, ITEM_MUG, ITEM_STAPLER, ITEM_DONUT,
       ITEM_APPLE, ITEM_CAN, ITEM_CLIP, ITEM_CALC, ITEM_SANDWICH, ITEM_PHONE };
enum { SFX_THROW = 0, SFX_BONK, SFX_HEAD, SFX_SPLASH, SFX_KO, SFX_UNLOCK, SFX_CLICK, SFX_GRR, SFX_COUNT };

typedef struct {
    const char *name;
    int unlock;
    int mult;
    float radius;
    float bounce;
    float spin;
    const char *quip;
} ItemDef;

static const ItemDef ITEMS[ITEM_COUNT] = {
    { "PAPER BALL", 0, 1, 6.0f, 0.45f, 9.0f, 0 },
    { "PENCIL", 80, 2, 4.0f, 0.50f, 12.0f, 0 },
    { "ERASER", 200, 2, 6.5f, 0.42f, 8.0f, 0 },
    { "COFFEE MUG", 380, 3, 8.5f, 0.30f, 6.0f, "MY COFFEE!" },
    { "STAPLER", 620, 3, 8.5f, 0.36f, 7.0f, "MY STAPLER!" },
    { "DONUT", 920, 3, 8.0f, 0.50f, 6.0f, "MY DONUT!" },
    { "APPLE", 1280, 3, 7.0f, 0.52f, 8.0f, 0 },
    { "SODA CAN", 1700, 4, 6.0f, 0.48f, 10.0f, "SHAKEN NOW!" },
    { "BINDER CLIP", 2200, 4, 4.5f, 0.58f, 14.0f, 0 },
    { "CALCULATOR", 2800, 4, 7.0f, 0.42f, 8.0f, "MY NUMBERS!" },
    { "SANDWICH", 3500, 5, 8.0f, 0.30f, 6.0f, "MY LUNCH!" },
    { "DESK PHONE", 4300, 5, 9.5f, 0.32f, 7.0f, "WHO IS IT?!" },
};

/* 5x7 font, glyphs: A-Z 0-9 - ! + : . ? */
static const uint8_t FONT[42][7] = {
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
};

/* sin(k * 11.25 degrees), 32 steps */
static const float CIRC[33] = {
    0.0f, 0.1951f, 0.3827f, 0.5556f, 0.7071f, 0.8315f, 0.9239f, 0.9808f,
    1.0f, 0.9808f, 0.9239f, 0.8315f, 0.7071f, 0.5556f, 0.3827f, 0.1951f,
    0.0f, -0.1951f, -0.3827f, -0.5556f, -0.7071f, -0.8315f, -0.9239f, -0.9808f,
    -1.0f, -0.9808f, -0.9239f, -0.8315f, -0.7071f, -0.5556f, -0.3827f, -0.1951f,
    0.0f,
};

/* 5-point star outline, unit = 100 */
static const int STAR5[10][2] = {
    { 0, -100 }, { 25, -34 }, { 95, -31 }, { 40, 13 }, { 59, 81 },
    { 0, 42 }, { -59, 81 }, { -40, 13 }, { -95, -31 }, { -25, -34 },
};

/* ---------- state ---------- */
static uint32_t *s_fb;
static uint32_t s_rng;
static uint32_t s_anim_ms;   /* always advances */
static uint32_t s_play_ms;   /* advances only in play */
static uint32_t s_last_ms;

static int s_state;
static int s_item;
static int s_prog_best, s_prog_total, s_prog_item;
static int s_run_score, s_run_hits, s_run_headshots, s_run_kos;
static int s_combo, s_temper;
static float s_combo_t;
static float s_hurt_t, s_hurt_max;
static int s_hurt_dir, s_hurt_expr;
static float s_ko_t;
static int s_idle_mode;
static float s_idle_t;
static float s_hand_cd;
static float s_bubble_left;
static char s_bubble[TXT_MAX];
static float s_toast_left;
static char s_toast[TXT_MAX];

typedef struct {
    int active, kind, live, mult;
    float x, y, z, px, py, pz, vx, vy, vz;
    float rot, age, r, bounce, spin, sfx_cd;
} Proj;
static Proj s_projs[MAX_PROJS];

typedef struct {
    float x, y, vx, vy, life;
    int kind, size;
    uint32_t col;
} Part;
static Part s_parts[MAX_PARTS];

typedef struct {
    float x, y, life;
    uint32_t col;
    char text[24];
} Pop;
static Pop s_pops[MAX_POPS];

/* touch latches */
static int s_prev_down;
static int s_press_x, s_press_y, s_press_state;
static int s_drag_active;
static int s_sx, s_sy, s_cx, s_cy;
static int s_pause_pressed;
static uint32_t s_pause_at;

/* cached static background (palette indices) */
#define BG_PIXELS (FB_W * FB_H)
static uint8_t s_bg_idx[BG_PIXELS];
static uint32_t s_bg_pal[256];
static uint32_t s_bg_dim[256]; /* dark variant for the menu screens */
static int s_bg_valid;
static int s_bg_np;

/* ---------- small utils ---------- */
static int iround(float v)
{
    return (int)(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

static float fabs_f(float v)
{
    return v < 0.0f ? -v : v;
}

static float clamp_f(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint32_t rng_next(void)
{
    uint32_t x = s_rng;
    if (x == 0u) x = 0x0ff1ce11u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng = x;
    return x;
}

static float rnd01(void)
{
    return (float)(rng_next() & 0xffffu) / 65535.0f;
}

static int in_box(int x, int y, int bx, int by, int bw, int bh)
{
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static int pause_hit(int x, int y)
{
    return x >= 200 && y < HUD_H;
}

static void append_str(char *dst, int cap, const char *s)
{
    int n = 0;
    while (dst[n] && n < cap - 1) n++;
    while (*s && n < cap - 1) dst[n++] = *s++;
    dst[n] = 0;
}

static void append_num(char *dst, int cap, int v)
{
    char tmp[12];
    int n = 0;
    if (v < 0) {
        append_str(dst, cap, "-");
        v = -v;
    }
    if (v == 0) {
        append_str(dst, cap, "0");
        return;
    }
    while (v > 0 && n < 11) {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (n > 0) {
        char c[2];
        c[0] = tmp[--n];
        c[1] = 0;
        append_str(dst, cap, c);
    }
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

static void fill_ellipse(int cx, int cy, int rx, int ry, uint32_t c)
{
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        float t = 1.0f - (float)(dy * dy) / (float)(ry * ry);
        if (t < 0.0f) continue;
        int half = 0;
        while ((float)((half + 1) * (half + 1)) <= t * (float)(rx * rx)) half++;
        int yy = cy + dy;
        if (yy < 0 || yy >= FB_H) continue;
        int x0 = cx - half, x1 = cx + half;
        if (x0 < 0) x0 = 0;
        if (x1 >= FB_W) x1 = FB_W - 1;
        uint32_t *row = &s_fb[yy * FB_W];
        for (int xx = x0; xx <= x1; xx++) row[xx] = c | 0xff000000u;
    }
}

static void fill_round_rect(int x, int y, int w, int h, int r, uint32_t c)
{
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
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

static void draw_line(int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx;
    int ay = dy < 0 ? -dy : dy;
    int steps = ax > ay ? ax : ay;
    if (steps == 0) { put_px(x0, y0, c); return; }
    for (int i = 0; i <= steps; i++) {
        put_px(x0 + dx * i / steps, y0 + dy * i / steps, c);
    }
}

static void draw_thick(int x0, int y0, int x1, int y1, int t, uint32_t c)
{
    if (t < 1) t = 1;
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx;
    int ay = dy < 0 ? -dy : dy;
    int steps = ax > ay ? ax : ay;
    if (steps == 0) { fill_rect(x0 - t / 2, y0 - t / 2, t, t, c); return; }
    for (int i = 0; i <= steps; i++) {
        fill_rect(x0 + dx * i / steps - t / 2, y0 + dy * i / steps - t / 2, t, t, c);
    }
}

/* convex quad fill, opaque, scanline */
static void fill_quad(float x0, float y0, float x1, float y1,
                      float x2, float y2, float x3, float y3, uint32_t c)
{
    float xs[4], ys[4];
    xs[0] = x0; ys[0] = y0; xs[1] = x1; ys[1] = y1;
    xs[2] = x2; ys[2] = y2; xs[3] = x3; ys[3] = y3;
    float ymin = ys[0], ymax = ys[0];
    for (int i = 1; i < 4; i++) {
        if (ys[i] < ymin) ymin = ys[i];
        if (ys[i] > ymax) ymax = ys[i];
    }
    int iy0 = (int)ymin, iy1 = (int)ymax + 1;
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FB_H - 1) iy1 = FB_H - 1;
    for (int y = iy0; y <= iy1; y++) {
        float sy = (float)y + 0.5f;
        float ix[4];
        int n = 0;
        for (int i = 0; i < 4; i++) {
            int j = (i + 1) & 3;
            float ya = ys[i], yb = ys[j];
            if ((ya <= sy && yb > sy) || (yb <= sy && ya > sy)) {
                float t = (sy - ya) / (yb - ya);
                ix[n++] = xs[i] + (xs[j] - xs[i]) * t;
            }
        }
        if (n < 2) continue;
        for (int a = 0; a < n - 1; a++) {
            for (int b = a + 1; b < n; b++) {
                if (ix[b] < ix[a]) { float tmp = ix[a]; ix[a] = ix[b]; ix[b] = tmp; }
            }
        }
        int xa = iround(ix[0]);
        int xb = iround(ix[n - 1]);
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
    long area = (long)(x1 - x0) * (y2 - y0) - (long)(x2 - x0) * (y1 - y0);
    if (area == 0) return;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= FB_W) maxx = FB_W - 1;
    if (maxy >= FB_H) maxy = FB_H - 1;
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            long w0 = (long)(x1 - x0) * (y - y0) - (long)(x - x0) * (y1 - y0);
            long w1 = (long)(x2 - x1) * (y - y1) - (long)(x - x1) * (y2 - y1);
            long w2 = (long)(x0 - x2) * (y - y2) - (long)(x - x2) * (y0 - y2);
            if (area > 0) {
                if (w0 >= 0 && w1 >= 0 && w2 >= 0) put_px(x, y, c);
            } else {
                if (w0 <= 0 && w1 <= 0 && w2 <= 0) put_px(x, y, c);
            }
        }
    }
}

static void draw_star(int cx, int cy, int size, uint32_t col, uint32_t edge)
{
    int px[10], py[10];
    for (int i = 0; i < 10; i++) {
        px[i] = cx + STAR5[i][0] * size / 100;
        py[i] = cy + STAR5[i][1] * size / 100;
    }
    if (edge) {
        for (int i = 0; i < 10; i++) {
            int j = (i + 1) % 10;
            fill_tri(cx + 1, cy + 2, px[i] + 1, py[i] + 2, px[j] + 1, py[j] + 2, edge);
        }
    }
    for (int i = 0; i < 10; i++) {
        int j = (i + 1) % 10;
        fill_tri(cx, cy, px[i], py[i], px[j], py[j], col);
    }
}

/* ---------- text ---------- */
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
    default: return -1;
    }
}

static int text_w(const char *s, int scale)
{
    int n = 0;
    while (s[n]) n++;
    if (n == 0) return 0;
    return n * 6 * scale - scale;
}

static void draw_text_plain(const char *s, int x, int y, int scale, uint32_t c)
{
    for (int i = 0; s[i]; i++) {
        int g = glyph_index(s[i]);
        if (g >= 0) {
            for (int row = 0; row < 7; row++) {
                uint8_t bits = FONT[g][row];
                for (int col = 0; col < 5; col++) {
                    if (bits & (0x10 >> col)) fill_rect(x + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
        x += 6 * scale;
    }
}

static void draw_text(const char *s, int x, int y, int scale, uint32_t c, uint32_t shadow)
{
    draw_text_plain(s, x + 1, y + 1, scale, shadow);
    draw_text_plain(s, x, y, scale, c);
}

static void draw_text_center(const char *s, int cx, int y, int scale, uint32_t c, uint32_t shadow)
{
    draw_text(s, cx - text_w(s, scale) / 2, y, scale, c, shadow);
}
/* ---------- sound ---------- */
typedef struct {
    const char *name;
    const uint8_t *wav;
    uint32_t bytes;
    float wait;
    uint32_t vol;
    int rank, queue;
} SfxDef;

static const SfxDef SFX[SFX_COUNT] = {
    { "throw.wav", SFX_THROW_WAV, (uint32_t)sizeof(SFX_THROW_WAV), 0.12f, 0x2c00u, 1, 0 },
    { "bonk.wav", SFX_BONK_WAV, (uint32_t)sizeof(SFX_BONK_WAV), 0.12f, 0x3400u, 2, 1 },
    { "head.wav", SFX_HEAD_WAV, (uint32_t)sizeof(SFX_HEAD_WAV), 0.22f, 0x3800u, 4, 1 },
    { "splash.wav", SFX_SPLASH_WAV, (uint32_t)sizeof(SFX_SPLASH_WAV), 0.24f, 0x3600u, 3, 1 },
    { "ko.wav", SFX_KO_WAV, (uint32_t)sizeof(SFX_KO_WAV), 0.46f, 0x3c00u, 6, 1 },
    { "unlock.wav", SFX_UNLOCK_WAV, (uint32_t)sizeof(SFX_UNLOCK_WAV), 0.36f, 0x3800u, 5, 1 },
    { "click.wav", SFX_CLICK_WAV, (uint32_t)sizeof(SFX_CLICK_WAV), 0.03f, 0x2400u, 0, 0 },
    { "grr.wav", SFX_GRR_WAV, (uint32_t)sizeof(SFX_GRR_WAV), 0.30f, 0x3000u, 2, 1 },
};

static int s_sfx_ok, s_sfx_pending;
static float s_sfx_wait;

static void sfx_path(const char *name, char *out, int cap)
{
    out[0] = 0;
    append_str(out, cap, DATA_DIR "/");
    append_str(out, cap, name);
}

static void sfx_start(int id)
{
    char path[56];
    sfx_path(SFX[id].name, path, (int)sizeof path);
    if (hb_audio_play_wav_main(path, SFX[id].vol)) s_sfx_wait = SFX[id].wait;
    else s_sfx_wait = 0.02f;
}

static void sfx_play(int id)
{
    if (!s_sfx_ok) return;
    if (s_sfx_wait > 0.0f) {
        if (SFX[id].queue && (s_sfx_pending < 0 || SFX[id].rank > SFX[s_sfx_pending].rank)) {
            s_sfx_pending = id;
        }
        return;
    }
    sfx_start(id);
    s_sfx_pending = -1;
}

static void sfx_advance(float dt)
{
    if (s_sfx_wait <= 0.0f) return;
    s_sfx_wait -= dt;
    if (s_sfx_wait > 0.0f) return;
    s_sfx_wait = 0.0f;
    if (s_sfx_pending >= 0) {
        int id = s_sfx_pending;
        s_sfx_pending = -1;
        sfx_start(id);
    }
}

static void sfx_init(void)
{
    hb_fs_mkdir(DATA_DIR);
    s_sfx_ok = 1;
    for (int i = 0; i < SFX_COUNT; i++) {
        char path[56];
        sfx_path(SFX[i].name, path, (int)sizeof path);
        if (hb_fs_size(path) == SFX[i].bytes) continue;
        if (!hb_fs_write(path, SFX[i].wav, SFX[i].bytes)) s_sfx_ok = 0;
    }
}

/* ---------- progress ---------- */
static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static int unlocked_count_for(int total)
{
    int n = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (total >= ITEMS[i].unlock) n++;
    }
    return n;
}

static void save_progress(void)
{
    uint8_t b[12];
    if (s_item < 0 || s_item >= ITEM_COUNT) s_item = 0;
    if (s_prog_best > POINT_CAP) s_prog_best = POINT_CAP;
    if (s_prog_total > POINT_CAP) s_prog_total = POINT_CAP;
    b[0] = 'O';
    b[1] = 'J';
    b[2] = 1;
    b[3] = (uint8_t)s_item;
    put_le32(&b[4], (uint32_t)s_prog_best);
    put_le32(&b[8], (uint32_t)s_prog_total);
    hb_fs_mkdir(DATA_DIR);
    hb_fs_write(PROGRESS_PATH, b, 12);
}

static void load_progress(void)
{
    uint8_t b[12];
    s_prog_best = 0;
    s_prog_total = 0;
    s_prog_item = 0;
    s_item = 0;
    if (hb_fs_read(PROGRESS_PATH, b, 12) == 12 && b[0] == 'O' && b[1] == 'J' && b[2] == 1) {
        uint32_t best = get_le32(&b[4]);
        uint32_t total = get_le32(&b[8]);
        int item = (int)b[3];
        if (item >= 0 && item < ITEM_COUNT && best <= (uint32_t)POINT_CAP && total <= (uint32_t)POINT_CAP) {
            s_prog_best = (int)best;
            s_prog_total = (int)total;
            s_prog_item = item;
            if (s_prog_total < ITEMS[item].unlock) s_prog_item = 0; /* locked -> paper ball */
            s_item = s_prog_item;
        }
    }
}

/* ---------- projection ---------- */
static float proj_s(float z)
{
    float d = z - CAM_Z;
    if (d < 10.0f) d = 10.0f;
    return FOCAL / d;
}

static int w2sx(float x, float z)
{
    return iround(CX + x * proj_s(z));
}

static int w2sy(float y, float z)
{
    return iround(HORIZON - (y - CAM_Y) * proj_s(z));
}

static uint32_t mix_rgb(uint32_t a, uint32_t b, int t)
{
    if (t < 0) t = 0;
    if (t > 256) t = 256;
    int ar = (int)((a >> 16) & 0xff), ag = (int)((a >> 8) & 0xff), ab = (int)(a & 0xff);
    int br = (int)((b >> 16) & 0xff), bg = (int)((b >> 8) & 0xff), bb = (int)(b & 0xff);
    int r = ar + ((br - ar) * t >> 8);
    int g = ag + ((bg - ag) * t >> 8);
    int bl = ab + ((bb - ab) * t >> 8);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

/* ---------- static far background ---------- */
static void render_bg_raw(void)
{
    /* ceiling and wall */
    fill_rect(0, 0, FB_W, FB_H, 0xe6d8bf);
    fill_rect(0, 0, FB_W, 48, 0xd8d5ce);
    fill_rect(0, 46, FB_W, 2, 0xb8b2a6);
    fill_round_rect(66, 34, 108, 9, 2, 0xb0a99c);
    fill_round_rect(68, 35, 104, 6, 2, 0xfbf7e8);
    for (int y = 48; y < 244; y += 12) {
        int t = (y - 48) * 256 / 196;
        fill_rect(0, y, FB_W, 12, mix_rgb(0xeadfc8, 0xd9c9ad, t));
    }
    /* baseboard */
    fill_rect(0, 244, FB_W, 8, 0x9a8a70);
    fill_rect(0, 244, FB_W, 1, 0x7b6c55);

    /* window */
    fill_round_rect(53, 51, 60, 64, 3, 0xc9bfab);
    fill_rect(57, 55, 52, 56, 0x7fbde6);
    for (int i = 0; i < 7; i++) {
        fill_rect(57, 55 + i * 8, 52, 8, mix_rgb(0x79b9e6, 0xcdeefc, i * 40));
    }
    fill_ellipse(69, 73, 9, 4, 0xffffff);
    fill_ellipse(76, 71, 8, 5, 0xffffff);
    fill_ellipse(94, 86, 10, 4, 0xf4fbff);
    fill_ellipse(100, 84, 7, 4, 0xf4fbff);
    fill_rect(57, 99, 12, 12, 0x89a8c1);
    fill_rect(72, 95, 14, 16, 0x7b9cb7);
    fill_rect(88, 102, 10, 9, 0x92afc7);
    fill_rect(100, 97, 9, 14, 0x83a2bc);
    fill_rect(60, 102, 2, 2, 0xd6e6f1);
    fill_rect(65, 102, 2, 2, 0xd6e6f1);
    fill_rect(76, 99, 2, 2, 0xd6e6f1);
    fill_rect(81, 104, 2, 2, 0xd6e6f1);
    fill_rect(103, 101, 2, 2, 0xd6e6f1);
    /* blinds at top */
    fill_rect(57, 55, 52, 6, 0xe9e4d6);
    fill_rect(57, 61, 52, 2, 0xb9b2a2);
    fill_rect(57, 65, 52, 4, 0xe2dccd);
    fill_rect(57, 69, 52, 1, 0xc4bdad);
    /* mullions */
    fill_rect(82, 70, 2, 41, 0xf2eee2);
    fill_rect(57, 82, 52, 2, 0xf2eee2);
    /* sill */
    fill_rect(50, 113, 66, 3, 0xdad0ba);
    fill_rect(52, 116, 62, 2, 0x998c75);

    /* clock on the wall */
    fill_ellipse(166, 56, 12, 12, 0x4a3626);
    fill_ellipse(166, 56, 10, 10, 0xfffbf0);
    fill_rect(165, 46, 2, 2, 0x4a3626);
    fill_rect(165, 64, 2, 2, 0x4a3626);
    fill_rect(156, 55, 2, 2, 0x4a3626);
    fill_rect(174, 55, 2, 2, 0x4a3626);
    draw_thick(166, 56, 160, 50, 2, 0x3a2a1c);
    draw_line(166, 56, 173, 52, 0x3a2a1c);
    fill_ellipse(166, 56, 1, 1, 0xd2453a);

    /* worker of the month poster */
    fill_round_rect(137, 74, 54, 56, 3, 0x5c4026);
    fill_rect(140, 77, 48, 50, 0xfdf4dc);
    fill_rect(140, 77, 48, 9, 0xd2453a);
    draw_text_center("WORKER", 164, 78, 1, 0xfff4d3, 0xd2453a);
    fill_ellipse(164, 101, 10, 11, 0xc99a6c);
    fill_ellipse(164, 101, 9, 10, 0xf4c69c);
    fill_ellipse(164, 94, 10, 5, 0x56341e);
    fill_rect(159, 100, 2, 2, 0x2a1a12);
    fill_rect(167, 100, 2, 2, 0x2a1a12);
    draw_line(159, 107, 164, 109, 0x7a3a26);
    draw_line(164, 109, 169, 107, 0x7a3a26);
    draw_text_center("OF MONTH", 164, 117, 1, 0x6a4728, 0xfdf4dc);

    /* "hang in there" cat poster (left wall) */
    fill_round_rect(59, 124, 46, 34, 2, 0x4a5560);
    fill_rect(62, 127, 40, 28, 0xfdf1d8);
    draw_text_center("HANG IN", 82, 128, 1, 0x3d5a80, 0x3d5a80);
    /* tiny cat */
    fill_tri(74, 145, 78, 137, 81, 144, 0xe8a55a);
    fill_tri(90, 145, 86, 137, 83, 144, 0xe8a55a);
    fill_ellipse(82, 146, 7, 6, 0xe8a55a);
    fill_ellipse(79, 145, 1, 1, 0x2a1a12);
    fill_ellipse(85, 145, 1, 1, 0x2a1a12);
    fill_ellipse(82, 148, 1, 1, 0xb85a4e);
    draw_line(71, 146, 75, 147, 0x8a6a3c);
    draw_line(93, 146, 89, 147, 0x8a6a3c);

    /* floor: far to near carpet bands */
    float z_far = BACK_Z;
    int fly = w2sy(0.0f, z_far);
    fill_rect(0, fly, FB_W, FB_H - fly, 0x5f6d85);
    for (int k = 0; k < 7; k++) {
        float za = 350.0f - (float)k * 30.0f;
        float zb = za - 30.0f;
        if (zb < 136.0f) zb = 136.0f;
        float sa = proj_s(za), sb = proj_s(zb);
        float ta = HORIZON + (0.0f - CAM_Y) * sa;
        float tb = HORIZON + (0.0f - CAM_Y) * sb;
        float xa0 = CX - SIDE_X * sa, xa1 = CX + SIDE_X * sa;
        float xb0 = CX - SIDE_X * sb, xb1 = CX + SIDE_X * sb;
        uint32_t col = mix_rgb(0x46536a, 0x60708a, k * 40);
        fill_quad(xb0, tb, xb1, tb, xa1, ta, xa0, ta, col);
    }
    fill_rect(0, 356, FB_W, FB_H - 356, 0x60708a);
    /* carpet seams */
    for (int k = 1; k < 7; k++) {
        float z = 350.0f - (float)k * 30.0f;
        int y = w2sy(0.0f, z);
        int xl = w2sx(-SIDE_X, z), xr = w2sx(SIDE_X, z);
        if (y < 432) fill_rect(xl, y, xr - xl + 1, 1, 0x3d4a60);
    }
    for (int sx = -48; sx <= 48; sx += 24) {
        draw_line(w2sx((float)sx, 350.0f), w2sy(0.0f, 350.0f),
                  w2sx((float)sx, 140.0f), w2sy(0.0f, 140.0f), 0x3f4c62);
    }

    /* cubicle side walls (fabric panels) */
    for (int side = -1; side <= 1; side += 2) {
        float wx = (float)side * SIDE_X;
        for (int k = 0; k < 7; k++) {
            float za = 350.0f - (float)k * 30.0f;
            float zb = za - 30.0f;
            if (zb < 140.0f) zb = 140.0f;
            int ax = w2sx(wx, za), bx = w2sx(wx, zb);
            int at = w2sy(SIDE_TOP, za), bt = w2sy(SIDE_TOP, zb);
            int ab = w2sy(0.0f, za), bb = w2sy(0.0f, zb);
            uint32_t col = mix_rgb(0x5d7893, 0x7d97b2, k * 40);
            fill_quad((float)bx, (float)bt, (float)ax, (float)at,
                      (float)ax, (float)ab, (float)bx, (float)bb, col);
            /* fabric seam */
            draw_line(ax, at, ax, ab, 0x536d87);
        }
        /* far corner post */
        int fx = w2sx(wx, 350.0f);
        fill_rect(fx - 1, w2sy(SIDE_TOP, 350.0f), 3, w2sy(0.0f, 350.0f) - w2sy(SIDE_TOP, 350.0f), 0x4d647c);
        /* top trim */
        draw_thick(w2sx(wx, 140.0f), w2sy(SIDE_TOP, 140.0f), w2sx(wx, 350.0f), w2sy(SIDE_TOP, 350.0f), 4, 0xd6dde4);
        draw_thick(w2sx(wx, 140.0f), w2sy(SIDE_TOP, 140.0f) + 3, w2sx(wx, 350.0f), w2sy(SIDE_TOP, 350.0f) + 2, 1, 0x42586e);
        /* baseboard */
        draw_thick(w2sx(wx, 140.0f), w2sy(0.0f, 140.0f), w2sx(wx, 350.0f), w2sy(0.0f, 350.0f), 4, 0x405067);
    }

    /* pinned notes on the left wall */
    {
        float sx0 = (float)w2sx(-SIDE_X, 224.0f);
        int bx = (int)sx0;
        /* yellow sticky note */
        fill_quad((float)(bx - 1), 148.0f, (float)(bx + 15), 150.0f, (float)(bx + 14), 168.0f, (float)(bx - 2), 166.0f, 0xffe27a);
        fill_ellipse(bx + 6, 153, 2, 2, 0xd2453a);
        fill_rect(bx + 2, 158, 9, 1, 0x8a7028);
        fill_rect(bx + 2, 161, 7, 1, 0x8a7028);
        /* blue sticky note */
        fill_quad((float)(bx + 10), 176.0f, (float)(bx + 26), 179.0f, (float)(bx + 24), 196.0f, (float)(bx + 8), 193.0f, 0x9fe3ef);
        fill_ellipse(bx + 16, 181, 2, 2, 0x2f6fa8);
        fill_rect(bx + 12, 186, 9, 1, 0x3d6d82);
        fill_rect(bx + 11, 189, 8, 1, 0x3d6d82);
        /* white sheet */
        fill_quad((float)(bx - 2), 202.0f, (float)(bx + 17), 206.0f, (float)(bx + 15), 229.0f, (float)(bx - 4), 225.0f, 0xf7f4ea);
        fill_rect(bx + 2, 210, 9, 1, 0xa8a498);
        fill_rect(bx + 2, 214, 10, 1, 0xa8a498);
        fill_rect(bx + 1, 218, 8, 1, 0xa8a498);
        fill_ellipse(bx + 5, 206, 2, 2, 0xd2453a);
    }
    /* pinned notes on the right wall */
    {
        int bx = w2sx(SIDE_X, 224.0f);
        /* calendar */
        fill_quad((float)(bx - 13), 150.0f, (float)(bx + 10), 148.0f, (float)(bx + 11), 176.0f, (float)(bx - 12), 178.0f, 0xfdfbf4);
        fill_quad((float)(bx - 13), 150.0f, (float)(bx + 10), 148.0f, (float)(bx + 10), 154.0f, (float)(bx - 13), 156.0f, 0xd2453a);
        for (int r = 0; r < 3; r++) {
            for (int c = 0; c < 4; c++) {
                fill_rect(bx - 10 + c * 5, 159 + r * 5, 2, 2, 0x6d7f95);
            }
        }
        /* green note */
        fill_quad((float)(bx - 22), 188.0f, (float)(bx - 6), 186.0f, (float)(bx - 4), 203.0f, (float)(bx - 20), 205.0f, 0xbfe8b8);
        fill_ellipse(bx - 13, 190, 2, 2, 0x2f7a4a);
        fill_rect(bx - 18, 194, 9, 1, 0x3c6a48);
        fill_rect(bx - 18, 197, 7, 1, 0x3c6a48);
        /* small card */
        fill_quad((float)(bx - 11), 210.0f, (float)(bx + 8), 208.0f, (float)(bx + 10), 226.0f, (float)(bx - 9), 228.0f, 0xf7f4ea);
        fill_ellipse(bx, 217, 5, 5, 0xf4c69c);
        fill_ellipse(bx, 214, 5, 3, 0x56341e);
        fill_rect(bx - 2, 217, 1, 1, 0x2a1a12);
        fill_rect(bx + 1, 217, 1, 1, 0x2a1a12);
        fill_ellipse(bx, 224, 1, 1, 0xd2453a);
    }
}

static void bg_cache_build(void)
{
    static int16_t hash_slot[512];
    static uint32_t hash_key[512];
    render_bg_raw();
    for (int i = 0; i < 512; i++) { hash_slot[i] = -1; hash_key[i] = 0; }
    int np = 0;
    for (int i = 0; i < BG_PIXELS; i++) {
        uint32_t c = s_fb[i] & 0x00ffffffu;
        uint32_t h = (c * 2654435761u) >> 23;
        int found = -1;
        for (int probe = 0; probe < 512; probe++) {
            int slot = (int)((h + (uint32_t)probe) & 511u);
            if (hash_slot[slot] < 0) {
                if (np < 256) {
                    hash_slot[slot] = (int16_t)np;
                    hash_key[slot] = c;
                    s_bg_pal[np] = c;
                    s_bg_idx[i] = (uint8_t)np;
                    np++;
                    found = 0;
                }
                break;
            }
            if (hash_key[slot] == c) {
                s_bg_idx[i] = (uint8_t)hash_slot[slot];
                found = 0;
                break;
            }
        }
        if (found < 0) s_bg_idx[i] = 0; /* palette full: should not happen */
    }
    /* pre-set the alpha byte and build the dark variant for the menu screens */
    for (int i = 0; i < np; i++) {
        uint32_t c = s_bg_pal[i];
        s_bg_dim[i] = mix_rgb(c, 0x0c1622, 70) | 0xff000000u;
        s_bg_pal[i] = c | 0xff000000u;
    }
    s_bg_np = np;
    s_bg_valid = 1;
}

/* copy cached background rows [y0, y1); dim picks the dark palette */
static void blit_bg(int dim, int y0, int y1)
{
    if (!s_bg_valid) bg_cache_build();
    const uint32_t *pal = dim ? s_bg_dim : s_bg_pal;
    int i0 = y0 * FB_W, i1 = y1 * FB_W;
    if (i0 < 0) i0 = 0;
    if (i1 > BG_PIXELS) i1 = BG_PIXELS;
    for (int i = i0; i < i1; i++) s_fb[i] = pal[s_bg_idx[i]];
}
/* ---------- item art ---------- */
static void rpt(int cx, int cy, int ri, float u, float v, int rad, int *ox, int *oy)
{
    float c = CIRC[(ri + 8) & 31];
    float s = CIRC[ri & 31];
    float uu = u * (float)rad, vv = v * (float)rad;
    *ox = cx + iround(uu * c - vv * s);
    *oy = cy + iround(uu * s + vv * c);
}

static void rot_quad(int cx, int cy, int ri, float u0, float v0, float u1, float v1, int rad, uint32_t col)
{
    int x0, y0, x1, y1, x2, y2, x3, y3;
    rpt(cx, cy, ri, u0, v0, rad, &x0, &y0);
    rpt(cx, cy, ri, u1, v0, rad, &x1, &y1);
    rpt(cx, cy, ri, u1, v1, rad, &x2, &y2);
    rpt(cx, cy, ri, u0, v1, rad, &x3, &y3);
    fill_quad((float)x0, (float)y0, (float)x1, (float)y1, (float)x2, (float)y2, (float)x3, (float)y3, col);
}

static void rot_line(int cx, int cy, int ri, float u0, float v0, float u1, float v1, int rad, uint32_t col)
{
    int ax, ay, bx, by;
    rpt(cx, cy, ri, u0, v0, rad, &ax, &ay);
    rpt(cx, cy, ri, u1, v1, rad, &bx, &by);
    draw_line(ax, ay, bx, by, col);
}

static void draw_item(int kind, int cx, int cy, int r, int ri)
{
    ri &= 31;
    if (r < 2) r = 2;
    switch (kind) {
    case ITEM_PAPER:
        fill_ellipse(cx + 1, cy + 1, r, r, 0x8f978f);
        fill_ellipse(cx, cy, r, r, 0xf4f3ea);
        fill_ellipse(cx - r / 3, cy - r / 3, (r * 55) / 100, (r * 55) / 100, 0xffffff);
        rot_line(cx, cy, ri, -0.45f, -0.25f, 0.15f, -0.55f, r, 0xbcbcae);
        rot_line(cx, cy, ri, 0.05f, 0.3f, 0.55f, -0.05f, r, 0xbcbcae);
        rot_line(cx, cy, ri, -0.4f, 0.4f, 0.0f, 0.1f, r, 0xbcbcae);
        break;
    case ITEM_PENCIL: {
        int x0, y0, x1, y1, x2, y2;
        rpt(cx, cy, ri, 0.42f, -0.22f, r, &x0, &y0);
        rpt(cx, cy, ri, 0.42f, 0.22f, r, &x1, &y1);
        rpt(cx, cy, ri, 1.0f, 0.0f, r, &x2, &y2);
        fill_tri(x0, y0, x1, y1, x2, y2, 0xe8c79c);
        rpt(cx, cy, ri, 0.8f, -0.07f, r, &x0, &y0);
        rpt(cx, cy, ri, 0.8f, 0.07f, r, &x1, &y1);
        fill_tri(x0, y0, x1, y1, x2, y2, 0x33302e);
        rot_quad(cx, cy, ri, -0.86f, -0.22f, 0.46f, 0.22f, r, 0xf4c430);
        rot_line(cx, cy, ri, -0.86f, 0.16f, 0.46f, 0.16f, r, 0xd39d1c);
        rot_quad(cx, cy, ri, -0.86f, -0.24f, -0.78f, 0.24f, r, 0x9aa4ad);
        rot_quad(cx, cy, ri, -1.02f, -0.24f, -0.86f, 0.24f, r, 0xe57c8f);
        break;
    }
    case ITEM_ERASER:
        rot_quad(cx, cy, ri, -0.85f, -0.55f, 0.85f, 0.55f, r, 0xf08fa0);
        rot_quad(cx, cy, ri, -0.05f, -0.57f, 0.6f, 0.57f, r, 0x4f7fc9);
        rot_line(cx, cy, ri, -0.85f, -0.55f, 0.85f, -0.55f, r, 0xc76f84);
        rot_line(cx, cy, ri, -0.85f, 0.55f, 0.85f, 0.55f, r, 0xc06a7e);
        rot_line(cx, cy, ri, -0.05f, -0.57f, -0.05f, 0.57f, r, 0x3a62a3);
        rot_line(cx, cy, ri, 0.15f, -0.25f, 0.42f, -0.25f, r, 0xdfe8f5);
        break;
    case ITEM_MUG: {
        int tx, ty;
        rot_quad(cx, cy, ri, 0.42f, -0.34f, 1.0f, -0.18f, r, 0xeef1f4);
        rot_quad(cx, cy, ri, 0.86f, -0.34f, 1.0f, 0.34f, r, 0xeef1f4);
        rot_quad(cx, cy, ri, 0.42f, 0.18f, 1.0f, 0.34f, r, 0xeef1f4);
        rot_quad(cx, cy, ri, -0.62f, -0.7f, 0.5f, 0.65f, r, 0xf7f8f9);
        rot_quad(cx, cy, ri, 0.22f, -0.7f, 0.5f, 0.65f, r, 0xc7d2dc);
        rot_quad(cx, cy, ri, -0.62f, -0.1f, 0.5f, 0.08f, r, 0x4c8fd6);
        rot_line(cx, cy, ri, -0.62f, -0.7f, 0.5f, -0.7f, r, 0x9aa8b4);
        rot_line(cx, cy, ri, -0.62f, 0.65f, 0.5f, 0.65f, r, 0x8c99a5);
        rpt(cx, cy, ri, -0.06f, -0.68f, r, &tx, &ty);
        fill_ellipse(tx, ty, (r * 56) / 100 + 1, (r * 20) / 100 + 1, 0xdfe6ec);
        fill_ellipse(tx, ty, (r * 44) / 100, (r * 12) / 100, 0x6b4630);
        break;
    }
    case ITEM_STAPLER:
        rot_quad(cx, cy, ri, -0.9f, 0.15f, 0.85f, 0.5f, r, 0x2b2e35);
        rot_quad(cx, cy, ri, -0.85f, -0.45f, 0.7f, -0.05f, r, 0x474e5b);
        rot_quad(cx, cy, ri, -0.75f, -0.4f, 0.3f, -0.28f, r, 0xd94b3f);
        rot_quad(cx, cy, ri, -0.25f, -0.5f, 0.05f, 0.2f, r, 0xb9c3cd);
        rot_quad(cx, cy, ri, 0.7f, 0.15f, 0.92f, 0.5f, r, 0xbfc8d2);
        break;
    case ITEM_DONUT: {
        for (int i = 0; i < 8; i++) {
            int k = i * 4;
            int px = cx + iround(CIRC[k & 31] * (float)r * 0.52f);
            int py = cy + iround(CIRC[(k + 8) & 31] * (float)r * 0.52f);
            fill_ellipse(px, py, (r * 44) / 100, (r * 44) / 100, 0xdd9b55);
        }
        for (int i = 0; i < 8; i++) {
            int k = i * 4;
            int px = cx + iround(CIRC[k & 31] * (float)r * 0.52f);
            int py = cy + iround(CIRC[(k + 8) & 31] * (float)r * 0.52f);
            fill_ellipse(px, py, (r * 34) / 100, (r * 34) / 100, 0xf28bb0);
        }
        /* sprinkles */
        fill_ellipse(cx - r * 30 / 100, cy - r * 40 / 100, 1, 1, 0xffe14a);
        fill_ellipse(cx + r * 28 / 100, cy - r * 42 / 100, 1, 1, 0x6fd6f0);
        fill_ellipse(cx + r * 44 / 100, cy - r * 6 / 100, 1, 1, 0xffffff);
        fill_ellipse(cx - r * 44 / 100, cy + r * 8 / 100, 1, 1, 0x8be08a);
        fill_ellipse(cx + r * 10 / 100, cy + r * 48 / 100, 1, 1, 0xffe14a);
        fill_ellipse(cx - r * 12 / 100, cy + r * 44 / 100, 1, 1, 0xffffff);
        break;
    }
    case ITEM_APPLE: {
        int sx, sy, lx, ly;
        fill_ellipse(cx, cy + 1, (r * 88) / 100, r, 0xd9322c);
        fill_ellipse(cx - r * 30 / 100, cy - r * 30 / 100, (r * 28) / 100, (r * 40) / 100, 0xf06a5c);
        fill_ellipse(cx - r * 40 / 100, cy - r * 42 / 100, (r * 14) / 100, (r * 20) / 100, 0xffd9d2);
        rpt(cx, cy, ri, 0.0f, -0.86f, r, &sx, &sy);
        rpt(cx, cy, ri, 0.25f, -1.2f, r, &lx, &ly);
        draw_thick(sx, sy, lx, ly, 2, 0x6b4423);
        rpt(cx, cy, ri, 0.55f, -0.98f, r, &lx, &ly);
        fill_ellipse(lx, ly, (r * 32) / 100, (r * 16) / 100, 0x58a84a);
        break;
    }
    case ITEM_CAN: {
        int tx, ty;
        rot_quad(cx, cy, ri, -0.45f, -0.8f, 0.45f, 0.8f, r, 0xd9dee3);
        rot_quad(cx, cy, ri, -0.45f, 0.7f, 0.45f, 0.8f, r, 0xa9b2ba);
        rot_quad(cx, cy, ri, -0.45f, -0.48f, 0.45f, 0.48f, r, 0xd8392e);
        rot_quad(cx, cy, ri, -0.45f, -0.06f, 0.45f, 0.04f, r, 0xf6f6f6);
        rot_line(cx, cy, ri, -0.45f, -0.48f, 0.45f, -0.48f, r, 0xa82820);
        rpt(cx, cy, ri, 0.0f, -0.8f, r, &tx, &ty);
        fill_ellipse(tx, ty, (r * 42) / 100, (r * 15) / 100, 0xaab3bb);
        fill_ellipse(tx, ty, (r * 24) / 100, (r * 8) / 100, 0x7f8992);
        break;
    }
    case ITEM_CLIP: {
        rot_quad(cx, cy, ri, -0.55f, -0.38f, 0.55f, 0.38f, r, 0x22252b);
        rot_quad(cx, cy, ri, -0.42f, -0.25f, 0.42f, -0.12f, r, 0x4a4f58);
        int ax, ay, bx, by, c1x, c1y, c2x, c2y;
        /* top wire handle */
        rpt(cx, cy, ri, -0.46f, -0.36f, r, &ax, &ay);
        rpt(cx, cy, ri, -0.34f, -0.92f, r, &bx, &by);
        draw_thick(ax, ay, bx, by, 2, 0xc7d0d8);
        rpt(cx, cy, ri, 0.34f, -0.92f, r, &c1x, &c1y);
        rpt(cx, cy, ri, 0.46f, -0.36f, r, &c2x, &c2y);
        draw_thick(bx, by, c1x, c1y, 2, 0xc7d0d8);
        draw_thick(c1x, c1y, c2x, c2y, 2, 0x9aa3ad);
        /* bottom wire handle */
        rpt(cx, cy, ri, -0.46f, 0.36f, r, &ax, &ay);
        rpt(cx, cy, ri, -0.34f, 0.92f, r, &bx, &by);
        draw_thick(ax, ay, bx, by, 2, 0xc7d0d8);
        rpt(cx, cy, ri, 0.34f, 0.92f, r, &c1x, &c1y);
        rpt(cx, cy, ri, 0.46f, 0.36f, r, &c2x, &c2y);
        draw_thick(bx, by, c1x, c1y, 2, 0xc7d0d8);
        draw_thick(c1x, c1y, c2x, c2y, 2, 0x9aa3ad);
        break;
    }
    case ITEM_CALC: {
        int px, py;
        rot_quad(cx, cy, ri, -0.55f, -0.85f, 0.55f, 0.85f, r, 0x2f3640);
        rot_quad(cx, cy, ri, -0.55f, -0.85f, 0.55f, -0.74f, r, 0x424c5a);
        rot_quad(cx, cy, ri, -0.4f, -0.66f, 0.4f, -0.36f, r, 0xa9d9b2);
        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 3; col++) {
                float u0 = -0.38f + (float)col * 0.28f;
                float v0 = -0.2f + (float)row * 0.3f;
                uint32_t kc = (col == 2) ? 0xf0a23a : 0xd7dde3;
                rot_quad(cx, cy, ri, u0, v0, u0 + 0.18f, v0 + 0.18f, r, kc);
            }
        }
        rpt(cx, cy, ri, 0.0f, 0.72f, r, &px, &py);
        fill_ellipse(px, py, 1, 1, 0x9fb0c4);
        break;
    }
    case ITEM_SANDWICH:
        rot_quad(cx, cy, ri, -0.8f, 0.25f, 0.8f, 0.62f, r, 0xdba55f);
        rot_quad(cx, cy, ri, -0.9f, 0.05f, 0.9f, 0.25f, r, 0x69b357);
        rot_quad(cx, cy, ri, -0.8f, -0.1f, 0.8f, 0.05f, r, 0xe0503f);
        rot_quad(cx, cy, ri, -0.85f, -0.25f, 0.85f, -0.1f, r, 0xf6c945);
        rot_quad(cx, cy, ri, -0.75f, -0.62f, 0.75f, -0.25f, r, 0xedc07b);
        rot_line(cx, cy, ri, -0.75f, -0.62f, 0.75f, -0.62f, r, 0xc9974e);
        break;
    case ITEM_PHONE: {
        int px, py;
        rot_quad(cx, cy, ri, -0.8f, -0.45f, 0.8f, 0.55f, r, 0x2c313b);
        rot_quad(cx, cy, ri, -0.65f, -0.28f, 0.65f, 0.18f, r, 0x3a414e);
        /* handset resting on top */
        rot_quad(cx, cy, ri, -0.92f, -0.86f, 0.92f, -0.6f, r, 0x1e2229);
        rot_quad(cx, cy, ri, -0.96f, -0.9f, -0.62f, -0.44f, r, 0x262b34);
        rot_quad(cx, cy, ri, 0.62f, -0.9f, 0.96f, -0.44f, r, 0x262b34);
        rot_line(cx, cy, ri, -0.8f, -0.76f, 0.8f, -0.76f, r, 0x4a5361);
        /* keypad */
        for (int row = 0; row < 2; row++) {
            for (int col = 0; col < 3; col++) {
                float u0 = -0.3f + (float)col * 0.22f;
                float v0 = 0.24f + (float)row * 0.12f;
                rpt(cx, cy, ri, u0, v0, r, &px, &py);
                fill_ellipse(px, py, 1, 1, 0xc3ccd6);
            }
        }
        break;
    }
    default:
        break;
    }
}

/* ---------- jerk character ---------- */
static void draw_jerk_face(int cx, int cy, int r, int expr, int dir)
{
    const uint32_t OUT = 0x4a2f1e, SKIN = 0xf4c69c, SKIN_D = 0xd9a070;
    const uint32_t HAIR = 0x56341e, HAIR_H = 0x7d5330;
    (void)dir;
    if (r < 8) r = 8;
    int eh = r * 11 / 10;
    fill_ellipse(cx - r * 9 / 10, cy + r / 8, r / 5, r / 3, SKIN_D);
    fill_ellipse(cx + r * 9 / 10, cy + r / 8, r / 5, r / 3, SKIN_D);
    fill_ellipse(cx, cy, r + 1, eh + 1, OUT);
    fill_ellipse(cx, cy, r, eh, SKIN);
    fill_ellipse(cx, cy - r * 45 / 100, r * 104 / 100, r * 66 / 100, HAIR);
    fill_ellipse(cx, cy + r * 12 / 100, r * 90 / 100, r * 86 / 100, SKIN);
    fill_ellipse(cx - r * 22 / 100, cy - r * 56 / 100, r * 46 / 100, r * 13 / 100, HAIR);
    fill_ellipse(cx - r * 20 / 100, cy - r * 66 / 100, r * 28 / 100, r * 7 / 100, HAIR_H);

    int ex = r * 36 / 100;
    int ey = cy - r * 4 / 100;
    int ew = r * 26 / 100; if (ew < 3) ew = 3;
    int eh2 = r * 18 / 100; if (eh2 < 2) eh2 = 2;
    int t = r >= 32 ? 2 : 1;
    int brow_y = ey - eh2 / 2 - r * 13 / 100;

    if (expr == EXPR_KO) {
        int s = r * 11 / 100; if (s < 2) s = 2;
        draw_thick(cx - ex - s, ey - s, cx - ex + s, ey + s, 2, OUT);
        draw_thick(cx - ex - s, ey + s, cx - ex + s, ey - s, 2, OUT);
        draw_thick(cx + ex - s, ey - s, cx + ex + s, ey + s, 2, OUT);
        draw_thick(cx + ex - s, ey + s, cx + ex + s, ey - s, 2, OUT);
        draw_thick(cx - ex - ew / 2, brow_y - r * 4 / 100, cx - ex + ew / 2, brow_y, t + 1, HAIR);
        draw_thick(cx + ex + ew / 2, brow_y - r * 4 / 100, cx + ex - ew / 2, brow_y, t + 1, HAIR);
        fill_ellipse(cx, cy + r * 46 / 100, r * 20 / 100, r * 24 / 100, OUT);
        fill_ellipse(cx, cy + r * 50 / 100, r * 12 / 100, r * 14 / 100, 0x7c2c28);
    } else if (expr == EXPR_HURT) {
        int ew2 = ew + r * 6 / 100;
        int eh3 = eh2 + r * 8 / 100;
        fill_ellipse(cx - ex, ey, ew2 / 2, eh3 / 2, 0xffffff);
        fill_ellipse(cx + ex, ey, ew2 / 2, eh3 / 2, 0xffffff);
        fill_ellipse(cx - ex, ey, r * 7 / 100, r * 7 / 100, 0x2a1a12);
        fill_ellipse(cx + ex, ey, r * 7 / 100, r * 7 / 100, 0x2a1a12);
        draw_thick(cx - ex - ew / 2, brow_y - r * 8 / 100, cx - ex + ew / 2, brow_y - r * 3 / 100, t + 1, HAIR);
        draw_thick(cx + ex - ew / 2, brow_y - r * 3 / 100, cx + ex + ew / 2, brow_y - r * 8 / 100, t + 1, HAIR);
        fill_ellipse(cx, cy + r * 48 / 100, r * 20 / 100, r * 26 / 100, OUT);
        fill_ellipse(cx, cy + r * 52 / 100, r * 12 / 100, r * 14 / 100, 0x7c2c28);
        fill_ellipse(cx - r * 42 / 100, cy + r * 26 / 100, r * 13 / 100, r * 9 / 100, 0xec9d84);
        fill_ellipse(cx + r * 42 / 100, cy + r * 26 / 100, r * 13 / 100, r * 9 / 100, 0xec9d84);
    } else if (expr == EXPR_ANGRY) {
        int eh4 = eh2 * 7 / 10;
        if (eh4 < 2) eh4 = 2;
        fill_ellipse(cx - ex, ey, ew / 2, eh4 / 2, 0xffffff);
        fill_ellipse(cx + ex, ey, ew / 2, eh4 / 2, 0xffffff);
        fill_ellipse(cx - ex + r * 4 / 100, ey + 1, r * 7 / 100, r * 7 / 100, 0x2a1a12);
        fill_ellipse(cx + ex - r * 4 / 100, ey + 1, r * 7 / 100, r * 7 / 100, 0x2a1a12);
        draw_thick(cx - ex - ew / 2, brow_y - r * 8 / 100, cx - ex + ew / 2, brow_y + r * 4 / 100, t + 1, HAIR);
        draw_thick(cx + ex + ew / 2, brow_y - r * 8 / 100, cx + ex - ew / 2, brow_y + r * 4 / 100, t + 1, HAIR);
        draw_thick(cx - r * 18 / 100, cy + r * 54 / 100, cx - r * 6 / 100, cy + r * 45 / 100, t + 1, OUT);
        draw_thick(cx - r * 6 / 100, cy + r * 45 / 100, cx + r * 6 / 100, cy + r * 45 / 100, t + 1, OUT);
        draw_thick(cx + r * 6 / 100, cy + r * 45 / 100, cx + r * 18 / 100, cy + r * 54 / 100, t + 1, OUT);
        fill_ellipse(cx - r * 40 / 100, cy + r * 24 / 100, r * 13 / 100, r * 9 / 100, 0xf09a84);
        fill_ellipse(cx + r * 40 / 100, cy + r * 24 / 100, r * 13 / 100, r * 9 / 100, 0xf09a84);
    } else if (expr == EXPR_LAUGH) {
        draw_thick(cx - ex - ew / 2, ey + 1, cx - ex, ey - r * 6 / 100, t + 1, OUT);
        draw_thick(cx - ex, ey - r * 6 / 100, cx - ex + ew / 2, ey + 1, t + 1, OUT);
        draw_thick(cx + ex - ew / 2, ey + 1, cx + ex, ey - r * 6 / 100, t + 1, OUT);
        draw_thick(cx + ex, ey - r * 6 / 100, cx + ex + ew / 2, ey + 1, t + 1, OUT);
        draw_thick(cx - ex - ew / 2, brow_y - r * 4 / 100, cx - ex + ew / 2, brow_y - r * 8 / 100, t + 1, HAIR);
        draw_thick(cx + ex - ew / 2, brow_y - r * 8 / 100, cx + ex + ew / 2, brow_y - r * 4 / 100, t + 1, HAIR);
        fill_ellipse(cx, cy + r * 46 / 100, r * 28 / 100, r * 20 / 100, OUT);
        fill_ellipse(cx, cy + r * 50 / 100, r * 21 / 100, r * 14 / 100, 0x7c2c28);
        fill_rect(cx - r * 19 / 100, cy + r * 32 / 100, r * 38 / 100, r * 8 / 100, 0xffffff);
    } else if (expr == EXPR_SIP) {
        draw_thick(cx - ex - ew / 2, ey, cx - ex + ew / 2, ey, t + 1, OUT);
        draw_thick(cx + ex - ew / 2, ey, cx + ex + ew / 2, ey, t + 1, OUT);
        draw_thick(cx - ex - ew / 2, brow_y, cx - ex + ew / 2, brow_y - r * 3 / 100, t, HAIR);
        draw_thick(cx + ex - ew / 2, brow_y, cx + ex + ew / 2, brow_y - r * 3 / 100, t, HAIR);
        fill_ellipse(cx, cy + r * 46 / 100, r * 9 / 100, r * 10 / 100, OUT);
        fill_ellipse(cx, cy + r * 46 / 100, r * 5 / 100, r * 5 / 100, 0xb85a4e);
    } else {
        /* SMUG: half-lidded side-eye and a smirk */
        fill_ellipse(cx - ex, ey, ew / 2, eh2 / 2, 0xffffff);
        fill_ellipse(cx + ex, ey, ew / 2, eh2 / 2, 0xffffff);
        fill_ellipse(cx - ex + r * 5 / 100, ey + 2, r * 7 / 100 + 1, r * 7 / 100 + 1, 0x2a1a12);
        fill_ellipse(cx + ex + r * 5 / 100, ey + 2, r * 7 / 100 + 1, r * 7 / 100 + 1, 0x2a1a12);
        fill_rect(cx - ex - ew / 2, ey - eh2 / 2, ew, eh2 / 2 + 1, SKIN);
        fill_rect(cx + ex - ew / 2, ey - eh2 / 2, ew, eh2 / 2 + 1, SKIN);
        draw_thick(cx - ex - ew / 2, ey, cx - ex + ew / 2, ey, 1, OUT);
        draw_thick(cx + ex - ew / 2, ey, cx + ex + ew / 2, ey, 1, OUT);
        draw_thick(cx - ex - ew / 2, brow_y, cx - ex + ew / 2, brow_y, t + 1, HAIR);
        draw_thick(cx + ex - ew / 2, brow_y - r * 7 / 100, cx + ex + ew / 2, brow_y - r * 2 / 100, t + 1, HAIR);
        draw_thick(cx - r * 20 / 100, cy + r * 40 / 100, cx - r * 4 / 100, cy + r * 50 / 100, t + 1, OUT);
        draw_thick(cx - r * 4 / 100, cy + r * 50 / 100, cx + r * 14 / 100, cy + r * 48 / 100, t + 1, OUT);
        draw_thick(cx + r * 14 / 100, cy + r * 48 / 100, cx + r * 26 / 100, cy + r * 38 / 100, t + 1, OUT);
    }
    draw_thick(cx + r * 4 / 100, ey + r * 8 / 100, cx + r * 12 / 100, cy + r * 24 / 100, t, SKIN_D);
    draw_thick(cx + r * 12 / 100, cy + r * 24 / 100, cx + r * 2 / 100, cy + r * 26 / 100, t, SKIN_D);
}

static void draw_arm(int x0, int y0, int x1, int y1, uint32_t sleeve)
{
    draw_thick(x0, y0, x1, y1, 9, 0x2c3444);
    draw_thick(x0, y0, x1, y1, 7, sleeve);
}

static void draw_chair(int hx, float drop)
{
    int cy = 88 + (int)(drop * 0.35f);
    fill_round_rect(hx - 47, cy + 2, 94, 124, 18, 0x1c2738);
    fill_round_rect(hx - 45, cy, 90, 122, 16, 0x31425d);
    fill_round_rect(hx - 38, cy + 7, 76, 108, 12, 0x263550);
    fill_round_rect(hx - 34, cy + 12, 68, 14, 5, 0x33476a);
}

static void draw_jerk(void)
{
    float sc = proj_s(JERK_Z);
    int hx = 120;
    int hy = iround(HORIZON - (HEAD_Y - CAM_Y) * sc);
    int ko = s_ko_t > 0.0f;
    int hurt = (s_hurt_t > 0.0f) && !ko;
    int expr = EXPR_SMUG;
    int bob = 0, lean = 0, drop = 0;

    if (ko) {
        float el = KO_TIME - s_ko_t;
        float p = clamp_f(el / 0.28f, 0.0f, 1.0f);
        drop = iround(140.0f * p);
        expr = EXPR_KO;
        lean = -s_hurt_dir * 2;
    } else if (hurt) {
        float k = s_hurt_t / (s_hurt_max > 0.01f ? s_hurt_max : 0.01f);
        expr = s_hurt_expr;
        lean = iround((float)s_hurt_dir * 4.0f * k);
        bob = -iround(3.0f * k);
    } else if (s_idle_mode == IDLE_COFFEE) {
        expr = EXPR_SIP;
        bob = ((s_play_ms / 130u) & 1u) ? -1 : 0;
        lean = 2;
    } else if (s_idle_mode == IDLE_PHONE) {
        expr = EXPR_LAUGH;
        bob = (int)((s_play_ms / 150u) & 1u);
        lean = 2;
    } else {
        expr = EXPR_SMUG;
        bob = (int)((s_play_ms / 420u) & 1u);
    }

    draw_chair(hx, (float)drop);
    int cxh = hx + lean;
    int cyh = hy + bob + drop;

    /* shoulders and shirt */
    int ty0 = 121 + drop + bob / 2;
    int ty1 = 214 + drop;
    if (ty1 > 312) ty1 = 312;
    if (ty1 > ty0) {
        int scx = hx + lean / 2;
        int xl0 = scx - 26, xr0 = scx + 26;
        int xl1 = hx - 39, xr1 = hx + 39;
        /* rounded shoulder caps */
        fill_ellipse(scx - 24, ty0 + 11, 12, 11, 0xf5f6f8);
        fill_ellipse(scx + 24, ty0 + 11, 12, 11, 0xf5f6f8);
        fill_ellipse(scx - 27, ty0 + 14, 8, 9, 0xd9dfe7);
        fill_quad((float)xl0, (float)(ty0 + 2), (float)xr0, (float)(ty0 + 2),
                  (float)xr1, (float)ty1, (float)xl1, (float)ty1, 0xf5f6f8);
        fill_quad((float)xl0, (float)(ty0 + 2), (float)(xl0 + 10), (float)(ty0 + 4),
                  (float)(xl1 + 11), (float)ty1, (float)xl1, (float)ty1, 0xd9dfe7);
    }
    fill_rect(cxh - 8, cyh + 16, 16, 16, 0xd9a070);

    /* arms */
    if (!ko) {
        if (hurt || expr == EXPR_ANGRY) {
            draw_arm(hx - 30, 138 + drop, hx - 40, 112 + drop, 0xf2f4f6);
            draw_arm(hx + 30, 138 + drop, hx + 40, 112 + drop, 0xf2f4f6);
            fill_ellipse(hx - 40, 108 + drop, 5, 5, 0xf4c69c);
            fill_ellipse(hx + 40, 108 + drop, 5, 5, 0xf4c69c);
        } else if (s_idle_mode == IDLE_COFFEE) {
            draw_arm(hx + 30, 140 + drop, hx + 24, 122 + drop, 0xf2f4f6);
        } else if (s_idle_mode == IDLE_PHONE) {
            draw_arm(hx - 30, 140 + drop, hx - 20, 118 + drop, 0xf2f4f6);
            fill_ellipse(hx - 20, 114 + drop + bob, 5, 5, 0xf4c69c);
            fill_round_rect(cxh - 27, cyh - 8, 9, 22, 3, 0x23272f);
            fill_round_rect(cxh - 27, cyh - 10, 9, 7, 3, 0x3a414e);
            fill_round_rect(cxh - 27, cyh + 8, 9, 7, 3, 0x3a414e);
            draw_thick(cxh - 14, cyh + 9, hx - 20, 128 + drop, 2, 0x23272f);
        } else {
            int tb = (int)((s_play_ms / 110u) & 1u);
            fill_ellipse(hx - 14, 198 + drop - tb, 5, 3, 0xf4c69c);
            fill_ellipse(hx + 14, 198 + drop - (1 - tb), 5, 3, 0xf4c69c);
        }
    }

    /* collar */
    int cy0 = 124 + drop + bob / 2 + lean / 3;
    fill_tri(hx - 12 + lean / 2, cy0, hx + lean / 2, cy0 + 12, hx - 28 + lean / 2, cy0 + 2, 0xffffff);
    fill_tri(hx + 12 + lean / 2, cy0, hx + lean / 2, cy0 + 12, hx + 28 + lean / 2, cy0 + 2, 0xffffff);
    draw_line(hx - 12 + lean / 2, cy0, hx + lean / 2, cy0 + 12, 0xb9c2ce);
    draw_line(hx + 12 + lean / 2, cy0, hx + lean / 2, cy0 + 12, 0xb9c2ce);

    /* tie */
    int tx = hx + (lean * 2) / 3;
    int ty = 134 + drop + bob / 2;
    int tend = 190 + drop;
    if (tend > 310) tend = 310;
    fill_tri(tx - 5, ty, tx + 5, ty, tx, ty + 8, 0xd6352a);
    if (tend > ty + 8) {
        fill_tri(tx - 4, ty + 8, tx + 4, ty + 8, tx + 6, tend, 0xd6352a);
        fill_tri(tx + 4, ty + 8, tx + 6, tend, tx, tend, 0xb92820);
        if (tend > ty + 18) draw_line(tx - 1, ty + 12, tx - 1, tend - 6, 0xf06a5c);
    }

    draw_jerk_face(cxh, cyh, 20, expr, s_hurt_dir);
    if (!ko && !hurt && s_idle_mode == IDLE_COFFEE && s_hurt_t <= 0.0f) {
        /* mug held up to the mouth, drawn over the face */
        draw_item(ITEM_MUG, cxh + 20, cyh + 5, 8, 0);
        fill_ellipse(cxh + 20, cyh + 14, 5, 4, 0xf4c69c);
        int st = (int)((s_play_ms / 180u) & 3u);
        draw_line(cxh + 16, cyh - 6 - st, cxh + 15, cyh - 9 - st, 0xffffff);
        draw_line(cxh + 23, cyh - 6, cxh + 24, cyh - 9, 0xffffff);
    }
}

static void draw_monitor(void)
{
    blend_rect(150, 197, 56, 7, 0x2a1a0c, 90);
    fill_round_rect(156, 195, 42, 7, 3, 0x232830);
    fill_rect(158, 196, 38, 1, 0x4a5260);
    fill_rect(171, 186, 12, 10, 0x2b303a);
    fill_rect(171, 186, 3, 10, 0x3d4450);
    fill_round_rect(150, 142, 54, 46, 5, 0x1f242d);
    fill_round_rect(152, 144, 50, 42, 4, 0x3a4250);
    fill_rect(153, 145, 48, 2, 0x5a6476);
    for (int i = 0; i < 5; i++) fill_rect(158 + i * 6, 150, 3, 18, 0x2c333f);
    /* sticky notes on the back of the monitor */
    fill_quad(176.0f, 154.0f, 190.0f, 155.0f, 189.0f, 170.0f, 175.0f, 169.0f, 0xffe27a);
    fill_ellipse(183, 157, 1, 1, 0xd2453a);
    fill_quad(160.0f, 172.0f, 174.0f, 171.0f, 175.0f, 183.0f, 161.0f, 184.0f, 0xf5a8c0);
    fill_rect(163, 176, 8, 1, 0x8a4a60);
    fill_ellipse(177, 185, 2, 2, 0x9fb0c4);
    fill_rect(157, 188, 40, 1, 0x161a20);
}

static void draw_desk(void)
{
    int xbl = w2sx(DESK_X0, DESK_Z1), xbr = w2sx(DESK_X1, DESK_Z1), yb = w2sy(DESK_Y1, DESK_Z1);
    int xfl = w2sx(DESK_X0, DESK_Z0), xfr = w2sx(DESK_X1, DESK_Z0), yf = w2sy(DESK_Y1, DESK_Z0);
    int fy = w2sy(0.0f, DESK_Z0);

    blend_rect(xfl - 4, fy - 2, xfr - xfl + 9, 8, 0x141c28, 110);
    fill_rect(xfl, yf, xfr - xfl + 1, fy - yf + 1, 0xa87a4c);
    fill_rect(xfl, yf, 7, fy - yf, 0x8f6640);
    fill_rect(xfr - 6, yf, 7, fy - yf, 0x8f6640);
    fill_rect(xfl, yf, xfr - xfl + 1, 3, 0x775434);
    /* drawer */
    fill_round_rect(84, 226, 72, 54, 4, 0xb98a58);
    fill_rect(85, 227, 70, 1, 0xdcb27e);
    fill_rect(84, 278, 72, 2, 0x7a5938);
    fill_rect(84, 226, 2, 54, 0x8c6540);
    fill_rect(154, 226, 2, 54, 0x8c6540);
    fill_round_rect(105, 249, 30, 6, 3, 0x46331f);
    fill_rect(106, 250, 28, 2, 0x8a6c4c);
    /* top surface */
    fill_quad((float)xbl, (float)yb, (float)xbr, (float)yb, (float)xfr, (float)yf, (float)xfl, (float)yf, 0xcf9e66);
    fill_quad((float)xbl, (float)yb, (float)xbr, (float)yb, (float)(xbr - 3), (float)(yb + 3), (float)(xfl + 4), (float)(yb + 3), 0xdcb07a);
    fill_rect(xfl, yf - 1, xfr - xfl + 1, 2, 0xeac793);

    /* paper stack */
    fill_quad(86.0f, 207.0f, 112.0f, 206.0f, 114.0f, 211.0f, 88.0f, 212.0f, 0xf7f4ea);
    fill_quad(88.0f, 205.0f, 110.0f, 204.0f, 113.0f, 208.0f, 89.0f, 209.0f, 0xffffff);
    draw_line(92, 206, 106, 205, 0xb9b5a8);
    /* coffee mug on desk (his, left side) */
    fill_ellipse(60, 208, 8, 2, 0x8a6a44);
    draw_line(52, 198, 48, 199, 0xf6f7f8);
    draw_line(48, 199, 48, 203, 0xf6f7f8);
    draw_line(48, 203, 52, 204, 0xf6f7f8);
    fill_round_rect(52, 195, 14, 12, 2, 0xf6f7f8);
    fill_rect(53, 199, 12, 2, 0x4c8fd6);
    fill_ellipse(59, 195, 7, 2, 0xdfe6ec);
    fill_ellipse(59, 195, 5, 1, 0x6b4630);
    /* keyboard */
    fill_quad(94.0f, 204.0f, 146.0f, 204.0f, 150.0f, 211.0f, 90.0f, 211.0f, 0x3a4250);
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 8; c++) {
            fill_rect(94 + c * 6 + r * 2, 206 + r * 3, 4, 2, 0x8794a6);
        }
    }
    draw_monitor();
}

static void draw_scene_world(void)
{
    blit_bg(0, HUD_H, TRAY_Y);
    draw_jerk();
    draw_desk();
    /* steam from the desk mug */
    {
        int st = (int)((s_play_ms / 190u) & 3u);
        int sy = 191 - st;
        draw_line(56, sy, 55, sy - 3, 0xf2f6fa);
        draw_line(62, sy + 1, 63, sy - 2, 0xf2f6fa);
    }
    /* projectiles, far to near */
    int order[MAX_PROJS], n = 0;
    for (int i = 0; i < MAX_PROJS; i++) {
        if (s_projs[i].active) order[n++] = i;
    }
    for (int a = 0; a < n - 1; a++) {
        for (int b = a + 1; b < n; b++) {
            if (s_projs[order[b]].z > s_projs[order[a]].z) {
                int tmp = order[a]; order[a] = order[b]; order[b] = tmp;
            }
        }
    }
    for (int a = 0; a < n; a++) {
        Proj *p = &s_projs[order[a]];
        float sc = proj_s(p->z);
        int sx = iround(CX + p->x * sc);
        int sy = iround(HORIZON - (p->y - CAM_Y) * sc);
        int rr = iround(p->r * sc);
        if (rr < 2) rr = 2;
        if (rr > 44) rr = 44;
        int ri = (int)(p->rot * 32.0f / 6.2832f) & 31;
        draw_item(p->kind, sx, sy, rr, ri);
    }
}
/* ---------- effects: particles, popups, bubble, toast, stars ---------- */
static void spawn_part(float x, float y, float vx, float vy, float life, int kind, int size, uint32_t col)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        if (s_parts[i].life > 0.0f) continue;
        Part *p = &s_parts[i];
        p->x = x; p->y = y; p->vx = vx; p->vy = vy;
        p->life = life;
        p->kind = kind; p->size = size; p->col = col;
        return;
    }
}

static void burst(int x, int y, int n, int kind, uint32_t col, float speed, float life)
{
    for (int i = 0; i < n; i++) {
        float dx = rnd01() * 2.0f - 1.0f;
        float sp = speed * (0.6f + rnd01() * 0.7f);
        spawn_part((float)x + (rnd01() * 8.0f - 4.0f), (float)y + (rnd01() * 6.0f - 3.0f),
                   dx * sp, -rnd01() * speed * 0.9f - 20.0f,
                   life * (0.7f + rnd01() * 0.5f), kind,
                   kind == 1 ? 5 : (kind == 2 ? 3 : 2), col);
    }
}

static void popup_spawn(float x, float y, const char *text, uint32_t col)
{
    int slot = 0;
    float best = 1e9f;
    for (int i = 0; i < MAX_POPS; i++) {
        if (s_pops[i].life <= 0.0f) { slot = i; best = -1.0f; break; }
        if (s_pops[i].life < best) { best = s_pops[i].life; slot = i; }
    }
    Pop *p = &s_pops[slot];
    p->x = x; p->y = y;
    p->life = 0.85f; p->col = col;
    int k = 0;
    while (text[k] && k < 23) { p->text[k] = text[k]; k++; }
    p->text[k] = 0;
}

static void update_fx(float dt)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        Part *p = &s_parts[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += (p->kind == 1 ? 150.0f : 380.0f) * dt;
        p->vx *= (1.0f - 0.8f * dt);
    }
    for (int i = 0; i < MAX_POPS; i++) {
        Pop *p = &s_pops[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->y -= 26.0f * dt;
    }
}

static void draw_parts(void)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        Part *p = &s_parts[i];
        if (p->life <= 0.0f) continue;
        int x = iround(p->x), y = iround(p->y);
        if (p->kind == 1) draw_star(x, y, p->size, p->col, 0x5a3a12);
        else if (p->kind == 2) fill_ellipse(x, y, p->size, p->size + 1, p->col);
        else fill_rect(x - p->size / 2, y - p->size / 2, p->size, p->size, p->col);
    }
}

static void draw_pops(void)
{
    for (int i = 0; i < MAX_POPS; i++) {
        Pop *p = &s_pops[i];
        if (p->life <= 0.0f) continue;
        int w = text_w(p->text, 2);
        int cx = iround(p->x);
        if (cx < w / 2 + 3) cx = w / 2 + 3;
        if (cx > FB_W - w / 2 - 3) cx = FB_W - w / 2 - 3;
        draw_text_center(p->text, cx, iround(p->y), 2, p->col, 0x2a1c12);
    }
}

static void bubble_set(const char *text, float t)
{
    int k = 0;
    while (text[k] && k < 17) { s_bubble[k] = text[k]; k++; }
    s_bubble[k] = 0;
    s_bubble_left = t;
}

static void draw_bubble(void)
{
    if (s_bubble_left <= 0.0f || !s_bubble[0]) return;
    int w = text_w(s_bubble, 2) + 18;
    if (w > 224) w = 224;
    int x = (FB_W - w) / 2;
    int y = 54;
    fill_round_rect(x - 1, y - 1, w + 2, 28, 9, 0x2a1c12);
    fill_round_rect(x, y, w, 26, 8, 0xfffbee);
    fill_tri(113, y + 25, 127, y + 25, 120, y + 35, 0x2a1c12);
    fill_tri(115, y + 24, 125, y + 24, 120, y + 32, 0xfffbee);
    draw_text_plain(s_bubble, 120 - text_w(s_bubble, 2) / 2, y + 6, 2, 0x2a1c12);
}

static void toast_set(const char *item_name)
{
    char b[TXT_MAX];
    b[0] = 0;
    append_str(b, TXT_MAX, "NEW ITEM: ");
    append_str(b, TXT_MAX, item_name);
    int k = 0;
    while (b[k] && k < TXT_MAX - 1) { s_toast[k] = b[k]; k++; }
    s_toast[k] = 0;
    s_toast_left = TOAST_TIME;
}

static void draw_toast(void)
{
    if (s_toast_left <= 0.0f || !s_toast[0]) return;
    int w1 = text_w("UNLOCKED!", 2), w2 = text_w(s_toast, 1);
    int w = (w1 > w2 ? w1 : w2) + 24;
    int x = (FB_W - w) / 2, y = 316;
    fill_round_rect(x - 1, y - 1, w + 2, 36, 8, 0x0a121c);
    fill_round_rect(x, y, w, 34, 7, 0xf0a232);
    fill_round_rect(x + 2, y + 2, w - 4, 30, 5, 0x1a283b);
    draw_text_center("UNLOCKED!", 120, y + 5, 2, 0xffd45e, 0x3a2208);
    draw_text_center(s_toast, 120, y + 22, 1, 0xf4f8fc, 0x060d16);
}

static void draw_stars_fx(void)
{
    int cx = 120, cy = 105, rad = 27, size = 5;
    if (s_ko_t > 0.0f) {
        /* stars circle over the empty chair while he is down */
        float el = KO_TIME - s_ko_t;
        int drop = 0;
        if (el < 0.28f) drop = iround(140.0f * (el / 0.28f));
        cy = 108 + drop / 5;
        rad = 30;
        size = 6;
    } else if (s_hurt_t > 0.0f) {
        float k = s_hurt_t / (s_hurt_max > 0.01f ? s_hurt_max : 0.01f);
        cy = 102 - iround(3.0f * k);
        rad = 27;
        size = 5;
    } else {
        return;
    }
    int base = (int)((s_play_ms / 22u) & 31u);
    for (int i = 0; i < 3; i++) {
        int a = (base + i * 11) & 31;
        int x = cx + iround(CIRC[a] * (float)rad);
        int y = cy + iround(CIRC[(a + 24) & 31] * (float)rad * 0.42f) - 14;
        draw_star(x, y, size, 0xffe14a, 0x6a4312);
    }
}

static void draw_ko_banner(void)
{
    float el = KO_TIME - s_ko_t;
    if (s_ko_t <= 0.0f || el > 1.15f) return;
    draw_text_center("K.O.!", 120, 104, 4, 0xffe14a, 0x3a1e0a);
    draw_text_center("+100", 120, 138, 2, 0xfff6dc, 0x3a1e0a);
}

/* ---------- HUD, tray, drag overlay ---------- */
static void draw_hud(void)
{
    fill_rect(0, 0, FB_W, HUD_H, 0x14202f);
    fill_rect(0, HUD_H - 2, FB_W, 2, 0x33465e);
    draw_text_plain("SCORE", 7, 4, 1, 0x8fa7c0);
    char buf[16];
    buf[0] = 0;
    append_num(buf, 16, s_run_score);
    draw_text(buf, 7, 13, 2, 0xfff3d6, 0x060d16);
    if (s_combo >= 2) {
        char cb[10];
        cb[0] = 'X';
        cb[1] = 0;
        append_num(cb, 10, s_combo > 99 ? 99 : s_combo);
        draw_text(cb, 150 - text_w(cb, 2) / 2, 9, 2, 0xffd45e, 0x3a2208);
    }
    /* temper gauge */
    fill_tri(77, 29, 81, 21, 85, 29, 0xff8a2a);
    fill_tri(79, 29, 81, 25, 83, 29, 0xffd45e);
    fill_round_rect(88, 24, 96, 7, 3, 0x060d16);
    fill_rect(91, 26, 90, 3, 0x223247);
    if (s_temper > 0) {
        int fw = 90 * s_temper / TEMPER_MAX;
        if (fw > 90) fw = 90;
        if (fw < 2) fw = 2;
        uint32_t tc = mix_rgb(0xffc23a, 0xff4a2a, s_temper * 256 / TEMPER_MAX);
        fill_rect(91, 26, fw, 3, tc);
    }
    /* pause icon */
    fill_round_rect(208, 9, 6, 15, 2, 0xe8f1fa);
    fill_round_rect(217, 9, 6, 15, 2, 0xe8f1fa);
}

static int hand_ready(void);

static void draw_tray(void)
{
    fill_rect(0, TRAY_Y, FB_W, FB_H - TRAY_Y, 0x1c2736);
    fill_rect(0, TRAY_Y, FB_W, 2, 0x3a506b);
    fill_rect(0, TRAY_Y + 2, FB_W, 1, 0x121b27);
    draw_text_center(ITEMS[s_item].name, 120, TRAY_Y + 6, 1, 0xf6e6c2, 0x060d16);
    int n = unlocked_count_for(s_prog_total);
    /* left arrow */
    fill_round_rect(6, 381, 28, 38, 7, 0x0d1622);
    fill_round_rect(7, 382, 26, 36, 6, n > 1 ? 0x2f4663 : 0x243549);
    draw_thick(23, 391, 15, 400, 3, n > 1 ? 0xf2f7fc : 0x5a6b80);
    draw_thick(15, 400, 23, 409, 3, n > 1 ? 0xf2f7fc : 0x5a6b80);
    /* right arrow */
    fill_round_rect(206, 381, 28, 38, 7, 0x0d1622);
    fill_round_rect(207, 382, 26, 36, 6, n > 1 ? 0x2f4663 : 0x243549);
    draw_thick(217, 391, 225, 400, 3, n > 1 ? 0xf2f7fc : 0x5a6b80);
    draw_thick(225, 400, 217, 409, 3, n > 1 ? 0xf2f7fc : 0x5a6b80);

    int hx = 120, hy = 398;
    if (s_drag_active && s_state == ST_PLAY) {
        int dy = s_sy - s_cy;
        if (dy < 0) dy = 0;
        if (dy > 90) dy = 90;
        int dxs = s_cx - s_sx;
        if (dxs > -60) {
            if (dxs < 60) hx -= dxs / 5;
        }
        hy += dy / 6;
    }
    if (hand_ready() && s_state == ST_PLAY) {
        int rr = 14 + (int)(ITEMS[s_item].radius * 0.55f);
        if (rr > 20) rr = 20;
        fill_round_rect(hx - 24, 421, 48, 18, 7, 0x3f5b80);
        fill_rect(hx - 22, 421, 44, 2, 0x5a7aa3);
        fill_ellipse(hx, hy + 8, 20, 14, 0xf4c69c);
        draw_item(s_item, hx, hy, rr, 0);
        fill_ellipse(hx - rr + 2, hy + 5, 4, 5, 0xf4c69c);
        fill_ellipse(hx - 9, hy + rr - 2, 4, 5, 0xf4c69c);
        fill_ellipse(hx, hy + rr, 4, 5, 0xf4c69c);
        fill_ellipse(hx + 9, hy + rr - 2, 4, 5, 0xf4c69c);
        fill_ellipse(hx + rr - 2, hy + 4, 4, 6, 0xe8b587);
    } else {
        fill_round_rect(96, 424, 48, 18, 7, 0x3f5b80);
        fill_rect(98, 424, 44, 2, 0x5a7aa3);
        fill_round_rect(102, 412, 36, 18, 8, 0xf4c69c);
        fill_ellipse(106, 416, 4, 5, 0xf4c69c);
        fill_ellipse(114, 414, 4, 5, 0xf4c69c);
        fill_ellipse(122, 414, 4, 5, 0xf4c69c);
        fill_ellipse(130, 416, 4, 5, 0xf4c69c);
        fill_ellipse(138, 418, 4, 6, 0xe8b587);
    }
}

static void draw_drag_overlay(void)
{
    if (!s_drag_active || s_state != ST_PLAY) return;
    int dy = s_sy - s_cy;
    float p = ((float)dy - SWIPE_BASE) / SWIPE_FULL;
    p = clamp_f(p, 0.0f, 1.0f);
    int ok = dy >= SWIPE_MIN;
    /* power bar just above the tray */
    fill_round_rect(76, 346, 88, 10, 4, 0x0a121c);
    fill_rect(80, 349, 80, 4, 0x223247);
    if (ok) {
        int fw = (int)(80.0f * p) + 2;
        if (fw > 80) fw = 80;
        fill_rect(80, 349, fw, 4, mix_rgb(0xffd23e, 0xff5a2a, (int)(p * 200.0f)));
    }
    /* pull line from press point to current point */
    if (s_cy < s_sy) {
        int mx = (s_sx + s_cx) / 2, my = (s_sy + s_cy) / 2;
        uint32_t lc = ok ? 0xfff3d6 : 0x9fb0c4;
        draw_line(s_sx, s_sy, mx, my, lc);
        draw_line(mx, my, s_cx, s_cy, lc);
        fill_ellipse(s_sx, s_sy, 3, 3, lc);
    }
}

static void draw_play_frame(int with_input)
{
    draw_scene_world();
    draw_pops();
    draw_parts();
    draw_stars_fx();
    draw_ko_banner();
    draw_bubble();
    draw_toast();
    if (with_input) draw_drag_overlay();
    draw_hud();
    draw_tray();
}

/* ---------- pause view ---------- */
static void draw_button(int x, int y, int w, int h, const char *label, int scale, int primary)
{
    fill_round_rect(x - 2, y - 1, w + 4, h + 5, 12, 0x0a111c);
    if (primary) {
        fill_round_rect(x - 1, y - 1, w + 2, h + 2, 11, 0xfff0c8);
        fill_round_rect(x, y, w, h, 10, 0xf0a232);
        fill_rect(x + 9, y + 2, w - 18, 2, 0xffd27a);
        fill_rect(x + 9, y + h - 4, w - 18, 3, 0xd4831c);
    } else {
        fill_round_rect(x - 1, y - 1, w + 2, h + 2, 11, 0x3d536e);
        fill_round_rect(x, y, w, h, 10, 0x1b2a3c);
        fill_rect(x + 9, y + 2, w - 18, 2, 0x2f4763);
        fill_rect(x + 9, y + h - 4, w - 18, 3, 0x101b29);
    }
    draw_text_center(label, x + w / 2, y + (h - 7 * scale) / 2, scale, 0xffffff,
                     primary ? 0x4a2606 : 0x060f18);
}

static void draw_pause(void)
{
    draw_play_frame(0);
    blend_rect(0, 0, FB_W, FB_H, 0x060d16, 150);
    fill_round_rect(P_CARD_X - 2, P_CARD_Y - 1, P_CARD_W + 4, P_CARD_H + 5, 14, 0x060b12);
    fill_round_rect(P_CARD_X - 1, P_CARD_Y - 1, P_CARD_W + 2, P_CARD_H + 2, 13, 0xf0a232);
    fill_round_rect(P_CARD_X, P_CARD_Y, P_CARD_W, P_CARD_H, 12, 0x162538);
    fill_round_rect(P_CARD_X + 3, P_CARD_Y + 3, P_CARD_W - 6, 5, 3, 0x263c57);
    draw_text_center("PAUSED", 120, P_CARD_Y + 18, 3, 0xfff6dc, 0x0a121c);
    char buf[32];
    buf[0] = 0;
    append_str(buf, 32, "SCORE ");
    append_num(buf, 32, s_run_score);
    draw_text_center(buf, 120, P_CARD_Y + 50, 2, 0xffd45e, 0x0a121c);
    buf[0] = 0;
    append_str(buf, 32, "BEST ");
    append_num(buf, 32, s_prog_best);
    draw_text_center(buf, 120, P_CARD_Y + 70, 1, 0xdfe9f5, 0x0a121c);
    draw_button(P_RES_X, P_RES_Y, P_RES_W, P_RES_H, "RESUME", 2, 1);
    draw_button(P_MENU_X, P_MENU_Y, P_MENU_W, P_MENU_H, "MENU", 2, 0);
    draw_text_center("RUN ENDS AT MENU", 120, P_CARD_Y + P_CARD_H - 16, 1, 0x9fb4c9, 0x0a121c);
}
/* ---------- title and items views ---------- */
static void draw_title(void)
{
    blit_bg(1, 0, FB_H);
    draw_text_center("OFFICE", 120, 18, 5, 0xfff6dc, 0x3a1c08);
    draw_text_center("JERK", 120, 56, 5, 0xffd23e, 0x3a1c08);
    draw_star(60, 110, 9, 0xffd23e, 0x3a1c08);
    draw_star(186, 122, 8, 0xfff0a0, 0x3a1c08);
    draw_star(176, 196, 6, 0xffd23e, 0x3a1c08);

    int bx = 120, by = 152, br = 54;
    fill_ellipse(bx, by + 3, br + 3, br + 3, 0x060c14);
    fill_ellipse(bx, by, br + 2, br + 2, 0xffb52e);
    fill_ellipse(bx, by, br - 2, br - 2, 0x1a2c44);
    fill_ellipse(bx, by, br - 6, br - 6, 0x22395a);
    /* mini bust inside the badge */
    fill_quad((float)(bx - 26), 179.0f, (float)(bx + 26), 179.0f,
              (float)(bx + 15), 200.0f, (float)(bx - 15), 200.0f, 0xf5f6f8);
    fill_quad((float)(bx - 26), 179.0f, (float)(bx - 17), 180.0f,
              (float)(bx - 10), 200.0f, (float)(bx - 15), 200.0f, 0xd9dfe7);
    fill_tri(bx - 8, 180, bx, 189, bx - 20, 183, 0xffffff);
    fill_tri(bx + 8, 180, bx, 189, bx + 20, 183, 0xffffff);
    draw_line(bx - 8, 180, bx, 189, 0xb9c2ce);
    draw_line(bx + 8, 180, bx, 189, 0xb9c2ce);
    fill_tri(bx - 4, 187, bx + 4, 187, bx, 193, 0xd6352a);
    fill_tri(bx - 3, 192, bx + 3, 192, bx + 5, 200, 0xd6352a);
    fill_tri(bx + 3, 192, bx + 5, 200, bx - 1, 200, 0xb92820);
    draw_jerk_face(bx, 149, 28, EXPR_SMUG, 0);

    draw_button(T_PLAY_X, T_PLAY_Y, T_PLAY_W, T_PLAY_H, "PLAY", 3, 1);
    draw_button(T_ITEMS_X, T_ITEMS_Y, T_ITEMS_W, T_ITEMS_H, "ITEMS", 2, 0);

    char buf[TXT_MAX];
    buf[0] = 0;
    append_str(buf, TXT_MAX, "BEST ");
    append_num(buf, TXT_MAX, s_prog_best);
    append_str(buf, TXT_MAX, "  TOTAL ");
    append_num(buf, TXT_MAX, s_prog_total);
    draw_text_center(buf, 120, 360, 1, 0xdfe9f5, 0x081018);
    buf[0] = 0;
    append_str(buf, TXT_MAX, "ITEMS ");
    append_num(buf, TXT_MAX, unlocked_count_for(s_prog_total));
    append_str(buf, TXT_MAX, " OF 12");
    draw_text_center(buf, 120, 374, 1, 0xdfe9f5, 0x081018);
    draw_text_center("SWIPE UP TO THROW", 120, 392, 1, 0xffd45e, 0x081018);
    draw_text_center("TAP RIGHT SIDE TO PAUSE", 120, 404, 1, 0x9fb4c9, 0x081018);
    draw_text_center("TOTAL POINTS UNLOCK NEW ITEMS", 120, 416, 1, 0x9fb4c9, 0x081018);
}

static void draw_items(void)
{
    blit_bg(1, 0, FB_H);
    draw_text_center("ITEMS", 120, 10, 3, 0xfff6dc, 0x3a1c08);
    int n = unlocked_count_for(s_prog_total);
    char buf[TXT_MAX];
    buf[0] = 0;
    append_str(buf, TXT_MAX, "TOTAL ");
    append_num(buf, TXT_MAX, s_prog_total);
    append_str(buf, TXT_MAX, "  -  ");
    append_num(buf, TXT_MAX, n);
    append_str(buf, TXT_MAX, " OF 12");
    draw_text_center(buf, 120, 34, 1, 0xdfe9f5, 0x081018);

    for (int i = 0; i < ITEM_COUNT; i++) {
        int col = i % 3, row = i / 3;
        int x = I_GRID_X + col * I_STEP_X, y = I_GRID_Y + row * I_STEP_Y;
        int unlocked = i < n;
        int sel = (i == s_item);
        fill_round_rect(x - 1, y - 1, I_CELL_W + 2, I_CELL_H + 3, 9, 0x081018);
        if (unlocked) {
            fill_round_rect(x, y, I_CELL_W, I_CELL_H, 8, sel ? 0xffe9a8 : 0xf4ead2);
            fill_round_rect(x + 2, y + 2, I_CELL_W - 4, 5, 3, sel ? 0xfff8dc : 0xfbf5e4);
            fill_round_rect(x + 3, y + I_CELL_H - 5, I_CELL_W - 6, 3, 2, sel ? 0xe6b552 : 0xd6c8a8);
            draw_item(i, x + I_CELL_W / 2, y + 22, 12, 0);
            draw_text_center(ITEMS[i].name, x + I_CELL_W / 2, y + 40, 1, 0x263342,
                             sel ? 0xffe9a8 : 0xf4ead2);
            const char *st = sel ? "IN USE" : "READY";
            draw_text_plain(st, x + I_CELL_W / 2 - text_w(st, 1) / 2, y + 53, 1,
                            sel ? 0xb06a00 : 0x178a52);
        } else {
            fill_round_rect(x, y, I_CELL_W, I_CELL_H, 8, 0x182536);
            fill_round_rect(x + 2, y + 2, I_CELL_W - 4, 4, 2, 0x233550);
            /* dark icon tile; only the 24x24 icon area is dimmed */
            fill_round_rect(x + I_CELL_W / 2 - 13, y + 9, 26, 26, 7, 0x111b2b);
            draw_item(i, x + I_CELL_W / 2, y + 22, 12, 0);
            blend_rect(x + I_CELL_W / 2 - 12, y + 10, 24, 24, 0x0c1622, 125);
            int lx = x + I_CELL_W - 16, ly = y + 5;
            draw_thick(lx + 2, ly + 5, lx + 2, ly + 1, 2, 0xc9d3df);
            draw_thick(lx + 9, ly + 5, lx + 9, ly + 1, 2, 0xc9d3df);
            draw_thick(lx + 2, ly + 1, lx + 9, ly + 1, 2, 0xc9d3df);
            fill_round_rect(lx, ly + 5, 11, 9, 2, 0xc9d3df);
            fill_ellipse(lx + 5, ly + 9, 1, 1, 0x3a4a5e);
            draw_text_center(ITEMS[i].name, x + I_CELL_W / 2, y + 40, 1, 0xc4d2e2, 0x0e1724);
            char cb[20];
            cb[0] = 0;
            append_num(cb, 20, ITEMS[i].unlock);
            append_str(cb, 20, " PTS");
            draw_text_center(cb, x + I_CELL_W / 2, y + 53, 1, 0xffb45e, 0x2a1606);
        }
    }
    draw_button(I_BACK_X, I_BACK_Y, I_BACK_W, I_BACK_H, "BACK", 2, 0);
    draw_text_center("LOCKED ITEMS SHOW THEIR POINT COST", 120, 394, 1, 0x9fb4c9, 0x081018);
    draw_text_center("SELECT AN ITEM TO USE IT", 120, 406, 1, 0x9fb4c9, 0x081018);
}

/* ---------- game logic ---------- */
static int hand_ready(void)
{
    if (s_hand_cd > 0.0f) return 0;
    for (int i = 0; i < MAX_PROJS; i++) {
        if (!s_projs[i].active) return 1;
    }
    return 0;
}

static void clear_transients(void)
{
    for (int i = 0; i < MAX_PROJS; i++) s_projs[i].active = 0;
    for (int i = 0; i < MAX_PARTS; i++) s_parts[i].life = 0.0f;
    for (int i = 0; i < MAX_POPS; i++) s_pops[i].life = 0.0f;
    s_bubble_left = 0.0f; s_bubble[0] = 0;
    s_toast_left = 0.0f; s_toast[0] = 0;
    s_combo = 0; s_combo_t = 0.0f; s_temper = 0;
    s_hurt_t = 0.0f; s_hurt_max = 1.0f; s_hurt_dir = 0; s_hurt_expr = EXPR_HURT;
    s_ko_t = 0.0f;
    s_hand_cd = 0.0f;
    s_idle_mode = IDLE_TYPE; s_idle_t = 2.4f;
    s_drag_active = 0; s_pause_pressed = 0;
    s_play_ms = 0;
    s_run_score = 0; s_run_hits = 0; s_run_headshots = 0; s_run_kos = 0;
}

static void start_run(void)
{
    clear_transients();
    s_press_state = ST_PLAY;
    s_state = ST_PLAY;
}

static void launch_proj(float vx, float vy, float vz)
{
    int slot = -1;
    for (int i = 0; i < MAX_PROJS; i++) {
        if (!s_projs[i].active) { slot = i; break; }
    }
    if (slot < 0) return;
    Proj *p = &s_projs[slot];
    p->active = 1;
    p->kind = s_item;
    p->live = 1;
    p->mult = ITEMS[s_item].mult;
    p->x = HAND_X; p->y = HAND_Y; p->z = HAND_Z;
    p->px = p->x; p->py = p->y; p->pz = p->z;
    p->vx = vx; p->vy = vy; p->vz = vz;
    p->rot = 0.0f; p->age = 0.0f;
    p->r = ITEMS[s_item].radius;
    p->bounce = ITEMS[s_item].bounce;
    p->spin = ITEMS[s_item].spin;
    p->sfx_cd = 0.0f;
    s_hand_cd = HAND_DELAY;
    s_drag_active = 0;
    sfx_play(SFX_THROW);
}

static void launch_swipe(int dx, int dy_up)
{
    float p = ((float)dy_up - SWIPE_BASE) / SWIPE_FULL;
    p = clamp_f(p, 0.0f, 1.0f);
    float sp = THROW_BASE_S + THROW_ADD_S * p;
    float vx = clamp_f((float)dx * DRAG_VX, -240.0f, 240.0f);
    launch_proj(vx, sp * THROW_VY, sp * THROW_VZ);
}

static void miss_combo(void)
{
    s_combo = 0;
    s_combo_t = 0.0f;
}

static void on_hit(Proj *p, int head)
{
    if (!p->live) return;
    p->live = 0;
    s_run_hits++;
    if (head) s_run_headshots++;
    s_combo++;
    if (s_combo > 99) s_combo = 99;
    s_combo_t = COMBO_TIME;
    int cm = s_combo > COMBO_MAX_MULT ? COMBO_MAX_MULT : s_combo;
    int pts = (head ? 25 : 10) * p->mult * cm;
    int old_total = s_prog_total;
    s_run_score += pts;
    s_prog_total += pts;
    if (s_prog_total > POINT_CAP) s_prog_total = POINT_CAP;
    if (s_run_score > s_prog_best) s_prog_best = s_run_score;
    if (s_prog_best > POINT_CAP) s_prog_best = POINT_CAP;
    s_temper += head ? TEMPER_HEAD : TEMPER_BODY;
    int ko = 0;
    if (s_temper >= TEMPER_MAX) {
        s_temper = 0;
        ko = 1;
        s_run_kos++;
        s_run_score += KO_BONUS;
        s_prog_total += KO_BONUS;
        if (s_prog_total > POINT_CAP) s_prog_total = POINT_CAP;
        if (s_run_score > s_prog_best) s_prog_best = s_run_score;
        if (s_prog_best > POINT_CAP) s_prog_best = POINT_CAP;
    }
    int dir = p->vx >= 0.0f ? 1 : -1;
    if (ko) {
        s_ko_t = KO_TIME;
        s_hurt_t = 0.0f;
        s_hurt_dir = -dir;
        s_bubble_left = 0.0f;
        s_bubble[0] = 0;
    } else {
        s_hurt_expr = EXPR_HURT;
        s_hurt_max = head ? HURT_HEAD : HURT_BODY;
        s_hurt_t = s_hurt_max;
        s_hurt_dir = dir;
        const char *q = 0;
        if (ITEMS[p->kind].quip) q = ITEMS[p->kind].quip;
        else if (head) {
            static const char *hq[4] = { "OW MY HEAD!", "NOT COOL!", "TELLING HR!", "HEY!!" };
            q = hq[(s_run_headshots - 1) & 3];
        } else {
            static const char *bq[4] = { "OW!", "HEY WATCH IT!", "WHAT IS WRONG?", "JERK!" };
            q = bq[(s_run_hits - 1) & 3];
        }
        bubble_set(q, BUBBLE_TIME);
    }
    int before = unlocked_count_for(old_total);
    int after = unlocked_count_for(s_prog_total);
    int unlocked_now = after > before;
    if (unlocked_now) {
        int newest = after - 1;
        if (newest >= ITEM_COUNT) newest = ITEM_COUNT - 1;
        toast_set(ITEMS[newest].name);
        s_toast_left = TOAST_TIME;
    }
    save_progress();

    float sc = proj_s(p->z);
    int sx = iround(CX + p->x * sc);
    int sy = iround(HORIZON - (p->y - CAM_Y) * sc);
    if (sx < 30) sx = 30;
    if (sx > 210) sx = 210;
    if (sy < 120) sy = 120;
    if (sy > 300) sy = 300;
    char ptext[24];
    ptext[0] = 0;
    if (head) append_str(ptext, 24, "HEAD +");
    else append_str(ptext, 24, "+");
    append_num(ptext, 24, pts);
    popup_spawn(head ? 120.0f : (float)sx, head ? 124.0f : (float)sy - 6.0f, ptext, 0xffe27a);

    if (head) {
        burst(120, 104, 5, 1, 0xffe14a, 120.0f, 0.5f);
        burst(120, 104, 5, 0, 0xffffff, 110.0f, 0.35f);
    } else {
        burst(sx, sy, 3, 1, 0xffe14a, 90.0f, 0.45f);
        burst(sx, sy, 5, 0, 0xffffff, 100.0f, 0.3f);
    }
    if (p->kind == ITEM_MUG) burst(sx, sy, 8, 2, 0x6b4630, 90.0f, 0.5f);
    else if (p->kind == ITEM_CAN) burst(sx, sy, 6, 2, 0xd8392e, 95.0f, 0.5f);
    if (ko) burst(120, 120, 8, 1, 0xffe14a, 150.0f, 0.6f);

    if (head) sfx_play(SFX_HEAD);
    else if (p->kind == ITEM_MUG || p->kind == ITEM_CAN) sfx_play(SFX_SPLASH);
    else sfx_play(SFX_BONK);
    if (ko) sfx_play(SFX_KO);
    if (unlocked_now) sfx_play(SFX_UNLOCK);
}

/* bounce sound; resting items make tiny collisions every step, so stay quiet below a speed threshold */
static void coll_sfx(Proj *p)
{
    if (p->sfx_cd > 0.0f) return;
    if (fabs_f(p->vx) + fabs_f(p->vy) + fabs_f(p->vz) < 55.0f) return;
    sfx_play(SFX_BONK);
    p->sfx_cd = 0.14f;
}

/* AABB bounce using the previous position to pick the face that was crossed */
static int collide_box(Proj *p, float x0, float y0, float z0, float x1, float y1, float z1)
{
    float r = p->r;
    if (p->x < x0 - r || p->x > x1 + r || p->y < y0 - r || p->y > y1 + r ||
        p->z < z0 - r || p->z > z1 + r) return 0;
    if (p->pz <= z0 - r && p->vz > 0.0f && p->py >= y0 - r && p->py <= y1 + r) {
        p->z = z0 - r;
        p->vz = -p->vz * p->bounce;
        return 1;
    }
    if (p->pz >= z1 + r && p->vz < 0.0f && p->py >= y0 - r && p->py <= y1 + r) {
        p->z = z1 + r;
        p->vz = -p->vz * p->bounce;
        return 1;
    }
    if (p->py >= y1 + r && p->vy < 0.0f && p->px >= x0 - r && p->px <= x1 + r) {
        p->y = y1 + r;
        if (-p->vy < 45.0f) {
            p->vy = 0.0f;
            p->vx *= 0.80f;
            p->vz *= 0.80f;
            p->spin *= 0.6f;
        } else {
            p->vy = -p->vy * p->bounce;
            p->vx *= 0.86f;
            p->vz *= 0.86f;
            p->spin *= 0.6f;
        }
        return 1;
    }
    if (p->py <= y0 - r && p->vy > 0.0f && p->px >= x0 - r && p->px <= x1 + r) {
        p->y = y0 - r;
        p->vy = -p->vy * p->bounce;
        return 1;
    }
    if (p->px <= x0 - r && p->vx > 0.0f && p->py >= y0 - r && p->py <= y1 + r) {
        p->x = x0 - r;
        p->vx = -p->vx * p->bounce;
        return 1;
    }
    if (p->px >= x1 + r && p->vx < 0.0f && p->py >= y0 - r && p->py <= y1 + r) {
        p->x = x1 + r;
        p->vx = -p->vx * p->bounce;
        return 1;
    }
    /* fallback: push out along the shallowest axis */
    float dl = p->x - (x0 - r), dr = (x1 + r) - p->x;
    float db = p->y - (y0 - r), dtp = (y1 + r) - p->y;
    float df = p->z - (z0 - r), dk = (z1 + r) - p->z;
    float m = dl;
    int ax = 0;
    if (dr < m) { m = dr; ax = 1; }
    if (db < m) { m = db; ax = 2; }
    if (dtp < m) { m = dtp; ax = 3; }
    if (df < m) { m = df; ax = 4; }
    if (dk < m) { ax = 5; }
    switch (ax) {
    case 0: p->x = x0 - r; p->vx = -fabs_f(p->vx) * p->bounce; break;
    case 1: p->x = x1 + r; p->vx = fabs_f(p->vx) * p->bounce; break;
    case 2: p->y = y0 - r; p->vy = fabs_f(p->vy) * p->bounce; break;
    case 3: p->y = y1 + r; p->vy = -fabs_f(p->vy) * p->bounce; break;
    case 4: p->z = z0 - r; p->vz = -fabs_f(p->vz) * p->bounce; break;
    default: p->z = z1 + r; p->vz = fabs_f(p->vz) * p->bounce; break;
    }
    return 1;
}

static void step_proj(Proj *p, float h)
{
    p->px = p->x; p->py = p->y; p->pz = p->z;
    p->vy -= GRAV * h;
    p->x += p->vx * h;
    p->y += p->vy * h;
    p->z += p->vz * h;
    p->rot += p->spin * h;
    float r = p->r;

    if (p->live && s_ko_t <= 0.0f) {
        float dx = p->x, dy = p->y - HEAD_Y, dz = p->z - JERK_Z;
        float hr = HEAD_R + r;
        if (dx * dx + dy * dy + dz * dz <= hr * hr) {
            on_hit(p, 1);
            p->vz = -fabs_f(p->vz) * 0.3f;
            p->vy = 80.0f;
            p->vx += (p->x < 0.0f ? -70.0f : 70.0f);
            return;
        }
        if (p->x >= TORSO_X0 - r && p->x <= TORSO_X1 + r &&
            p->y >= TORSO_Y0 - r && p->y <= TORSO_Y1 + r &&
            p->z >= TORSO_Z0 - r && p->z <= TORSO_Z1 + r) {
            on_hit(p, 0);
            p->vz = -fabs_f(p->vz) * 0.3f;
            p->vy = 70.0f;
            p->vx += (p->x < 0.0f ? -80.0f : 80.0f);
            return;
        }
    }
    /* monitor */
    if (collide_box(p, MON_X0, MON_Y0, MON_Z0, MON_X1, MON_Y1, MON_Z1)) {
        if (p->live) { p->live = 0; miss_combo(); }
        p->vx *= 0.82f;
        p->vz *= 0.82f;
        p->spin *= 0.5f;
        coll_sfx(p);
        return;
    }
    /* desk */
    if (collide_box(p, DESK_X0, 0.0f, DESK_Z0, DESK_X1, DESK_Y1, DESK_Z1)) {
        if (p->live) { p->live = 0; miss_combo(); }
        coll_sfx(p);
        return;
    }
    /* cubicle side walls */
    if (p->z > SIDE_Z0 && p->z < BACK_Z && p->y < SIDE_TOP) {
        if (p->x < -SIDE_X + r) {
            p->x = -SIDE_X + r;
            p->vx = fabs_f(p->vx) * p->bounce;
            p->vz *= 0.92f;
            p->spin *= 0.7f;
            coll_sfx(p);
            return;
        }
        if (p->x > SIDE_X - r) {
            p->x = SIDE_X - r;
            p->vx = -fabs_f(p->vx) * p->bounce;
            p->vz *= 0.92f;
            p->spin *= 0.7f;
            coll_sfx(p);
            return;
        }
    }
    /* back wall */
    if (p->z > BACK_Z - r) {
        p->z = BACK_Z - r;
        p->vz = -fabs_f(p->vz) * p->bounce;
        p->vx *= 0.85f;
        coll_sfx(p);
        if (p->live) { p->live = 0; miss_combo(); }
        return;
    }
    /* floor */
    if (p->y < r) {
        p->y = r;
        if (p->vy < 0.0f) {
            if (-p->vy > 90.0f) {
                p->vy = -p->vy * p->bounce;
            } else {
                p->vy = 0.0f;
            }
            p->vx *= 0.80f;
            p->vz *= 0.80f;
            p->spin *= 0.5f;
            coll_sfx(p);
            if (p->live) { p->live = 0; miss_combo(); }
        }
    }
}

static void update_projs(float dt)
{
    for (int i = 0; i < MAX_PROJS; i++) {
        Proj *p = &s_projs[i];
        if (!p->active) continue;
        p->age += dt;
        p->sfx_cd -= dt;
        float rem = dt;
        while (rem > 0.0001f && p->active) {
            float h = rem > 0.005f ? 0.005f : rem;
            rem -= h;
            step_proj(p, h);
        }
        if (!p->active) continue;
        if (p->age > (p->live ? PROJ_LIVE_TIME : PROJ_DEAD_TIME) ||
            p->y < -30.0f || p->y > 280.0f || p->z > 372.0f || p->z < 4.0f ||
            p->x < -115.0f || p->x > 115.0f) {
            if (p->live) miss_combo();
            p->active = 0;
        }
    }
}

static void update_play(float dt)
{
    s_play_ms += (uint32_t)(dt * 1000.0f + 0.5f);
    if (s_hand_cd > 0.0f) {
        s_hand_cd -= dt;
        if (s_hand_cd < 0.0f) s_hand_cd = 0.0f;
    }
    if (s_combo_t > 0.0f) {
        s_combo_t -= dt;
        if (s_combo_t <= 0.0f) { s_combo_t = 0.0f; s_combo = 0; }
    }
    if (s_bubble_left > 0.0f) {
        s_bubble_left -= dt;
        if (s_bubble_left < 0.0f) s_bubble_left = 0.0f;
    }
    if (s_toast_left > 0.0f) {
        s_toast_left -= dt;
        if (s_toast_left < 0.0f) s_toast_left = 0.0f;
    }
    if (s_ko_t > 0.0f) {
        s_ko_t -= dt;
        if (s_ko_t <= 0.0f) {
            s_ko_t = 0.0f;
            s_hurt_expr = EXPR_ANGRY;
            s_hurt_max = ANGRY_TIME;
            s_hurt_t = ANGRY_TIME;
            s_hurt_dir = 0;
            s_idle_mode = IDLE_TYPE;
            s_idle_t = 2.2f;
            sfx_play(SFX_GRR);
        }
    } else if (s_hurt_t > 0.0f) {
        s_hurt_t -= dt;
        if (s_hurt_t <= 0.0f) {
            s_hurt_t = 0.0f;
            s_idle_mode = IDLE_TYPE;
            s_idle_t = 2.0f + rnd01() * 1.4f;
        }
    } else {
        s_idle_t -= dt;
        if (s_idle_t <= 0.0f) {
            int pick = (int)(rng_next() % 3u);
            if (pick == s_idle_mode) pick = (pick + 1) % 3;
            s_idle_mode = pick;
            s_idle_t = (pick == IDLE_TYPE ? 2.6f : 2.2f) + rnd01() * 1.4f;
        }
    }
    update_projs(dt);
    update_fx(dt);
}
/* ---------- touch ---------- */
static int items_cell_at(int x, int y)
{
    for (int i = 0; i < ITEM_COUNT; i++) {
        int col = i % 3, row = i / 3;
        int cx = I_GRID_X + col * I_STEP_X, cy = I_GRID_Y + row * I_STEP_Y;
        if (in_box(x, y, cx, cy, I_CELL_W, I_CELL_H)) return i;
    }
    return -1;
}

static void cycle_item(int dir)
{
    int n = unlocked_count_for(s_prog_total);
    if (n <= 1) return;
    if (s_item < 0 || s_item >= n) s_item = 0;
    s_item = (s_item + dir + n) % n;
    s_prog_item = s_item;
    save_progress();
}

static void handle_touch(const hb_spoint_t *t)
{
    int down = t ? t->down : 0;
    int x = t ? (int)t->x : 0;
    int y = t ? (int)t->y : 0;
    if (x < 0) x = 0;
    if (x > FB_W - 1) x = FB_W - 1;
    if (y < 0) y = 0;
    if (y > FB_H - 1) y = FB_H - 1;

    if (down && !s_prev_down) {
        s_press_x = x;
        s_press_y = y;
        s_press_state = s_state;
        s_pause_pressed = 0;
        s_drag_active = 0;
        if (s_state == ST_PLAY) {
            if (pause_hit(x, y)) {
                s_pause_pressed = 1;
            } else if (y < TRAY_Y && hand_ready()) {
                s_drag_active = 1;
                s_sx = s_cx = x;
                s_sy = s_cy = y;
            }
        }
    } else if (down && s_prev_down) {
        if (s_drag_active) {
            s_cx = x;
            s_cy = y;
        }
    } else if (!down && s_prev_down) {
        if (s_press_state == ST_PLAY && s_state == ST_PLAY) {
            if (s_drag_active) {
                s_cx = x;
                s_cy = y;
                int dy_up = s_sy - y;
                int dx = x - s_sx;
                s_drag_active = 0;
                if (dy_up >= SWIPE_MIN && hand_ready()) launch_swipe(dx, dy_up);
            } else if (s_pause_pressed) {
                s_pause_pressed = 0;
                if (pause_hit(x, y)) {
                    s_state = ST_PAUSE;
                    s_pause_at = s_anim_ms;
                    sfx_play(SFX_CLICK);
                }
            } else if (s_press_y >= TRAY_Y && y >= TRAY_Y) {
                int in_left = s_press_x >= 4 && s_press_x <= 38 && s_press_y >= 378 && s_press_y <= 424 &&
                              x >= 0 && x < 110 && y >= 360;
                int in_right = s_press_x >= 202 && s_press_x <= 236 && s_press_y >= 378 && s_press_y <= 424 &&
                               x >= 110 && x < FB_W && y >= 360;
                if (in_left) {
                    cycle_item(-1);
                    sfx_play(SFX_CLICK);
                } else if (in_right) {
                    cycle_item(1);
                    sfx_play(SFX_CLICK);
                }
            }
        } else if (s_press_state == s_state) {
            if (s_state == ST_TITLE) {
                if (in_box(s_press_x, s_press_y, T_PLAY_X, T_PLAY_Y, T_PLAY_W, T_PLAY_H) &&
                    in_box(x, y, T_PLAY_X, T_PLAY_Y, T_PLAY_W, T_PLAY_H)) {
                    start_run();
                    sfx_play(SFX_CLICK);
                } else if (in_box(s_press_x, s_press_y, T_ITEMS_X, T_ITEMS_Y, T_ITEMS_W, T_ITEMS_H) &&
                           in_box(x, y, T_ITEMS_X, T_ITEMS_Y, T_ITEMS_W, T_ITEMS_H)) {
                    s_state = ST_ITEMS;
                    sfx_play(SFX_CLICK);
                }
            } else if (s_state == ST_ITEMS) {
                int cell = items_cell_at(s_press_x, s_press_y);
                if (cell >= 0 && cell == items_cell_at(x, y)) {
                    int n = unlocked_count_for(s_prog_total);
                    if (cell < n) {
                        s_item = cell;
                        s_prog_item = cell;
                        save_progress();
                        sfx_play(SFX_CLICK);
                    }
                } else if (in_box(s_press_x, s_press_y, I_BACK_X, I_BACK_Y, I_BACK_W, I_BACK_H) &&
                           in_box(x, y, I_BACK_X, I_BACK_Y, I_BACK_W, I_BACK_H)) {
                    s_state = ST_TITLE;
                    sfx_play(SFX_CLICK);
                }
            } else if (s_state == ST_PAUSE) {
                if (s_anim_ms - s_pause_at >= PAUSE_LOCK_MS) {
                    if (in_box(s_press_x, s_press_y, P_RES_X, P_RES_Y, P_RES_W, P_RES_H) &&
                        in_box(x, y, P_RES_X, P_RES_Y, P_RES_W, P_RES_H)) {
                        s_state = ST_PLAY;
                        sfx_play(SFX_CLICK);
                    } else if (in_box(s_press_x, s_press_y, P_MENU_X, P_MENU_Y, P_MENU_W, P_MENU_H) &&
                               in_box(x, y, P_MENU_X, P_MENU_Y, P_MENU_W, P_MENU_H)) {
                        clear_transients();
                        s_state = ST_TITLE;
                        sfx_play(SFX_CLICK);
                    }
                }
            }
        }
        s_pause_pressed = 0;
        s_drag_active = 0;
    }
    s_prev_down = down;
}

static void draw_frame(void)
{
    if (s_state == ST_TITLE) draw_title();
    else if (s_state == ST_ITEMS) draw_items();
    else if (s_state == ST_PLAY) draw_play_frame(1);
    else draw_pause();
}

/* ---------- runtime entry points ---------- */
void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    s_fb = hb_raw_fb();
    s_rng = 0x0ff1ce11u;
    s_anim_ms = 0;
    s_last_ms = hb_time_uptime_ms();
    s_prev_down = 0;
    s_press_x = s_press_y = 0;
    s_press_state = ST_TITLE;
    s_pause_at = 0;
    s_sx = s_sy = s_cx = s_cy = 0;
    s_run_score = 0; s_run_hits = 0; s_run_headshots = 0; s_run_kos = 0;
    s_sfx_ok = 0;
    s_sfx_wait = 0.0f;
    s_sfx_pending = -1;
    s_bg_valid = 0;
    clear_transients();
    s_state = ST_TITLE;
    load_progress();
    sfx_init();
    music_init();
}

void hb_raw_frame(const hb_spoint_t *touch)
{
    handle_touch(touch);
    uint32_t now = hb_time_uptime_ms();
    uint32_t dt_ms = now - s_last_ms;
    s_last_ms = now;
    if (dt_ms > 50u) dt_ms = 50u;
    s_anim_ms += dt_ms;
    float dt = (float)dt_ms * 0.001f;
    sfx_advance(dt);
    if (s_state == ST_PLAY) update_play(dt);
    draw_frame();
    music_tick();
}

/* ---------- host test hooks ---------- */
#ifdef OJ_TEST
int oj_test_state(void) { return s_state; }
int oj_test_score(void) { return s_run_score; }
int oj_test_best(void) { return s_prog_best; }
int oj_test_total(void) { return s_prog_total; }
int oj_test_item(void) { return s_item; }
int oj_test_saved_item(void) { return s_prog_item; }
int oj_test_unlocked(void) { return unlocked_count_for(s_prog_total); }
int oj_test_temper(void) { return s_temper; }
int oj_test_combo(void) { return s_combo; }
int oj_test_hits(void) { return s_run_hits; }
int oj_test_headshots(void) { return s_run_headshots; }
int oj_test_kos(void) { return s_run_kos; }
int oj_test_hand_ready(void) { return hand_ready(); }
int oj_test_bubble_active(void) { return s_bubble_left > 0.0f; }
int oj_test_toast_active(void) { return s_toast_left > 0.0f; }
int oj_test_ko_active(void) { return s_ko_t > 0.0f; }
int oj_test_hurt_active(void) { return s_hurt_t > 0.0f; }
int oj_test_hurt_expr(void) { return s_hurt_expr; }
int oj_test_idle_mode(void) { return s_idle_mode; }
int oj_test_bg_colors(void) { return s_bg_np; }
int oj_test_drag_active(void) { return s_drag_active; }
const char *oj_test_toast(void) { return s_toast; }
const char *oj_test_bubble(void) { return s_bubble; }

int oj_test_proj_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_PROJS; i++) {
        if (s_projs[i].active) n++;
    }
    return n;
}

int oj_test_proj_info(int idx, float *x, float *y, float *z, int *live)
{
    int k = 0;
    for (int i = 0; i < MAX_PROJS; i++) {
        if (!s_projs[i].active) continue;
        if (k == idx) {
            if (x) *x = s_projs[i].x;
            if (y) *y = s_projs[i].y;
            if (z) *z = s_projs[i].z;
            if (live) *live = s_projs[i].live;
            return 1;
        }
        k++;
    }
    return 0;
}

void oj_test_throw(float vx, float vy, float vz) { launch_proj(vx, vy, vz); }
void oj_test_set_hand_cd(float v) { s_hand_cd = v; }
void oj_test_set_idle(int mode, float t) { if (mode >= 0 && mode <= 2) { s_idle_mode = mode; s_idle_t = t; } }
#endif
