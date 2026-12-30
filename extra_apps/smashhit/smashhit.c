/*
 * smashhit — a fan clone of Smash Hit for iPod nano 7 (NanoApps).
 *
 * RAW_SURFACE game. Hold the screen to stream steel balls at the centre
 * reticle, aim with tilt or by dragging, shatter every glass pane in a wall
 * before it reaches you, and hit golden crystals for +3 balls. The run has
 * 11 levels of 3 rooms (3 walls each), with a checkpoint after every room.
 * Progress is saved at /Data/SmashHit/progress. Six short embedded WAV
 * effects are copied there on first launch.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "sfx_data.h"
#include <stddef.h>

#define FB_W            240
#define FB_H            432
#define DATA_DIR        "/Data/SmashHit"
#define PROGRESS_PATH   DATA_DIR "/progress"

/* Perspective. z units are corridor depth; near plane is z = 0. */
#define VPX             120.0f
#define VPY             190.0f
#define HORIZON         190
#define NEAR_Z          2.2f
#define START_Z         7.5f
#define FAR_Z           12.0f
#define WALL_GAP        6.8f
#define ROOM_PASS_Z     22.3f   /* travel at which the third wall passes */
#define WALL_SPAWN_GAP  3.5f    /* travel between wall spawns after wall 0 */

/* Glass wall plane, in near-plane pixels. */
#define WALL_X0         15.0f
#define WALL_W          210.0f
#define WALL_Y0         100.0f
#define WALL_H          324.0f
#define PANE_GAP        5.0f
#define CRYS_ROW_TOP    0.13f
#define CRYS_ROW_MID    0.38f
#define CRYS_ROW_LOW    0.64f
#define CRYS_NEAR_R     14.0f

/* Game rules. */
#define LEVEL_COUNT     11
#define ROOM_COUNT      3
#define WALLS_PER_ROOM  3
#define START_BALLS     10
#define MAX_BALLS       99
#define BALLS_PER_CRYSTAL 3
#define FIRE_INTERVAL   0.155f
#define AIM_MIN_X       24.0f
#define AIM_MAX_X       216.0f
#define AIM_MIN_Y       64.0f
#define AIM_MAX_Y       386.0f
#define AIM_CENTER_X    120.0f
#define AIM_CENTER_Y    215.0f
#define AIM_RANGE_MG    380.0f
#define AIM_DEAD_MG     25
#define CRASH_TIME      0.55f
#define OVER_LOCK_MS    350u
#define PAUSE_LOCK_MS   90u

#define MAX_WALLS       5
#define MAX_PARTS       140
#define MAX_SHOTS       16
#define MAX_POPS        8
#define HUD_H           38

enum { ST_TITLE, ST_PLAY, ST_PAUSE, ST_CRASH, ST_OVER, ST_LEVEL_DONE, ST_ALL_DONE };
enum { ROW_TOP, ROW_MID, ROW_LOW };
enum { PART_SHARD, PART_SPARK };
enum { BAN_LEVEL, BAN_CHECKPOINT, BAN_ROOM };
enum { SFX_THROW, SFX_GLASS, SFX_CRYSTAL, SFX_SMASH, SFX_CRASH, SFX_CHECKPOINT, SFX_COUNT };

/* Title menu buttons. */
#define TITLE_PLAY_X    34
#define TITLE_PLAY_Y    266
#define TITLE_PLAY_W    172
#define TITLE_PLAY_H    44
#define TITLE_NEW_X     65
#define TITLE_NEW_Y     336
#define TITLE_NEW_W     110
#define TITLE_NEW_H     28

/* Pause card. */
#define PC_X            26
#define PC_Y            96
#define PC_W            188
#define PC_H            244
#define BTN_RESUME_X    46
#define BTN_RESUME_Y    196
#define BTN_RESUME_W    148
#define BTN_RESUME_H    40
#define BTN_RESTART_X   46
#define BTN_RESTART_Y   244
#define BTN_RESTART_W   148
#define BTN_RESTART_H   36
#define BTN_MENU_X      46
#define BTN_MENU_Y      288
#define BTN_MENU_W      148
#define BTN_MENU_H      32

/* Game over card. */
#define GO_X            24
#define GO_Y            98
#define GO_W            192
#define GO_H            232
#define BTN_RETRY_X     44
#define BTN_RETRY_Y     190
#define BTN_RETRY_W     152
#define BTN_RETRY_H     44
#define BTN_GMENU_X     70
#define BTN_GMENU_Y     246
#define BTN_GMENU_W     100
#define BTN_GMENU_H     34

/* Level complete card. */
#define LD_X            24
#define LD_Y            96
#define LD_W            192
#define LD_H            248
#define BTN_CONT_X      38
#define BTN_CONT_Y      250
#define BTN_CONT_W      164
#define BTN_CONT_H      44

/* ------------------------------------------------------------- font 5x7 --- */
static const uint8_t FONT5X7[41][7] = {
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
    { 0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00 }, /* : */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04 }, /* . */
};

/* ------------------------------------------------------- wall patterns ---- */
typedef struct {
    uint8_t ncols;
    uint8_t ncrys;
    uint8_t ccol[4];
    uint8_t crow[4];
} WallPattern;

static const WallPattern PATTERNS[16] = {
    { 3, 1, { 1, 0, 0, 0 },       { ROW_LOW, 0, 0, 0 } },       /* 0: centre crystal in line with reticle */
    { 3, 2, { 0, 2, 0, 0 },       { ROW_MID, ROW_MID, 0, 0 } }, /* 1 */
    { 3, 3, { 0, 1, 2, 0 },       { ROW_MID, ROW_MID, ROW_MID, 0 } }, /* 2 */
    { 2, 2, { 0, 1, 0, 0 },       { ROW_MID, ROW_MID, 0, 0 } }, /* 3 */
    { 3, 3, { 0, 1, 2, 0 },       { ROW_TOP, ROW_MID, ROW_LOW, 0 } }, /* 4 */
    { 4, 2, { 0, 2, 0, 0 },       { ROW_MID, ROW_MID, 0, 0 } }, /* 5 */
    { 3, 1, { 1, 0, 0, 0 },       { ROW_TOP, 0, 0, 0 } },       /* 6 */
    { 2, 2, { 0, 1, 0, 0 },       { ROW_LOW, ROW_TOP, 0, 0 } }, /* 7 */
    { 3, 3, { 0, 1, 2, 0 },       { ROW_LOW, ROW_MID, ROW_TOP, 0 } }, /* 8 */
    { 4, 4, { 0, 1, 2, 3 },       { ROW_MID, ROW_TOP, ROW_LOW, ROW_MID } }, /* 9 */
    { 3, 3, { 0, 2, 1, 0 },       { ROW_MID, ROW_MID, ROW_TOP, 0 } }, /* 10 */
    { 2, 2, { 0, 1, 0, 0 },       { ROW_TOP, ROW_LOW, 0, 0 } }, /* 11 */
    { 3, 3, { 0, 1, 2, 0 },       { ROW_LOW, ROW_TOP, ROW_MID, 0 } }, /* 12 */
    { 4, 2, { 1, 2, 0, 0 },       { ROW_MID, ROW_MID, 0, 0 } }, /* 13 */
    { 3, 1, { 1, 0, 0, 0 },       { ROW_MID, 0, 0, 0 } },       /* 14 */
    { 3, 3, { 1, 0, 2, 0 },       { ROW_TOP, ROW_LOW, ROW_LOW, 0 } }, /* 15 */
};

/* 11 levels x 3 rooms x 3 walls. Level 1 room 1 starts with pattern 0. */
static const uint8_t LEVEL_SEQ[LEVEL_COUNT][ROOM_COUNT * WALLS_PER_ROOM] = {
    {  0,  1,  2,   3,  4,  2,   5,  8, 10 },
    {  2,  1,  3,   4,  8, 10,   5, 12, 15 },
    {  1,  3,  4,  10, 12, 15,   5,  9, 13 },
    {  3,  4, 10,  12, 15,  8,   5,  9, 13 },
    {  2,  4,  8,  10, 12, 13,   9, 15,  5 },
    {  4, 10, 12,  15,  9, 13,   5, 14,  8 },
    {  8, 12, 15,   5,  9, 13,  10, 14,  6 },
    { 10,  5,  9,  13, 15,  8,  12, 14,  6 },
    { 12, 13,  9,  15,  5, 14,   8, 10,  6 },
    {  4, 12, 13,   9, 15,  6,  14,  5, 10 },
    {  9, 13, 15,   5, 14,  6,  12, 10,  8 },
};

/* Level colour themes: sky top, sky bottom, accent, accent dark. */
typedef struct { uint32_t sky_top, sky_bottom, accent, accent_dark; } Theme;
static const Theme THEMES[LEVEL_COUNT] = {
    { 0x0f9dbbu, 0x6fe3f2u, 0x14bfdau, 0x07526du }, /* 1 cyan */
    { 0x0a94b4u, 0x5bd8eeu, 0x11b2d2u, 0x064b66u }, /* 2 aqua */
    { 0x2e93c4u, 0x9bd9f2u, 0x4aa7d8u, 0x124b74u }, /* 3 ice */
    { 0x16a696u, 0x7be6d2u, 0x23bfa9u, 0x08564cu }, /* 4 mint */
    { 0x2a7fc6u, 0x86c9f4u, 0x3c96e0u, 0x0e3f73u }, /* 5 blue */
    { 0x0a9fb0u, 0x70e6deu, 0x18c4bfu, 0x06535au }, /* 6 lagoon */
    { 0x4b93c9u, 0xf7d3b2u, 0xf4ad7cu, 0x15496au }, /* 7 dawn */
    { 0x6f8fd2u, 0xd3c5f3u, 0x9f8ae0u, 0x2d336bu }, /* 8 lavender */
    { 0xd58d6du, 0xffdcc0u, 0xffb287u, 0x6c3f44u }, /* 9 peach */
    { 0xc9943fu, 0xffe6a3u, 0xf7c35au, 0x65481cu }, /* 10 amber */
    { 0x7c5ab0u, 0xf6a7beu, 0xe58faeu, 0x3a2860u }, /* 11 dusk */
};

/* --------------------------------------------------------------- state ---- */
typedef struct {
    int active;
    int pattern_id;
    int ncols;
    int room;
    int idx_in_room;
    float z;
    uint8_t pane_alive;     /* bit mask, one bit per column */
    uint8_t cry_alive;      /* bit mask, one bit per crystal */
} Wall;

typedef struct {
    float x, y, vx, vy;
    float life, max_life;
    float size;
    uint32_t col, col2;
    int kind;
} Particle;

typedef struct {
    float x0, y0, x1, y1;
    float t, dur;
} Shot;

typedef struct {
    float x, y;
    char text[8];
    float life;
} Popup;

typedef struct {
    uint32_t sky_top, sky_bottom, accent, accent_dark;
    uint32_t ray_dark, ray_a, ray_b;
    uint32_t floor_a, floor_b, seam, floor_edge, floor_outside, lane;
    uint32_t post, post_hi, post_edge;
    uint32_t shadow;
} Pal;

static uint32_t *s_fb;
static uint32_t s_rng = 0x1234567u;
static Pal s_pal;

/* The corridor background only changes with the level theme, so it is drawn
 * once per level into a palette-indexed copy and blitted every frame. */
#define BG_PIXELS       (FB_W * FB_H)
static uint8_t s_bg_idx[BG_PIXELS];
static uint32_t s_bg_pal[256];
static uint32_t s_bg_key[256];
static int s_bg_valid, s_bg_theme;

static int s_state = ST_TITLE;
static uint32_t s_last_ms, s_anim_ms;
static float s_crash_t, s_shake, s_shake_x, s_shake_y;
static uint32_t s_over_at, s_done_at, s_pause_at;

