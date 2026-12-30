/*
 * papertoss — a compact Paper Toss style office trash-bin game for iPod nano 7.
 *
 * RAW_SURFACE game: no LVGL. A first-person office scene is drawn straight into
 * the 240x432 framebuffer. Swipe up on the screen to throw a crumpled paper
 * ball at the bin. Swipe length sets throw power, swipe angle sets left/right
 * aim, and a desk fan blows the ball sideways. Clean center shots score +2.
 *
 * The ball moves in a small 3D world (x sideways, y up, z into the room) and
 * is projected with a simple pinhole camera. The best score is saved under
 * /Data/PaperToss so it survives relaunches. Three short WAV effects (throw,
 * bounce, score) are embedded in the app, written to /Data/PaperToss on first
 * launch, and played through the SDK audio player.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "sfx_data.h"

/* ---------------------------------------------------------------- layout --- */
#define FB_W        240
#define FB_H        432
#define TOP_H       44

/* Projection: camera above the floor looking straight into the room. */
#define CX          120
#define HORIZON     132
#define FOCAL       310.0f
#define CAM_Y       95.0f
#define CAM_Z       -80.0f
#define WALL_Y      188

/* Bin and ball world sizes in centimetres. */
#define BIN_Z           220.0f
#define BIN_RIM_Y       58.0f
#define BIN_CATCH_D     58.0f      /* generous depth of the opening */
#define BIN_CATCH_W     12.0f
#define BIN_VIS_HW      34.0f      /* half width used for the drawing */
#define BALL_R          6.0f

#define START_X     0.0f
#define START_Y     26.0f
#define START_Z     20.0f

#define GRAV        980.0f
#define WIND_ACC    36.0f          /* cm/s^2 for each wind step */
#define SWIPE_MIN   22             /* pixels of upward drag to throw */
#define SWEET_P0    0.27f          /* power range that reaches the bin */
#define SWEET_P1    0.54f
#define RESULT_TIME 0.95f
#define SCORE_TIME  0.90f

#define DATA_DIR    "/Data/PaperToss"
#define BEST_PATH   DATA_DIR "/best"

/* ------------------------------------------------------------- font 5x7 --- */
static const uint8_t FONT5X7[39][7] = {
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
};

static const int VEC8[8][2] = {
    { 100, 0 }, { 71, 71 }, { 0, 100 }, { -71, 71 },
    { -100, 0 }, { -71, -71 }, { 0, -100 }, { 71, -71 },
};

/* ----------------------------------------------------------- game state --- */
enum { ST_READY, ST_FLY, ST_MISS, ST_SCORE };

static uint32_t *s_fb;
static int s_state = ST_READY;
static int s_wind;                  /* -3..3, positive blows right */
static float s_bin_x;               /* bin centre, world x */
static float s_x, s_y, s_z;         /* ball position */
static float s_vx, s_vy, s_vz;
static float s_spin;
static float s_timer;
static int s_score, s_best, s_streak, s_msg_type;
static int s_prev_down, s_dragging;
static int s_sx, s_sy, s_cx, s_cy;  /* swipe start and current point */
static uint32_t s_rng;
static uint32_t s_last_ms, s_anim_ms;

