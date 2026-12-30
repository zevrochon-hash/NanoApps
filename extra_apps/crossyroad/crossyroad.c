/*
 * crossyroad — a compact Crossy Road style endless hopper for iPod nano 7.
 *
 * RAW_SURFACE game: no LVGL. A bright top-down world is drawn straight into
 * the 240x432 framebuffer. Swipe up/down/left/right to hop one lane, or tap
 * to hop forward. Cross roads without getting hit and rivers by landing on
 * logs. The score is the furthest row reached. Best score is saved under
 * /Data/CrossyRoad so it survives relaunches. Three short WAV effects (hop,
 * splat, splash) are stored in the app and copied to /Data/CrossyRoad on
 * first launch.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "sfx_data.h"

/* ---------------------------------------------------------------- layout --- */
#define FB_W        240
#define FB_H        432
#define TOP_H       28
#define TILE_W      24.0f
#define LANE_H      30.0f
#define PLAYER_Y    300.0f
#define HOP_TIME    0.115f
#define HOP_ARC     10.0f
#define SWIPE_MIN   18
#define TAP_MAX     12
#define X_LIMIT     4.0f
#define RIDE_LIMIT  4.55f

#define DATA_DIR    "/Data/CrossyRoad"
#define BEST_PATH   DATA_DIR "/best"

enum { ST_TITLE, ST_PLAY, ST_OVER };
enum { L_GRASS, L_ROAD, L_RIVER };
enum { DEATH_NONE, DEATH_SPLAT, DEATH_SPLASH };
enum { HOP_UP, HOP_RIGHT, HOP_DOWN, HOP_LEFT };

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

/* ----------------------------------------------------------- game state --- */
static uint32_t *s_fb;
static int s_state = ST_TITLE;
static uint32_t s_seed, s_run_count;
static float s_time;
static float s_cam_row;

static int s_row;
static float s_x;
static int s_score, s_best;

static int s_hop_active, s_queued_dir;
static float s_hop_t;
static int s_from_row, s_to_row;
static float s_from_x, s_to_x;

static int s_prev_down, s_touch_locked, s_swipe_done;
static int s_press_x, s_press_y, s_last_x, s_last_y;
static int s_moved_once;
static int s_death, s_new_best;
static uint32_t s_anim_ms, s_last_ms;