static int s_level, s_room, s_balls;
static float s_travel, s_speed;
static int s_room_spawned;
static float s_next_wall_spawn;
static int s_glass_level, s_crystals_level, s_shots_fired;
static int s_prog_level, s_prog_room, s_prog_balls;
static int s_cp_level, s_cp_room, s_cp_balls, s_cp_glass, s_cp_crystals;

static Wall s_walls[MAX_WALLS];
static Particle s_parts[MAX_PARTS];
static Shot s_shots[MAX_SHOTS];
static Popup s_pops[MAX_POPS];
static int s_shot_count;

static float s_aim_x, s_aim_y, s_drag_dx, s_drag_dy;
static int32_t s_base0, s_base1;
static float s_fire_cd;
static int s_trigger, s_pause_pressed, s_drag_active;
static int s_drag_last_x, s_drag_last_y;

static float s_ball_flash_t, s_reticle_pulse;
static float s_banner_left;
static char s_banner_title[24], s_banner_sub[32];
static float s_flash_t, s_flash_dur;

static int s_prev_down, s_press_x, s_press_y, s_press_state;

/* ---------------------------------------------------------- small utils --- */
static int clamp_i(int v, int lo, int hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }
static float clamp_f(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }
static int iround(float v) { return v >= 0.0f ? (int)(v + 0.5f) : (int)(v - 0.5f); }
static float fabs_f(float v) { return v < 0.0f ? -v : v; }
static float lerp_f(float a, float b, float t) { return a + (b - a) * t; }

static uint32_t rng_next(void)
{
    uint32_t x = s_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s_rng = x;
    return x;
}
static float rnd01(void) { return (float)(rng_next() & 0xffffu) / 65535.0f; }
static float rnd_range(float lo, float hi) { return lo + (hi - lo) * rnd01(); }

static uint32_t mix_col(uint32_t a, uint32_t b, int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    uint32_t ar = (a >> 16) & 255u, ag = (a >> 8) & 255u, ab = a & 255u;
    uint32_t br = (b >> 16) & 255u, bg = (b >> 8) & 255u, bb = b & 255u;
    uint32_t r = (ar * (uint32_t)(100 - pct) + br * (uint32_t)pct) / 100u;
    uint32_t g = (ag * (uint32_t)(100 - pct) + bg * (uint32_t)pct) / 100u;
    uint32_t bl = (ab * (uint32_t)(100 - pct) + bb * (uint32_t)pct) / 100u;
    return (r << 16) | (g << 8) | bl;
}

static int str_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
#define TXT_MAX 48
static void append_str(char *dst, int *n, int cap, const char *s)
{
    while (*s && *n < cap - 1) dst[(*n)++] = *s++;
    dst[*n] = 0;
}
static void itoa_u(unsigned v, char *out)
{
    char tmp[12];
    int n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v > 0) { tmp[n++] = (char)('0' + v % 10u); v /= 10u; }
    int k = 0;
    while (n > 0) out[k++] = tmp[--n];
    out[k] = 0;
}
static void fmt_join_num(char *out, const char *a, unsigned v, const char *b)
{
    int n = 0; out[0] = 0;
    append_str(out, &n, TXT_MAX, a);
    char num[12]; itoa_u(v, num);
    append_str(out, &n, TXT_MAX, num);
    append_str(out, &n, TXT_MAX, b);
}
static void fmt_level_room(char *out, int with_of3)
{
    char num[12];
    int n = 0; out[0] = 0;
    append_str(out, &n, TXT_MAX, "LEVEL ");
    itoa_u((unsigned)(s_level + 1), num);
    append_str(out, &n, TXT_MAX, num);
    append_str(out, &n, TXT_MAX, "  ROOM ");
    itoa_u((unsigned)(s_room + 1), num);
    append_str(out, &n, TXT_MAX, num);
    if (with_of3) append_str(out, &n, TXT_MAX, " OF 3");
}

/* Money-free trig table: 32 steps per turn. */
#define CIRC32 32
static const float CIRC[CIRC32 + 1] = {
    0.0000f, 0.1951f, 0.3827f, 0.5556f, 0.7071f, 0.8315f, 0.9239f, 0.9808f,
    1.0000f, 0.9808f, 0.9239f, 0.8315f, 0.7071f, 0.5556f, 0.3827f, 0.1951f,
    0.0000f,-0.1951f,-0.3827f,-0.5556f,-0.7071f,-0.8315f,-0.9239f,-0.9808f,
    -1.0000f,-0.9808f,-0.9239f,-0.8315f,-0.7071f,-0.5556f,-0.3827f,-0.1951f,
    0.0000f
};

/* ------------------------------------------------------------- pixels ----- */
static void put_px(int x, int y, uint32_t c)
{
    if ((unsigned)x < (unsigned)FB_W && (unsigned)y < (unsigned)FB_H)
        s_fb[y * FB_W + x] = c;
}

static void fill_rect(int x, int y, int w, int h, uint32_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0) return;
    for (int j = y; j < y + h; j++) {
        uint32_t *row = s_fb + j * FB_W;
        for (int i = x; i < x + w; i++) row[i] = c;
    }
}

static void blend_hline(int x, int y, int w, uint32_t c, int alpha)
{
    if (alpha <= 0) return;
    if (alpha > 255) alpha = 255;
    if (y < 0 || y >= FB_H) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > FB_W) w = FB_W - x;
    if (w <= 0) return;
    uint32_t cr = (c >> 16) & 255u, cg = (c >> 8) & 255u, cb = c & 255u;
    uint32_t ia = (uint32_t)(255 - alpha), a = (uint32_t)alpha;
    uint32_t *row = s_fb + y * FB_W + x;
    for (int i = 0; i < w; i++) {
        uint32_t p = row[i];
        uint32_t r = (((p >> 16) & 255u) * ia + cr * a) / 255u;
        uint32_t g = (((p >> 8) & 255u) * ia + cg * a) / 255u;
        uint32_t b = ((p & 255u) * ia + cb * a) / 255u;
        row[i] = (r << 16) | (g << 8) | b;
    }
}

static void blend_rect(int x, int y, int w, int h, uint32_t c, int alpha)
{
    if (alpha <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > FB_H) h = FB_H - y;
    for (int j = y; j < y + h; j++) blend_hline(x, j, w, c, alpha);
}

static int isqrt_i(int v)
{
    if (v <= 0) return 0;
    int x = v, y = (x + 1) / 2;
    while (y < x) { x = y; y = (x + v / x) / 2; }
    return x;
}

static void fill_ellipse(int cx, int cy, int rx, int ry, uint32_t c)
{
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        int inside = ry * ry - dy * dy;
        if (inside < 0) inside = 0;
        int hw = (rx * isqrt_i(inside) + ry / 2) / ry;
        fill_rect(cx - hw, cy + dy, hw * 2 + 1, 1, c);
    }
}

static void fill_round_rect(int x, int y, int w, int h, int r, uint32_t c)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++) {
        int inset = 0;
        if (j < r) {
            int dy = r - 1 - j;
            inset = r - isqrt_i(r * r - dy * dy);
        } else if (j >= h - r) {
            int dy = j - (h - r);
            inset = r - isqrt_i(r * r - dy * dy);
        }
        fill_rect(x + inset, y + j, w - inset * 2, 1, c);
    }
}

static void draw_line(int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int steps = (dx < 0 ? -dx : dx);
    if ((dy < 0 ? -dy : dy) > steps) steps = (dy < 0 ? -dy : dy);
    if (steps <= 0) { put_px(x0, y0, c); return; }
    for (int i = 0; i <= steps; i++) {
        int x = x0 + (int)((float)dx * (float)i / (float)steps + 0.5f);
        int y = y0 + (int)((float)dy * (float)i / (float)steps + 0.5f);
        put_px(x, y, c);
    }
}

static void paint_tri(int x0, int y0, int x1, int y1, int x2, int y2,
                      uint32_t c, int alpha)
{
    int minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    int maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    int miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    int maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= FB_W) maxx = FB_W - 1;
    if (maxy >= FB_H) maxy = FB_H - 1;
    int area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (area == 0) return;
    uint32_t cr = (c >> 16) & 255u, cg = (c >> 8) & 255u, cb = c & 255u;
    uint32_t ia = (uint32_t)(255 - alpha);
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            int w0 = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);
            int w1 = (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1);
            int w2 = (x0 - x2) * (y - y2) - (y0 - y2) * (x - x2);
            if (area > 0) {
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            } else {
                if (w0 > 0 || w1 > 0 || w2 > 0) continue;
            }
            if (alpha >= 255) {
                s_fb[y * FB_W + x] = c;
            } else if (alpha > 0) {
                uint32_t p = s_fb[y * FB_W + x];
                uint32_t r = (((p >> 16) & 255u) * ia + cr * (uint32_t)alpha) / 255u;
                uint32_t g = (((p >> 8) & 255u) * ia + cg * (uint32_t)alpha) / 255u;
                uint32_t b = ((p & 255u) * ia + cb * (uint32_t)alpha) / 255u;
                s_fb[y * FB_W + x] = (r << 16) | (g << 8) | b;
            }
        }
    }
}

static void fill_trap(float x0, float y0, float x1, float y1,
                      float x2, float y2, float x3, float y3, uint32_t c, int alpha)
{
    int ymin = (int)y0;
    if ((int)y1 < ymin) ymin = (int)y1;
    if ((int)y2 < ymin) ymin = (int)y2;
    if ((int)y3 < ymin) ymin = (int)y3;
    int ymax = (int)y0;
    if ((int)y1 > ymax) ymax = (int)y1;
    if ((int)y2 > ymax) ymax = (int)y2;
    if ((int)y3 > ymax) ymax = (int)y3;
    if (ymin < 0) ymin = 0;
    if (ymax >= FB_H) ymax = FB_H - 1;
    float ax[4] = { x0, x1, x2, x3 };
    float ay[4] = { y0, y1, y2, y3 };
    for (int y = ymin; y <= ymax; y++) {
        float yf = (float)y + 0.5f;
        float xs[4];
        int nx = 0;
        for (int i = 0; i < 4; i++) {
            int j = (i + 1) & 3;
            float ya = ay[i], yb = ay[j];
            if ((ya <= yf && yb > yf) || (yb <= yf && ya > yf)) {
                float t = (yf - ya) / (yb - ya);
                if (nx < 4) xs[nx++] = ax[i] + (ax[j] - ax[i]) * t;
            }
        }
        if (nx < 2) continue;
        for (int a = 0; a < nx; a++) {
            for (int b = a + 1; b < nx; b++) {
                if (xs[b] < xs[a]) { float t = xs[a]; xs[a] = xs[b]; xs[b] = t; }
            }
        }
        int xl = iround(xs[0]);
        int xr = iround(xs[nx - 1]);
        if (xl < 0) xl = 0;
        if (xr >= FB_W) xr = FB_W - 1;
        if (xr < xl) continue;
        for (int x = xl; x <= xr; x++) {
            if (alpha >= 255) {
                s_fb[y * FB_W + x] = c;
            } else if (alpha > 0) {
                uint32_t p = s_fb[y * FB_W + x];
                uint32_t r = (((p >> 16) & 255u) * (uint32_t)(255 - alpha) + ((c >> 16) & 255u) * (uint32_t)alpha) / 255u;
                uint32_t g = (((p >> 8) & 255u) * (uint32_t)(255 - alpha) + ((c >> 8) & 255u) * (uint32_t)alpha) / 255u;
                uint32_t bl = ((p & 255u) * (uint32_t)(255 - alpha) + (c & 255u) * (uint32_t)alpha) / 255u;
                s_fb[y * FB_W + x] = (r << 16) | (g << 8) | bl;
            }
        }
    }
}