static uint32_t rnd_u32(void)
{
    uint32_t x = s_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng = x;
    return x;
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

static uint32_t mix_col(uint32_t a, uint32_t b, int t, int n)
{
    if (n <= 0) return a;
    int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
    int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
    int r = ar + (br - ar) * t / n;
    int g = ag + (bg - ag) * t / n;
    int bl = ab + (bb - ab) * t / n;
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

static void draw_line(int x0, int y0, int x1, int y1, int thick, uint32_t c)
{
    if (thick <= 0) return;
    int dx = x1 - x0, dy = y1 - y0;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    int err = dx - dy;
    int half = thick / 2;
    for (;;) {
        if (thick <= 1) put_px(x0, y0, c);
        else fill_rect(x0 - half, y0 - half, thick, thick, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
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
    if (c == '+') return 38;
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
    draw_text(x + 1, y + 1, s, scale, shadow);
    draw_text(x, y, s, scale, col);
}

static void draw_text_center(int cx, int y, const char *s, int scale,
                             uint32_t col, uint32_t shadow)
{
    int w = text_w(s, scale);
    draw_text_sh(cx - w / 2, y, s, scale, col, shadow);
}

/* ------------------------------------------------------------- physics ---- */
static float swipe_power(int dy_up)
{
    float p = ((float)dy_up - 15.0f) / 160.0f;
    if (p < 0.0f) p = 0.0f;
    else if (p > 1.0f) p = 1.0f;
    return p;
}

static void arm_ball(void)
{
    s_state = ST_READY;
    s_msg_type = 0;
    s_dragging = 0;
    s_x = START_X;
    s_y = START_Y;
    s_z = START_Z;
    s_vx = s_vy = s_vz = 0.0f;
    s_spin = 0.0f;
}

static void place_target(void)
{
    int off = 4 + (int)(rnd_u32() % 13u);       /* 4..16 cm */
    s_bin_x = (rnd_u32() & 1u) ? (float)off : -(float)off;
    s_wind = (int)(rnd_u32() % 7u) - 3;         /* -3..3 */
}

static void next_round(void)
{
    arm_ball();
    place_target();
}

static void load_best(void)
{
    uint32_t v = 0;
    if (hb_fs_read(BEST_PATH, &v, (uint32_t)sizeof v) == (uint32_t)sizeof v &&
        v <= 1000000u)
        s_best = (int)v;
}

static void ensure_data_dir(void)
{
    hb_fs_mkdir("/Data");
    hb_fs_mkdir(DATA_DIR);
}

static void save_best(void)
{
    uint32_t v = (uint32_t)s_best;
    ensure_data_dir();
    hb_fs_write(BEST_PATH, &v, (uint32_t)sizeof v);
}

/* --------------------------------------------------------------- sound ---- */
/* The WAV files last 0.15 s (throw), 0.10 s (bounce) and 0.34 s (score).
   Gameplay leaves at least 0.26 s between calls, so the SDK's single-shot
   audio job is free before the next sound starts. */
enum { SFX_THROW, SFX_BOUNCE, SFX_SCORE, SFX_COUNT };

static const struct {
    const char *path;
    const uint8_t *wav;
    uint32_t size;
} SFX_FILES[SFX_COUNT] = {
    { DATA_DIR "/throw.wav",  SFX_THROW_WAV,  (uint32_t)sizeof SFX_THROW_WAV  },
    { DATA_DIR "/bounce.wav", SFX_BOUNCE_WAV, (uint32_t)sizeof SFX_BOUNCE_WAV },
    { DATA_DIR "/score.wav",  SFX_SCORE_WAV,  (uint32_t)sizeof SFX_SCORE_WAV  },
};

#define SFX_VOL_THROW      0x2400u
#define SFX_VOL_BOUNCE_MIN 0x1200u
#define SFX_VOL_BOUNCE     0x2800u
#define SFX_VOL_SCORE      0x3400u
#define SFX_VOL_SWISH      0x3800u

static uint8_t s_sfx_ok;            /* bit per sound that is on disk */
static int s_bounce_done;           /* one bounce sound per throw */

static void sfx_init(void)
{
    s_sfx_ok = 0;
    ensure_data_dir();
    for (int i = 0; i < SFX_COUNT; i++) {
        if (hb_fs_size(SFX_FILES[i].path) == SFX_FILES[i].size ||
            hb_fs_write(SFX_FILES[i].path, SFX_FILES[i].wav, SFX_FILES[i].size))
            s_sfx_ok |= (uint8_t)(1u << i);
    }
}

static void sfx_play(int id, uint32_t volume)
{
    if (s_sfx_ok & (uint8_t)(1u << id))
        hb_audio_play_wav_main(SFX_FILES[id].path, volume);
}

static void start_miss(void)
{
    if (s_state != ST_FLY) return;
    s_state = ST_MISS;
    s_timer = RESULT_TIME;
    s_streak = 0;
    s_msg_type = 0;
}

static void on_score(float xc, float zc)
{
    float dx = xc - s_bin_x;
    float dz = zc - BIN_Z;
    if (dx < 0.0f) dx = -dx;
    if (dz < 0.0f) dz = -dz;
    int swish = (dx < 7.0f && dz < 16.0f);
    int pts = swish ? 2 : 1;
    s_score += pts;
    s_streak++;
    s_msg_type = swish ? 2 : 1;
    if (s_score > s_best) {
        s_best = s_score;
        save_best();
    }
    s_state = ST_SCORE;
    s_timer = SCORE_TIME;
    s_dragging = 0;
    sfx_play(SFX_SCORE, swish ? SFX_VOL_SWISH : SFX_VOL_SCORE);
}

static void launch_ball(int dx_px, int dy_up)
{
    if (dx_px > 110) dx_px = 110;
    else if (dx_px < -110) dx_px = -110;
    float p = swipe_power(dy_up);
    s_x = START_X;
    s_y = START_Y;
    s_z = START_Z;
    s_vx = (float)dx_px;
    s_vz = 180.0f + 370.0f * p;
    s_vy = 240.0f + 260.0f * p;
    s_spin = 0.0f;
    s_msg_type = 0;
    s_state = ST_FLY;
    s_dragging = 0;
    s_bounce_done = 0;
    sfx_play(SFX_THROW, SFX_VOL_THROW);
}

static void step_ball(float dt)
{
    float px = s_x, py = s_y, pz = s_z;
    s_vx += (float)s_wind * WIND_ACC * dt;
    s_vy -= GRAV * dt;
    s_x += s_vx * dt;
    s_y += s_vy * dt;
    s_z += s_vz * dt;
    s_spin += dt * 6.0f;

    if (s_state == ST_FLY && s_vy < 0.0f && py > BIN_RIM_Y && s_y <= BIN_RIM_Y) {
        float denom = py - s_y;
        if (denom > 0.0001f) {
            float f = (py - BIN_RIM_Y) / denom;
            float xc = px + (s_x - px) * f;
            float zc = pz + (s_z - pz) * f;
            if (zc >= BIN_Z - BIN_CATCH_D && zc <= BIN_Z + BIN_CATCH_D &&
                xc >= s_bin_x - BIN_CATCH_W && xc <= s_bin_x + BIN_CATCH_W) {
                on_score(xc, zc);
                return;
            }
            start_miss();
        }
    }

    if (s_y <= BALL_R) {
        s_y = BALL_R;
        float impact = -s_vy;
        if (s_vy < -45.0f) {
            s_vy = -s_vy * 0.36f;
            s_vx *= 0.62f;
            s_vz *= 0.62f;
        } else {
            s_vy = 0.0f;
            s_vx *= 0.82f;
            s_vz *= 0.82f;
        }
        if (!s_bounce_done) {
            s_bounce_done = 1;
            if (impact > 110.0f) {
                uint32_t vol = (uint32_t)(impact * 14.0f);
                if (vol > SFX_VOL_BOUNCE) vol = SFX_VOL_BOUNCE;
                else if (vol < SFX_VOL_BOUNCE_MIN) vol = SFX_VOL_BOUNCE_MIN;
                sfx_play(SFX_BOUNCE, vol);
            }
        }
        if (s_state == ST_FLY) start_miss();
    }
}

static void step_game(float dt)
{
    if (s_state == ST_READY) return;
    if (s_state == ST_FLY) {
        step_ball(dt);
        return;
    }
    s_timer -= dt;
    if (s_state == ST_MISS) step_ball(dt);
    if (s_timer <= 0.0f) next_round();
}

/* ----------------------------------------------------------- projection --- */
static int iround(float v)
{
    return (int)(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

static float scale_at(float z)
{
    float d = z - CAM_Z;
    if (d < 5.0f) d = 5.0f;
    return FOCAL / d;
}

static int proj_x(float x, float z) { return CX + iround(x * scale_at(z)); }
static int proj_y(float y, float z) { return HORIZON - iround((y - CAM_Y) * scale_at(z)); }

static int ball_radius_at(float z)
{
    int r = iround(BALL_R * scale_at(z));
    if (r < 4) r = 4;
    else if (r > 24) r = 24;
    return r;
}

/* --------------------------------------------------------------- room ----- */
static void draw_room(void)
{
    /* wall, subtle vertical gradient */
    for (int i = 0; i < 9; i++) {
        int y0 = TOP_H + (WALL_Y - TOP_H) * i / 9;
        int y1 = TOP_H + (WALL_Y - TOP_H) * (i + 1) / 9;
        fill_rect(0, y0, FB_W, y1 - y0, mix_col(0xe6dac6u, 0xcdbda2u, i, 8));
    }

    /* window with blinds */
    fill_rect(16, 50, 88, 80, 0x5b4e40u);
    fill_rect(18, 52, 84, 76, 0x70614fu);
    fill_rect(21, 55, 78, 70, 0xb9dcf0u);
    for (int i = 0; i < 4; i++)
        fill_rect(21, 55 + i * 16, 78, 16, mix_col(0x78b6e4u, 0xc3e2f4u, i, 3));
    for (int y = 58; y < 121; y += 6) {
        fill_rect(21, y, 78, 2, 0xe9eef2u);
        fill_rect(21, y + 2, 78, 1, 0xb2c0cau);
    }
    fill_rect(36, 55, 1, 68, 0xd5dde3u);
    fill_rect(82, 55, 1, 68, 0xd5dde3u);
    fill_rect(12, 128, 96, 5, 0x705f4cu);
    fill_rect(12, 128, 96, 1, 0x8e7a63u);
    fill_rect(16, 133, 88, 1, 0xbcab92u);

    /* wall clock */
    fill_ellipse(190, 82, 19, 19, 0x4c3b2eu);
    fill_ellipse(190, 82, 16, 16, 0xfbf2dfu);
    fill_rect(189, 68, 2, 3, 0x5d4d3eu);
    fill_rect(189, 93, 2, 3, 0x5d4d3eu);
    fill_rect(176, 81, 3, 2, 0x5d4d3eu);
    fill_rect(201, 81, 3, 2, 0x5d4d3eu);
    draw_line(190, 82, 183, 74, 2, 0x2b3442u);
    draw_line(190, 82, 200, 73, 1, 0x2b3442u);
    fill_ellipse(190, 82, 2, 2, 0xb14a3au);

    /* baseboard */
    fill_rect(0, WALL_Y - 8, FB_W, 8, 0x6d5c49u);
    fill_rect(0, WALL_Y - 8, FB_W, 1, 0x907c64u);
    fill_rect(0, WALL_Y - 1, FB_W, 1, 0x4a3f33u);

    /* carpeted floor */
    for (int i = 0; i < 7; i++) {
        int y0 = WALL_Y + (FB_H - WALL_Y) * i / 7;
        int y1 = WALL_Y + (FB_H - WALL_Y) * (i + 1) / 7;
        fill_rect(0, y0, FB_W, y1 - y0, mix_col(0x55637eu, 0x343f58u, i, 6));
    }
    int wspan = WALL_Y - HORIZON;
    int yspan = FB_H - HORIZON;
    for (int xb = -120; xb <= 360; xb += 60) {
        int xw = CX + (xb - CX) * wspan / yspan;
        draw_line(xw, WALL_Y, xb, FB_H, 1, 0x2c364bu);
    }
    static const int seam[7] = { 198, 212, 232, 260, 296, 344, 404 };
    for (int i = 0; i < 7; i++)
        fill_rect(0, seam[i], FB_W, 1, 0x2c364bu);
}

static void draw_wind_streaks(void)
{
    if (s_wind == 0) return;
    int dir = s_wind > 0 ? 1 : -1;
    int mag = s_wind > 0 ? s_wind : -s_wind;
    int speed = 55 + mag * 22;
    int phase = (int)((s_anim_ms * (uint32_t)speed / 1000u) % 180u);
    for (int row = 0; row < 3; row++) {
        for (int k = 0; k < 2; k++) {
            int b = 30 + ((phase + row * 61 + k * 90) % 180);
            int x = dir > 0 ? b : (FB_W - 16 - b);
            blend_rect(x, 136 + row * 10, 16, 2, 0xeaf3fcu, 64);
        }
    }
}

/* ---------------------------------------------------------------- fan ----- */
static void draw_fan(void)
{
    int cx = (s_wind > 0) ? 27 : 213;
    int cy = 186;

    /* shadow, stand, base */
    fill_ellipse(cx, 270, 24, 6, 0x2b3449u);
    fill_rect(cx - 3, cy + 18, 6, 56, 0x4a5668u);
    fill_rect(cx - 3, cy + 18, 2, 56, 0x6d7b8fu);
    fill_ellipse(cx, 264, 23, 7, 0x394354u);
    fill_ellipse(cx, 262, 19, 5, 0x59677du);
    fill_ellipse(cx - 7, 261, 6, 2, 0x77879eu);
    fill_rect(cx - 5, cy + 16, 10, 12, 0x3c4758u);

    /* housing ring and dark interior */
    fill_ellipse(cx, cy, 25, 25, 0x8c9aaeu);
    fill_ellipse(cx, cy, 21, 21, 0x1e2733u);

    /* rotating blades */
    int mag = s_wind < 0 ? -s_wind : s_wind;
    uint32_t period = (uint32_t)(s_wind == 0 ? 140 : 84 - 14 * mag);
    int step = (int)((s_anim_ms / period) % 8u);
    for (int i = 0; i < 4; i++) {
        int d = (step + i * 2) & 7;
        int x1 = cx + VEC8[d][0] * 4 / 100, y1 = cy + VEC8[d][1] * 4 / 100;
        int x2 = cx + VEC8[d][0] * 17 / 100, y2 = cy + VEC8[d][1] * 17 / 100;
        draw_line(x1, y1, x2, y2, 4, 0xa8c1deu);
        draw_line(x1, y1, x2, y2, 1, 0xd0e1f4u);
    }
    for (int d = 0; d < 8; d++) {
        draw_line(cx + VEC8[d][0] * 4 / 100, cy + VEC8[d][1] * 4 / 100,
                  cx + VEC8[d][0] * 21 / 100, cy + VEC8[d][1] * 21 / 100,
                  1, 0x3f4b5du);
    }
    fill_ellipse(cx, cy, 5, 5, 0xdfe7f1u);
    fill_ellipse(cx, cy, 2, 2, 0x8d9bb0u);
}

/* --------------------------------------------------------------- bin ------ */
static void draw_bin(void)
{
    float sc = scale_at(BIN_Z);
    int bx = CX + iround(s_bin_x * sc);
    int y_top = HORIZON - iround((BIN_RIM_Y - CAM_Y) * sc);
    int y_bot = HORIZON - iround((0.0f - CAM_Y) * sc);
    int hw_top = iround(BIN_VIS_HW * sc);
    int hw_bot = iround((float)hw_top * 0.72f);
    int span = y_bot - y_top;

    /* floor shadow */
    fill_ellipse(bx + 3, y_bot + 4, hw_bot + 10, 7, 0x2a3347u);
    fill_ellipse(bx + 1, y_bot + 2, hw_bot + 3, 4, 0x232c3du);

    /* tapered body */
    for (int y = y_top; y < y_bot; y++) {
        int half = hw_top - (hw_top - hw_bot) * (y - y_top) / span;
        fill_rect(bx - half, y, 2 * half + 1, 1, 0x8c98aau);
        fill_rect(bx - half, y, 2, 1, 0xaab5c3u);
        fill_rect(bx + half - 1, y, 2, 1, 0x657182u);
    }
    /* horizontal ribs */
    for (int y = y_top + 6; y < y_bot - 3; y += 7) {
        int half = hw_top - (hw_top - hw_bot) * (y - y_top) / span;
        fill_rect(bx - half + 1, y, 2 * half - 1, 1, 0x677384u);
    }
    /* vertical ribs */
    for (int i = -4; i <= 4; i++) {
        int xt = bx + i * hw_top / 5;
        int xbt = bx + i * hw_bot / 5;
        draw_line(xt, y_top + 4, xbt, y_bot - 2, 1, 0x6b7788u);
    }
    /* base band */
    fill_rect(bx - hw_bot, y_bot - 3, 2 * hw_bot + 1, 3, 0x5c6777u);
    fill_rect(bx - hw_bot, y_bot - 3, 2 * hw_bot + 1, 1, 0x7f8b9bu);

    /* rim and dark opening */
    fill_ellipse(bx, y_top, hw_top, 7, 0xc9d3dfu);
    fill_ellipse(bx, y_top, hw_top - 3, 4, 0x2a323eu);
    fill_ellipse(bx, y_top + 1, hw_top - 6, 3, 0x141a23u);
}

/* --------------------------------------------------------------- hand ----- */
static void draw_hand_back(void)
{
    /* sleeve and cuff */
    fill_rect(91, 408, 58, 24, 0x2f4e7cu);
    fill_rect(91, 408, 58, 1, 0x4b70a4u);
    fill_rect(91, 408, 58, 3, 0x223a5eu);
    /* palm */
    fill_ellipse(120, 390, 29, 24, 0xdfa97fu);
    fill_ellipse(120, 397, 26, 15, 0xd59b72u);
}

static void draw_hand_fingers(int hold)
{
    int fy = hold ? 363 : 374;
    for (int i = 0; i < 4; i++) {
        int fx = 103 + i * 9;
        fill_ellipse(fx, fy, 5, 9, 0xbb845eu);
        fill_ellipse(fx, fy, 4, 8, 0xe8b78fu);
    }
    int ty = hold ? 354 : 368;
    fill_ellipse(141, ty, 7, 11, 0xb9825cu);
    fill_ellipse(140, ty - 1, 5, 9, 0xe8b78fu);
}

/* -------------------------------------------------------------- paper ----- */
static void ball_pt(int cx, int cy, int rot, int u, int v, int *ox, int *oy)
{
    int a = VEC8[rot & 7][0], b = VEC8[rot & 7][1];
    *ox = cx + (a * u - b * v) / 100;
    *oy = cy + (b * u + a * v) / 100;
}

static void draw_paper_ball(int cx, int cy, int r, int rot)
{
    if (r < 1) r = 1;
    int r2 = r * r;
    int rim2 = (r - 1) * (r - 1);
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 > r2) continue;
            uint32_t c;
            if (r > 2 && d2 > rim2) {
                c = 0x8a8477u;
            } else {
                int lit = 218 - (dx * 38 + dy * 48) / r;
                if (lit < 150) lit = 150;
                else if (lit > 252) lit = 252;
                c = ((uint32_t)lit << 16) | ((uint32_t)(lit - 3) << 8) |
                    (uint32_t)(lit - 16);
            }
            put_px(cx + dx, cy + dy, c);
        }
    }
    if (r >= 8) {
        int x1, y1, x2, y2, x3, y3, x4, y4;
        ball_pt(cx, cy, rot, -r * 55 / 100, -r * 20 / 100, &x1, &y1);
        ball_pt(cx, cy, rot,  r * 10 / 100,  r * 25 / 100, &x2, &y2);
        ball_pt(cx, cy, rot,  r * 55 / 100, -r * 15 / 100, &x3, &y3);
        draw_line(x1, y1, x2, y2, 1, 0x948d7fu);
        draw_line(x2, y2, x3, y3, 1, 0x948d7fu);
        ball_pt(cx, cy, rot, -r * 20 / 100, r * 50 / 100, &x1, &y1);
        ball_pt(cx, cy, rot,  r * 30 / 100, r * 40 / 100, &x4, &y4);
        draw_line(x1, y1, x4, y4, 1, 0xa39c8eu);
    } else if (r >= 4) {
        int x1, y1, x2, y2;
        ball_pt(cx, cy, rot, -r * 45 / 100, -r * 10 / 100, &x1, &y1);
        ball_pt(cx, cy, rot,  r * 35 / 100,  r * 25 / 100, &x2, &y2);
        draw_line(x1, y1, x2, y2, 1, 0x9a9385u);
    }
}

static void draw_ball_shadow(void)
{
    if (s_state != ST_FLY && s_state != ST_MISS) return;
    int sx = proj_x(s_x, s_z);
    int sy = proj_y(0.0f, s_z);
    int rx = ball_radius_at(s_z) + 2;
    int ry = rx / 3;
    if (ry < 2) ry = 2;
    blend_ellipse(sx, sy, rx, ry, 0x141a28u, 85);
}

static void draw_flight_ball(void)
{
    if (s_state != ST_FLY && s_state != ST_MISS) return;
    int sx = proj_x(s_x, s_z);
    int sy = proj_y(s_y, s_z);
    int r = ball_radius_at(s_z);
    draw_paper_ball(sx, sy, r, ((int)(s_spin * 2.0f)) & 7);
}

/* --------------------------------------------------------- ready/status --- */
static void draw_ready_ui(void)
{
    if (s_state != ST_READY) return;
    if (s_dragging) {
        int dy = s_sy - s_cy;
        if (dy < 0) dy = 0;
        float p = swipe_power(dy);
        const int bx = 70, by = 302, bw = 100, bh = 12;
        fill_rect(bx - 1, by - 1, bw + 2, bh + 2, 0xf3ead7u);
        fill_rect(bx, by, bw, bh, 0x202a3bu);
        int good = (p >= SWEET_P0 && p <= SWEET_P1);
        uint32_t col = good ? 0x7ee081u : 0xf2b64bu;
        int fillw = (int)((float)(bw - 4) * p + 0.5f);
        if (fillw > 0) fill_rect(bx + 2, by + 2, fillw, bh - 4, col);
        int m0 = bx + 2 + (int)((float)(bw - 4) * SWEET_P0);
        int m1 = bx + 2 + (int)((float)(bw - 4) * SWEET_P1);
        fill_rect(m0, by - 4, 1, 3, 0xf5efe3u);
        fill_rect(m0, by + bh + 1, 1, 3, 0xf5efe3u);
        fill_rect(m1, by - 4, 1, 3, 0xf5efe3u);
        fill_rect(m1, by + bh + 1, 1, 3, 0xf5efe3u);
        draw_text_center(CX, 286, "POWER", 1, 0xf5efe3u, 0x1e2636u);
    } else {
        draw_text_center(CX, 302, "SWIPE UP TO THROW", 1, 0xf7f1e3u, 0x252d3eu);
    }
}

static void draw_hud(void)
{
    fill_rect(0, 0, FB_W, TOP_H, 0x111823u);
    fill_rect(0, TOP_H - 1, FB_W, 1, 0x2b3749u);

    char buf[16];
    draw_text(8, 6, "SCORE", 1, 0x91a4bbu);
    itoa_u(s_score, buf);
    draw_text_sh(8, 17, buf, 2, 0xf7f9fcu, 0x06090fu);
    if (s_streak >= 2) {
        char st[20];
        const char *p = "STREAK ";
        int n = 0;
        while (*p) st[n++] = *p++;
        itoa_u(s_streak, buf);
        for (int i = 0; buf[i]; i++) st[n++] = buf[i];
        st[n] = 0;
        draw_text(8, 34, st, 1, 0xffd166u);
    }

    draw_text_center(CX, 6, "WIND", 1, 0x91a4bbu, 0x06090fu);
    if (s_wind == 0) {
        draw_text_center(CX, 19, "CALM", 1, 0x9db2c9u, 0x06090fu);
    } else {
        int dir = s_wind > 0 ? 1 : -1;
        int mag = s_wind > 0 ? s_wind : -s_wind;
        for (int i = 0; i < 3; i++) {
            uint32_t col = (i < mag) ? 0x6fd3ffu : 0x2e3b4fu;
            int chx = CX + (i - 1) * 11;
            if (dir > 0) {
                draw_line(chx - 3, 18, chx + 2, 23, 2, col);
                draw_line(chx + 2, 23, chx - 3, 28, 2, col);
            } else {
                draw_line(chx + 3, 18, chx - 2, 23, 2, col);
                draw_line(chx - 2, 23, chx + 3, 28, 2, col);
            }
        }
    }

    int bw = text_w("BEST", 1);
    draw_text(FB_W - 8 - bw, 6, "BEST", 1, 0x91a4bbu);
    itoa_u(s_best, buf);
    int vw = text_w(buf, 2);
    draw_text_sh(FB_W - 8 - vw, 17, buf, 2, 0xf7f9fcu, 0x06090fu);
}

static void draw_popup(void)
{
    char buf[24];
    if (s_state == ST_SCORE) {
        const char *msg = (s_msg_type == 2) ? "SWISH! +2" : "+1";
        draw_text_center(CX, 132, msg, 2, 0xffe27au, 0x33260bu);
        if (s_streak >= 3) {
            const char *p = "STREAK ";
            int n = 0;
            while (*p) buf[n++] = *p++;
            itoa_u(s_streak, buf + n);
            draw_text_center(CX, 152, buf, 1, 0xfff1c2u, 0x33260bu);
        }
    } else if (s_state == ST_MISS) {
        draw_text_center(CX, 134, "MISS", 2, 0xff9d90u, 0x351a16u);
    }
}

static void draw_frame(void)
{
    s_fb = hb_raw_fb();
    int ball_behind = (s_state == ST_FLY || s_state == ST_MISS) && s_z > BIN_Z;
    draw_room();
    draw_wind_streaks();
    draw_fan();
    draw_ball_shadow();
    if (ball_behind) draw_flight_ball();
    draw_bin();
    draw_hand_back();
    if (s_state == ST_READY) {
        int hx = proj_x(START_X, START_Z);
        int hy = proj_y(START_Y, START_Z);
        draw_paper_ball(hx, hy, ball_radius_at(START_Z), 2);
    }
    draw_hand_fingers(s_state == ST_READY);
    if (!ball_behind) draw_flight_ball();
    draw_ready_ui();
    draw_hud();
    draw_popup();
}

/* --------------------------------------------------------------- touch ---- */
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
            if (s_state == ST_READY && y >= TOP_H) {
                s_dragging = 1;
                s_sx = s_cx = x;
                s_sy = s_cy = y;
            }
        } else if (s_dragging) {
            s_cx = x;
            s_cy = y;
        }
    } else {
        if (s_prev_down && s_dragging) {
            s_cx = x;
            s_cy = y;
            s_dragging = 0;
            int dy_up = s_sy - s_cy;
            int dx = s_cx - s_sx;
            if (dy_up >= SWIPE_MIN) launch_ball(dx, dy_up);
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
    s_rng = 0x51a7c0deu;
    s_score = 0;
    s_streak = 0;
    s_best = 0;
    sfx_init();
    load_best();
    s_prev_down = 0;
    s_dragging = 0;
    s_anim_ms = 0;
    s_last_ms = hb_time_uptime_ms();
    /* first round is gentle: bin slightly right, light wind from the right */
    s_bin_x = 6.0f;
    s_wind = -1;
    arm_ball();
}

void hb_raw_frame(const hb_spoint_t *t)
{
    handle_touch(t);

    uint32_t now = hb_time_uptime_ms();
    uint32_t dt_ms = now - s_last_ms;
    s_last_ms = now;
    if (dt_ms > 50u) dt_ms = 50u;
    s_anim_ms += dt_ms;
    if (s_state != ST_READY) step_game((float)dt_ms * 0.001f);

    draw_frame();
}