static uint32_t hash_u32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static int iround(float v)
{
    return (int)(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

static int floor_i(float v)
{
    int i = (int)v;
    if ((float)i > v) i--;
    return i;
}

static float absf(float v)
{
    return v < 0.0f ? -v : v;
}

static float wrapf(float v, float span)
{
    int k = (int)(v / span);
    v -= (float)k * span;
    if (v < 0.0f) v += span;
    if (v >= span) v -= span;
    return v;
}

static void itoa_u(int v, char *out)
{
    char tmp[12];
    int n = 0;
    unsigned u = v < 0 ? 0u : (unsigned)v;
    if (u == 0) {
        out[0] = '0';
        out[1] = 0;
        return;
    }
    while (u) { tmp[n++] = (char)('0' + u % 10u); u /= 10u; }
    for (int i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    out[n] = 0;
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

static void blend_ellipse(int cx, int cy, int rx, int ry, uint32_t c, int a)
{
    if (rx <= 0 || ry <= 0) return;
    int ry2 = ry * ry;
    uint32_t rx2 = (uint32_t)(rx * rx);
    for (int dy = -ry; dy <= ry; dy++) {
        int rem = ry2 - dy * dy;
        int half = isqrt_u32(((uint32_t)rem * rx2) / (uint32_t)ry2);
        blend_rect(cx - half, cy + dy, half * 2 + 1, 1, c, a);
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
static void load_best(void)
{
    uint32_t v = 0;
    if (hb_fs_read(BEST_PATH, &v, (uint32_t)sizeof v) == (uint32_t)sizeof v &&
        v <= 1000000u)
        s_best = (int)v;
}

static void save_best(void)
{
    uint32_t v = (uint32_t)s_best;
    hb_fs_mkdir(DATA_DIR);
    hb_fs_write(BEST_PATH, &v, (uint32_t)sizeof v);
}

/* --------------------------------------------------------------- sound ---- */
/* WAV lengths: hop 0.072 s, splat 0.28 s, splash 0.34 s. The wait time is
   longer than each sound, so the SDK single-shot player is never reused
   while a sound is still playing. */
enum { SFX_HOP, SFX_SPLAT, SFX_SPLASH, SFX_COUNT };

static const struct {
    const char *path;
    const uint8_t *wav;
    uint32_t size;
    float wait;
} SFX_FILES[SFX_COUNT] = {
    { DATA_DIR "/hop.wav",    SFX_HOP_WAV,    (uint32_t)sizeof SFX_HOP_WAV,    0.095f },
    { DATA_DIR "/splat.wav",  SFX_SPLAT_WAV,  (uint32_t)sizeof SFX_SPLAT_WAV,  0.31f  },
    { DATA_DIR "/splash.wav", SFX_SPLASH_WAV, (uint32_t)sizeof SFX_SPLASH_WAV, 0.37f  },
};

#define SFX_VOL_HOP     0x2c00u
#define SFX_VOL_SPLAT   0x3800u
#define SFX_VOL_SPLASH  0x3600u

static uint8_t s_sfx_ok;
static float s_sfx_wait;

static void sfx_init(void)
{
    s_sfx_ok = 0;
    s_sfx_wait = 0.0f;
    hb_fs_mkdir(DATA_DIR);
    for (int i = 0; i < SFX_COUNT; i++) {
        if (hb_fs_size(SFX_FILES[i].path) == SFX_FILES[i].size ||
            hb_fs_write(SFX_FILES[i].path, SFX_FILES[i].wav, SFX_FILES[i].size))
            s_sfx_ok |= (uint8_t)(1u << i);
    }
}

static void sfx_advance(float dt)
{
    if (s_sfx_wait > 0.0f) {
        s_sfx_wait -= dt;
        if (s_sfx_wait < 0.0f) s_sfx_wait = 0.0f;
    }
}

static void sfx_play(int id, uint32_t volume)
{
    if (!(s_sfx_ok & (uint8_t)(1u << id))) return;
    if (s_sfx_wait > 0.0f) return;
    if (hb_audio_play_wav_main(SFX_FILES[id].path, volume))
        s_sfx_wait = SFX_FILES[id].wait;
}

/* --------------------------------------------------------------- world ---- */
/* Every 8-row block has a road run, one grass row, a river run and at least
   one grass row. Row 0 and row 1 are always safe grass. Block 0 is gentle. */
#define BLOCK_LEN 8

static int row_kind(int row)
{
    if (row <= 1) return L_GRASS;
    int t = row - 2;
    int block = t / BLOCK_LEN;
    int local = t % BLOCK_LEN;
    int road, river;
    if (block == 0) {
        road = 2;
        river = 2;
    } else {
        uint32_t bh = hash_u32(s_seed ^ (uint32_t)(block + 1) * 0x9e3779b9u);
        road = 1 + (int)(bh & 3u);
        river = 1 + (int)((bh >> 4) % 3u);
        if (road + river > 6) river = 6 - road;
    }
    if (local < road) return L_ROAD;
    if (local == road) return L_GRASS;
    if (local <= road + river) return L_RIVER;
    return L_GRASS;
}

static uint32_t row_hash(int row)
{
    return hash_u32(s_seed ^ (uint32_t)row * 0x85ebca6bu);
}

static void lane_info(int row, int *dir, float *speed)
{
    uint32_t h = row_hash(row);
    int boost = row / 35;
    if (boost > 12) boost = 12;
    *dir = (h & 1u) ? 1 : -1;
    *speed = 2.35f + (float)boost * 0.12f +
             (float)((h >> 8) & 255u) * (0.9f / 255.0f);
}

#define VEH_COLOR_N 6
static const uint32_t VEH_COLORS[VEH_COLOR_N] = {
    0xe74c3cu, 0xf2c14eu, 0x3fa7f5u, 0x9b6bdfu, 0xecf0f3u, 0xf08a3cu,
};

typedef struct { float x, len; int dir, truck; uint32_t color; } Veh;

static Veh vehicle_at(int row, int slot)
{
    Veh v;
    int dir;
    float speed;
    lane_info(row, &dir, &speed);
    uint32_t lh = row_hash(row);
    uint32_t vh = hash_u32(lh ^ ((uint32_t)slot * 0x27d4eb2fu + 0x165667b1u));
    v.dir = dir;
    v.truck = ((vh % 5u) == 0u);
    v.len = v.truck ? 2.8f : 1.8f;
    v.color = VEH_COLORS[(vh >> 16) % VEH_COLOR_N];
    float jitter = ((float)((vh >> 8) & 255u) / 255.0f - 0.5f) * 1.2f;
    float raw = -9.0f + (float)slot * 6.0f + jitter + (float)dir * speed * s_time;
    v.x = wrapf(raw + 9.0f, 18.0f) - 9.0f;
    return v;
}

static int vehicle_hits(int row, float x)
{
    for (int slot = 0; slot < 3; slot++) {
        Veh v = vehicle_at(row, slot);
        if (absf(x - v.x) < v.len * 0.5f + 0.28f) return 1;
    }
    return 0;
}

#define LOG_LEN       3.2f
#define LOG_SAFE_HALF 1.42f

typedef struct { float x, vx; } Log;

static Log log_at_slot(int row, int slot)
{
    Log l;
    int dir;
    float speed;
    lane_info(row, &dir, &speed);
    uint32_t lh = row_hash(row);
    uint32_t vh = hash_u32(lh ^ ((uint32_t)slot * 0x9e3779b1u + 0x7f4a7c15u));
    l.vx = (float)dir * speed * 0.5f;
    float jitter = ((float)((vh >> 8) & 255u) / 255.0f - 0.5f) * 0.8f;
    float raw = -7.5f + (float)slot * 5.0f + jitter + l.vx * s_time;
    l.x = wrapf(raw + 7.5f, 15.0f) - 7.5f;
    return l;
}

static int log_under(int row, float x)
{
    for (int slot = 0; slot < 3; slot++) {
        Log l = log_at_slot(row, slot);
        if (absf(x - l.x) <= LOG_SAFE_HALF) return 1;
    }
    return 0;
}

static float river_vx(int row)
{
    int dir;
    float speed;
    lane_info(row, &dir, &speed);
    return (float)dir * speed * 0.5f;
}

/* ------------------------------------------------------------- gameplay --- */
static void start_run(void)
{
    s_state = ST_PLAY;
    s_row = 0;
    s_x = 0.0f;
    s_score = 0;
    s_time = 0.0f;
    s_cam_row = 0.0f;
    s_hop_active = 0;
    s_hop_t = 0.0f;
    s_queued_dir = -1;
    s_from_row = s_to_row = 0;
    s_from_x = s_to_x = 0.0f;
    s_moved_once = 0;
    s_death = DEATH_NONE;
    s_new_best = 0;
    s_run_count++;
    s_seed = hash_u32(0x9e3779b9u ^ hb_time_uptime_ms() ^
                      s_run_count * 0x85ebca6bu);
    if (s_seed == 0) s_seed = 0x51a7c0deu;
}

static void game_over(int cause)
{
    if (s_state != ST_PLAY) return;
    s_state = ST_OVER;
    s_death = cause;
    s_hop_active = 0;
    s_queued_dir = -1;
    s_new_best = 0;
    sfx_play(cause == DEATH_SPLASH ? SFX_SPLASH : SFX_SPLAT,
             cause == DEATH_SPLASH ? SFX_VOL_SPLASH : SFX_VOL_SPLAT);
    if (s_score > s_best) {
        s_best = s_score;
        s_new_best = 1;
        save_best();
    }
    if (s_prev_down) s_touch_locked = 1;
}

static void on_land(void)
{
    if (s_row > s_score) s_score = s_row;
    int k = row_kind(s_row);
    if (k == L_ROAD) {
        if (vehicle_hits(s_row, s_x)) game_over(DEATH_SPLAT);
    } else if (k == L_RIVER) {
        if (!log_under(s_row, s_x)) game_over(DEATH_SPLASH);
    }
}

static void request_hop(int dir)
{
    if (s_state != ST_PLAY) return;
    if (s_hop_active) { s_queued_dir = dir; return; }
    int nr = s_row;
    float nx = s_x;
    if (dir == HOP_UP) nr++;
    else if (dir == HOP_DOWN) {
        if (nr <= 0) return;
        nr--;
    } else if (dir == HOP_LEFT) {
        nx -= 1.0f;
        if (nx < -X_LIMIT) return;
    } else if (dir == HOP_RIGHT) {
        nx += 1.0f;
        if (nx > X_LIMIT) return;
    } else return;
    s_from_row = s_row;
    s_to_row = nr;
    s_from_x = s_x;
    s_to_x = nx;
    s_hop_t = 0.0f;
    s_hop_active = 1;
    s_queued_dir = -1;
    s_moved_once = 1;
    sfx_play(SFX_HOP, SFX_VOL_HOP);
}

static void update_play(float dt)
{
    sfx_advance(dt);
    s_time += dt;
    if (s_hop_active) {
        s_hop_t += dt / HOP_TIME;
        if (s_hop_t >= 1.0f) {
            s_hop_t = 1.0f;
            s_row = s_to_row;
            s_x = s_to_x;
            s_hop_active = 0;
            on_land();
            if (s_state == ST_PLAY && s_queued_dir >= 0) {
                int d = s_queued_dir;
                s_queued_dir = -1;
                request_hop(d);
            }
        }
        return;
    }
    int k = row_kind(s_row);
    if (k == L_RIVER) {
        s_x += river_vx(s_row) * dt;
        if (s_x < -RIDE_LIMIT || s_x > RIDE_LIMIT) game_over(DEATH_SPLASH);
    } else if (k == L_ROAD) {
        if (vehicle_hits(s_row, s_x)) game_over(DEATH_SPLAT);
    }
}

static void player_visual(float *vx, float *vrow, float *arc)
{
    if (s_hop_active) {
        float t = s_hop_t;
        if (t < 0.0f) t = 0.0f;
        else if (t > 1.0f) t = 1.0f;
        float e = t * t * (3.0f - 2.0f * t);
        *vx = s_from_x + (s_to_x - s_from_x) * e;
        *vrow = (float)s_from_row + ((float)s_to_row - (float)s_from_row) * e;
        *arc = HOP_ARC * 4.0f * t * (1.0f - t);
    } else {
        *vx = s_x;
        *vrow = (float)s_row;
        *arc = 0.0f;
    }
}

static void update_cam(float dt)
{
    float vx, vr, arc;
    player_visual(&vx, &vr, &arc);
    float k = dt * 12.0f;
    if (k > 1.0f) k = 1.0f;
    s_cam_row += (vr - s_cam_row) * k;
}

/* ------------------------------------------------------------ sprites ----- */
static void draw_vehicle(int sx, int cy, float len_cols, int dir, int truck,
                         uint32_t col)
{
    int half = iround(len_cols * TILE_W * 0.5f);
    if (sx + half < 0 || sx - half > FB_W) return;
    int h = truck ? 18 : 16;
    int y = cy - h / 2;
    uint32_t wheel = 0x16191fu;
    uint32_t light = 0xfff2a8u;
    uint32_t tail = 0xe23b3bu;

    blend_rect(sx - half + 2, y + 3, 2 * half, h, 0x10161du, 90);
    /* wheels */
    fill_round_rect(sx - half + 4, y - 2, 8, 4, 2, wheel);
    fill_round_rect(sx + half - 12, y - 2, 8, 4, 2, wheel);
    fill_round_rect(sx - half + 4, y + h - 2, 8, 4, 2, wheel);
    fill_round_rect(sx + half - 12, y + h - 2, 8, 4, 2, wheel);

    if (!truck) {
        fill_round_rect(sx - half, y, 2 * half, h, 4, col);
        fill_round_rect(sx - half + 1, y + h - 4, 2 * half - 2, 3, 2,
                        shade_col(col, 72));
        fill_rect(sx - half + 6, y + 2, 2 * half - 12, 1,
                  shade_col(col, 128));
        /* windows */
        int fx = dir > 0 ? sx + half - 9 : sx - half + 4;
        int rx = dir > 0 ? sx - half + 5 : sx + half - 9;
        fill_rect(rx, y + 4, 4, h - 8, 0x2c4a68u);
        fill_rect(fx, y + 3, 5, h - 6, 0x203a54u);
        fill_rect(fx + (dir > 0 ? 0 : 1), y + 4, 4, 2, 0x6fa9cfu);
        /* lights */
        int hx = dir > 0 ? sx + half - 2 : sx - half;
        int tx = dir > 0 ? sx - half : sx + half - 2;
        fill_rect(hx, y + 2, 2, 3, light);
        fill_rect(hx, y + h - 5, 2, 3, light);
        fill_rect(tx, y + 2, 2, 3, tail);
        fill_rect(tx, y + h - 5, 2, 3, tail);
    } else {
        int cab_w = 13;
        int x_front = dir > 0 ? sx + half - cab_w : sx - half;
        int cargo_x = dir > 0 ? sx - half : sx - half + cab_w + 2;
        int cargo_w = 2 * half - cab_w - 2;
        fill_round_rect(cargo_x, y, cargo_w, h, 2, col);
        fill_rect(cargo_x + 2, y + 2, cargo_w - 4, 1, shade_col(col, 128));
        fill_rect(cargo_x, y + h - 4, cargo_w, 4, shade_col(col, 70));
        fill_rect(cargo_x + cargo_w / 2, y + 3, 1, h - 6, shade_col(col, 82));
        fill_round_rect(x_front, y + 1, cab_w, h - 2, 3, 0xe8eef4u);
        fill_round_rect(x_front, y + h - 5, cab_w, 4, 2, 0xbfc9d1u);
        int wsx = dir > 0 ? x_front + cab_w - 4 : x_front + 1;
        fill_rect(wsx, y + 4, 3, h - 8, 0x2c4a68u);
        int hx = dir > 0 ? sx + half - 2 : sx - half;
        int tx = dir > 0 ? sx - half : sx + half - 2;
        fill_rect(hx, y + 3, 2, 3, light);
        fill_rect(hx, y + h - 6, 2, 3, light);
        fill_rect(tx, y + 3, 2, 3, tail);
        fill_rect(tx, y + h - 6, 2, 3, tail);
    }
}

static void draw_log(int sx, int cy)
{
    int half = iround(LOG_LEN * TILE_W * 0.5f);
    if (sx + half < 0 || sx - half > FB_W) return;
    int h = 16;
    int y = cy - h / 2;
    blend_rect(sx - half + 2, y + 4, 2 * half, h, 0x113a5cu, 85);
    fill_round_rect(sx - half, y, 2 * half, h, 6, 0x8a5a2fu);
    fill_round_rect(sx - half + 1, y + h - 5, 2 * half - 2, 4, 3, 0x6d4421u);
    fill_rect(sx - half + 8, y + 2, 2 * half - 16, 2, 0xbb854fu);
    fill_rect(sx - half + 8, y + 5, 2, 6, 0x6d4421u);
    fill_rect(sx + half - 10, y + 5, 2, 6, 0x6d4421u);
    fill_ellipse(sx - half + 4, cy, 2, 4, 0xc9965cu);
    fill_ellipse(sx + half - 4, cy, 2, 4, 0xc9965cu);
}

static void c_ell(int cx, int cy, int dx, int dy, int rx, int ry, int sc, uint32_t c)
{
    fill_ellipse(cx + dx * sc, cy + dy * sc, rx * sc, ry * sc, c);
}

static void c_rect(int cx, int cy, int dx, int dy, int w, int h, int sc, uint32_t c)
{
    fill_rect(cx + dx * sc, cy + dy * sc, w * sc, h * sc, c);
}

/* Front-facing white chicken. (cx, cy) is the centre of the body. */
static void draw_chicken(int cx, int cy, int sc)
{
    uint32_t outline = 0xc3ccd3u;
    uint32_t white = 0xf8fafcu;
    uint32_t leg = 0xe78c2eu;
    uint32_t foot = 0xf4a33au;
    uint32_t comb = 0xe23b3bu;

    /* legs and feet */
    c_rect(cx, cy, -5, 8, 2, 6, sc, leg);
    c_rect(cx, cy, 3, 8, 2, 6, sc, leg);
    c_rect(cx, cy, -8, 13, 5, 2, sc, foot);
    c_rect(cx, cy, 3, 13, 5, 2, sc, foot);

    /* tail bumps */
    c_ell(cx, cy, -9, 8, 3, 4, sc, outline);
    c_ell(cx, cy, 9, 8, 3, 4, sc, outline);
    c_ell(cx, cy, -9, 8, 2, 3, sc, white);
    c_ell(cx, cy, 9, 8, 2, 3, sc, white);

    /* body and head outline, then fill */
    c_ell(cx, cy, 0, 3, 10, 9, sc, outline);
    c_ell(cx, cy, 0, -8, 8, 8, sc, outline);
    c_ell(cx, cy, 0, 3, 9, 8, sc, white);
    c_ell(cx, cy, 0, -8, 7, 7, sc, white);

    /* belly shade and wings */
    c_ell(cx, cy, 0, 6, 7, 4, sc, 0xe8edf1u);
    c_ell(cx, cy, -8, 2, 2, 4, sc, 0xdde4e9u);
    c_ell(cx, cy, 8, 2, 2, 4, sc, 0xdde4e9u);

    /* comb */
    c_ell(cx, cy, -4, -15, 2, 3, sc, comb);
    c_ell(cx, cy, 0, -17, 2, 3, sc, comb);
    c_ell(cx, cy, 4, -15, 2, 3, sc, comb);

    /* eyes, beak, wattle */
    c_rect(cx, cy, -4, -10, 2, 2, sc, 0x1c2229u);
    c_rect(cx, cy, 2, -10, 2, 2, sc, 0x1c2229u);
    c_rect(cx, cy, -2, -7, 4, 2, sc, 0xffc04au);
    c_rect(cx, cy, -1, -5, 2, 2, sc, 0xe69127u);
    c_rect(cx, cy, -1, -3, 2, 3, sc, comb);
}

/* --------------------------------------------------------------- scene ---- */
static void draw_lane_bg(int row, int yt, int yb, int h)
{
    int kind = row_kind(row);
    if (kind == L_GRASS) {
        for (int c = 0; c < 10; c++) {
            uint32_t base = ((row + c) & 1) ? 0x78c248u : 0x71ba43u;
            fill_rect(c * 24, yt, 24, h, base);
            uint32_t hh = hash_u32(s_seed ^ (uint32_t)row * 0x1b873593u ^
                                   (uint32_t)c * 0xcc9e2d51u);
            int tx = c * 24 + 3 + (int)(hh % 17u);
            int ty = yt + 5 + (int)((hh >> 8) % (uint32_t)(h - 10));
            fill_rect(tx, ty, 3, 2, 0x5ea336u);
            fill_rect(tx + 1, ty - 2, 1, 2, 0x99da66u);
            int tx2 = c * 24 + 3 + (int)((hh >> 16) % 17u);
            int ty2 = yt + 8 + (int)((hh >> 24) % (uint32_t)(h - 14));
            fill_rect(tx2, ty2, 2, 2, 0x8ccd5au);
        }
        fill_rect(0, yt, FB_W, 1, 0xa0dc70u);
        fill_rect(0, yb - 2, FB_W, 2, 0x559c34u);
    } else if (kind == L_ROAD) {
        fill_rect(0, yt, FB_W, h, 0x4a505cu);
        fill_rect(0, yt, FB_W, 1, 0x5c6472u);
        fill_rect(0, yb - 1, FB_W, 1, 0x353b45u);
        int ly = yt + h / 2;
        for (int x = 2; x < FB_W; x += 22)
            fill_rect(x, ly, 10, 2, 0xe8c95au);
    } else {
        fill_rect(0, yt, FB_W, h, 0x2f8fd9u);
        int ofs = (int)((s_anim_ms / 45u) % 28u);
        for (int i = 0; i < 2; i++) {
            int wy = yt + 8 + i * 11;
            int shift = i ? 14 : 0;
            for (int x = -28 + ((ofs + shift) % 28); x < FB_W; x += 28)
                fill_rect(x, wy, 8, 2, 0x66b9eeu);
        }
        fill_rect(0, yb - 3, FB_W, 3, 0x2678bbu);
        if (row_kind(row + 1) != L_RIVER) {
            fill_rect(0, yt, FB_W, 3, 0xd9c78eu);
            fill_rect(0, yt + 3, FB_W, 1, 0x2a7fc4u);
        }
        if (row_kind(row - 1) != L_RIVER) {
            fill_rect(0, yb - 3, FB_W, 3, 0xcbb87cu);
            fill_rect(0, yb - 4, FB_W, 1, 0x1f6ba8u);
        }
    }
}

static void draw_world(void)
{
    fill_rect(0, 0, FB_W, FB_H, 0x71ba43u);
    int top = floor_i(s_cam_row + 11.0f);
    int bot = floor_i(s_cam_row - 6.0f);
    for (int r = top; r >= bot; r--) {
        int yt = iround(PLAYER_Y - ((float)r + 0.5f - s_cam_row) * LANE_H);
        int yb = iround(PLAYER_Y - ((float)r - 0.5f - s_cam_row) * LANE_H);
        if (yb <= 0 || yt >= FB_H) continue;
        int h = yb - yt;
        int cy = yt + h / 2;
        int kind = row_kind(r);
        draw_lane_bg(r, yt, yb, h);

        if (kind == L_ROAD) {
            for (int slot = 0; slot < 3; slot++) {
                Veh v = vehicle_at(r, slot);
                int sx = iround(120.0f + v.x * TILE_W);
                draw_vehicle(sx, cy, v.len, v.dir, v.truck, v.color);
            }
        } else if (kind == L_RIVER) {
            for (int slot = 0; slot < 3; slot++) {
                Log l = log_at_slot(r, slot);
                int sx = iround(120.0f + l.x * TILE_W);
                draw_log(sx, cy);
            }
        }
    }
}

static void draw_player(void)
{
    float vx, vr, arc;
    player_visual(&vx, &vr, &arc);
    float gy = PLAYER_Y - (vr - s_cam_row) * LANE_H;
    int px = iround(120.0f + vx * TILE_W);
    int py = iround(gy - arc - 2.0f);
    int sr = 10 - (int)(arc * 0.35f);
    if (sr < 5) sr = 5;
    if (sr > 10) sr = 10;
    blend_ellipse(px, iround(gy) + 12, sr, 4, 0x102018u, 85);
    draw_chicken(px, py, 1);
}

/* ---------------------------------------------------------------- HUD ----- */
static void draw_hud(void)
{
    fill_rect(0, 0, FB_W, TOP_H, 0x111823u);
    fill_rect(0, TOP_H - 1, FB_W, 1, 0x2b3749u);

    char buf[16];
    itoa_u(s_score, buf);
    draw_text_sh(10, 7, buf, 2, 0xf7f9fcu, 0x06090fu);

    int best = s_score > s_best ? s_score : s_best;
    char b[24];
    int n = 0;
    const char *p = "BEST ";
    while (*p) b[n++] = *p++;
    itoa_u(best, buf);
    for (int i = 0; buf[i]; i++) b[n++] = buf[i];
    b[n] = 0;
    draw_text(FB_W - 10 - text_w(b, 1), 10, b, 1, 0x9fb2c8u);
}

static void draw_hint(void)
{
    if (s_moved_once) return;
    fill_round_rect(58, 398, 124, 22, 8, 0x142033u);
    draw_text_plain_center(120, 406, "SWIPE UP TO HOP", 1, 0xf4f7fbu);
}

static void blend_round_shadow(int x, int y, int w, int h, uint32_t c, int a)
{
    /* Soft block shadow behind a menu card. */
    blend_rect(x + 4, y + 4, w - 8, h - 8, c, a);
    blend_rect(x, y + 4, w, h - 8, c, a);
    blend_rect(x + 4, y, w - 8, h, c, a);
}

static void draw_card(int x, int y, int w, int h)
{
    blend_round_shadow(x + 5, y + 6, w, h, 0x05080fu, 110);
    fill_round_rect(x - 2, y - 2, w + 4, h + 4, 16, 0xffd35au);
    fill_round_rect(x, y, w, h, 14, 0x17263au);
    fill_rect(x + 16, y + 2, w - 32, 1, 0x243a55u);
}

static void draw_button(int x, int y, int w, int h, const char *label, int hot)
{
    uint32_t green = hot ? 0x5fc23au : 0x4eaa2fu;
    blend_rect(x + 2, y + 4, w, h, 0x081018u, 120);
    fill_round_rect(x, y + 3, w, h, 12, 0x2d6d22u);
    fill_round_rect(x, y, w, h, 12, green);
    fill_round_rect(x + 2, y + 2, w - 4, 3, 1, shade_col(green, 126));
    int tw = text_w(label, 2);
    draw_text_sh(120 - tw / 2, y + (h - 14) / 2, label, 2, 0xffffffu, 0x1c4a16u);
}

static void draw_title(void)
{
    blend_rect(0, 0, FB_W, FB_H, 0x08101cu, 135);
    int x = 18, y = 56, w = 204, h = 284;
    draw_card(x, y, w, h);

    draw_chicken(120, 112, 2);

    draw_text_center(120, 150, "CROSSY", 4, 0xffd23fu, 0x0b1320u);
    draw_text_center(120, 182, "ROAD", 4, 0xffffffu, 0x0b1320u);

    char buf[16];
    char b[24];
    int n = 0;
    const char *p = "BEST ";
    while (*p) b[n++] = *p++;
    itoa_u(s_best, buf);
    for (int i = 0; buf[i]; i++) b[n++] = buf[i];
    b[n] = 0;
    draw_text_plain_center(120, 223, b, 2, 0xcfe6ffu);

    int hot = (int)((s_anim_ms / 450u) & 1u);
    draw_button(38, 250, 164, 42, "TAP TO START", hot);

    draw_text_plain_center(120, 302, "SWIPE UP TO HOP", 1, 0xa9c6e2u);
    draw_text_plain_center(120, 315, "SWIPE SIDES TO STEER", 1, 0xa9c6e2u);
}

static void draw_over(void)
{
    blend_rect(0, 0, FB_W, FB_H, 0x08101cu, 145);
    int x = 26, y = 86, w = 188, h = 254;
    draw_card(x, y, w, h);

    draw_text_center(120, 104, "GAME OVER", 3, 0xffd23fu, 0x0b1320u);
    const char *cause = (s_death == DEATH_SPLASH) ? "SPLASH!" : "SPLAT!";
    uint32_t cc = (s_death == DEATH_SPLASH) ? 0x88d6ffu : 0xff8c7au;
    draw_text_plain_center(120, 138, cause, 2, cc);

    draw_text_plain_center(120, 168, "SCORE", 1, 0x9fb2c8u);
    char buf[16];
    itoa_u(s_score, buf);
    draw_text_center(120, 180, buf, 4, 0xffffffu, 0x0b1320u);

    char b[24];
    int n = 0;
    const char *p = "BEST ";
    while (*p) b[n++] = *p++;
    itoa_u(s_best, buf);
    for (int i = 0; buf[i]; i++) b[n++] = buf[i];
    b[n] = 0;
    draw_text_plain_center(120, 218, b, 2, 0xcfe6ffu);

    if (s_new_best)
        draw_text_plain_center(120, 240, "NEW BEST!", 2, 0xffd23fu);

    int hot = (int)((s_anim_ms / 450u) & 1u);
    draw_button(38, 270, 164, 38, "TAP TO RETRY", hot);
}

static void draw_frame(void)
{
    s_fb = hb_raw_fb();
    draw_world();
    draw_player();
    if (s_state == ST_PLAY) {
        draw_hud();
        draw_hint();
    } else if (s_state == ST_TITLE) {
        draw_title();
    } else {
        draw_over();
    }
}

/* --------------------------------------------------------------- touch ---- */
static int swipe_dir(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx;
    int ay = dy < 0 ? -dy : dy;
    if (ax >= ay) return dx >= 0 ? HOP_RIGHT : HOP_LEFT;
    return dy < 0 ? HOP_UP : HOP_DOWN;
}

static void gesture_action(int dir)
{
    if (s_state == ST_PLAY) request_hop(dir);
    else start_run();
}

static void handle_touch(const hb_spoint_t *t)
{
    int down = t->down;
    int x = t->x, y = t->y;
    if (x < 0) x = 0;
    else if (x >= FB_W) x = FB_W - 1;
    if (y < 0) y = 0;
    else if (y >= FB_H) y = FB_H - 1;

    if (down) {
        if (!s_prev_down) {
            s_press_x = s_last_x = x;
            s_press_y = s_last_y = y;
            s_swipe_done = 0;
            s_touch_locked = 0;
        } else {
            s_last_x = x;
            s_last_y = y;
            if (!s_swipe_done && !s_touch_locked) {
                int dx = x - s_press_x, dy = y - s_press_y;
                int ax = dx < 0 ? -dx : dx;
                int ay = dy < 0 ? -dy : dy;
                if (ax >= SWIPE_MIN || ay >= SWIPE_MIN) {
                    s_swipe_done = 1;
                    gesture_action(swipe_dir(dx, dy));
                }
            }
        }
    } else if (s_prev_down) {
        s_last_x = x;
        s_last_y = y;
        if (!s_swipe_done && !s_touch_locked) {
            int dx = s_last_x - s_press_x, dy = s_last_y - s_press_y;
            int ax = dx < 0 ? -dx : dx;
            int ay = dy < 0 ? -dy : dy;
            if (ax >= SWIPE_MIN || ay >= SWIPE_MIN)
                gesture_action(swipe_dir(dx, dy));
            else if (ax < TAP_MAX && ay < TAP_MAX)
                gesture_action(HOP_UP);
        }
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
    s_best = 0;
    s_score = 0;
    s_row = 0;
    s_x = 0.0f;
    s_time = 0.0f;
    s_cam_row = 0.0f;
    s_hop_active = 0;
    s_hop_t = 0.0f;
    s_queued_dir = -1;
    s_from_row = s_to_row = 0;
    s_from_x = s_to_x = 0.0f;
    s_prev_down = 0;
    s_touch_locked = 0;
    s_swipe_done = 0;
    s_moved_once = 0;
    s_death = DEATH_NONE;
    s_new_best = 0;
    s_run_count = 0;
    s_anim_ms = 0;
    s_last_ms = hb_time_uptime_ms();
    s_seed = hash_u32(0x51a7c0deu ^ hb_time_uptime_ms());
    if (s_seed == 0) s_seed = 0x9e3779b9u;
    sfx_init();
    load_best();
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

    if (s_state == ST_TITLE) {
        s_time += dt;
        sfx_advance(dt);
    } else if (s_state == ST_PLAY) {
        update_play(dt);
        if (s_state == ST_PLAY) update_cam(dt);
    } else {
        sfx_advance(dt);
    }

    draw_frame();
}