static void draw_circle(int cx, int cy, int r, uint32_t c)
{
    if (r <= 0) { put_px(cx, cy, c); return; }
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        put_px(cx + x, cy + y, c); put_px(cx + y, cy + x, c);
        put_px(cx - y, cy + x, c); put_px(cx - x, cy + y, c);
        put_px(cx - x, cy - y, c); put_px(cx - y, cy - x, c);
        put_px(cx + y, cy - x, c); put_px(cx + x, cy - y, c);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

/* ------------------------------------------------------------- text ------- */
static int text_w(const char *s, int scale)
{
    int n = str_len(s);
    return n <= 0 ? 0 : (n * 6 - 1) * scale;
}

static const uint8_t *font_glyph(int ch)
{
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch >= 'A' && ch <= 'Z') return FONT5X7[ch - 'A'];
    if (ch >= '0' && ch <= '9') return FONT5X7[ch - '0' + 26];
    if (ch == '-') return FONT5X7[36];
    if (ch == '!') return FONT5X7[37];
    if (ch == '+') return FONT5X7[38];
    if (ch == ':') return FONT5X7[39];
    if (ch == '.') return FONT5X7[40];
    return 0;
}

static void draw_text_raw(int x, int y, const char *s, int scale, uint32_t fg)
{
    for (const char *p = s; *p; p++) {
        const uint8_t *g = font_glyph((unsigned char)*p);
        if (g) {
            for (int r = 0; r < 7; r++) {
                uint8_t bits = g[r];
                for (int c = 0; c < 5; c++) if (bits & (1u << (4 - c)))
                    fill_rect(x + c * scale, y + r * scale, scale, scale, fg);
            }
        }
        x += 6 * scale;
    }
}

static void draw_text_plain(int x, int y, const char *s, int scale, uint32_t fg)
{
    draw_text_raw(x, y, s, scale, fg);
}

static void draw_text(int x, int y, const char *s, int scale, uint32_t fg, uint32_t sh)
{
    if (sh) draw_text_raw(x + scale, y + scale, s, scale, sh);
    draw_text_raw(x, y, s, scale, fg);
}

static void draw_text_center(int cx, int y, const char *s, int scale,
                             uint32_t fg, uint32_t sh)
{
    draw_text(cx - text_w(s, scale) / 2, y, s, scale, fg, sh);
}

static void draw_text_plain_center(int cx, int y, const char *s, int scale, uint32_t fg)
{
    draw_text_plain(cx - text_w(s, scale) / 2, y, s, scale, fg);
}

/* ------------------------------------------------------- storage/sound ---- */
static void save_progress_file(int level, int room, int balls)
{
    level = clamp_i(level, 0, LEVEL_COUNT - 1);
    room = clamp_i(room, 0, ROOM_COUNT - 1);
    balls = clamp_i(balls, 1, MAX_BALLS);
    uint8_t b[4];
    b[0] = 'S'; b[1] = (uint8_t)level; b[2] = (uint8_t)room; b[3] = (uint8_t)balls;
    hb_fs_mkdir(DATA_DIR);
    hb_fs_write(PROGRESS_PATH, b, 4);
    s_prog_level = level; s_prog_room = room; s_prog_balls = balls;
}

static void load_progress_file(void)
{
    uint8_t b[4];
    s_prog_level = 0; s_prog_room = 0; s_prog_balls = START_BALLS;
    if (hb_fs_read(PROGRESS_PATH, b, 4) == 4 && b[0] == 'S' &&
        b[1] < LEVEL_COUNT && b[2] < ROOM_COUNT && b[3] >= 1 && b[3] <= MAX_BALLS) {
        s_prog_level = b[1]; s_prog_room = b[2]; s_prog_balls = b[3];
    }
}

typedef struct {
    const char *name;
    const uint8_t *wav;
    uint32_t bytes;
    float wait;
    uint32_t vol;
} SfxDef;

static const SfxDef SFX[SFX_COUNT] = {
    { "throw.wav",      SFX_THROW_WAV,      sizeof(SFX_THROW_WAV),      0.085f, 0x3000u },
    { "glass.wav",      SFX_GLASS_WAV,      sizeof(SFX_GLASS_WAV),      0.200f, 0x3600u },
    { "crystal.wav",    SFX_CRYSTAL_WAV,    sizeof(SFX_CRYSTAL_WAV),    0.315f, 0x3800u },
    { "smash.wav",      SFX_SMASH_WAV,      sizeof(SFX_SMASH_WAV),      0.345f, 0x3a00u },
    { "crash.wav",      SFX_CRASH_WAV,      sizeof(SFX_CRASH_WAV),      0.445f, 0x3c00u },
    { "checkpoint.wav", SFX_CHECKPOINT_WAV, sizeof(SFX_CHECKPOINT_WAV), 0.415f, 0x3800u },
};

static int s_sfx_ok, s_sfx_pending;
static float s_sfx_wait;

static void sfx_path(char *out, const char *name)
{
    int n = 0; out[0] = 0;
    append_str(out, &n, 64, DATA_DIR "/");
    append_str(out, &n, 64, name);
}

static int sfx_rank(int id)
{
    if (id == SFX_CRASH) return 6;
    if (id == SFX_CHECKPOINT) return 5;
    if (id == SFX_CRYSTAL) return 4;
    if (id == SFX_SMASH) return 3;
    if (id == SFX_GLASS) return 2;
    return 1;
}

static void sfx_start(int id)
{
    char path[64];
    sfx_path(path, SFX[id].name);
    if (hb_audio_play_wav_main(path, SFX[id].vol)) s_sfx_wait = SFX[id].wait;
}

static void sfx_play(int id)
{
    if (!s_sfx_ok) return;
    if (s_sfx_wait > 0.0f) {
        /* Only crash and checkpoint chimes wait for a gap. Action sounds
           arrive from a fast stream, so a delayed copy would sound wrong. */
        if (id == SFX_CRASH || id == SFX_CHECKPOINT) {
            if (s_sfx_pending < 0 || sfx_rank(id) > sfx_rank(s_sfx_pending))
                s_sfx_pending = id;
        }
        return;
    }
    sfx_start(id);
}

static void sfx_advance(float dt)
{
    if (s_sfx_wait <= 0.0f) return;
    s_sfx_wait -= dt;
    if (s_sfx_wait <= 0.0f) {
        s_sfx_wait = 0.0f;
        if (s_sfx_pending >= 0) {
            int id = s_sfx_pending;
            s_sfx_pending = -1;
            sfx_start(id);
        }
    }
}

static void sfx_init(void)
{
    hb_fs_mkdir(DATA_DIR);
    s_sfx_ok = 1;
    s_sfx_wait = 0.0f;
    s_sfx_pending = -1;
    for (int i = 0; i < SFX_COUNT; i++) {
        char path[64];
        sfx_path(path, SFX[i].name);
        if (hb_fs_size(path) == SFX[i].bytes) continue;
        if (!hb_fs_write(path, SFX[i].wav, SFX[i].bytes)) s_sfx_ok = 0;
    }
}

/* ---------------------------------------------------- palette / geometry --- */
static void set_theme(int level)
{
    if (level < 0) level = 0;
    if (level >= LEVEL_COUNT) level = LEVEL_COUNT - 1;
    const Theme *th = &THEMES[level];
    s_pal.sky_top = th->sky_top;
    s_pal.sky_bottom = th->sky_bottom;
    s_pal.accent = th->accent;
    s_pal.accent_dark = th->accent_dark;
    s_pal.ray_dark = mix_col(th->sky_top, th->accent_dark, 34);
    s_pal.ray_a = mix_col(th->sky_top, th->sky_bottom, 45);
    s_pal.ray_b = mix_col(th->sky_top, th->sky_bottom, 75);
    s_pal.floor_a = mix_col(th->accent, 0xffffffu, 86);
    s_pal.floor_b = mix_col(th->accent, 0xffffffu, 78);
    s_pal.seam = mix_col(th->accent, 0xffffffu, 58);
    s_pal.floor_edge = mix_col(th->accent, th->accent_dark, 45);
    s_pal.floor_outside = mix_col(th->accent_dark, 0x042737u, 35);
    s_pal.lane = mix_col(th->accent, 0xffffffu, 68);
    s_pal.post = mix_col(th->accent, 0xffffffu, 62);
    s_pal.post_hi = mix_col(th->accent, 0xffffffu, 84);
    s_pal.post_edge = mix_col(th->accent, th->accent_dark, 45);
    s_pal.shadow = 0x052f42u;
}

static float proj_scale(float z)
{
    return NEAR_Z / (NEAR_Z + z);
}

static void proj_rect(float nx, float ny, float nw, float nh, float z,
                      float *sx, float *sy, float *sw, float *sh)
{
    float s = proj_scale(z);
    *sx = VPX + (nx - VPX) * s;
    *sy = VPY + (ny - VPY) * s;
    *sw = nw * s;
    *sh = nh * s;
}

static float crystal_row_frac(int row)
{
    if (row == ROW_TOP) return CRYS_ROW_TOP;
    if (row == ROW_MID) return CRYS_ROW_MID;
    return CRYS_ROW_LOW;
}

static void wall_col_near(int ncols, int col, float *nx, float *nw)
{
    if (ncols < 2) ncols = 2;
    float colw = (WALL_W - PANE_GAP * (float)(ncols - 1)) / (float)ncols;
    *nx = WALL_X0 + (float)col * (colw + PANE_GAP);
    *nw = colw;
}

static void wall_pane_screen_rect(const Wall *w, int col,
                                  float *sx, float *sy, float *sw, float *sh)
{
    float nx, nw;
    wall_col_near(w->ncols, col, &nx, &nw);
    proj_rect(nx, WALL_Y0, nw, WALL_H, w->z, sx, sy, sw, sh);
}

static void wall_crystal_near(const Wall *w, int k, float *nx, float *ny)
{
    const WallPattern *pat = &PATTERNS[w->pattern_id];
    int col = pat->ccol[k];
    if (col >= w->ncols) col = w->ncols - 1;
    float nw;
    wall_col_near(w->ncols, col, nx, &nw);
    *nx += nw * 0.5f;
    *ny = WALL_Y0 + crystal_row_frac(pat->crow[k]) * WALL_H;
}

static void wall_crystal_screen(const Wall *w, int k, float *sx, float *sy, float *r)
{
    float nx, ny;
    wall_crystal_near(w, k, &nx, &ny);
    float s = proj_scale(w->z);
    *sx = VPX + (nx - VPX) * s;
    *sy = VPY + (ny - VPY) * s;
    *r = CRYS_NEAR_R * s;
}

static Wall *wall_find_free(void)
{
    for (int i = 0; i < MAX_WALLS; i++) if (!s_walls[i].active) return &s_walls[i];
    return 0;
}

static int spawn_wall_pattern(int pattern_id, float z, int room, int idx_in_room)
{
    Wall *w = wall_find_free();
    if (!w) return 0;
    if (pattern_id < 0) pattern_id = 0;
    if (pattern_id > 15) pattern_id = 15;
    const WallPattern *pat = &PATTERNS[pattern_id];
    w->active = 1;
    w->pattern_id = pattern_id;
    w->ncols = pat->ncols;
    w->room = room;
    w->idx_in_room = idx_in_room;
    w->z = z;
    w->pane_alive = (uint8_t)((1u << w->ncols) - 1u);
    w->cry_alive = (uint8_t)(pat->ncrys ? ((1u << pat->ncrys) - 1u) : 0u);
    return 1;
}

/* --------------------------------------------------- particles & banners --- */
static void banner_set(const char *title, const char *sub, float t)
{
    int n = 0; s_banner_title[0] = 0;
    while (title && *title && n < 23) s_banner_title[n++] = *title++;
    s_banner_title[n] = 0;
    n = 0; s_banner_sub[0] = 0;
    while (sub && *sub && n < 31) s_banner_sub[n++] = *sub++;
    s_banner_sub[n] = 0;
    s_banner_left = t;
}

static void popup_spawn(float x, float y, const char *text)
{
    Popup *p = 0;
    for (int i = 0; i < MAX_POPS; i++) {
        if (s_pops[i].life <= 0.0f) { p = &s_pops[i]; break; }
    }
    if (!p) p = &s_pops[0];
    int n = 0;
    while (text[n] && n < 7) { p->text[n] = text[n]; n++; }
    p->text[n] = 0;
    p->x = x; p->y = y; p->life = 0.75f;
}

