/*
 * badpiggies — a simplified Bad Piggies style cart builder for iPod nano 7.
 *
 * RAW_SURFACE game: no LVGL. Build a cart from wheels, balloons and soda
 * bottles around the pig, then send it rolling, gliding and fizzing across
 * gaps to the cake. Progress is saved under /Data/BadPiggies. Six short WAV
 * effects (build, remove, run, fizz, win, fail) are stored in the app and
 * copied to /Data/BadPiggies on first launch.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "sfx_data.h"

#define FB_W        240
#define FB_H        432
#define RUN_TOP     28
#define DATA_DIR    "/Data/BadPiggies"
#define PROGRESS_PATH DATA_DIR "/progress"

/* Build grid and world cell size. */
#define GRID_C      5
#define GRID_R      4
#define PIG_C       2
#define PIG_R       2
#define CELL        18.0f

/* Build screen geometry. */
#define GX0         45
#define GY0         62
#define GCELL       30
#define PAL_Y       204
#define PAL_W       68
#define PAL_H       74
#define PAL_X0      12
#define PAL_STEP    74
#define GO_X        20
#define GO_Y        316
#define GO_W        128
#define GO_H        46
#define CLR_X       156
#define CLR_W       64
#define STOP_X      180
#define STOP_Y      0
#define STOP_W      60
#define STOP_H      30

/* Physics tuning. */
#define GRAV            340.0f
#define LIFT            150.0f
#define WHEEL_BASE      78.0f
#define WHEEL_PER       26.0f
#define WHEEL_ACCEL     280.0f
#define WHEEL_BRAKE     200.0f
#define NO_WHEEL_FRICT  260.0f
#define AIR_DRAG        0.15f
#define BOOST_ACCEL     700.0f
#define BOOST_TIME      0.65f
#define MAX_VX          230.0f
#define MAX_FALL        280.0f
#define CLIMB_TOL       18.0f
#define WATER_Y         304.0f

enum { ST_TITLE, ST_BUILD, ST_RUN, ST_WIN, ST_FAIL };
enum { PART_NONE, PART_WHEEL, PART_BALLOON, PART_BOTTLE };
enum { FAIL_SPLASH, FAIL_STUCK };
enum { TAP_MAX = 12 };

/* ------------------------------------------------------------- font 5x7 --- */
static const uint8_t FONT5X7[38][7] = {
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
};

/* --------------------------------------------------------------- levels --- */
typedef struct { float x, y, w, h; } Rect;

typedef struct {
    const char *name;
    const char *hint;
    int wheels, balloons, bottles;
    float width;
    int nplat;
    Rect plat[4];
    float goal_x, goal_y;
    float start_x;
} Level;

#define LEVEL_COUNT 4

static const Level LEVELS[LEVEL_COUNT] = {
    {
        "FIRST ROLL", "ATTACH WHEELS AND GO!",
        2, 0, 0, 540.0f, 2,
        { { 0, 240, 250, 170 }, { 284, 246, 256, 164 } },
        430.0f, 246.0f, 24.0f
    },
    {
        "THE GAP", "TAP AT THE GAP TO FIZZ!",
        2, 1, 1, 640.0f, 2,
        { { 0, 240, 260, 170 }, { 404, 244, 236, 166 } },
        560.0f, 244.0f, 24.0f
    },
    {
        "DOUBLE GAP", "FIZZ AT BOTH GAPS!",
        2, 1, 2, 900.0f, 3,
        { { 0, 240, 210, 170 }, { 336, 246, 150, 164 }, { 636, 252, 250, 158 } },
        790.0f, 252.0f, 24.0f
    },
    {
        "BALLOON GLIDE", "TAP TO FIZZ AND GLIDE!",
        2, 2, 1, 840.0f, 2,
        { { 0, 200, 210, 204 }, { 510, 280, 280, 124 } },
        730.0f, 280.0f, 24.0f
    },
};

/* ----------------------------------------------------------- game state --- */
typedef struct {
    float x, y, vx, vy;
    float boost_t, dist, run_t, stuck_t;
    int w, h, min_c, max_c, min_r, max_r;
    int wheels, balloons, bottles, fizz, on_ground;
} RunState;

static uint32_t *s_fb;
static int s_state = ST_TITLE;
static uint32_t s_anim_ms, s_last_ms;

static uint8_t s_parts[GRID_R][GRID_C];
static int s_left[4];
static int s_sel;
static int s_level, s_progress;
static const char *s_msg;
static uint32_t s_msg_until;

static RunState s_run;
static float s_cam_x;
static int s_fail_cause;

static int s_prev_down, s_press_x, s_press_y;

static const int VEC8[8][2] = {
    { 100, 0 }, { 71, 71 }, { 0, 100 }, { -71, 71 },
    { -100, 0 }, { -71, -71 }, { 0, -100 }, { 71, -71 },
};

static int iround(float v) { return (int)(v >= 0.0f ? v + 0.5f : v - 0.5f); }
static int iabs(int v) { return v < 0 ? -v : v; }

static void append_str(char *dst, int *n, const char *src)
{
    while (*src) dst[(*n)++] = *src++;
    dst[*n] = 0;
}

static void itoa_u(int v, char *out)
{
    char tmp[12];
    int n = 0;
    unsigned u = v < 0 ? 0u : (unsigned)v;
    if (u == 0) { out[0] = '0'; out[1] = 0; return; }
    while (u) { tmp[n++] = (char)('0' + u % 10u); u /= 10u; }
    for (int i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    out[n] = 0;
}

static void fmt_level(char *out, int level, const char *tail)
{
    int n = 0;
    append_str(out, &n, "LEVEL ");
    char num[8];
    itoa_u(level, num);
    append_str(out, &n, num);
    append_str(out, &n, tail);
}

/* --------------------------------------------------------- pixel helpers --- */
static void put_px(int x, int y, uint32_t c)
{
    if ((unsigned)x >= (unsigned)FB_W || (unsigned)y >= (unsigned)FB_H) return;
    s_fb[y * FB_W + x] = c | 0xff000000u;
}

static void fill_rect(int x, int y, int w, int h, uint32_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0) return;
    c |= 0xff000000u;
    for (int yy = y; yy < y + h; yy++) {
        uint32_t *row = s_fb + yy * FB_W + x;
        for (int xx = 0; xx < w; xx++) row[xx] = c;
    }
}