static void spawn_particle(int kind, float x, float y, float vx, float vy,
                           float life, float size, uint32_t c1, uint32_t c2)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        Particle *p = &s_parts[i];
        if (p->life > 0.0f) continue;
        p->kind = kind; p->x = x; p->y = y; p->vx = vx; p->vy = vy;
        p->life = life; p->max_life = life; p->size = size;
        p->col = c1; p->col2 = c2;
        return;
    }
}

/* Fill a rectangular pane region with flying glass shards. */
static void spawn_glass_burst(float sx, float sy, float sw, float sh,
                              float hx, float hy, int count, float power)
{
    for (int i = 0; i < count; i++) {
        float px = sx + rnd01() * sw;
        float py = sy + rnd01() * sh;
        float dx = px - hx, dy = py - hy;
        float d = fabs_f(dx) + fabs_f(dy) + 6.0f;
        float sp = rnd_range(45.0f, 190.0f) * power;
        float vx = dx / d * sp + rnd_range(-35.0f, 35.0f);
        float vy = dy / d * sp - rnd_range(20.0f, 90.0f);
        float life = rnd_range(0.45f, 1.05f);
        float sz = rnd_range(2.0f, 5.5f) * (0.7f + 0.3f * power);
        uint32_t c1 = (rng_next() & 1u) ? 0xf4feffu : 0xc7f5ffu;
        uint32_t c2 = (rng_next() & 1u) ? 0x8de6f7u : 0x5ccbe6u;
        spawn_particle(PART_SHARD, px, py, vx, vy, life, sz, c1, c2);
    }
}

static void spawn_spark_burst(float x, float y, int count)
{
    for (int i = 0; i < count; i++) {
        float sp = rnd_range(35.0f, 120.0f);
        int dir = (int)(rnd01() * 8.0f) & 7;   /* 8-way direction */
        float dx = (dir == 0 || dir == 7 || dir == 1) ? 1.0f :
                   (dir >= 3 && dir <= 5) ? -1.0f : 0.0f;
        float dy = (dir >= 1 && dir <= 3) ? 1.0f :
                   (dir >= 5 && dir <= 7) ? -1.0f : 0.0f;
        float vx = dx * sp * 0.8f + rnd_range(-18.0f, 18.0f);
        float vy = dy * sp * 0.8f - 20.0f;
        float life = rnd_range(0.30f, 0.70f);
        uint32_t c1 = (rng_next() & 1u) ? 0xfff58au : 0xffffffu;
        uint32_t c2 = 0xffc23du;
        spawn_particle(PART_SPARK, x, y, vx, vy, life, rnd_range(1.5f, 3.0f), c1, c2);
    }
}

static void update_fx(float dt)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        Particle *p = &s_parts[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        if (p->life <= 0.0f) { p->life = 0.0f; continue; }
        if (p->kind == PART_SHARD) p->vy += 310.0f * dt;
        else { p->vx *= (1.0f - 2.2f * dt); p->vy += 40.0f * dt; }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        if (p->y > (float)FB_H + 30.0f || p->x < -30.0f || p->x > (float)FB_W + 30.0f)
            p->life = 0.0f;
    }
    int keep = 0;
    for (int i = 0; i < s_shot_count; i++) {
        Shot *sh = &s_shots[i];
        sh->t += dt;
        if (sh->t < sh->dur) { if (keep != i) s_shots[keep] = *sh; keep++; }
    }
    s_shot_count = keep;
    for (int i = 0; i < MAX_POPS; i++) {
        Popup *p = &s_pops[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->y -= 22.0f * dt;
        if (p->life < 0.0f) p->life = 0.0f;
    }
    if (s_banner_left > 0.0f) { s_banner_left -= dt; if (s_banner_left < 0.0f) s_banner_left = 0.0f; }
    if (s_ball_flash_t > 0.0f) { s_ball_flash_t -= dt; if (s_ball_flash_t < 0.0f) s_ball_flash_t = 0.0f; }
    if (s_reticle_pulse > 0.0f) { s_reticle_pulse -= dt; if (s_reticle_pulse < 0.0f) s_reticle_pulse = 0.0f; }
    if (s_shake > 0.0f) { s_shake -= dt; if (s_shake < 0.0f) s_shake = 0.0f; }
}

/* ------------------------------------------------------- game control ----- */
static void aim_calibrate(void)
{
    int32_t a[3] = { 0, 0, 0 };
    hb_accel_read_milli_g(a);
    s_base0 = a[0];
    s_base1 = a[1];
}

static void aim_reset(void)
{
    s_drag_dx = 0.0f; s_drag_dy = 0.0f;
    s_aim_x = AIM_CENTER_X; s_aim_y = AIM_CENTER_Y;
    s_drag_active = 0;
    aim_calibrate();
}

static void begin_room(int level, int room, int balls, int banner_mode)
{
    level = clamp_i(level, 0, LEVEL_COUNT - 1);
    room = clamp_i(room, 0, ROOM_COUNT - 1);
    balls = clamp_i(balls, START_BALLS, MAX_BALLS);

    s_level = level;
    s_room = room;
    s_balls = balls;
    s_cp_level = level; s_cp_room = room; s_cp_balls = balls;
    s_glass_level = s_cp_glass;
    s_crystals_level = s_cp_crystals;
    save_progress_file(level, room, balls);

    for (int i = 0; i < MAX_WALLS; i++) s_walls[i].active = 0;
    for (int i = 0; i < MAX_PARTS; i++) s_parts[i].life = 0.0f;
    for (int i = 0; i < MAX_POPS; i++) s_pops[i].life = 0.0f;
    s_shot_count = 0;

    s_travel = 0.0f;
    s_speed = 3.0f + 0.12f * (float)level + 0.06f * (float)room;
    if (s_speed > 4.6f) s_speed = 4.6f;
    set_theme(level);
    aim_reset();

    s_trigger = 0; s_pause_pressed = 0; s_drag_active = 0;
    s_fire_cd = 0.0f; s_reticle_pulse = 0.0f; s_ball_flash_t = 0.0f;
    s_shake = 0.0f; s_flash_t = 0.0f; s_crash_t = 0.0f;
    s_prev_down = 0;

    spawn_wall_pattern((int)LEVEL_SEQ[level][room * WALLS_PER_ROOM], START_Z, room, 0);
    s_room_spawned = 1;
    s_next_wall_spawn = WALL_SPAWN_GAP;

    char title[TXT_MAX], sub[TXT_MAX];
    if (banner_mode == BAN_LEVEL) {
        fmt_join_num(title, "LEVEL ", (unsigned)(level + 1), "");
        fmt_join_num(sub, "ROOM ", (unsigned)(room + 1), " OF 3");
        banner_set(title, sub, 1.6f);
    } else if (banner_mode == BAN_CHECKPOINT) {
        fmt_level_room(sub, 1);
        banner_set("CHECKPOINT", sub, 1.7f);
    } else {
        fmt_join_num(title, "ROOM ", (unsigned)(room + 1), " OF 3");
        fmt_join_num(sub, "LEVEL ", (unsigned)(level + 1), "");
        banner_set(title, sub, 1.4f);
    }

    s_state = ST_PLAY;
}

static void crash_wall(Wall *w)
{
    s_state = ST_CRASH;
    s_crash_t = 0.0f;
    s_trigger = 0; s_drag_active = 0; s_pause_pressed = 0;
    s_flash_t = 0.28f; s_flash_dur = 0.28f;
    s_shake = 0.50f;
    s_banner_left = 0.0f;
    float z = w->z < 0.0f ? 0.0f : w->z;
    for (int c = 0; c < w->ncols; c++) {
        if (!(w->pane_alive & (1u << c))) continue;
        float nx, nw;
        wall_col_near(w->ncols, c, &nx, &nw);
        float sx, sy, sw, sh;
        proj_rect(nx, WALL_Y0, nw, WALL_H, z, &sx, &sy, &sw, &sh);
        spawn_glass_burst(sx, sy, sw, sh, VPX, VPY, 16, 1.7f);
    }
    sfx_play(SFX_CRASH);
}

static void level_complete(void)
{
    s_trigger = 0; s_drag_active = 0; s_pause_pressed = 0;
    if (s_level >= LEVEL_COUNT - 1) {
        s_cp_level = 0; s_cp_room = 0; s_cp_balls = START_BALLS;
        s_cp_glass = 0; s_cp_crystals = 0;
        save_progress_file(0, 0, START_BALLS);
        s_state = ST_ALL_DONE;
    } else {
        int next = s_level + 1;
        int nb = s_balls < START_BALLS ? START_BALLS : s_balls;
        s_cp_level = next; s_cp_room = 0; s_cp_balls = nb;
        s_cp_glass = 0; s_cp_crystals = 0;
        save_progress_file(next, 0, nb);
        s_state = ST_LEVEL_DONE;
    }
    s_done_at = s_anim_ms;
    sfx_play(SFX_CHECKPOINT);
}

static void finish_room(void)
{
    if (s_room + 1 >= ROOM_COUNT) { level_complete(); return; }
    int next = s_room + 1;
    int cp_balls = s_balls < START_BALLS ? START_BALLS : s_balls;
    s_cp_glass = s_glass_level;
    s_cp_crystals = s_crystals_level;
    s_cp_level = s_level;
    s_cp_room = next;
    s_cp_balls = cp_balls;
    sfx_play(SFX_CHECKPOINT);
    begin_room(s_level, next, cp_balls, BAN_CHECKPOINT);
}

static void fire_ball_at_aim(void)
{
    if (s_balls <= 0) return;
    s_balls--;
    s_shots_fired++;
    float ax = s_aim_x, ay = s_aim_y;
    int panes = 0, crys = 0;

    /* Visit walls nearest first. The ball pops crystals there, breaks any
       pane at the aim point, and stops at the first broken pane. If no pane
       is in the way it flies on to the wall behind. */
    float seen_z = -1e9f;
    for (;;) {
        Wall *w = 0;
        for (int i = 0; i < MAX_WALLS; i++) {
            Wall *cand = &s_walls[i];
            if (!cand->active || cand->z <= seen_z) continue;
            if (!w || cand->z < w->z) w = cand;
        }
        if (!w) break;
        seen_z = w->z;
        const WallPattern *pat = &PATTERNS[w->pattern_id];
        float ws = proj_scale(w->z);
        int wall_panes = 0;
        for (int c = 0; c < w->ncols; c++) {
            if (!(w->pane_alive & (1u << c))) continue;
            float sx, sy, sw, sh;
            wall_pane_screen_rect(w, c, &sx, &sy, &sw, &sh);
            if (ax >= sx - 2.0f && ax <= sx + sw + 2.0f &&
                ay >= sy - 2.0f && ay <= sy + sh + 2.0f) {
                w->pane_alive &= (uint8_t)~(1u << c);
                panes++;
                wall_panes++;
                s_glass_level++;
                spawn_glass_burst(sx, sy, sw, sh, ax, ay, sh > 55.0f ? 10 : 5, 1.0f);
            }
        }
        for (int k = 0; k < pat->ncrys; k++) {
            if (!(w->cry_alive & (1u << k))) continue;
            float cx, cy, cr;
            wall_crystal_screen(w, k, &cx, &cy, &cr);
            float dx = cx - ax, dy = cy - ay;
            float hr = CRYS_NEAR_R * ws + 4.5f;
            if (dx * dx + dy * dy <= hr * hr) {
                w->cry_alive &= (uint8_t)~(1u << k);
                crys++;
                s_crystals_level++;
                s_balls = clamp_i(s_balls + BALLS_PER_CRYSTAL, 0, MAX_BALLS);
                spawn_spark_burst(cx, cy, 12);
                s_ball_flash_t = 0.35f;
                popup_spawn(cx, cy - 10.0f, "+3");
            }
        }
        if (wall_panes) break;
    }

    if (s_shot_count < MAX_SHOTS) {
        Shot *sh = &s_shots[s_shot_count++];
        sh->x0 = 120.0f; sh->y0 = 416.0f;
        sh->x1 = ax; sh->y1 = ay;
        sh->t = 0.0f;
        int dx = (int)(ax - 120.0f), dy = (int)(ay - 416.0f);
        int dist = isqrt_i(dx * dx + dy * dy);
        sh->dur = clamp_f(0.045f + (float)dist / 2600.0f, 0.05f, 0.13f);
    }

    if (crys > 0) sfx_play(SFX_CRYSTAL);
    if (panes >= 2) {
        sfx_play(SFX_SMASH);
        s_shake = 0.16f;
    } else if (panes == 1) {
        if (crys == 0) sfx_play(SFX_GLASS);
        s_shake = 0.06f;
    } else if (crys == 0) {
        sfx_play(SFX_THROW);
    }
    s_reticle_pulse = 0.10f;
    if (s_balls <= 0) banner_set("OUT OF BALLS!", "DO NOT LET GLASS HIT YOU", 1.4f);
}

static void update_aim(float dt, const hb_spoint_t *t)
{
    int32_t a[3] = { 0, 0, 0 };
    hb_accel_read_milli_g(a);

    if (s_drag_active && t && t->down && !s_pause_pressed) {
        int x = clamp_i(t->x, 0, FB_W - 1);
        int y = clamp_i(t->y, 0, FB_H - 1);
        s_drag_dx += (float)(x - s_drag_last_x) * 1.35f;
        s_drag_dy += (float)(y - s_drag_last_y) * 1.35f;
        s_drag_last_x = x; s_drag_last_y = y;
    }
    s_drag_dx = clamp_f(s_drag_dx, -150.0f, 150.0f);
    s_drag_dy = clamp_f(s_drag_dy, -170.0f, 170.0f);

    int tx = -(a[0] - s_base0);
    int ty = a[1] - s_base1;
    if (tx > -AIM_DEAD_MG && tx < AIM_DEAD_MG) tx = 0;
    else tx = tx > 0 ? tx - AIM_DEAD_MG : tx + AIM_DEAD_MG;
    if (ty > -AIM_DEAD_MG && ty < AIM_DEAD_MG) ty = 0;
    else ty = ty > 0 ? ty - AIM_DEAD_MG : ty + AIM_DEAD_MG;

    float tilt_x = (float)tx / AIM_RANGE_MG * 96.0f;
    float tilt_y = (float)ty / AIM_RANGE_MG * 150.0f;
    float gx = AIM_CENTER_X + tilt_x + s_drag_dx;
    float gy = AIM_CENTER_Y + tilt_y + s_drag_dy;
    gx = clamp_f(gx, AIM_MIN_X, AIM_MAX_X);
    gy = clamp_f(gy, AIM_MIN_Y, AIM_MAX_Y);

    float k = 16.0f * dt;
    if (k > 0.85f) k = 0.85f;
    if (k < 0.0f) k = 0.0f;
    s_aim_x += (gx - s_aim_x) * k;
    s_aim_y += (gy - s_aim_y) * k;
    s_aim_x = clamp_f(s_aim_x, AIM_MIN_X, AIM_MAX_X);
    s_aim_y = clamp_f(s_aim_y, AIM_MIN_Y, AIM_MAX_Y);
}

static void update_play(float dt, const hb_spoint_t *t)
{
    update_aim(dt, t);

    /* Stream fire while the screen is held. */
    if (s_trigger) {
        if (s_fire_cd > 0.0f) s_fire_cd -= dt;
        if (s_fire_cd <= 0.0f) {
            if (s_balls > 0) fire_ball_at_aim();
            s_fire_cd = FIRE_INTERVAL;
        }
    } else {
        s_fire_cd = 0.0f;
    }

    s_travel += s_speed * dt;
    float dz = s_speed * dt;
    for (int i = 0; i < MAX_WALLS; i++)
        if (s_walls[i].active) s_walls[i].z -= dz;

    while (s_room_spawned < WALLS_PER_ROOM && s_travel >= s_next_wall_spawn) {
        int idx = s_room_spawned;
        int pid = (int)LEVEL_SEQ[s_level][s_room * WALLS_PER_ROOM + idx];
        spawn_wall_pattern(pid, FAR_Z, s_room, idx);
        s_room_spawned++;
        s_next_wall_spawn += WALL_GAP;
    }

    for (;;) {
        int pi = -1;
        float minz = 0.0f;
        for (int i = 0; i < MAX_WALLS; i++) {
            Wall *w = &s_walls[i];
            if (!w->active || w->z > 0.0f) continue;
            if (pi < 0 || w->z < minz) { pi = i; minz = w->z; }
        }
        if (pi < 0) break;
        Wall *w = &s_walls[pi];
        if (w->pane_alive) { crash_wall(w); return; }
        int was_last = (w->idx_in_room == WALLS_PER_ROOM - 1);
        w->active = 0;
        if (was_last) { finish_room(); return; }
    }

    update_fx(dt);
}

/* Start or resume from the saved progress (title play button). */
static void start_from_title(void)
{
    s_cp_glass = 0; s_cp_crystals = 0;
    int mode = (s_prog_room > 0) ? BAN_CHECKPOINT : BAN_LEVEL;
    begin_room(s_prog_level, s_prog_room, s_prog_balls, mode);
}

static void start_new_game(void)
{
    s_cp_glass = 0; s_cp_crystals = 0;
    begin_room(0, 0, START_BALLS, BAN_LEVEL);
}

static void retry_checkpoint(void)
{
    begin_room(s_cp_level, s_cp_room, s_cp_balls, BAN_ROOM);
}

/* ----------------------------------------------------------- drawing ------ */
static void draw_sunburst(int cx, int cy, float radius,
                          uint32_t dark, uint32_t light_a, uint32_t light_b)
{
    for (int k = 0; k < 16; k++) {
        int a0 = (k * 2) & 31;
        int a1 = (k * 2 + 1) & 31;
        uint32_t col = (k & 1) ? ((k & 2) ? light_b : light_a) : dark;
        int x1 = cx + iround(CIRC[a0] * radius);
        int y1 = cy - iround(CIRC[(a0 + 8) & 31] * radius);
        int x2 = cx + iround(CIRC[a1] * radius);
        int y2 = cy - iround(CIRC[(a1 + 8) & 31] * radius);
        paint_tri(cx, cy, x1, y1, x2, y2, col, 255);
    }
}

static void draw_steel_ball(int cx, int cy, int r)
{
    if (r < 2) r = 2;
    fill_ellipse(cx + 1, cy + 2, r, r, 0x052f42u);
    fill_ellipse(cx, cy, r + 1, r + 1, 0x0a3346u);
    fill_ellipse(cx, cy, r, r, 0x8fa3b3u);
    fill_ellipse(cx - 1, cy - 2, (r * 4) / 5, (r * 4) / 5, 0xcbd9e4u);
    fill_ellipse(cx - (r * 2) / 5, cy - (r * 2) / 5, r / 3, r / 3, 0xf8fdffu);
    fill_ellipse(cx + (r * 2) / 5, cy + (r * 3) / 10, r / 3, r / 4, 0x637a8cu);
}

static void draw_crystal_art(int cx, int cy, int r)
{
    if (r < 3) r = 3;
    /* Soft halo diamond. */
    paint_tri(cx, cy - r - 3, cx - r - 3, cy, cx + r + 3, cy, 0xfffbd0u, 90);
    paint_tri(cx, cy + r + 3, cx - r - 3, cy, cx + r + 3, cy, 0xfffbd0u, 90);
    /* Four facets. */
    paint_tri(cx, cy - r, cx - r, cy, cx, cy, 0xfff7a0u, 255);
    paint_tri(cx, cy - r, cx + r, cy, cx, cy, 0xffe24au, 255);
    paint_tri(cx, cy + r, cx - r, cy, cx, cy, 0xf6bd1cu, 255);
    paint_tri(cx, cy + r, cx + r, cy, cx, cy, 0xdd9810u, 255);
    /* Dark outline keeps it readable on bright glass and sky. */
    draw_line(cx, cy - r, cx + r, cy, 0x5a3b06u);
    draw_line(cx + r, cy, cx, cy + r, 0x5a3b06u);
    draw_line(cx, cy + r, cx - r, cy, 0x5a3b06u);
    draw_line(cx - r, cy, cx, cy - r, 0x5a3b06u);
    if (r >= 6) {
        draw_line(cx, cy - r + 1, cx + r - 1, cy, 0xfffbd0u);
        draw_line(cx, cy + r - 1, cx - r + 1, cy, 0xb97a0cu);
        fill_rect(cx - r / 4 - 1, cy - r / 2 - 1, 2, 2, 0xffffffu);
    } else {
        put_px(cx, cy - 1, 0xfffbd0u);
    }
}

static void draw_pane(float sx, float sy, float sw, float sh, int fogpct)
{
    int x = iround(sx), y = iround(sy);
    int w = iround(sw), h = iround(sh);
    if (w < 3) w = 3;
    if (h < 3) h = 3;
    if (x + w < 0 || x > FB_W || y + h < 0 || y > FB_H) return;

    uint32_t frame = mix_col(0x0b5a76u, 0x4bb6d0u, fogpct);
    uint32_t frame_hi = 0xf2feffu;
    uint32_t tint = mix_col(0x24b4dcu, 0x7fd8eeu, fogpct);

    /* One blend stands in for the old two-layer tint (same final opacity). */
    blend_rect(x, y, w, h, mix_col(tint, 0xcff7ffu, 53), 138);

    /* Diagonal reflection streaks. */
    if (w >= 12 && h >= 20) {
        for (int k = 0; k < 2; k++) {
            int off = (k == 0) ? (w * 18) / 100 : (w * 58) / 100;
            int sw2 = (k == 0) ? (w * 11) / 100 : (w * 4) / 100;
            if (sw2 < 1) sw2 = 1;
            for (int j = 2; j < h - 2; j++) {
                int xa = x + off + (j * (w / 3)) / (h > 1 ? h : 1);
                if (xa < x + 2) xa = x + 2;
                if (xa + sw2 > x + w - 2) xa = x + w - 2 - sw2;
                blend_hline(xa, y + j, sw2, 0xffffffu, k == 0 ? 95 : 70);
            }
        }
    }

    /* Frame: dark teal rails with an ice bevel just inside. */
    fill_rect(x, y, w, 2, frame);
    fill_rect(x, y + h - 2, w, 2, frame);
    fill_rect(x, y, 2, h, frame);
    fill_rect(x + w - 2, y, 2, h, frame);
    fill_rect(x + 2, y + 2, w - 4, 1, frame_hi);
    fill_rect(x + 2, y + 2, 1, h - 4, frame_hi);
    if (w >= 10 && h >= 10) {
        put_px(x + 4, y + h - 5, frame_hi);
        put_px(x + w - 5, y + h - 5, frame_hi);
    }
}