static void blend_rect(int x, int y, int w, int h, uint32_t c, int a)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0 || a <= 0) return;
    if (a > 255) a = 255;
    int sr = (c >> 16) & 255, sg = (c >> 8) & 255, sb = c & 255;
    for (int yy = y; yy < y + h; yy++) {
        uint32_t *row = s_fb + yy * FB_W + x;
        for (int xx = 0; xx < w; xx++) {
            uint32_t d = row[xx];
            int dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;
            int r = (sr * a + dr * (255 - a)) / 255;
            int g = (sg * a + dg * (255 - a)) / 255;
            int b = (sb * a + db * (255 - a)) / 255;
            row[xx] = 0xff000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
}

static uint32_t shade_col(uint32_t c, int pct)
{
    int r = (int)((c >> 16) & 255u) * pct / 100;
    int g = (int)((c >> 8) & 255u) * pct / 100;
    int b = (int)(c & 255u) * pct / 100;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static uint32_t mix_col(uint32_t a, uint32_t b, int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int r = (int)((a >> 16) & 255u) * (100 - pct) / 100 + (int)((b >> 16) & 255u) * pct / 100;
    int g = (int)((a >> 8) & 255u) * (100 - pct) / 100 + (int)((b >> 8) & 255u) * pct / 100;
    int bl = (int)(a & 255u) * (100 - pct) / 100 + (int)(b & 255u) * pct / 100;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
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

static void fill_ellipse(int cx, int cy, int rx, int ry, uint32_t c)
{
    if (rx <= 0 || ry <= 0) return;
    int ry2 = ry * ry;
    uint32_t rx2 = (uint32_t)(rx * rx);
    for (int dy = -ry; dy <= ry; dy++) {
        int rem = ry2 - dy * dy;
        int half = isqrt_u32(((uint32_t)rem * rx2) / (uint32_t)ry2);
        fill_rect(cx - half, cy + dy, half * 2 + 1, 1, c);
    }
}

static void fill_round_rect(int x, int y, int w, int h, int r, uint32_t c)
{
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) { fill_rect(x, y, w, h, c); return; }
    int r2 = r * r;
    for (int row = 0; row < h; row++) {
        int inset = 0;
        if (row < r) {
            int dy = r - 1 - row;
            inset = r - isqrt_u32((uint32_t)(r2 - dy * dy));
        } else if (row >= h - r) {
            int dy = row - (h - r);
            inset = r - isqrt_u32((uint32_t)(r2 - dy * dy));
        }
        fill_rect(x + inset, y + row, w - inset * 2, 1, c);
    }
}

static void draw_line(int x0, int y0, int x1, int y1, uint32_t c)
{
    int dx = iabs(x1 - x0), dy = -iabs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put_px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void blend_round_shadow(int x, int y, int w, int h, uint32_t c, int a)
{
    blend_rect(x + 4, y + 4, w - 8, h - 8, c, a);
    blend_rect(x, y + 4, w, h - 8, c, a);
    blend_rect(x + 4, y, w - 8, h, c, a);
}

/* --------------------------------------------------------------- text ----- */
static int glyph_index(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '0' && c <= '9') return 26 + (c - '0');
    if (c == '-') return 36;
    if (c == '!') return 37;
    return -1;
}

static int text_w(const char *s, int scale)
{
    int n = 0;
    while (s[n]) n++;
    return n > 0 ? n * 6 * scale - scale : 0;
}

static void draw_text(int x, int y, const char *s, int scale, uint32_t col)
{
    for (; *s; s++, x += 6 * scale) {
        int gi = glyph_index(*s);
        if (gi < 0) continue;
        const uint8_t *g = FONT5X7[gi];
        for (int r = 0; r < 7; r++) {
            uint8_t bits = g[r];
            for (int c = 0; c < 5; c++) {
                if (!(bits & (0x10u >> c))) continue;
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++)
                        put_px(x + c * scale + sx, y + r * scale + sy, col);
            }
        }
    }
}

static void draw_text_sh(int x, int y, const char *s, int scale, uint32_t col,
                         uint32_t shadow)
{
    draw_text(x + scale, y + scale, s, scale, shadow);
    draw_text(x, y, s, scale, col);
}

static void draw_text_center(int cx, int y, const char *s, int scale,
                             uint32_t col, uint32_t shadow)
{
    int w = text_w(s, scale);
    draw_text_sh(cx - w / 2, y, s, scale, col, shadow);
}

static void draw_text_plain_center(int cx, int y, const char *s, int scale,
                                   uint32_t col)
{
    int w = text_w(s, scale);
    draw_text(cx - w / 2, y, s, scale, col);
}

/* ------------------------------------------------------------- storage ---- */
static void load_progress(void)
{
    uint32_t v = 0;
    if (hb_fs_read(PROGRESS_PATH, &v, (uint32_t)sizeof v) == (uint32_t)sizeof v &&
        v < (uint32_t)LEVEL_COUNT)
        s_progress = (int)v;
    else
        s_progress = 0;
}

static void save_progress(void)
{
    uint32_t v = (uint32_t)s_progress;
    hb_fs_mkdir(DATA_DIR);
    hb_fs_write(PROGRESS_PATH, &v, (uint32_t)sizeof v);
}

/* --------------------------------------------------------------- sound ---- */
/* WAV lengths: build 0.075 s, remove 0.09 s, run 0.27 s, fizz 0.31 s,
   win 0.41 s, fail 0.36 s. The wait time is longer than each sound, so the
   SDK single-shot player is never reused while a sound is still playing. */
enum { SFX_BUILD, SFX_REMOVE, SFX_RUN, SFX_FIZZ, SFX_WIN, SFX_FAIL, SFX_COUNT };

static const struct {
    const char *path;
    const uint8_t *wav;
    uint32_t size;
    float wait;
    uint32_t volume;
} SFX_FILES[SFX_COUNT] = {
    { DATA_DIR "/build.wav",  SFX_BUILD_WAV,  (uint32_t)sizeof SFX_BUILD_WAV,  0.095f, 0x2c00u },
    { DATA_DIR "/remove.wav", SFX_REMOVE_WAV, (uint32_t)sizeof SFX_REMOVE_WAV, 0.110f, 0x2800u },
    { DATA_DIR "/run.wav",    SFX_RUN_WAV,    (uint32_t)sizeof SFX_RUN_WAV,    0.290f, 0x2c00u },
    { DATA_DIR "/fizz.wav",   SFX_FIZZ_WAV,   (uint32_t)sizeof SFX_FIZZ_WAV,   0.330f, 0x3400u },
    { DATA_DIR "/win.wav",    SFX_WIN_WAV,    (uint32_t)sizeof SFX_WIN_WAV,    0.430f, 0x3800u },
    { DATA_DIR "/fail.wav",   SFX_FAIL_WAV,   (uint32_t)sizeof SFX_FAIL_WAV,   0.380f, 0x3400u },
};

static uint8_t s_sfx_ok;
static float s_sfx_wait;
static int s_sfx_pending = -1;

static void sfx_init(void)
{
    s_sfx_ok = 0;
    s_sfx_wait = 0.0f;
    s_sfx_pending = -1;
    hb_fs_mkdir(DATA_DIR);
    for (int i = 0; i < SFX_COUNT; i++) {
        if (hb_fs_size(SFX_FILES[i].path) == SFX_FILES[i].size ||
            hb_fs_write(SFX_FILES[i].path, SFX_FILES[i].wav, SFX_FILES[i].size))
            s_sfx_ok |= (uint8_t)(1u << i);
    }
}

static void sfx_start(int id)
{
    if (hb_audio_play_wav_main(SFX_FILES[id].path, SFX_FILES[id].volume))
        s_sfx_wait = SFX_FILES[id].wait;
}

static void sfx_play(int id)
{
    if (!(s_sfx_ok & (uint8_t)(1u << id))) return;
    if (s_sfx_wait > 0.0f) {
        /* Keep a win or fail jingle if a run sound is still playing. */
        if (id == SFX_WIN || id == SFX_FAIL) s_sfx_pending = id;
        return;
    }
    sfx_start(id);
}

static void sfx_advance(float dt)
{
    if (s_sfx_wait > 0.0f) {
        s_sfx_wait -= dt;
        if (s_sfx_wait < 0.0f) s_sfx_wait = 0.0f;
    }
    if (s_sfx_wait <= 0.0f && s_sfx_pending >= 0) {
        int id = s_sfx_pending;
        s_sfx_pending = -1;
        sfx_start(id);
    }
}

/* ------------------------------------------------------------- messages --- */
static void set_msg(const char *m)
{
    s_msg = m;
    s_msg_until = s_anim_ms + 1800u;
}

static void clear_msg(void)
{
    s_msg = 0;
    s_msg_until = 0;
}

static int msg_active(void)
{
    return s_msg && s_anim_ms < s_msg_until;
}

/* -------------------------------------------------------------- build ----- */
static int in_grid(int c, int r)
{
    return c >= 0 && c < GRID_C && r >= 0 && r < GRID_R;
}

static int cell_occ(int c, int r)
{
    if (c == PIG_C && r == PIG_R && in_grid(c, r)) return 1;
    return in_grid(c, r) && s_parts[r][c] != PART_NONE;
}

static void clear_parts(void)
{
    const Level *lv = &LEVELS[s_level];
    for (int r = 0; r < GRID_R; r++)
        for (int c = 0; c < GRID_C; c++)
            s_parts[r][c] = PART_NONE;
    s_left[PART_WHEEL] = lv->wheels;
    s_left[PART_BALLOON] = lv->balloons;
    s_left[PART_BOTTLE] = lv->bottles;
    clear_msg();
}

static void load_level(int idx)
{
    if (idx < 0) idx = 0;
    if (idx >= LEVEL_COUNT) idx = LEVEL_COUNT - 1;
    s_level = idx;
    clear_parts();
    s_sel = PART_NONE;
    s_fail_cause = FAIL_SPLASH;
    s_state = ST_BUILD;
}

static int adjacent_to_build(int c, int r)
{
    static const int dc[4] = { 1, -1, 0, 0 };
    static const int dr[4] = { 0, 0, 1, -1 };
    for (int i = 0; i < 4; i++) {
        int nc = c + dc[i], nr = r + dr[i];
        if (in_grid(nc, nr) && cell_occ(nc, nr)) return 1;
    }
    return 0;
}

static int can_remove(int sc, int sr)
{
    int vis[GRID_R][GRID_C];
    int stc[GRID_C * GRID_R], str[GRID_R * GRID_C];
    int top = 0, seen = 0, total = 0;
    for (int r = 0; r < GRID_R; r++)
        for (int c = 0; c < GRID_C; c++) {
            vis[r][c] = 0;
            if (cell_occ(c, r) && !(c == sc && r == sr)) total++;
        }
    vis[PIG_R][PIG_C] = 1;
    stc[top] = PIG_C;
    str[top] = PIG_R;
    top++;
    static const int dc[4] = { 1, -1, 0, 0 };
    static const int dr[4] = { 0, 0, 1, -1 };
    while (top > 0) {
        top--;
        int c = stc[top], r = str[top];
        seen++;
        for (int i = 0; i < 4; i++) {
            int nc = c + dc[i], nr = r + dr[i];
            if (!in_grid(nc, nr) || vis[nr][nc]) continue;
            if (nc == sc && nr == sr) continue;
            if (!cell_occ(nc, nr)) continue;
            vis[nr][nc] = 1;
            stc[top] = nc;
            str[top] = nr;
            top++;
        }
    }
    return seen == total;
}

static void grid_click(int c, int r)
{
    if (!in_grid(c, r)) return;
    if (c == PIG_C && r == PIG_R) {
        set_msg("THAT CELL IS THE PIG");
        return;
    }
    if (s_parts[r][c] != PART_NONE) {
        if (can_remove(c, r)) {
            s_left[s_parts[r][c]]++;
            s_parts[r][c] = PART_NONE;
            clear_msg();
            sfx_play(SFX_REMOVE);
        } else {
            set_msg("PART SUPPORTS OTHERS");
        }
        return;
    }
    if (s_sel == PART_NONE) {
        set_msg("PICK A PART FIRST");
        return;
    }
    if (s_left[s_sel] <= 0) {
        set_msg("NO PARTS LEFT");
        return;
    }
    if (!adjacent_to_build(c, r)) {
        set_msg("MUST TOUCH PIG OR PART");
        return;
    }
    s_parts[r][c] = (uint8_t)s_sel;
    s_left[s_sel]--;
    if (s_left[s_sel] <= 0) s_sel = PART_NONE;
    clear_msg();
    sfx_play(SFX_BUILD);
}

/* -------------------------------------------------------------- physics --- */
static void compute_shape(RunState *r)
{
    int min_c = GRID_C, max_c = -1, min_r = GRID_R, max_r = -1;
    for (int rr = 0; rr < GRID_R; rr++)
        for (int cc = 0; cc < GRID_C; cc++) {
            if (!cell_occ(cc, rr)) continue;
            if (cc < min_c) min_c = cc;
            if (cc > max_c) max_c = cc;
            if (rr < min_r) min_r = rr;
            if (rr > max_r) max_r = rr;
        }
    r->min_c = min_c;
    r->max_c = max_c;
    r->min_r = min_r;
    r->max_r = max_r;
    r->w = (max_c - min_c + 1) * (int)CELL;
    r->h = (max_r - min_r + 1) * (int)CELL;
    r->wheels = r->balloons = r->bottles = 0;
    for (int rr = 0; rr < GRID_R; rr++)
        for (int cc = 0; cc < GRID_C; cc++) {
            int k = s_parts[rr][cc];
            if (k == PART_WHEEL) r->wheels++;
            else if (k == PART_BALLOON) r->balloons++;
            else if (k == PART_BOTTLE) r->bottles++;
        }
}

static int overlap(float x, float y, float w, float h, const Rect *p)
{
    return x < p->x + p->w && x + w > p->x && y < p->y + p->h && y + h > p->y;
}

static void start_run(void)
{
    RunState *r = &s_run;
    const Level *lv = &LEVELS[s_level];
    r->x = lv->start_x;
    r->vx = r->vy = 0.0f;
    r->boost_t = 0.0f;
    r->dist = 0.0f;
    r->run_t = 0.0f;
    r->stuck_t = 0.0f;
    compute_shape(r);
    r->y = lv->plat[0].y - (float)r->h;
    r->fizz = r->bottles;
    r->on_ground = 1;
    s_cam_x = 0.0f;
    float pigx = r->x + (float)(PIG_C - r->min_c) * CELL;
    float target = pigx - 86.0f;
    if (target < 0.0f) target = 0.0f;
    float maxc = lv->width - (float)FB_W;
    if (maxc < 0.0f) maxc = 0.0f;
    if (target > maxc) target = maxc;
    s_cam_x = target;
    s_fail_cause = FAIL_SPLASH;
    s_state = ST_RUN;
    clear_msg();
    sfx_play(SFX_RUN);
}

static void use_bottle(void)
{
    if (s_state != ST_RUN) return;
    if (s_run.fizz > 0 && s_run.boost_t <= 0.0f) {
        s_run.fizz--;
        s_run.boost_t = BOOST_TIME;
        sfx_play(SFX_FIZZ);
    }
}

static void fail_run(int cause)
{
    if (s_state != ST_RUN) return;
    s_fail_cause = cause;
    s_state = ST_FAIL;
    sfx_play(SFX_FAIL);
}

static int next_level_idx(void)
{
    return (s_level == LEVEL_COUNT - 1) ? 0 : s_level + 1;
}

static void win_run(void)
{
    if (s_state != ST_RUN) return;
    s_state = ST_WIN;
    int next = next_level_idx();
    if (next != s_progress) {
        s_progress = next;
        save_progress();
    }
    sfx_play(SFX_WIN);
}

static void run_step(float dt)
{
    RunState *r = &s_run;
    const Level *lv = &LEVELS[s_level];
    r->run_t += dt;
    if (r->boost_t > 0.0f) {
        r->boost_t -= dt;
        if (r->boost_t < 0.0f) r->boost_t = 0.0f;
    }

    /* Forces. */
    r->vy += (GRAV - LIFT * (float)r->balloons) * dt;
    if (r->vy > MAX_FALL) r->vy = MAX_FALL;

    if (r->on_ground && r->wheels > 0) {
        float target = WHEEL_BASE + WHEEL_PER * (float)r->wheels;
        if (r->vx < target) {
            r->vx += WHEEL_ACCEL * dt;
            if (r->vx > target) r->vx = target;
        } else if (r->vx > target) {
            r->vx -= WHEEL_BRAKE * dt;
            if (r->vx < target) r->vx = target;
        }
    } else if (r->on_ground) {
        float f = NO_WHEEL_FRICT * dt;
        if (r->vx > f) r->vx -= f;
        else r->vx = 0.0f;
    } else {
        r->vx -= r->vx * AIR_DRAG * dt;
    }
    if (r->boost_t > 0.0f) {
        r->vx += BOOST_ACCEL * dt;
        if (r->vx > MAX_VX) r->vx = MAX_VX;
    }
    if (r->vx < 0.0f) r->vx = 0.0f;

    /* Move horizontally. Wheeled carts can climb a small ledge. */
    float nx = r->x + r->vx * dt;
    for (int pass = 0; pass < 3; pass++) {
        int hit = -1;
        for (int i = 0; i < lv->nplat; i++)
            if (overlap(nx, r->y, (float)r->w, (float)r->h, &lv->plat[i])) {
                hit = i;
                break;
            }
        if (hit < 0) break;
        const Rect *p = &lv->plat[hit];
        float bottom = r->y + (float)r->h;
        if (r->vx > 0.0f && r->wheels > 0 &&
            bottom - p->y > -CLIMB_TOL && bottom - p->y < CLIMB_TOL) {
            r->y = p->y - (float)r->h;
            r->vy = 0.0f;
            continue;
        }
        if (r->vx > 0.0f) { nx = p->x - (float)r->w; r->vx = 0.0f; }
        else if (r->vx < 0.0f) { nx = p->x + p->w; r->vx = 0.0f; }
        break;
    }
    r->x = nx;

    /* Move vertically. */
    float ny = r->y + r->vy * dt;
    for (int pass = 0; pass < 3; pass++) {
        int hit = -1;
        for (int i = 0; i < lv->nplat; i++)
            if (overlap(r->x, ny, (float)r->w, (float)r->h, &lv->plat[i])) {
                hit = i;
                break;
            }
        if (hit < 0) break;
        const Rect *p = &lv->plat[hit];
        if (r->vy > 0.0f) { ny = p->y - (float)r->h; r->vy = 0.0f; }
        else if (r->vy < 0.0f) { ny = p->y + p->h; r->vy = 0.0f; }
        else { ny = p->y - (float)r->h; break; }
    }
    r->y = ny;

    /* Ground support check. */
    r->on_ground = 0;
    float bottom = r->y + (float)r->h;
    for (int i = 0; i < lv->nplat; i++) {
        const Rect *p = &lv->plat[i];
        if (bottom >= p->y - 0.6f && bottom <= p->y + 0.6f &&
            r->x + (float)r->w > p->x && r->x < p->x + p->w) {
            r->on_ground = 1;
            break;
        }
    }
    if (r->wheels > 0) r->dist += r->vx * dt;

    /* Fall in the water. */
    if (r->y + (float)r->h > WATER_Y + 6.0f) {
        fail_run(FAIL_SPLASH);
        return;
    }

    /* Pig reaches cake. */
    float px = r->x + (float)(PIG_C - r->min_c) * CELL;
    float py = r->y + (float)(PIG_R - r->min_r) * CELL;
    if (px < lv->goal_x + 12.0f && px + CELL > lv->goal_x - 12.0f &&
        py < lv->goal_y && py + CELL > lv->goal_y - 26.0f) {
        win_run();
        return;
    }

    /* Stuck or too slow. */
    if (r->on_ground && r->vx < 6.0f && r->boost_t <= 0.0f)
        r->stuck_t += dt;
    else
        r->stuck_t = 0.0f;
    if (r->stuck_t > 2.0f || r->run_t > 18.0f) {
        fail_run(FAIL_STUCK);
        return;
    }
}

static void update_run(float dt)
{
    float remain = dt;
    while (remain > 0.0001f && s_state == ST_RUN) {
        float step = remain > 0.008f ? 0.008f : remain;
        run_step(step);
        remain -= step;
    }
    if (s_state == ST_RUN) {
        const Level *lv = &LEVELS[s_level];
        float pigx = s_run.x + (float)(PIG_C - s_run.min_c) * CELL + CELL * 0.5f;
        float target = pigx - 86.0f;
        float maxc = lv->width - (float)FB_W;
        if (maxc < 0.0f) maxc = 0.0f;
        if (target < 0.0f) target = 0.0f;
        if (target > maxc) target = maxc;
        float k = dt * 7.0f;
        if (k > 1.0f) k = 1.0f;
        s_cam_x += (target - s_cam_x) * k;
        if (s_cam_x < 0.0f) s_cam_x = 0.0f;
        if (s_cam_x > maxc) s_cam_x = maxc;
    }
}

/* --------------------------------------------------------------- art ------ */
static const char *part_name(int kind)
{
    if (kind == PART_WHEEL) return "WHEEL";
    if (kind == PART_BALLOON) return "BALLOON";
    if (kind == PART_BOTTLE) return "BOTTLE";
    return "";
}

static void draw_pig_art(int cx, int cy, int r)
{
    int ear_dx = r * 62 / 100;
    int ear_dy = r * 78 / 100;
    int ear_r = r * 34 / 100;
    if (ear_r < 2) ear_r = 2;
    /* ears */
    fill_ellipse(cx - ear_dx, cy - ear_dy, ear_r + 1, ear_r + 1, 0x3e7a28);
    fill_ellipse(cx + ear_dx, cy - ear_dy, ear_r + 1, ear_r + 1, 0x3e7a28);
    fill_ellipse(cx - ear_dx, cy - ear_dy, ear_r - 1, ear_r - 1, 0x7cc242);
    fill_ellipse(cx + ear_dx, cy - ear_dy, ear_r - 1, ear_r - 1, 0x7cc242);
    /* head */
    fill_ellipse(cx, cy + 1, r + 1, r, 0x3e7a28);
    fill_ellipse(cx, cy, r, r - 1, 0x7cc242);
    /* forehead light */
    int hl_rx = r * 30 / 100, hl_ry = r * 16 / 100;
    if (hl_rx < 1) hl_rx = 1;
    if (hl_ry < 1) hl_ry = 1;
    fill_ellipse(cx - r * 24 / 100, cy - r * 40 / 100, hl_rx, hl_ry, 0x9ade62);
    /* eyes */
    int eye_dx = r * 38 / 100;
    int eye_rx = r * 18 / 100, eye_ry = r * 22 / 100;
    if (eye_rx < 2) eye_rx = 2;
    if (eye_ry < 2) eye_ry = 2;
    fill_ellipse(cx - eye_dx, cy - r * 14 / 100, eye_rx, eye_ry, 0xfbfdf7);
    fill_ellipse(cx + eye_dx, cy - r * 14 / 100, eye_rx, eye_ry, 0xfbfdf7);
    int pup_r = r * 10 / 100;
    if (pup_r < 1) pup_r = 1;
    fill_ellipse(cx - eye_dx + r * 5 / 100, cy - r * 11 / 100, pup_r, pup_r + (r >= 18 ? 1 : 0), 0x1c2418);
    fill_ellipse(cx + eye_dx + r * 5 / 100, cy - r * 11 / 100, pup_r, pup_r + (r >= 18 ? 1 : 0), 0x1c2418);
    if (r >= 18) {
        put_px(cx - eye_dx + r * 2 / 100, cy - r * 16 / 100, 0xffffffu);
        put_px(cx + eye_dx + r * 2 / 100, cy - r * 16 / 100, 0xffffffu);
        /* brows */
        fill_rect(cx - eye_dx - r * 16 / 100, cy - r * 38 / 100, r * 28 / 100, r * 6 / 100 + 1, 0x3e7a28);
        fill_rect(cx + eye_dx - r * 12 / 100, cy - r * 38 / 100, r * 28 / 100, r * 6 / 100 + 1, 0x3e7a28);
    }
    /* snout */
    int sn_rx = r * 46 / 100, sn_ry = r * 34 / 100;
    if (sn_rx < 3) sn_rx = 3;
    if (sn_ry < 2) sn_ry = 2;
    int sn_y = cy + r * 32 / 100;
    fill_ellipse(cx, sn_y, sn_rx + 1, sn_ry + 1, 0x4f8f30);
    fill_ellipse(cx, sn_y, sn_rx, sn_ry, 0xa8e06a);
    int ns_rx = r * 8 / 100, ns_ry = r * 12 / 100;
    if (ns_rx < 1) ns_rx = 1;
    if (ns_ry < 2) ns_ry = 2;
    fill_ellipse(cx - r * 20 / 100, sn_y, ns_rx, ns_ry, 0x3f6f28);
    fill_ellipse(cx + r * 20 / 100, sn_y, ns_rx, ns_ry, 0x3f6f28);
    /* smile corners below snout */
    if (r >= 18) {
        int sy = cy + r * 72 / 100;
        fill_ellipse(cx - r * 28 / 100, sy, r * 9 / 100 + 1, r * 6 / 100 + 1, 0x3e7a28);
        fill_ellipse(cx + r * 28 / 100, sy, r * 9 / 100 + 1, r * 6 / 100 + 1, 0x3e7a28);
    }
}

static void draw_wheel_art(int cx, int cy, int r, int dir8)
{
    fill_ellipse(cx, cy, r + 1, r + 1, 0x12161d);
    fill_ellipse(cx, cy, r, r, 0x2a313d);
    fill_ellipse(cx, cy, r * 64 / 100, r * 64 / 100, 0x8e9aab);
    fill_ellipse(cx, cy, r * 34 / 100, r * 34 / 100, 0xd8dfe8);
    int d = dir8 & 7;
    int d2 = (d + 2) & 7;
    int ex = cx + VEC8[d][0] * r * 82 / 10000;
    int ey = cy + VEC8[d][1] * r * 82 / 10000;
    draw_line(cx - (ex - cx), cy - (ey - cy), ex, ey, 0x596575);
    int ex2 = cx + VEC8[d2][0] * r * 82 / 10000;
    int ey2 = cy + VEC8[d2][1] * r * 82 / 10000;
    draw_line(cx - (ex2 - cx), cy - (ey2 - cy), ex2, ey2, 0x596575);
    fill_ellipse(cx, cy, r * 16 / 100 + 1, r * 16 / 100 + 1, 0x39424f);
}

static void draw_balloon_art(int cx, int cy, int s, int bob)
{
    int rx = s * 28 / 100, ry = s * 33 / 100;
    if (rx < 4) rx = 4;
    if (ry < 5) ry = 5;
    int by = cy - s * 3 / 100 + bob;
    draw_line(cx, by + ry + 2, cx, cy + s * 40 / 100, 0x6e5a40);
    fill_ellipse(cx, by, rx + 1, ry + 1, 0x8e2525);
    fill_ellipse(cx, by, rx, ry, 0xe74b3e);
    fill_ellipse(cx - rx * 34 / 100, by - ry * 34 / 100, rx * 28 / 100 + 1, ry * 22 / 100 + 1, 0xffa197);
    fill_ellipse(cx + rx * 36 / 100, by + ry * 36 / 100, rx * 24 / 100 + 1, ry * 16 / 100 + 1, 0xc5342b);
    fill_rect(cx - 2, by + ry - 1, 4, 3, 0x8e2525);
}

static void draw_bottle_art(int cx, int cy, int s, int fizz)
{
    int bw = s * 70 / 100;
    int bh = s * 42 / 100;
    if (bh < 8) bh = 8;
    if (bw < 11) bw = 11;
    if (fizz) cx -= 1 + (int)((s_anim_ms / 60u) & 1u);
    int x0 = cx - bw / 2, y0 = cy - bh / 2;
    if (fizz) {
        /* white soda puffs trailing behind */
        for (int i = 0; i < 3; i++) {
            int off = 3 + i * (s * 14 / 100 + 2) + (int)((s_anim_ms / 70u + (uint32_t)i * 3u) % 4u);
            int py = cy - 2 + ((i & 1) ? 2 : -2) + (int)((s_anim_ms / 100u + (uint32_t)i) % 3u) - 1;
            int rr = (s * 10 / 100) - i;
            if (rr < 1) rr = 1;
            fill_ellipse(x0 - off, py, rr + 1, rr + 1, 0xd6f1ff);
            fill_ellipse(x0 - off, py, rr, rr, 0xffffff);
        }
    }
    fill_round_rect(x0, y0 + 1, bw, bh, bh / 2, 0x205e2c);
    fill_round_rect(x0 + 1, y0, bw - 2, bh - 2, (bh - 2) / 2, 0x43b154);
    fill_rect(x0 + 3, y0 + 1, bw - 10, 1, 0xa9ecb0);
    /* label */
    int lw = bw * 32 / 100;
    fill_rect(cx - lw / 2, y0 + 2, lw, bh - 5, 0xf3efd7);
    fill_rect(cx - lw / 2 + 1, y0 + 4, lw - 2, 1, 0xd94c3f);
    fill_rect(cx - lw / 2 + 1, y0 + bh - 5, lw - 2, 1, 0xd94c3f);
    /* neck and cap */
    fill_rect(x0 + bw - 2, cy - bh / 5 - 1, 3, bh * 2 / 5 + 2, 0x205e2c);
    fill_round_rect(x0 + bw, cy - bh / 4 - 1, 3, bh / 2 + 2, 1, 0xe1e8ec);
}

static void draw_cake_art(int cx, int base_y)
{
    fill_ellipse(cx, base_y - 1, 16, 3, 0xe6edf3);
    fill_ellipse(cx, base_y - 2, 12, 2, 0xcbd5de);
    fill_round_rect(cx - 12, base_y - 16, 24, 13, 3, 0xf6c66a);
    fill_rect(cx - 11, base_y - 9, 22, 2, 0xe75d78);
    fill_rect(cx - 11, base_y - 14, 22, 1, 0xffe3a3);
    fill_round_rect(cx - 11, base_y - 25, 22, 12, 4, 0xff9dba);
    fill_round_rect(cx - 11, base_y - 17, 4, 6, 2, 0xff9dba);
    fill_round_rect(cx - 2, base_y - 16, 4, 5, 2, 0xff9dba);
    fill_round_rect(cx + 7, base_y - 17, 4, 6, 2, 0xff9dba);
    fill_rect(cx - 8, base_y - 23, 3, 2, 0xffffff);
    fill_rect(cx + 1, base_y - 21, 3, 2, 0xfff2a8);
    fill_rect(cx + 5, base_y - 24, 2, 2, 0xffffff);
    fill_ellipse(cx, base_y - 28, 3, 3, 0xdc3434);
    put_px(cx - 1, base_y - 29, 0xffb0a8);
    draw_line(cx, base_y - 31, cx + 2, base_y - 35, 0x5e3b20);
}

static void draw_crate_tile(int x, int y, int sz)
{
    fill_round_rect(x + 1, y + 1, sz - 2, sz - 2, 2, 0xb3793d);
    fill_rect(x + 2, y + 2, sz - 4, 1, 0xd49b5a);
    fill_rect(x + 2, y + sz - 3, sz - 4, 1, 0x885828);
    fill_rect(x + 2, y + 3, 1, sz - 6, 0xc78c4c);
}

static void draw_part_icon(int kind, int cx, int cy, int s)
{
    if (kind == PART_WHEEL) draw_wheel_art(cx, cy, s * 38 / 100, 0);
    else if (kind == PART_BALLOON) draw_balloon_art(cx, cy, s, 0);
    else if (kind == PART_BOTTLE) draw_bottle_art(cx, cy, s, 0);
}

static void draw_cloud(int cx, int cy, int sc)
{
    fill_ellipse(cx, cy, 14 * sc, 6 * sc, 0xecf8ff);
    fill_ellipse(cx - 10 * sc, cy + 1 * sc, 9 * sc, 5 * sc, 0xecf8ff);
    fill_ellipse(cx + 11 * sc, cy + 1 * sc, 10 * sc, 5 * sc, 0xecf8ff);
    fill_ellipse(cx + 2 * sc, cy - 4 * sc, 9 * sc, 5 * sc, 0xf7fcff);
    fill_ellipse(cx, cy + 5 * sc, 16 * sc, 2 * sc, 0xd2eaf7);
}

/* ------------------------------------------------------------- backdrops -- */
static void draw_menu_bg(void)
{
    for (int i = 0; i < 10; i++) {
        uint32_t c = mix_col(0x3d93d6u, 0xc4e9f8u, i * 100 / 9);
        fill_rect(0, i * 37, FB_W, 38, c);
    }
    fill_ellipse(198, 56, 20, 20, 0xffe9a0);
    fill_ellipse(198, 56, 14, 14, 0xffd23f);
    fill_ellipse(193, 51, 5, 5, 0xfff1b8);
    draw_cloud(48, 84, 1);
    draw_cloud(196, 132, 1);
    fill_ellipse(40, 376, 110, 56, 0x69b845);
    fill_ellipse(198, 384, 120, 62, 0x74c24c);
    fill_rect(0, 358, FB_W, 74, 0x5da93a);
    fill_rect(0, 358, FB_W, 2, 0x7cc248);
    for (int x = 8; x < FB_W; x += 26) {
        fill_rect(x, 372, 3, 2, 0x4d9430);
        fill_rect(x + 1, 370, 1, 2, 0x8dd65a);
        fill_rect(x + 12, 398, 3, 2, 0x4d9430);
    }
}

static void draw_run_sky(void)
{
    for (int i = 0; i < 8; i++) {
        uint32_t c = mix_col(0x3d93d6u, 0xb9e4f6u, i * 100 / 7);
        fill_rect(0, RUN_TOP + i * 38, FB_W, 38, c);
    }
    fill_rect(0, 0, FB_W, RUN_TOP, 0x3d93d6u);
    int sx = 196 - iround(s_cam_x * 0.10f);
    fill_ellipse(sx, 68, 19, 19, 0xffe9a0);
    fill_ellipse(sx, 68, 13, 13, 0xffd23f);
    fill_ellipse(sx - 4, 64, 5, 5, 0xfff1b8);
    for (int i = 0; i < 6; i++) {
        int cx = 40 + i * 165 - iround(s_cam_x * 0.35f);
        if (cx > -40 && cx < FB_W + 40)
            draw_cloud(cx, 88 + (i % 3) * 30, 1);
    }
    for (int i = 0; i < 8; i++) {
        int cx = 70 + i * 140 - iround(s_cam_x * 0.5f);
        if (cx < -110 || cx > FB_W + 110) continue;
        uint32_t col = (i & 1) ? 0x7ccb69u : 0x69ba5au;
        fill_ellipse(cx, 322, 100, 50, col);
    }
    /* Water band. */
    fill_rect(0, RUN_TOP + (int)WATER_Y, FB_W, FB_H - RUN_TOP - (int)WATER_Y, 0x2f8fd9u);
    fill_rect(0, RUN_TOP + (int)WATER_Y, FB_W, 1, 0x7cc6f2u);
    int ofs = (int)((s_anim_ms / 55u) % 32u);
    for (int i = 0; i < 4; i++) {
        int wy = RUN_TOP + (int)WATER_Y + 8 + i * 22;
        for (int x = -32 + ((ofs + i * 11) % 32); x < FB_W; x += 32) {
            fill_rect(x, wy, 10, 1, 0x5fb4ec);
            fill_rect(x + 14, wy + 1, 6, 1, 0x46a2e2);
        }
    }
}

static void draw_platform(const Rect *p)
{
    int x = iround(p->x - s_cam_x);
    int y = RUN_TOP + iround(p->y);
    int w = iround(p->w);
    int h = FB_H - y;
    if (x + w < 0 || x > FB_W) return;
    /* dirt body */
    fill_rect(x, y + 8, w, h, 0x8f5c33u);
    fill_rect(x, y + 8, w, 2, 0xa66e3fu);
    fill_rect(x, y + 30, w, 8, 0x7f502c);
    fill_rect(x, FB_H - 16, w, 16, 0x6f4526);
    fill_rect(x, y, w, 8, 0x69b842u);
    fill_rect(x, y, w, 2, 0x9ade62);
    fill_rect(x, y + 8, w, 2, 0x4e9630);
    /* grass edge */
    for (int xx = 0; xx < w; xx += 12) {
        fill_rect(x + xx, y + 8, 4, 2, 0x4e9630);
        fill_rect(x + xx + 6, y + 8, 2, 3, 0x5ca838);
    }
    /* dirt stones */
    for (int xx = 14; xx < w - 10; xx += 46) {
        int dot = ((xx + (int)p->x) / 46) & 1;
        fill_ellipse(x + xx + dot * 7, y + 24 + dot * 26, 3, 2, 0x754a29);
        fill_ellipse(x + xx + 22, y + 48, 2, 2, 0xa67344);
    }
    /* side edges */
    fill_rect(x, y + 8, 2, h, 0x6f4526);
    fill_rect(x + w - 2, y + 8, 2, h, 0x6f4526);
    fill_rect(x, y, 2, 8, 0x4e9630);
    fill_rect(x + w - 2, y, 2, 8, 0x4e9630);
}

static void draw_world(void)
{
    const Level *lv = &LEVELS[s_level];
    draw_run_sky();
    for (int i = 0; i < lv->nplat; i++) draw_platform(&lv->plat[i]);
    int cx = iround(lv->goal_x - s_cam_x);
    if (cx > -24 && cx < FB_W + 24)
        draw_cake_art(cx, RUN_TOP + iround(lv->goal_y));
}

static void draw_vehicle(void)
{
    const RunState *r = &s_run;
    int base_x = iround(r->x - s_cam_x);
    int base_y = RUN_TOP + iround(r->y);
    int fizz = r->boost_t > 0.0f;
    int fizz_drawn = 0;
    int angle = ((int)(r->dist * 1.4f)) & 7;

    /* Soda exhaust trailing behind the cart while fizzing. */
    if (fizz) {
        int rear = base_x - 3;
        int ey = base_y + r->h - 13;
        for (int i = 0; i < 4; i++) {
            int ph = (int)((s_anim_ms / 55u + (uint32_t)i * 3u) % 6u);
            int px = rear - 4 - i * 7 - ph;
            int py = ey + ((i & 1) ? 3 : -3) + (int)((s_anim_ms / 90u + (uint32_t)i * 2u) % 3u) - 1;
            int rr = 4 - i / 2;
            if (rr < 1) rr = 1;
            fill_ellipse(px, py, rr + 1, rr + 1, 0x8fd4f4);
            fill_ellipse(px, py, rr, rr, 0xffffff);
        }
    }

    /* wooden frame behind all cells */
    for (int rr = 0; rr < GRID_R; rr++)
        for (int cc = 0; cc < GRID_C; cc++) {
            if (!cell_occ(cc, rr)) continue;
            int px = base_x + (cc - r->min_c) * (int)CELL;
            int py = base_y + (rr - r->min_r) * (int)CELL;
            draw_crate_tile(px, py, (int)CELL);
        }
    /* parts and pig */
    for (int rr = 0; rr < GRID_R; rr++)
        for (int cc = 0; cc < GRID_C; cc++) {
            int kind = (cc == PIG_C && rr == PIG_R) ? -1 : s_parts[rr][cc];
            if (kind == PART_NONE) continue;
            int px = base_x + (cc - r->min_c) * (int)CELL;
            int py = base_y + (rr - r->min_r) * (int)CELL;
            int cx = px + (int)CELL / 2, cy = py + (int)CELL / 2;
            if (kind == -1) {
                draw_pig_art(cx, cy, 7);
            } else if (kind == PART_WHEEL) {
                draw_wheel_art(cx, cy, 8, angle);
            } else if (kind == PART_BALLOON) {
                int bob = ((s_anim_ms / 220u + (uint32_t)(rr * 3 + cc)) & 1u) ? 1 : -1;
                draw_balloon_art(cx, cy, (int)CELL, bob);
            } else if (kind == PART_BOTTLE) {
                int f = (fizz && !fizz_drawn) ? 1 : 0;
                draw_bottle_art(cx, cy, (int)CELL, f);
                fizz_drawn = 1;
            }
        }
}

/* ------------------------------------------------------------ build UI ---- */
static void draw_pill(int x, int y, int w, int h, uint32_t base, uint32_t edge)
{
    blend_rect(x + 2, y + 4, w, h, 0x081018u, 110);
    fill_round_rect(x, y + 3, w, h, 12, edge);
    fill_round_rect(x, y, w, h, 12, base);
    fill_round_rect(x + 3, y + 2, w - 6, 3, 1, shade_col(base, 128));
}

static void draw_button(int x, int y, int w, int h, const char *label,
                        int scale, int pulse)
{
    int hot = pulse ? (int)((s_anim_ms / 450u) & 1u) : 1;
    draw_pill(x, y, w, h, hot ? 0x5fc23au : 0x4eaa2fu, 0x2d6d22u);
    draw_text_center(x + w / 2, y + (h - 7 * scale) / 2, label, scale,
                     0xffffffu, 0x1c4a16u);
}

static void build_status_line(char *buf)
{
    int n = 0;
    buf[0] = 0;
    if (msg_active()) {
        append_str(buf, &n, s_msg);
    } else if (s_sel != PART_NONE && s_left[s_sel] > 0) {
        append_str(buf, &n, part_name(s_sel));
        append_str(buf, &n, " READY - TAP A CELL");
    } else {
        append_str(buf, &n, "SELECT A PART BELOW");
    }
}

static void draw_level_header(void)
{
    char b[16];
    fmt_level(b, s_level + 1, "");
    draw_text_sh(8, 7, b, 2, 0xf7f9fcu, 0x06090fu);
}

static void draw_build(void)
{
    const Level *lv = &LEVELS[s_level];
    draw_menu_bg();

    /* header */
    fill_rect(0, 0, FB_W, 28, 0x142033u);
    fill_rect(0, 27, FB_W, 1, 0x2b3749u);
    draw_level_header();
    draw_text(FB_W - 8 - text_w(lv->name, 1), 10, lv->name, 1, 0xffd35au);

    draw_text_center(120, 36, lv->hint, 1, 0xffffffu, 0x0d2036u);

    /* grid panel */
    blend_rect(43, 58, 162, 142, 0x050b14u, 100);
    fill_round_rect(37, 50, 166, 146, 10, 0xffd35au);
    fill_round_rect(39, 52, 162, 142, 8, 0x152a42u);

    for (int r = 0; r < GRID_R; r++)
        for (int c = 0; c < GRID_C; c++) {
            int x = GX0 + c * GCELL, y = GY0 + r * GCELL;
            uint32_t bg = ((r + c) & 1) ? 0x1f3a57u : 0x1b3350u;
            if (c == PIG_C && r == PIG_R) bg = 0x254a3b;
            fill_rect(x + 1, y + 1, GCELL - 2, GCELL - 2, bg);
            fill_rect(x, y, 1, GCELL, 0x0f2033u);
            fill_rect(x, y, GCELL, 1, 0x0f2033u);
        }

    /* faint attachment hints on empty neighbour cells */
    if (s_sel != PART_NONE && s_left[s_sel] > 0) {
        for (int r = 0; r < GRID_R; r++)
            for (int c = 0; c < GRID_C; c++) {
                if (cell_occ(c, r) || !adjacent_to_build(c, r)) continue;
                int x = GX0 + c * GCELL + GCELL / 2;
                int y = GY0 + r * GCELL + GCELL / 2;
                fill_rect(x - 3, y, 7, 1, 0x63c95cu);
                fill_rect(x, y - 3, 1, 7, 0x63c95cu);
                put_px(x - 4, y, 0x9cf08cu);
                put_px(x + 4, y, 0x9cf08cu);
                put_px(x, y - 4, 0x9cf08cu);
                put_px(x, y + 4, 0x9cf08cu);
            }
    }

    draw_pig_art(GX0 + PIG_C * GCELL + GCELL / 2,
                 GY0 + PIG_R * GCELL + GCELL / 2, 12);
    for (int r = 0; r < GRID_R; r++)
        for (int c = 0; c < GRID_C; c++) {
            int k = s_parts[r][c];
            if (k == PART_NONE) continue;
            draw_part_icon(k, GX0 + c * GCELL + GCELL / 2,
                           GY0 + r * GCELL + GCELL / 2, GCELL);
        }

    /* palette */
    for (int i = 0; i < 3; i++) {
        int kind = i + 1;
        int bx = PAL_X0 + i * PAL_STEP, by = PAL_Y;
        if (s_sel == kind)
            fill_round_rect(bx - 2, by - 2, PAL_W + 4, PAL_H + 4, 11, 0xffd35au);
        else
            fill_round_rect(bx - 2, by - 2, PAL_W + 4, PAL_H + 4, 11, 0x1c3652u);
        fill_round_rect(bx, by, PAL_W, PAL_H, 9, 0x14273du);
        draw_part_icon(kind, bx + PAL_W / 2, by + 23, GCELL);
        draw_text_plain_center(bx + PAL_W / 2, by + 45, part_name(kind), 1, 0xf4f8fcu);
        char cnt[4];
        cnt[0] = 'x';
        cnt[1] = (char)('0' + (s_left[kind] > 9 ? 9 : s_left[kind]));
        cnt[2] = 0;
        draw_text_plain_center(bx + PAL_W / 2, by + 59, cnt, 1,
                               s_left[kind] > 0 ? 0xffd35au : 0x8fa3b8u);
        if (s_left[kind] <= 0)
            blend_rect(bx, by, PAL_W, PAL_H, 0x09131fu, 135);
    }

    char status[40];
    build_status_line(status);
    draw_text_center(120, 286, status, 1, 0xfff3c4u, 0x0d2036u);
    draw_text_center(120, 300, "PARTS MUST TOUCH EACH OTHER", 1, 0xffffffu, 0x0d2036u);

    draw_button(GO_X, GO_Y, GO_W, GO_H, "GO!", 3, 0);
    draw_pill(CLR_X, GO_Y, CLR_W, GO_H, 0x3c5673u, 0x22354au);
    draw_text_center(CLR_X + CLR_W / 2, GO_Y + 19, "CLEAR", 1, 0xffffffu, 0x122033u);

    draw_text_center(120, 376, "TAP A PLACED PART TO REMOVE", 1, 0xffffffu, 0x173015u);
    draw_text_center(120, 392, "TAP DURING RUN TO FIZZ!", 1, 0xfff3c4u, 0x173015u);
}

/* ----------------------------------------------------------- run HUD ------ */
static void draw_run_hud(void)
{
    fill_rect(0, 0, FB_W, RUN_TOP, 0x111823u);
    fill_rect(0, RUN_TOP - 1, FB_W, 1, 0x2b3749u);
    draw_level_header();
    fill_round_rect(STOP_X + (STOP_W - 48) / 2, STOP_Y + (STOP_H - 20) / 2,
                    48, 20, 6, 0x2c3f57u);
    draw_text_plain_center(STOP_X + STOP_W / 2, STOP_Y + 11, "STOP", 1, 0xf2f7fcu);
}

static void draw_fizz_pill(void)
{
    const RunState *r = &s_run;
    int hot = (int)((s_anim_ms / 300u) & 1u);
    if (r->boost_t > 0.0f) {
        fill_round_rect(76, 400, 88, 22, 8, 0x183a55u);
        draw_text_plain_center(120, 407, "FIZZING!", 1, 0xa9ecffu);
    } else if (r->fizz > 0) {
        char b[28];
        int n = 0;
        b[0] = 0;
        append_str(b, &n, "TAP TO FIZZ AT A GAP! X");
        b[n++] = (char)('0' + (r->fizz > 9 ? 9 : r->fizz));
        b[n] = 0;
        int w = text_w(b, 1) + 22;
        int x = 120 - w / 2;
        fill_round_rect(x, 400, w, 22, 8, hot ? 0x1f4a6du : 0x17263au);
        draw_text_plain_center(120, 407, b, 1, hot ? 0xa9ecffu : 0xf2f7fcu);
    }
}

/* ------------------------------------------------------ title and cards --- */
static void draw_title(void)
{
    draw_menu_bg();
    fill_ellipse(120, 244, 94, 22, 0x77c64bu);
    fill_ellipse(120, 240, 70, 16, 0x8ad65au);
    draw_pig_art(120, 198, 38);
    draw_text_center(120, 28, "BAD", 5, 0xffd23fu, 0x12243au);
    draw_text_center(120, 66, "PIGGIES", 5, 0xffd23fu, 0x12243au);
    draw_text_center(120, 112, "GET THE CAKE!", 2, 0xffffffu, 0x12243au);

    draw_button(38, 270, 164, 44, "TAP TO PLAY", 2, 1);

    char b[24];
    fmt_level(b, s_progress + 1, " OF 4");
    draw_text_center(120, 328, b, 1, 0xffffffu, 0x12243au);
    draw_text_center(120, 344, "BUILD - ROLL - FLY", 1, 0xffffffu, 0x12243au);
}

static void draw_card(int x, int y, int w, int h)
{
    blend_round_shadow(x + 5, y + 6, w, h, 0x05080fu, 115);
    fill_round_rect(x - 2, y - 2, w + 4, h + 4, 16, 0xffd35au);
    fill_round_rect(x, y, w, h, 14, 0x17263au);
    fill_rect(x + 16, y + 2, w - 32, 1, 0x243a55u);
}

static void draw_win(void)
{
    blend_rect(0, 0, FB_W, FB_H, 0x08101cu, 150);
    int last = (s_level == LEVEL_COUNT - 1);
    int x = 20, y = 104, w = 200, h = 240;
    draw_card(x, y, w, h);
    if (last) {
        draw_text_center(120, 126, "ALL CLEAR!", 3, 0xffd23fu, 0x0b1320u);
        draw_text_center(120, 160, "CAKE TIME!", 2, 0x9fe6ffu, 0x0b1320u);
    } else {
        draw_text_center(120, 122, "CLEAR!", 4, 0xffd23fu, 0x0b1320u);
        char b[28];
        fmt_level(b, s_level + 2, " IS NEXT!");
        draw_text_center(120, 160, b, 2, 0x9fe6ffu, 0x0b1320u);
    }
    draw_cake_art(120, 232);
    draw_button(40, 256, 160, 42, last ? "PLAY AGAIN" : "CONTINUE", 2, 1);
    draw_text_center(120, 316, "TAP ANYWHERE", 1, 0x9fb2c8u, 0x0b1320u);
}

static void draw_fail(void)
{
    blend_rect(0, 0, FB_W, FB_H, 0x08101cu, 150);
    int x = 20, y = 104, w = 200, h = 238;
    draw_card(x, y, w, h);
    int splash = (s_fail_cause == FAIL_SPLASH);
    draw_text_center(120, 124, splash ? "SPLASH!" : "STUCK!", 4,
                     splash ? 0x8fd8ffu : 0xffd23fu, 0x0b1320u);
    draw_text_plain_center(120, 164, splash ? "THE CART FELL IN THE WATER"
                                             : "THE CART COULD NOT MOVE", 1, 0xdfeaf5u);
    draw_text_plain_center(120, 178, splash ? "TRY AGAIN!" : "CHECK YOUR BUILD!", 1, 0x9fb2c8u);
    draw_pig_art(120, 218, 23);
    draw_button(48, 254, 144, 42, "REBUILD", 2, 1);
    draw_text_center(120, 312, "TAP ANYWHERE", 1, 0x9fb2c8u, 0x0b1320u);
}

static void draw_frame(void)
{
    s_fb = hb_raw_fb();
    if (s_state == ST_BUILD) {
        draw_build();
    } else if (s_state == ST_TITLE) {
        draw_title();
    } else {
        draw_world();
        draw_vehicle();
        if (s_state == ST_RUN) {
            draw_run_hud();
            draw_fizz_pill();
        } else if (s_state == ST_WIN) {
            draw_win();
        } else {
            draw_fail();
        }
    }
}

/* --------------------------------------------------------------- touch ---- */
static int palette_kind_at(int x, int y)
{
    if (y < PAL_Y || y >= PAL_Y + PAL_H) return PART_NONE;
    for (int i = 0; i < 3; i++) {
        int bx = PAL_X0 + i * PAL_STEP;
        if (x >= bx && x < bx + PAL_W) return i + 1;
    }
    return PART_NONE;
}

static void handle_click(int x, int y)
{
    if (s_state == ST_TITLE) {
        load_level(s_progress);
        return;
    }
    if (s_state == ST_WIN) {
        load_level(next_level_idx());
        return;
    }
    if (s_state == ST_FAIL) {
        s_state = ST_BUILD;
        return;
    }
    if (s_state == ST_RUN) {
        if (x >= STOP_X && x < STOP_X + STOP_W && y >= STOP_Y && y < STOP_Y + STOP_H) {
            s_state = ST_BUILD;
            clear_msg();
        } else {
            use_bottle();
        }
        return;
    }
    /* ST_BUILD */
    if (y >= GO_Y && y < GO_Y + GO_H) {
        if (x >= GO_X && x < GO_X + GO_W) {
            start_run();
            return;
        }
        if (x >= CLR_X && x < CLR_X + CLR_W) {
            clear_parts();
            return;
        }
    }
    int kind = palette_kind_at(x, y);
    if (kind != PART_NONE) {
        if (s_left[kind] <= 0) {
            set_msg("NO PARTS LEFT");
        } else {
            s_sel = kind;
            clear_msg();
        }
        return;
    }
    if (x >= GX0 && x < GX0 + GRID_C * GCELL &&
        y >= GY0 && y < GY0 + GRID_R * GCELL) {
        int c = (x - GX0) / GCELL;
        int r = (y - GY0) / GCELL;
        grid_click(c, r);
        return;
    }
}

static void handle_touch(const hb_spoint_t *t)
{
    int down = t->down;
    int x = t->x, y = t->y;
    if (x < 0) x = 0;
    else if (x >= FB_W) x = FB_W - 1;
    if (y < 0) y = 0;
    else if (y >= FB_H) y = FB_H - 1;
    if (down && !s_prev_down) {
        s_press_x = x;
        s_press_y = y;
    } else if (!down && s_prev_down &&
               iabs(x - s_press_x) <= TAP_MAX && iabs(y - s_press_y) <= TAP_MAX) {
        handle_click(s_press_x, s_press_y);
    }
    s_prev_down = down;
}

/* ----------------------------------------------------------- raw surface -- */
void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    s_fb = hb_raw_fb();
    s_state = ST_TITLE;
    s_level = 0;
    s_sel = 0;
    for (int r = 0; r < GRID_R; r++)
        for (int c = 0; c < GRID_C; c++)
            s_parts[r][c] = PART_NONE;
    for (int i = 0; i < 4; i++) s_left[i] = 0;
    s_progress = 0;
    clear_msg();
    s_cam_x = 0.0f;
    s_fail_cause = FAIL_SPLASH;
    s_prev_down = 0;
    s_press_x = s_press_y = 0;
    s_anim_ms = 0;
    s_last_ms = hb_time_uptime_ms();
    sfx_init();
    load_progress();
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
    if (s_state == ST_RUN) update_run(dt);
    draw_frame();
}