static void render_background_raw(void)
{
    fill_rect(0, 0, FB_W, FB_H, s_pal.sky_top);
    draw_sunburst(120, HORIZON, 340.0f, s_pal.ray_dark, s_pal.ray_a, s_pal.ray_b);

    /* Bright horizon glow. */
    fill_ellipse(120, HORIZON, 86, 28, mix_col(s_pal.sky_bottom, 0xffffffu, 35));
    fill_ellipse(120, HORIZON, 62, 20, mix_col(s_pal.sky_bottom, 0xffffffu, 62));
    fill_ellipse(120, HORIZON, 40, 13, 0xf6feffu);
    fill_ellipse(120, HORIZON, 22, 8, 0xffffffu);

    /* Floor: dark outer rim, edge band, bright inner triangle. */
    paint_tri(120, HORIZON, 4, FB_H, 236, FB_H, s_pal.floor_outside, 255);
    paint_tri(120, HORIZON, 10, FB_H, 230, FB_H, s_pal.floor_edge, 255);
    paint_tri(120, HORIZON, 15, FB_H, 225, FB_H, s_pal.floor_a, 255);

    /* Perspective floor tiles, far to near. */
    for (int i = 10; i >= 0; i--) {
        float z0 = 0.02f + 1.25f * (float)i;
        float z1 = z0 + 1.25f;
        float s0 = proj_scale(z0), s1 = proj_scale(z1);
        float y0 = (float)HORIZON + (float)(FB_H - HORIZON) * s0;
        float y1 = (float)HORIZON + (float)(FB_H - HORIZON) * s1;
        float x0a = VPX + (15.0f - VPX) * s0;
        float x0b = VPX + (225.0f - VPX) * s0;
        float x1a = VPX + (15.0f - VPX) * s1;
        float x1b = VPX + (225.0f - VPX) * s1;
        uint32_t col = (i & 1) ? s_pal.floor_b : s_pal.floor_a;
        fill_trap(x0a, y0, x0b, y0, x1b, y1, x1a, y1, col, 255);
        fill_rect(iround(x0a), iround(y0), iround(x0b - x0a) + 1, 1, s_pal.seam);
    }

    /* Lane lines converging on the vanishing point. */
    float sf = proj_scale(FAR_Z);
    for (int k = 0; k < 3; k++) {
        float nx = (k == 0) ? 70.0f : (k == 1) ? 120.0f : 170.0f;
        float fx = VPX + (nx - VPX) * sf;
        float fy = (float)HORIZON + (float)(FB_H - HORIZON) * sf;
        draw_line(iround(fx), iround(fy), iround(nx), FB_H - 1, s_pal.lane);
    }

    /* Side pillars, far to near. */
    for (int i = 8; i >= 1; i--) {
        float z = 0.35f + 1.7f * (float)i;
        float s = proj_scale(z);
        int fog = i * 6;
        uint32_t pcol = mix_col(s_pal.post, s_pal.sky_bottom, fog);
        uint32_t phi = mix_col(s_pal.post_hi, 0xffffffu, fog / 2);
        uint32_t psh = mix_col(s_pal.post_edge, s_pal.sky_bottom, fog);
        float top_y = (float)HORIZON + (24.0f - (float)HORIZON) * s;
        float bot_y = (float)HORIZON + (float)(FB_H - HORIZON + 18) * s;
        if (bot_y > (float)FB_H + 8.0f) bot_y = (float)FB_H + 8.0f;
        for (int side = 0; side < 2; side++) {
            float xin = (side == 0) ? 18.0f : 222.0f;
            float xout = (side == 0) ? -6.0f : 246.0f;
            float ix = VPX + (xin - VPX) * s;
            float ox = VPX + (xout - VPX) * s;
            int lx = iround(ix < ox ? ix : ox);
            int rx = iround(ix < ox ? ox : ix);
            int ty = iround(top_y), by = iround(bot_y);
            if (rx <= lx) rx = lx + 1;
            int pw = rx - lx, ph = by - ty;
            if (ph <= 0) continue;
            fill_rect(lx, ty, pw, ph, pcol);
            fill_rect(lx, ty, pw, 2, phi);
            if (pw >= 4) {
                if (side == 0) {
                    fill_rect(lx, ty, 1, ph, psh);
                    fill_rect(rx - 2, ty, 2, ph, phi);
                } else {
                    fill_rect(rx - 1, ty, 1, ph, psh);
                    fill_rect(lx, ty, 2, ph, phi);
                }
            }
            fill_rect(lx - 1, by - 2, pw + 2, 3, psh);
        }
    }
}

/* Store the rendered background as palette indices (few dozen colours), so a
 * normal frame only copies pixels instead of repainting the sunburst and floor. */
static void bg_cache_build(int theme)
{
    for (int i = 0; i < 256; i++) s_bg_key[i] = 0xffffffffu;
    for (int i = 0; i < BG_PIXELS; i++) {
        uint32_t c = s_fb[i] & 0xffffffu;
        uint32_t h = (c ^ (c >> 11) ^ (c >> 6)) & 255u;
        while (s_bg_key[h] != 0xffffffffu && s_bg_key[h] != c)
            h = (h + 1) & 255u;
        if (s_bg_key[h] == 0xffffffffu) {
            s_bg_key[h] = c;
            s_bg_pal[h] = c;
        }
        s_bg_idx[i] = (uint8_t)h;
    }
    s_bg_theme = theme;
    s_bg_valid = 1;
}

static void draw_background(void)
{
    if (!s_bg_valid || s_bg_theme != s_level) {
        render_background_raw();
        bg_cache_build(s_level);
        return;
    }
    for (int i = 0; i < BG_PIXELS; i++) s_fb[i] = s_bg_pal[s_bg_idx[i]];
}

static void draw_walls(void)
{
    int order[MAX_WALLS], n = 0;
    for (int i = 0; i < MAX_WALLS; i++) if (s_walls[i].active) order[n++] = i;
    for (int a = 0; a < n; a++) {
        for (int b = a + 1; b < n; b++) {
            if (s_walls[order[b]].z > s_walls[order[a]].z) {
                int t = order[a]; order[a] = order[b]; order[b] = t;
            }
        }
    }
    for (int a = 0; a < n; a++) {
        Wall *w = &s_walls[order[a]];
        float fogf = clamp_f(w->z / FAR_Z, 0.0f, 1.0f);
        int fogpct = (int)(fogf * 32.0f);
        for (int c = 0; c < w->ncols; c++) {
            if (!(w->pane_alive & (1u << c))) continue;
            float sx, sy, sw, sh;
            wall_pane_screen_rect(w, c, &sx, &sy, &sw, &sh);
            sx += s_shake_x; sy += s_shake_y;
            draw_pane(sx, sy, sw, sh, fogpct);
        }
    }
    for (int a = 0; a < n; a++) {
        Wall *w = &s_walls[order[a]];
        const WallPattern *pat = &PATTERNS[w->pattern_id];
        for (int k = 0; k < pat->ncrys; k++) {
            if (!(w->cry_alive & (1u << k))) continue;
            float cx, cy, cr;
            wall_crystal_screen(w, k, &cx, &cy, &cr);
            int r = iround(cr);
            if (r < 3) r = 3;
            draw_crystal_art(iround(cx + s_shake_x), iround(cy + s_shake_y), r);
        }
    }
}

static void draw_particles(void)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        Particle *p = &s_parts[i];
        if (p->life <= 0.0f) continue;
        float k = p->life / (p->max_life > 0.0f ? p->max_life : 1.0f);
        int cx = iround(p->x + s_shake_x), cy = iround(p->y + s_shake_y);
        if (p->kind == PART_SHARD) {
            int sz = iround(p->size * (0.45f + 0.55f * k));
            if (sz < 1) sz = 1;
            paint_tri(cx - sz, cy - sz / 2, cx + sz, cy - sz / 3,
                      cx + sz / 3, cy + sz, p->col2, 255);
            int in = sz > 2 ? sz - 1 : sz;
            paint_tri(cx - in, cy - in / 2, cx + in, cy - in / 3,
                      cx + in / 3, cy + in, p->col, 255);
        } else {
            int sz = iround(p->size * (0.5f + 0.5f * k));
            if (sz < 1) sz = 1;
            fill_rect(cx - sz, cy, sz * 2 + 1, 1, p->col2);
            fill_rect(cx, cy - sz, 1, sz * 2 + 1, p->col2);
            fill_rect(cx - sz + 1, cy, sz * 2 - 1, 1, p->col);
            fill_rect(cx, cy - sz + 1, 1, sz * 2 - 1, p->col);
            put_px(cx, cy, 0xffffffu);
        }
    }
}

static void draw_shots(void)
{
    for (int i = 0; i < s_shot_count; i++) {
        Shot *sh = &s_shots[i];
        float t = sh->dur > 0.0f ? sh->t / sh->dur : 1.0f;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float x = lerp_f(sh->x0, sh->x1, t);
        float y = lerp_f(sh->y0, sh->y1, t);
        float pt = t - 0.32f;
        if (pt > 0.0f) {
            float px = lerp_f(sh->x0, sh->x1, pt);
            float py = lerp_f(sh->y0, sh->y1, pt);
            draw_line(iround(px), iround(py), iround(x), iround(y), 0xd9fbffu);
        }
        draw_steel_ball(iround(x), iround(y), 5);
    }
}

static void draw_popups(void)
{
    for (int i = 0; i < MAX_POPS; i++) {
        Popup *p = &s_pops[i];
        if (p->life <= 0.0f) continue;
        draw_text_center(iround(p->x), iround(p->y), p->text, 2, 0xfff58au, 0x063c52u);
    }
}

static void draw_reticle(void)
{
    int ax = iround(s_aim_x), ay = iround(s_aim_y);
    if (s_reticle_pulse > 0.0f) {
        draw_circle(ax, ay, 10, 0x0b4a62u);
        draw_circle(ax, ay, 9, 0xd9fbffu);
    }
    draw_circle(ax, ay, 7, 0x0b3f55u);
    draw_circle(ax, ay, 6, 0xffffffu);
    fill_rect(ax - 2, ay - 2, 4, 4, 0x0b3f55u);
    fill_rect(ax - 1, ay - 1, 2, 2, 0xffffffu);
}

static void draw_hud(void)
{
    blend_rect(0, 0, FB_W, 36, 0x032f45u, 70);

    uint32_t numcol = 0xffffffu;
    if (s_balls <= 0) {
        int blink = (int)((s_anim_ms / 250u) & 1u);
        numcol = blink ? 0xffd2cau : 0xffffffu;
    } else if (s_ball_flash_t > 0.0f) {
        numcol = 0xb9ff9au;
    }
    draw_steel_ball(17, 18, 8);
    char nb[8];
    itoa_u((unsigned)s_balls, nb);
    draw_text(29, 11, nb, 2, numcol, 0x042a3cu);

    /* Level progress bar: three rooms, one third each. */
    float prog = ((float)s_room + clamp_f(s_travel / ROOM_PASS_Z, 0.0f, 1.0f)) / 3.0f;
    prog = clamp_f(prog, 0.0f, 1.0f);
    int bx = 68, by = 18, bw = 102;
    fill_rect(bx - 1, by - 1, bw + 2, 5, 0x042a3cu);
    fill_rect(bx, by, bw, 3, 0x1a7f9cu);
    int fw = iround((float)bw * prog);
    if (fw > 0) fill_rect(bx, by, fw, 3, 0xffffffu);
    for (int k = 1; k <= 2; k++) {
        int tx = bx + (bw * k) / 3;
        fill_rect(tx, by - 3, 2, 2, 0x042a3cu);
        fill_rect(tx, by + 3, 2, 2, 0x042a3cu);
    }
    if (prog > 0.0f) {
        int mx = bx + fw;
        if (mx > bx + bw) mx = bx + bw;
        fill_rect(mx - 2, by - 1, 4, 5, 0x042a3cu);
        fill_rect(mx - 1, by, 2, 3, 0xffffffu);
    }

    /* Pause icon. */
    fill_rect(210, 9, 6, 17, 0x042a3cu);
    fill_rect(220, 9, 6, 17, 0x042a3cu);
    fill_rect(212, 9, 4, 16, 0xffffffu);
    fill_rect(222, 9, 4, 16, 0xffffffu);
}

static void draw_banner(void)
{
    if (s_banner_left <= 0.0f || s_banner_title[0] == 0) return;
    int tw = text_w(s_banner_title, 2);
    int sw = text_w(s_banner_sub, 1);
    int inner = tw > sw ? tw : sw;
    int w = inner + 28;
    if (w > 228) w = 228;
    int h = s_banner_sub[0] ? 46 : 32;
    int x = 120 - w / 2, y = 45;
    fill_round_rect(x + 2, y + 4, w, h, 10, 0x021c2au);
    fill_round_rect(x, y, w, h, 10, 0xffd95au);
    fill_round_rect(x + 1, y + 1, w - 2, h - 2, 9, 0x07354cu);
    draw_text_center(120, y + 7, s_banner_title, 2, 0xfff3a0u, 0x03141fu);
    if (s_banner_sub[0])
        draw_text_plain_center(120, y + 28, s_banner_sub, 1, 0xffffffu);
}

static void draw_card(int x, int y, int w, int h)
{
    fill_round_rect(x + 3, y + 5, w, h, 14, 0x01141fu);
    fill_round_rect(x, y, w, h, 14, 0x7ceaf8u);
    fill_round_rect(x + 2, y + 2, w - 4, h - 4, 12, 0x042b3eu);
    fill_rect(x + 18, y + 2, w - 36, 1, 0x2b8da8u);
}

static void draw_button(int x, int y, int w, int h, const char *label, int scale, int dark)
{
    fill_round_rect(x + 2, y + 4, w, h, 9, 0x01141fu);
    if (dark) {
        fill_round_rect(x, y, w, h, 9, 0x2a8aa5u);
        fill_round_rect(x + 1, y + 1, w - 2, h - 2, 8, 0x0b3e55u);
        fill_rect(x + 8, y + 2, w - 16, 1, 0x1a6a84u);
        draw_text_center(x + w / 2, y + (h - 7 * scale) / 2, label, scale, 0xe2fbffu, 0x031b28u);
    } else {
        fill_round_rect(x, y, w, h, 9, 0xf4feffu);
        fill_round_rect(x + 1, y + 1, w - 2, h - 2, 8, 0x39cfe8u);
        fill_rect(x + 8, y + 2, w - 16, 1, 0xb9f6ffu);
        draw_text_center(x + w / 2, y + (h - 7 * scale) / 2, label, scale, 0xffffffu, 0x06415au);
    }
}

static void draw_cracks(uint32_t col)
{
    static const int16_t seg[][4] = {
        { 120, 246, 96, 180 }, { 96, 180, 104, 120 }, { 104, 120, 90, 62 },
        { 120, 246, 156, 170 }, { 156, 170, 146, 104 }, { 146, 104, 172, 38 },
        { 120, 246, 70, 258 }, { 70, 258, 34, 244 }, { 34, 244, 0, 256 },
        { 120, 246, 176, 264 }, { 176, 264, 208, 246 }, { 208, 246, 239, 260 },
        { 120, 246, 110, 310 }, { 110, 310, 76, 356 }, { 76, 356, 52, 431 },
        { 120, 246, 142, 314 }, { 142, 314, 162, 356 }, { 162, 356, 190, 431 },
        { 120, 246, 120, 330 }, { 120, 330, 126, 431 },
        { 96, 180, 78, 136 }, { 156, 170, 178, 118 },
        { 70, 258, 52, 292 }, { 176, 264, 196, 304 },
    };
    for (int i = 0; i < (int)(sizeof(seg) / sizeof(seg[0])); i++)
        draw_line(seg[i][0], seg[i][1], seg[i][2], seg[i][3], col);
}

/* --------------------------------------------------------- title / views --- */
static void draw_title(void)
{
    fill_rect(0, 0, FB_W, FB_H, 0x0f9dbbu);
    draw_sunburst(120, 186, 320.0f, 0x052c3fu, 0x1fb6d0u, 0x4fe1f1u);
    fill_ellipse(120, 186, 76, 76, 0x97f5ffu);
    fill_ellipse(120, 186, 72, 72, 0x052b3du);
    fill_ellipse(120, 186, 68, 68, 0x031d2bu);

    int ph = (int)((s_anim_ms / 55u) & 31u);
    int bob = (ph < 16 ? ph : 31 - ph) / 5 - 1;
    draw_crystal_art(38, 160 + bob, 13);
    draw_crystal_art(202, 222 - bob, 11);
    fill_ellipse(120, 186 + bob, 46, 46, 0x031b27u);
    draw_steel_ball(120, 186 + bob, 43);

    paint_tri(194, 142, 208, 135, 204, 152, 0xcff9ffu, 255);
    paint_tri(76, 246, 65, 254, 87, 258, 0xa6eefbu, 255);

    draw_text_center(120, 16, "SMASH", 5, 0xffffffu, 0x042c3fu);
    draw_text_center(120, 56, "HIT", 5, 0xffffffu, 0x042c3fu);

    draw_button(TITLE_PLAY_X, TITLE_PLAY_Y, TITLE_PLAY_W, TITLE_PLAY_H, "PLAY", 3, 0);

    int has_prog = (s_prog_level > 0 || s_prog_room > 0);
    if (has_prog) {
        char pl[TXT_MAX], num[12];
        int n = 0; pl[0] = 0;
        append_str(pl, &n, TXT_MAX, "CONTINUE: LEVEL ");
        itoa_u((unsigned)(s_prog_level + 1), num);
        append_str(pl, &n, TXT_MAX, num);
        append_str(pl, &n, TXT_MAX, "  ROOM ");
        itoa_u((unsigned)(s_prog_room + 1), num);
        append_str(pl, &n, TXT_MAX, num);
        draw_text_center(120, 320, pl, 1, 0xfff3a0u, 0x042c3fu);
        draw_button(TITLE_NEW_X, TITLE_NEW_Y, TITLE_NEW_W, TITLE_NEW_H, "NEW GAME", 2, 1);
    } else {
        draw_text_center(120, 320, "11 LEVELS OF GLASS", 1, 0xfff08au, 0x042c3fu);
    }

    draw_text_center(120, 378, "TAP OR HOLD TO SHOOT", 1, 0xffffffu, 0x042c3fu);
    draw_text_center(120, 392, "TILT OR DRAG TO AIM", 1, 0xffffffu, 0x042c3fu);
    draw_text_center(120, 406, "CRYSTALS GIVE +3 BALLS", 1, 0xffffffu, 0x042c3fu);
}

static void update_shake_offset(void)
{
    if (s_shake > 0.0f) {
        float m = s_shake * 8.0f;
        if (m > 3.5f) m = 3.5f;
        s_shake_x = rnd_range(-m, m);
        s_shake_y = rnd_range(-m, m);
    } else {
        s_shake_x = 0.0f; s_shake_y = 0.0f;
    }
}

static void draw_world(void)
{
    update_shake_offset();
    draw_background();
    draw_walls();
    draw_particles();
    draw_shots();
    draw_popups();
}

static void draw_play_view(void)
{
    draw_world();
    draw_reticle();
    draw_hud();
    draw_banner();
}

static void draw_pause_view(void)
{
    draw_world();
    blend_rect(0, 0, FB_W, FB_H, 0x032b3eu, 150);
    draw_card(PC_X, PC_Y, PC_W, PC_H);
    draw_text_center(120, PC_Y + 16, "PAUSED", 3, 0xffffffu, 0x03141fu);
    fill_rect(PC_X + 24, PC_Y + 48, PC_W - 48, 1, 0x1e6a83u);
    char line[TXT_MAX];
    fmt_level_room(line, 1);
    draw_text_plain_center(120, PC_Y + 58, line, 1, 0x9fe6f4u);
    char bl[TXT_MAX];
    fmt_join_num(bl, "BALLS ", (unsigned)s_balls, "");
    draw_text_center(120, PC_Y + 74, bl, 2, 0xfff2b0u, 0x03141fu);
    draw_button(BTN_RESUME_X, BTN_RESUME_Y, BTN_RESUME_W, BTN_RESUME_H, "RESUME", 2, 0);
    draw_button(BTN_RESTART_X, BTN_RESTART_Y, BTN_RESTART_W, BTN_RESTART_H, "RESTART", 2, 1);
    draw_button(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, "MENU", 2, 1);
}

static void draw_crash_view(void)
{
    draw_world();
    draw_cracks(0xe4fbffu);
    if (s_flash_t > 0.0f && s_flash_dur > 0.0f) {
        int a = (int)(s_flash_t / s_flash_dur * 160.0f);
        if (a > 0) blend_rect(0, 0, FB_W, FB_H, 0xffffffu, a);
    }
    draw_hud();
}

static void draw_over_view(void)
{
    draw_world();
    blend_rect(0, 0, FB_W, FB_H, 0x03202eu, 158);
    draw_cracks(0x4f9bb0u);
    draw_card(GO_X, GO_Y, GO_W, GO_H);
    draw_text_center(120, GO_Y + 24, "GAME OVER", 3, 0xffffffu, 0x03141fu);
    char line[TXT_MAX];
    fmt_level_room(line, 1);
    draw_text_plain_center(120, GO_Y + 58, line, 1, 0x9fe6f4u);
    {
        char num[12];
        int n = 0; line[0] = 0;
        append_str(line, &n, TXT_MAX, "GLASS ");
        itoa_u((unsigned)s_glass_level, num);
        append_str(line, &n, TXT_MAX, num);
        append_str(line, &n, TXT_MAX, "  CRYSTALS ");
        itoa_u((unsigned)s_crystals_level, num);
        append_str(line, &n, TXT_MAX, num);
        draw_text_plain_center(120, GO_Y + 72, line, 1, 0xb9dfe9u);
    }
    draw_button(BTN_RETRY_X, BTN_RETRY_Y, BTN_RETRY_W, BTN_RETRY_H, "RETRY", 2, 0);
    draw_button(BTN_GMENU_X, BTN_GMENU_Y, BTN_GMENU_W, BTN_GMENU_H, "MENU", 2, 1);
    draw_text_plain_center(120, GO_Y + 200, "RETRY FROM CHECKPOINT", 1, 0x9fc9d6u);
}

static void draw_done_view(int all_done)
{
    draw_world();
    blend_rect(0, 0, FB_W, FB_H, 0x032b3eu, 150);
    draw_card(LD_X, LD_Y, LD_W, LD_H);
    if (!all_done) {
        char t[TXT_MAX];
        fmt_join_num(t, "LEVEL ", (unsigned)(s_level + 1), "");
        draw_text_center(120, LD_Y + 16, t, 3, 0xffffffu, 0x03141fu);
        draw_text_center(120, LD_Y + 48, "COMPLETE!", 2, 0xfff3a0u, 0x03141fu);
    } else {
        draw_text_center(120, LD_Y + 16, "ALL DONE!", 3, 0xffffffu, 0x03141fu);
        draw_text_plain_center(120, LD_Y + 48, "YOU CLEARED ALL 11 LEVELS", 1, 0xfff3a0u);
    }
    fill_rect(LD_X + 24, LD_Y + 74, LD_W - 48, 1, 0x1e6a83u);
    char st[TXT_MAX];
    fmt_join_num(st, "GLASS ", (unsigned)s_glass_level, "");
    draw_text_center(120, LD_Y + 84, st, 2, 0xffffffu, 0x03141fu);
    fmt_join_num(st, "CRYSTALS ", (unsigned)s_crystals_level, "");
    draw_text_center(120, LD_Y + 104, st, 2, 0x9fe6f4u, 0x03141fu);
    fmt_join_num(st, "BALLS ", (unsigned)s_balls, "");
    draw_text_center(120, LD_Y + 124, st, 2, 0xfff2b0u, 0x03141fu);
    draw_button(BTN_CONT_X, BTN_CONT_Y, BTN_CONT_W, BTN_CONT_H, "CONTINUE", 2, 0);
    draw_text_plain_center(120, LD_Y + 212, all_done ? "TAP TO START AGAIN" : "TAP TO CONTINUE", 1, 0x9fc9d6u);
}

static void draw_frame(void)
{
    s_fb = hb_raw_fb();
    if (s_state == ST_TITLE) draw_title();
    else if (s_state == ST_PLAY) draw_play_view();
    else if (s_state == ST_PAUSE) draw_pause_view();
    else if (s_state == ST_CRASH) draw_crash_view();
    else if (s_state == ST_OVER) draw_over_view();
    else if (s_state == ST_LEVEL_DONE) draw_done_view(0);
    else draw_done_view(1);
}

/* -------------------------------------------------------------- touch ----- */
static int in_box(int x, int y, int bx, int by, int bw, int bh)
{
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static int pause_hit(int x, int y)
{
    return x >= 200 && y < HUD_H;
}

static void handle_touch(const hb_spoint_t *t)
{
    int down = t->down ? 1 : 0;
    int x = clamp_i(t->x, 0, FB_W - 1);
    int y = clamp_i(t->y, 0, FB_H - 1);

    if (down && !s_prev_down) {
        s_press_x = x; s_press_y = y; s_press_state = s_state;
        if (s_state == ST_PLAY) {
            if (pause_hit(x, y)) {
                s_pause_pressed = 1;
            } else {
                s_trigger = 1;
                s_fire_cd = 0.0f;
                s_drag_active = 1;
                s_drag_last_x = x; s_drag_last_y = y;
                if (s_balls <= 0 && s_banner_left <= 0.0f)
                    banner_set("OUT OF BALLS!", "DO NOT LET GLASS HIT YOU", 1.4f);
            }
        }
    } else if (!down && s_prev_down) {
        int px = s_press_x, py = s_press_y;
        if (s_state == ST_PLAY) {
            s_trigger = 0; s_drag_active = 0; s_fire_cd = 0.0f;
            if (s_pause_pressed) {
                if (pause_hit(px, py) && pause_hit(x, y)) {
                    s_state = ST_PAUSE;
                    s_pause_at = s_anim_ms;
                }
                s_pause_pressed = 0;
            }
        } else if (s_press_state == s_state) {
            if (s_state == ST_TITLE) {
                int has_prog = (s_prog_level > 0 || s_prog_room > 0);
                if (has_prog && in_box(px, py, TITLE_NEW_X, TITLE_NEW_Y,
                                       TITLE_NEW_W, TITLE_NEW_H)) {
                    start_new_game();
                } else {
                    start_from_title();
                }
            } else if (s_state == ST_PAUSE) {
                if (s_anim_ms - s_pause_at >= PAUSE_LOCK_MS) {
                    if (in_box(px, py, BTN_RESUME_X, BTN_RESUME_Y,
                               BTN_RESUME_W, BTN_RESUME_H)) {
                        s_state = ST_PLAY;
                        aim_reset();
                        s_trigger = 0; s_fire_cd = 0.0f; s_drag_active = 0;
                    } else if (in_box(px, py, BTN_RESTART_X, BTN_RESTART_Y,
                                      BTN_RESTART_W, BTN_RESTART_H)) {
                        retry_checkpoint();
                    } else if (in_box(px, py, BTN_MENU_X, BTN_MENU_Y,
                                      BTN_MENU_W, BTN_MENU_H)) {
                        s_state = ST_TITLE;
                        s_trigger = 0; s_drag_active = 0; s_banner_left = 0.0f;
                    }
                }
            } else if (s_state == ST_OVER) {
                if (s_anim_ms - s_over_at >= OVER_LOCK_MS) {
                    if (in_box(px, py, BTN_RETRY_X, BTN_RETRY_Y,
                               BTN_RETRY_W, BTN_RETRY_H)) {
                        retry_checkpoint();
                    } else if (in_box(px, py, BTN_GMENU_X, BTN_GMENU_Y,
                                      BTN_GMENU_W, BTN_GMENU_H)) {
                        s_state = ST_TITLE;
                        s_banner_left = 0.0f;
                    }
                }
            } else if (s_state == ST_LEVEL_DONE) {
                if (s_anim_ms - s_done_at >= OVER_LOCK_MS) {
                    int next = s_level + 1;
                    if (next >= LEVEL_COUNT) next = 0;
                    begin_room(next, 0, s_cp_balls, BAN_LEVEL);
                }
            } else if (s_state == ST_ALL_DONE) {
                if (s_anim_ms - s_done_at >= OVER_LOCK_MS) start_new_game();
            }
        }
    }
    s_prev_down = down;
}

/* ----------------------------------------------------------- raw surface -- */
void hb_raw_init(int w, int h)
{
    (void)w; (void)h;
    s_fb = hb_raw_fb();
    s_anim_ms = 0;
    s_last_ms = hb_time_uptime_ms();
    s_prev_down = 0;
    s_press_x = s_press_y = 0;
    s_press_state = ST_TITLE;

    s_level = 0; s_room = 0; s_balls = START_BALLS;
    s_travel = 0.0f; s_speed = 3.0f;
    s_room_spawned = 0; s_next_wall_spawn = 0.0f;
    s_glass_level = 0; s_crystals_level = 0; s_shots_fired = 0;
    s_cp_level = 0; s_cp_room = 0; s_cp_balls = START_BALLS;
    s_cp_glass = 0; s_cp_crystals = 0;

    for (int i = 0; i < MAX_WALLS; i++) s_walls[i].active = 0;
    for (int i = 0; i < MAX_PARTS; i++) s_parts[i].life = 0.0f;
    for (int i = 0; i < MAX_POPS; i++) s_pops[i].life = 0.0f;
    s_shot_count = 0;

    s_aim_x = AIM_CENTER_X; s_aim_y = AIM_CENTER_Y;
    s_drag_dx = 0.0f; s_drag_dy = 0.0f;
    s_base0 = 0; s_base1 = 0;
    s_fire_cd = 0.0f; s_trigger = 0; s_pause_pressed = 0;
    s_drag_active = 0; s_drag_last_x = 0; s_drag_last_y = 0;
    s_ball_flash_t = 0.0f; s_reticle_pulse = 0.0f;
    s_banner_left = 0.0f; s_banner_title[0] = 0; s_banner_sub[0] = 0;
    s_flash_t = 0.0f; s_flash_dur = 0.0f;
    s_bg_valid = 0; s_bg_theme = -1;
    s_crash_t = 0.0f; s_shake = 0.0f; s_shake_x = 0.0f; s_shake_y = 0.0f;
    s_over_at = 0; s_done_at = 0; s_pause_at = 0;
    s_sfx_ok = 0; s_sfx_wait = 0.0f; s_sfx_pending = -1;
    s_rng = 0x1234567u;

    load_progress_file();
    sfx_init();
    set_theme(s_prog_level);
    s_state = ST_TITLE;
}

void hb_raw_frame(const hb_spoint_t *t)
{
    handle_touch(t);
    uint32_t now = hb_time_uptime_ms();
    uint32_t dt_ms = now - s_last_ms;
    s_last_ms = now;
    if (dt_ms > 50u) dt_ms = 50u;
    s_anim_ms += dt_ms;
    float dt = (float)dt_ms * 0.001f;
    sfx_advance(dt);

    if (s_state == ST_PLAY) {
        update_play(dt, t);
    } else if (s_state == ST_CRASH) {
        s_crash_t += dt;
        if (s_flash_t > 0.0f) { s_flash_t -= dt; if (s_flash_t < 0.0f) s_flash_t = 0.0f; }
        update_fx(dt);
        if (s_crash_t >= CRASH_TIME) {
            s_state = ST_OVER;
            s_over_at = s_anim_ms;
            s_flash_t = 0.0f;
        }
    } else if (s_state == ST_OVER || s_state == ST_LEVEL_DONE || s_state == ST_ALL_DONE) {
        update_fx(dt);
    }
    draw_frame();
}

/* ------------------------------------------------------------- test API --- */
#ifdef SMASHHIT_TEST
static Wall *test_wall_by_index(int idx)
{
    int k = 0;
    for (int i = 0; i < MAX_WALLS; i++) {
        if (!s_walls[i].active) continue;
        if (k == idx) return &s_walls[i];
        k++;
    }
    return 0;
}
int sh_test_state(void) { return s_state; }
int sh_test_level(void) { return s_level; }
int sh_test_room(void) { return s_room; }
int sh_test_balls(void) { return s_balls; }
int sh_test_glass(void) { return s_glass_level; }
int sh_test_crystals(void) { return s_crystals_level; }
int sh_test_shots_fired(void) { return s_shots_fired; }
float sh_test_travel(void) { return s_travel; }
float sh_test_speed(void) { return s_speed; }
float sh_test_aim_x(void) { return s_aim_x; }
float sh_test_aim_y(void) { return s_aim_y; }
int sh_test_banner_active(void) { return s_banner_left > 0.0f ? 1 : 0; }
void sh_test_progress_mem(int *level, int *room, int *balls)
{
    *level = s_prog_level; *room = s_prog_room; *balls = s_prog_balls;
}
void sh_test_checkpoint(int *level, int *room, int *balls)
{
    *level = s_cp_level; *room = s_cp_room; *balls = s_cp_balls;
}
int sh_test_wall_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_WALLS; i++) if (s_walls[i].active) n++;
    return n;
}
int sh_test_wall_info(int idx, int *pattern, int *ncols, int *pane_mask,
                      int *cry_mask, int *room, int *idx_in_room, float *z)
{
    Wall *w = test_wall_by_index(idx);
    if (!w) return 0;
    *pattern = w->pattern_id; *ncols = w->ncols;
    *pane_mask = w->pane_alive; *cry_mask = w->cry_alive;
    *room = w->room; *idx_in_room = w->idx_in_room; *z = w->z;
    return 1;
}
int sh_test_pane_center(int idx, int col, int *x, int *y)
{
    Wall *w = test_wall_by_index(idx);
    if (!w || col < 0 || col >= w->ncols) return 0;
    float sx, sy, sw, sh;
    wall_pane_screen_rect(w, col, &sx, &sy, &sw, &sh);
    *x = iround(sx + sw * 0.5f);
    *y = iround(sy + sh * 0.5f);
    return 1;
}
int sh_test_crystal_center(int idx, int k, int *x, int *y)
{
    Wall *w = test_wall_by_index(idx);
    if (!w) return 0;
    const WallPattern *pat = &PATTERNS[w->pattern_id];
    if (k < 0 || k >= pat->ncrys) return 0;
    float cx, cy, cr;
    wall_crystal_screen(w, k, &cx, &cy, &cr);
    *x = iround(cx); *y = iround(cy);
    return 1;
}
void sh_test_reset_scene(void)
{
    for (int i = 0; i < MAX_WALLS; i++) s_walls[i].active = 0;
    for (int i = 0; i < MAX_PARTS; i++) s_parts[i].life = 0.0f;
    for (int i = 0; i < MAX_POPS; i++) s_pops[i].life = 0.0f;
    s_shot_count = 0;
    s_travel = 0.0f;
    s_room_spawned = WALLS_PER_ROOM;
    s_next_wall_spawn = 0.0f;
    s_banner_left = 0.0f;
    s_trigger = 0; s_fire_cd = 0.0f; s_drag_active = 0;
}
void sh_test_add_wall(int pattern_id, float z)
{
    spawn_wall_pattern(pattern_id, z, 0, 0);
    s_room_spawned = WALLS_PER_ROOM;
    s_next_wall_spawn = 0.0f;
}
void sh_test_set_balls(int n) { s_balls = clamp_i(n, 0, MAX_BALLS); }
void sh_test_set_aim(float x, float y)
{
    x = clamp_f(x, AIM_MIN_X, AIM_MAX_X);
    y = clamp_f(y, AIM_MIN_Y, AIM_MAX_Y);
    s_drag_dx = x - AIM_CENTER_X;
    s_drag_dy = y - AIM_CENTER_Y;
    s_aim_x = x; s_aim_y = y;
}
void sh_test_reset_aim(void) { aim_reset(); }
void sh_test_clear_wall(int idx)
{
    Wall *w = test_wall_by_index(idx);
    if (w) { w->pane_alive = 0; w->cry_alive = 0; }
}
void sh_test_clear_all_walls(void)
{
    for (int i = 0; i < MAX_WALLS; i++) {
        if (!s_walls[i].active) continue;
        s_walls[i].pane_alive = 0;
        s_walls[i].cry_alive = 0;
    }
}
void sh_test_jump_room(int level, int room, int balls)
{
    s_cp_glass = 0; s_cp_crystals = 0;
    begin_room(level, room, balls, BAN_LEVEL);
}
#endif

