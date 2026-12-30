/* Host test harness for Monkey Ball (fan clone). Builds the app for the
 * desktop with stubbed SDK calls, checks stage maps, ball physics, touch and
 * joystick, bananas, pillars, goal, falls, stage flow, save file, sfx and
 * looped-voice music modules, draws PPM screenshots for visual review, and
 * prints one line: checks N, fails F. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <sys/stat.h>
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "hb_shared.h"
#include "stage.h"
#include "game.h"
#include "draw.h"
#include "sfx.h"
#include "music.h"

/* ---------- SDK stubs ---------- */
static uint32_t g_fb[240 * 432];
uint32_t *hb_raw_fb(void) { return g_fb; }

static uint32_t g_now = 700000;
uint32_t hb_time_uptime_ms(void) { return g_now; }

hb_shared_t g_shared;
hb_shared_t *hb_shared = &g_shared;
static int g_home_down;
bool hb_button_pressed(hb_button_t b) { return b == HB_BTN_HOME && g_home_down; }

static uint32_t get_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

typedef struct {
    const uint8_t *desc;
    uint32_t frames;        /* buffer frames */
    uint32_t pos;
    uint32_t cut;           /* early-end countdown; 0 = run to buffer end */
    uint32_t first_count;   /* counter written by voice_fix */
    uint32_t last_rearm;    /* counter latched on the last self re-arm */
    int playing;
    int loops;
} HostVoice;
static HostVoice g_sim;
static int g_sim_stuck;
static int g_sim_fix_fail;              /* voice_fix returns 0: no attach */
static uint32_t g_sim_rate = 22050u;   /* mixer rate reported to voice_fix */

void mb_host_voice_ctor(void *d) { memset(d, 0, 0x80); }

int mb_host_voice_play(void *d)
{
    const uint8_t *b = (const uint8_t *)d;
    memset(&g_sim, 0, sizeof g_sim);
    g_sim.desc = b;
    g_sim.frames = get_le(b + 0x0c) / 4u;       /* stereo 16-bit: bytes / 4 */
    g_sim.playing = 1;
    ((uint8_t *)d)[0x64] = 1;
    return 1;
}

uint32_t mb_host_voice_fix(void *d, uint32_t frames)
{
    (void)d;
    g_sim.first_count = frames;
    if (g_sim_fix_fail) return 0;
    return g_sim_rate;
}

void mb_host_voice_cut(void *d, uint32_t frames)
{
    (void)d;
    if (g_sim_stuck) return;
    if (g_sim.playing && frames) g_sim.cut = frames;
}

int mb_host_voice_busy(void *d)
{
    (void)d;
    if (g_sim_stuck) return 1;
    return g_sim.playing;
}

/* advance simulated audio time in ms; models buffer end -> next descriptor */
static void sim_advance(uint32_t ms)
{
    uint32_t n = (uint32_t)(((uint64_t)ms * g_sim_rate) / 1000u);
    if (g_sim_stuck) return;
    while (n && g_sim.playing) {
        int cut = g_sim.cut != 0;
        uint32_t room = g_sim.frames - g_sim.pos;
        uint32_t take = cut ? (n < g_sim.cut ? n : g_sim.cut) : n;
        if (take > room) take = room;
        g_sim.pos += take;
        n -= take;
        if (cut) g_sim.cut -= take;
        int at_end = cut ? (g_sim.cut == 0 || g_sim.pos >= g_sim.frames)
                         : (g_sim.pos >= g_sim.frames);
        if (!at_end) continue;
        uint32_t next = get_le(g_sim.desc + 0x54);
        if (next == (uint32_t)(uintptr_t)g_sim.desc) {
            g_sim.pos = 0;
            g_sim.cut = 0;
            g_sim.loops++;
            g_sim.last_rearm = (get_le(g_sim.desc + 0x34) * g_sim_rate) / 1000u;
        } else {
            g_sim.playing = 0;
            ((uint8_t *)g_sim.desc)[0x64] = 0;
        }
    }
}

/* ---------- filesystem stubs ---------- */
#define MAX_FILE 16384
typedef struct {
    char path[48];
    uint8_t data[MAX_FILE];
    uint32_t size;
    int used;
} HFile;
static HFile g_files[8];
static int g_save_fail;
static int g_fail_bump;
static int g_mkdir_calls;

static void clear_files(void)
{
    memset(g_files, 0, sizeof g_files);
    g_save_fail = 0;
    g_fail_bump = 0;
    g_mkdir_calls = 0;
}

static HFile *file_find(const char *path)
{
    for (int i = 0; i < 8; i++)
        if (g_files[i].used && strcmp(g_files[i].path, path) == 0) return &g_files[i];
    return NULL;
}

bool hb_fs_mkdir(const char *path)
{
    if (strcmp(path, DATA_DIR) == 0) g_mkdir_calls++;
    return true;
}

uint32_t hb_fs_size(const char *path)
{
    HFile *f = file_find(path);
    return f ? f->size : 0u;
}

bool hb_fs_write(const char *path, const void *data, uint32_t size)
{
    if (size > MAX_FILE) return false;
    if (strcmp(path, SAVE_PATH) == 0 && g_save_fail) return false;
    if (g_fail_bump && strstr(path, "bump.wav")) return false;
    HFile *f = file_find(path);
    if (!f) {
        for (int i = 0; i < 8 && !f; i++)
            if (!g_files[i].used) { f = &g_files[i]; f->used = 1; snprintf(f->path, sizeof f->path, "%s", path); }
    }
    if (!f) return false;
    memcpy(f->data, data, size);
    f->size = size;
    return true;
}

uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size)
{
    HFile *f = file_find(path);
    if (!f) return 0u;
    if (f->size > max_size) return 0u;
    memcpy(buf, f->data, f->size);
    return f->size;
}

/* ---------- WAV player stub ---------- */
static char g_wav_played[8][48];
static int g_wav_count;
static int g_wav_fail;

bool hb_audio_play_wav_main(const char *path, uint32_t volume)
{
    (void)volume;
    if (g_wav_fail) return false;
    if (g_wav_count < 8) snprintf(g_wav_played[g_wav_count], 48, "%s", path);
    g_wav_count++;
    return true;
}

static void teleport(float x, float y, float vx, float vy);

/* ---------- test framework ---------- */
static int g_checks, g_fails;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_INT(a, b) do { long _a = (long)(a), _b = (long)(b); g_checks++; if (_a != _b) { g_fails++; printf("FAIL %s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); g_checks++; if (strcmp(_a, _b) != 0) { g_fails++; printf("FAIL %s:%d: %s = '%s', want '%s'\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_NEAR(a, b, eps) do { double _a = (double)(a), _b = (double)(b); g_checks++; if (fabs(_a - _b) > (eps)) { g_fails++; printf("FAIL %s:%d: %s = %.4f, want %.4f +- %.4f\n", __FILE__, __LINE__, #a, _a, _b, (double)(eps)); } } while (0)

static void frame_ms(int ms, int down, int x, int y)
{
    hb_spoint_t t;
    t.x = (int16_t)x;
    t.y = (int16_t)y;
    t.down = down;
    g_now += (uint32_t)ms;
    hb_raw_frame(&t);
}

static void idle(int ms)
{
    while (ms > 0) {
        int d = ms > 16 ? 16 : ms;
        frame_ms(d, 0, 0, 0);
        ms -= d;
    }
}

static void reset_sdk(void)
{
    memset(g_fb, 0, sizeof g_fb);
    g_shared.magic = HB_SHARED_MAGIC;
    g_shared.prepare_unload = NULL;
    g_home_down = 0;
    g_sim_stuck = 0;
    g_sim_fix_fail = 0;
    g_sim_rate = 22050u;
    g_wav_count = 0;
    g_wav_fail = 0;
    g_now = 700000;
    memset(&g_sim, 0, sizeof g_sim);
}

static void boot(void)
{
    hb_raw_init(240, 432);
    hb_raw_frame(0);
}

static void fresh(void)
{
    clear_files();
    reset_sdk();
    boot();
}

static int count_color(uint32_t rgb)
{
    rgb &= 0xffffffu;
    int n = 0;
    for (int i = 0; i < 240 * 432; i++)
        if ((g_fb[i] & 0xffffffu) == rgb) n++;
    return n;
}

/* ---------- screenshots ---------- */
static void shot(const char *name)
{
    mkdir("extra_apps/monkeyball/build", 0755);
    mkdir("extra_apps/monkeyball/build/shots", 0755);
    char path[128];
    snprintf(path, sizeof path, "extra_apps/monkeyball/build/shots/%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); return; }
    fprintf(f, "P6\n240 432\n255\n");
    for (int i = 0; i < 240 * 432; i++) {
        uint32_t c = g_fb[i];
        uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* start a run from the title (tap anywhere) */
static void start_run(void)
{
    frame_ms(16, 1, 120, 300);
    frame_ms(16, 0, 120, 300);
}

/* ---------- test: stage maps ---------- */
static int bfs_reach(const MbStage *s, int sx, int sy, int gx, int gy)
{
    int seen[32][STAGE_COLS];
    memset(seen, 0, sizeof seen);
    int qx[128], qy[128], qh = 0, qt = 0;
    seen[sy][sx] = 1;
    qx[qt] = sx; qy[qt] = sy; qt++;
    while (qh < qt) {
        int x = qx[qh], y = qy[qh];
        qh++;
        if (x == gx && y == gy) return 1;
        static const int DX[4] = { 1, -1, 0, 0 };
        static const int DY[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx < 0 || nx >= STAGE_COLS || ny < 0 || ny >= s->rows) continue;
            if (seen[ny][nx]) continue;
            char ch = stage_cell(s, nx, ny);
            if (ch == '.' || ch == 'P') continue;
            seen[ny][nx] = 1;
            qx[qt] = nx; qy[qt] = ny; qt++;
        }
    }
    return 0;
}

static void test_stage_maps(void)
{
    int total_bananas = 0;
    for (int i = 0; i < STAGE_COUNT; i++) {
        const MbStage *s = stage_get(i);
        CHECK(s->rows >= 9 && s->rows <= 24);
        int sx = -1, sy = -1, gx = -1, gy = -1, np = 0, nb = 0;
        int len = 0;
        while (s->name[len]) len++;
        CHECK(len >= 4 && len <= 17);
        for (int r = 0; r < s->rows; r++) {
            const char *row = s->map[r];
            CHECK_INT((int)strlen(row), STAGE_COLS);
            for (int c = 0; c < STAGE_COLS; c++) {
                char ch = row[c];
                CHECK(ch == '.' || ch == '#' || ch == 'S' || ch == 'G' || ch == 'B' || ch == 'P');
                if (ch == 'S') { sx = c; sy = r; }
                if (ch == 'G') { gx = c; gy = r; }
                if (ch == 'P') np++;
                if (ch == 'B') nb++;
            }
            /* every non-empty row must be arranged around the center */
            CHECK(row[0] == '.' && row[STAGE_COLS - 1] == '.');
        }
        CHECK(sx >= 0 && gx >= 0);
        CHECK(gy > sy);
        CHECK(bfs_reach(s, sx, sy, gx, gy));
        CHECK(np <= MAX_PILLARS);
        CHECK(nb >= 3 && nb <= MAX_BANANAS);
        total_bananas += nb;
        CHECK(sy <= 2);            /* the ball starts near the front */
    }
    CHECK_INT(total_bananas, 21);
    CHECK(stage_get(-3) == stage_get(0));
    CHECK(stage_get(99) == stage_get(STAGE_COUNT - 1));
    CHECK_INT((int)stage_cell(stage_get(0), -1, 0), '.');
    CHECK_INT((int)stage_cell(stage_get(0), 0, 99), '.');
    CHECK_INT((int)stage_cell(stage_get(0), 4, 1), 'S');
    CHECK_NEAR(stage_cx(stage_get(0), 4), 0.0f, 1e-6);
    CHECK_NEAR(stage_cx(stage_get(0), 0), -4.0f, 1e-6);
    CHECK_NEAR(stage_cx(stage_get(0), 8), 4.0f, 1e-6);
}

/* ---------- test: title, start, touch ---------- */
static void test_title_and_touch(void)
{
    fresh();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.best, 0);
    CHECK_INT(g_mkdir_calls, 2);                   /* sfx_init and game_init */
    CHECK(count_color(0x2f7fe0) > 100);            /* sky top */
    CHECK(count_color(0xffd54a) > 30);             /* SUPER gold text */
    CHECK(count_color(0x3f97e4) > 200);            /* glass ball body */
    CHECK(count_color(0xf6cf9a) > 40);             /* muzzle */
    CHECK(g_shared.prepare_unload != NULL);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_OFF); /* silent on the title */
    shot("title");
    /* animation advances with time: the frame changes */
    uint32_t h0 = 0, h1 = 0;
    for (int i = 0; i < 240 * 432; i++) h0 = (h0 ^ g_fb[i]) * 16777619u;
    idle(300);
    for (int i = 0; i < 240 * 432; i++) h1 = (h1 ^ g_fb[i]) * 16777619u;
    CHECK(h0 != h1);
    CHECK_INT(g_game.state, G_TITLE);              /* idle does not start it */

    /* tap starts the run */
    start_run();
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.stage, 0);
    CHECK_INT(g_game.score, 0);
    CHECK_INT(g_game.joy_active, 0);               /* title tap does not grab the stick */
    CHECK_INT(g_game.banana_total, 7);
    CHECK_INT(g_game.np, 0);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    CHECK_STR(g_game.popup, "FIRST ROLL");
    CHECK_NEAR(g_game.px, 0.0f, 1e-5);
    CHECK_NEAR(g_game.py, 1.0f, 1e-5);
    CHECK(g_game.popup_until > g_now);
    shot("play_start");
    /* stage name popup shows, then clears after its time */
    CHECK(count_color(0xfff2b0) > 120);
    idle(1500);
    CHECK(g_now > g_game.popup_until);
    CHECK(count_color(0xfff2b0) < 120);

    /* joystick: press, drag beyond the ring (clamped), release */
    frame_ms(16, 1, 60, 300);
    CHECK_INT(g_game.joy_active, 1);
    CHECK_INT(g_game.joy_dx, 0);
    CHECK_INT(g_game.joy_dy, 0);
    frame_ms(16, 1, 200, 300);                     /* 140 px right of base */
    CHECK_INT(g_game.joy_dx, JOY_R);
    CHECK_INT(g_game.joy_dy, 0);
    frame_ms(16, 1, 60, 400);                      /* 100 px down: clamped to 40 */
    CHECK_INT(g_game.joy_dx, 0);
    CHECK_INT(g_game.joy_dy, JOY_R);
    frame_ms(16, 1, 60, 300 - 20);                 /* half up */
    CHECK_INT(g_game.joy_dx, 0);
    CHECK_INT(g_game.joy_dy, -20);
    frame_ms(16, 1, 100, 300 - 30);                /* diagonal 40,40 -> 56.6 clamped */
    CHECK(g_game.joy_dx * g_game.joy_dx + g_game.joy_dy * g_game.joy_dy <= JOY_R * JOY_R + 1);
    CHECK(g_game.joy_dx > 0 && g_game.joy_dy < 0);
    frame_ms(16, 0, 0, 0);
    CHECK_INT(g_game.joy_active, 0);
    CHECK_INT(g_game.joy_dx, 0);
    CHECK_INT(g_game.joy_dy, 0);

    /* presses near a screen edge keep the stick ring on screen (and below
       the HUD), so full tilt is reachable in every direction */
    {
        static const int PX[4] = { 120, 4, 236, 120 };
        static const int PY[4] = { 428, 300, 300, 6 };
        static const int EX[4] = { 0, JOY_R, -JOY_R, 0 };   /* full drag from base */
        static const int EY[4] = { -JOY_R, 0, 0, JOY_R };
        for (int i = 0; i < 4; i++) {
            frame_ms(16, 1, PX[i], PY[i]);
            CHECK_INT(g_game.joy_active, 1);
            CHECK_INT(g_game.joy_dx, 0);
            CHECK_INT(g_game.joy_dy, 0);
            CHECK(g_game.joy_x0 >= JOY_R + 2 && g_game.joy_x0 <= SCREEN_W - JOY_R - 2);
            CHECK(g_game.joy_y0 >= JOY_R + 24 && g_game.joy_y0 <= SCREEN_H - JOY_R - 2);
            frame_ms(16, 1, g_game.joy_x0 + EX[i], g_game.joy_y0 + EY[i]);
            CHECK_INT(g_game.joy_dx, EX[i]);
            CHECK_INT(g_game.joy_dy, EY[i]);
            frame_ms(16, 0, 0, 0);
            CHECK_INT(g_game.joy_active, 0);
        }
        /* the ball barely moved during those eight frames of tiny tilts */
        CHECK(g_game.py > 0.7f && g_game.py < 1.4f);
        CHECK_INT(g_game.falling, 0);
    }
}

/* ---------- test: physics ---------- */
static void test_physics(void)
{
    /* accelerate toward +y (up on screen) for 0.3 s from the start */
    fresh();
    start_run();
    idle(40);
    frame_ms(16, 1, 120, 380);
    frame_ms(16, 1, 120, 340);
    for (int i = 0; i < 16; i++) frame_ms(16, 1, 120, 340);
    CHECK(g_game.vy > 1.4f && g_game.vy < 3.5f);
    CHECK(fabsf(g_game.vx) < 0.01f);
    CHECK(g_game.py > 1.05f && g_game.py < 1.6f);
    CHECK_NEAR(g_game.px, 0.0f, 1e-4);
    /* release: drag slows the ball to a full stop, no input = no motion */
    idle(16);
    CHECK(g_game.vy > 1.0f);
    float vy_before = g_game.vy;
    idle(16);
    CHECK(g_game.vy < vy_before);
    CHECK(g_game.vy > vy_before * 0.85f);           /* drag is gentle, not a cliff */
    int steps = 0;
    while ((g_game.vx != 0.0f || g_game.vy != 0.0f) && steps < 400 && !g_game.falling) {
        idle(16);
        steps++;
    }
    CHECK(steps > 10 && steps < 200);
    CHECK_INT(g_game.falling, 0);
    CHECK_NEAR(g_game.vx, 0.0f, 1e-7);
    CHECK_NEAR(g_game.vy, 0.0f, 1e-7);
    CHECK(g_game.py > 1.6f && g_game.py < 3.0f);
    CHECK_INT(g_game.bananas_taken, 1);            /* rolled into the row 2 banana */
    CHECK_INT(g_game.score, 10);
    /* standing still stays still */
    float stopx = g_game.px, stopy = g_game.py;
    idle(300);
    CHECK_NEAR(g_game.px, stopx, 1e-7);
    CHECK_NEAR(g_game.py, stopy, 0.0f + 1e-7);

    /* drag decay on an open lane: start fast, slow down smoothly */
    fresh();
    start_run();
    idle(40);
    teleport(2.0f, 3.0f, 0.0f, 4.9f);              /* lane col 6: no bananas */
    idle(16);
    CHECK(g_game.vy < 4.85f && g_game.vy > 4.2f);
    CHECK(g_game.py > 3.05f);
    idle(16);
    float v1 = g_game.vy;
    idle(16);
    CHECK(g_game.vy < v1);
    idle(1600);
    CHECK_NEAR(g_game.vx, 0.0f, 1e-7);
    CHECK_NEAR(g_game.vy, 0.0f, 1e-7);
    CHECK_INT(g_game.falling, 0);
    CHECK_INT(g_game.bananas_taken, 0);
    CHECK_INT(g_game.score, 0);
    CHECK(g_game.py > 5.0f && g_game.py < 5.6f); /* v/drag = 2.33 units of coast */

    /* speed cap on the long narrow bridge: hold the stick, stay <= 5.0 */
    fresh();
    start_run();
    idle(40);
    g_game.stage = 1;
    game_setup_stage(1);
    teleport(0.0f, 1.0f, 0.0f, 0.0f);
    frame_ms(16, 1, 120, 380);
    frame_ms(16, 1, 120, 340);
    float vmax = 0.0f;
    int t;
    for (t = 0; t < 150; t++) {
        frame_ms(16, 1, 120, 340);
        float sp = sqrtf(g_game.vx * g_game.vx + g_game.vy * g_game.vy);
        if (sp > vmax) vmax = sp;
        if (g_game.cleared || g_game.falling) break;
    }
    CHECK(vmax <= 5.0001f);
    CHECK(vmax > 4.5f);                            /* settles near the cap, not beyond */
    CHECK(t < 150);                                /* reached the goal ring on the bridge */
    CHECK_INT(g_game.cleared, 1);
    CHECK_INT(g_game.bananas_taken, 3);            /* grabbed all three on the way */

    /* stick down tilts -y; sideways tilts x */
    fresh();
    start_run();
    idle(40);
    frame_ms(16, 1, 120, 200);
    frame_ms(16, 1, 120, 260);
    CHECK(g_game.vy < 0.0f);
    int tf = 0;
    while (!g_game.falling && tf < 120) { frame_ms(16, 1, 120, 260); tf++; }
    CHECK_INT(g_game.falling, 1);                  /* rolled off the front edge */
    CHECK(g_game.py < g_game.start_y);
    fresh();
    start_run();
    idle(40);
    frame_ms(16, 1, 120, 300);
    frame_ms(16, 1, 160, 300);
    frame_ms(16, 1, 160, 300);
    CHECK(g_game.vx > 0.0f);
    CHECK(fabsf(g_game.vy) < 0.01f);
}

/* ---------- test: bananas, pillars, goal, fall ---------- */
static void teleport(float x, float y, float vx, float vy)
{
    g_game.px = x;
    g_game.py = y;
    g_game.vx = vx;
    g_game.vy = vy;
}

static void test_items_and_fall(void)
{
    /* ---- banana pickup ---- */
    fresh();
    start_run();
    frame_ms(16, 1, 120, 300);                     /* joystick down, then release */
    frame_ms(16, 0, 0, 0);
    CHECK(g_game.banana[0].taken == 0);
    teleport(g_game.banana[0].x, g_game.banana[0].y, 0, 0);
    idle(16);
    CHECK_INT(g_game.banana[0].taken, 1);
    CHECK_INT(g_game.bananas_taken, 1);
    CHECK_INT(g_game.score, 10);
    CHECK_INT(g_game.attempt_score, 10);
    CHECK(g_wav_count >= 1);
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/banana.wav");
    /* a second frame on the same spot gives nothing more */
    idle(16);
    CHECK_INT(g_game.score, 10);

    /* ---- pillar bounce (stage 4 "BUMPER ALLEY") ---- */
    fresh();
    start_run();
    idle(40);
    g_game.stage = 3;
    game_setup_stage(3);
    CHECK_INT(g_game.np, 6);
    CHECK_INT(g_game.banana_total, 3);
    CHECK_STR(g_game.popup, "BUMPER ALLEY");
    CHECK_NEAR(g_game.pillar[0].x, -1.0f, 1e-5);
    CHECK_NEAR(g_game.pillar[0].y, 3.0f, 1e-5);
    teleport(-1.0f, 2.2f, 0.0f, 3.0f);
    float vymin = 10.0f;
    int hit = 0;
    for (int i = 0; i < 20; i++) {
        idle(16);
        if (g_game.vy < vymin) vymin = g_game.vy;
        if (g_game.vy < 0.0f) hit = 1;
    }
    CHECK(hit);
    CHECK(vymin < -1.0f);
    CHECK(g_game.py < 3.0f);
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/bump.wav");
    /* the ball cannot tunnel into the pillar */
    teleport(-1.0f, 3.0f, 0.0f, 0.0f);
    idle(16);
    {
        float dx = g_game.px - (-1.0f), dy = g_game.py - 3.0f;
        CHECK(sqrtf(dx * dx + dy * dy) >= BALL_R + PILLAR_R - 0.001f);
    }

    /* ---- fall and respawn ---- */
    fresh();
    start_run();
    idle(40);
    g_game.joy_active = 1;
    g_game.joy_x0 = 0; g_game.joy_y0 = 0;
    teleport(0.0f, 2.0f, 0.0f, 0.0f);
    idle(16);
    CHECK_INT(g_game.bananas_taken, 1);
    CHECK_INT(g_game.score, 10);
    /* roll off the right edge of the start island (row 1 is floor cols 1..7) */
    teleport(3.2f, 1.0f, 2.5f, 0.0f);
    g_game.joy_active = 0;
    int t = 0;
    while (!g_game.falling && t < 60) { idle(16); t++; }
    CHECK_INT(g_game.falling, 1);
    CHECK_STR(g_game.toast, "FALL!");
    /* the banana pling may still be sounding: FALL waits its turn, then plays */
    idle(200);
    CHECK_INT(g_game.falling, 1);
    CHECK(g_game.z < -0.1f);
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/fall.wav");
    shot("fall");
    t = 0;
    while (g_game.falling && t < 100) { idle(16); t++; }
    CHECK_INT(g_game.falling, 0);
    CHECK_NEAR(g_game.px, g_game.start_x, 1e-5);
    CHECK_NEAR(g_game.py, g_game.start_y, 1e-5);
    CHECK_NEAR(g_game.vx, 0.0f, 1e-6);
    CHECK_NEAR(g_game.vy, 0.0f, 1e-6);
    CHECK_NEAR(g_game.z, 0.0f, 1e-6);
    CHECK_INT(g_game.bananas_taken, 0);
    CHECK_INT(g_game.banana[0].taken, 0);
    CHECK_INT(g_game.score, 0);
    CHECK_INT(g_game.attempt_score, 0);
    CHECK_STR(g_game.toast, "TRY AGAIN!");

    /* ---- stage start view and a rolling view with the joystick ---- */
    fresh();
    start_run();
    idle(40);
    shot("play_stage1");
    teleport(0.0f, 4.6f, 0.0f, 2.5f);
    frame_ms(16, 1, 90, 370);
    frame_ms(16, 1, 120, 355);
    shot("play_roll");
    frame_ms(16, 0, 0, 0);

    /* ---- goal: normal clear, bonus clear, stage advance ---- */
    fresh();
    start_run();
    idle(40);
    /* near the goal between the banana rows: ring and flag visible */
    teleport(1.2f, 8.4f, 0.0f, 0.0f);
    idle(16);
    CHECK_INT(g_game.cleared, 0);
    CHECK_INT(g_game.bananas_taken, 0);
    shot("play_goal");
    /* roll into the ring without all bananas: +50 */
    teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
    idle(16);
    CHECK_INT(g_game.cleared, 1);
    CHECK_INT(g_game.score, 50);
    CHECK_STR(g_game.popup, "GOAL! +50");
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/goal.wav");
    idle(200);
    shot("goal_popup");
    CHECK_INT(g_game.stage, 0);                    /* stays during the drop animation */
    CHECK(g_game.z < 0.0f);
    idle(CLEAR_MS);
    CHECK_INT(g_game.stage, 1);
    CHECK_INT(g_game.cleared, 0);
    CHECK_NEAR(g_game.px, 0.0f, 1e-5);
    CHECK_NEAR(g_game.py, 1.0f, 1e-5);
    CHECK_STR(g_game.popup, "NARROW BRIDGE");
    CHECK_INT(g_game.banana_total, 3);

    /* all bananas on stage 2: +70 */
    idle(40);
    shot("play_bridge");
    for (int i = 0; i < g_game.nb; i++) {
        teleport(g_game.banana[i].x, g_game.banana[i].y, 0.0f, 0.0f);
        idle(16);
    }
    CHECK_INT(g_game.bananas_taken, 3);
    CHECK_INT(g_game.score, 50 + 30);
    teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
    idle(16);
    CHECK_INT(g_game.cleared, 1);
    CHECK_STR(g_game.popup, "ALL BANANAS! +70");
    CHECK_INT(g_game.score, 50 + 30 + 70);
    idle(CLEAR_MS + 32);
    CHECK_INT(g_game.stage, 2);
    CHECK_STR(g_game.popup, "SPLIT PATH");
}

/* ---------- test: full run, save, ALL CLEAR ---------- */
static void clear_stage_all(void)
{
    /* wait out any popup/stage intro time is not needed: teleports work */
    for (int i = 0; i < g_game.nb; i++) {
        teleport(g_game.banana[i].x, g_game.banana[i].y, 0.0f, 0.0f);
        idle(16);
    }
    teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
    idle(16);
    idle(CLEAR_MS + 32);
}

static void test_full_run_and_save(void)
{
    fresh();
    CHECK(file_find(SAVE_PATH) == NULL);
    start_run();
    idle(40);
    /* stage 3 screenshot with bumpers (Bumper Alley is stage 4) */
    g_game.stage = 3;
    game_setup_stage(3);
    teleport(0.8f, 4.4f, 0.0f, 0.6f);
    idle(16);
    shot("play_bumpers");
    g_game.stage = 4;
    game_setup_stage(4);
    teleport(0.0f, 4.2f, 0.0f, 0.8f);
    idle(16);
    shot("play_island");

    /* do the whole run from the start for real */
    fresh();
    start_run();
    idle(40);
    /* every stage: 10 per banana + 50 goal + 20 all-bananas bonus */
    static const int CUM[STAGE_COUNT] = { 140, 240, 350, 450, 560 };
    for (int st = 0; st < STAGE_COUNT; st++) {
        CHECK_INT(g_game.stage, st);
        CHECK_INT(g_game.state, G_PLAY);
        CHECK_INT(g_game.bananas_taken, 0);
        clear_stage_all();
        if (st < STAGE_COUNT - 1) {
            CHECK_INT(g_game.stage, st + 1);
            CHECK_INT(g_game.state, G_PLAY);
            CHECK_INT(g_game.score, CUM[st]);
        }
    }
    /* after the last stage: ALL CLEAR */
    CHECK_INT(g_game.state, G_DONE);
    CHECK_INT(g_game.score, 560);
    CHECK_INT(g_game.best, 560);
    CHECK_INT(g_game.new_best, 1);
    CHECK_STR(g_game.popup, "");
    /* save file: magic, version, score LE32, checksum */
    HFile *f = file_find(SAVE_PATH);
    CHECK(f != NULL);
    if (f) {
        CHECK_INT(f->size, SAVE_BYTES);
        CHECK_INT(f->data[0], 'M');
        CHECK_INT(f->data[1], 'B');
        CHECK_INT(f->data[2], 1);
        CHECK_INT(get_le(f->data + 3), 560);
        uint8_t s = 0x5au;
        for (int i = 0; i < SAVE_BYTES - 1; i++)
            s = (uint8_t)((s + (uint8_t)(f->data[i] ^ (uint8_t)(i * 29))) * 5u + 11u);
        CHECK_INT(f->data[7], s);
    }
    /* ALL CLEAR screen renders score, best, time and NEW BEST */
    CHECK(count_color(0xffe066) > 30 || count_color(0xff8a5a) > 30);
    /* stop the music through the frame tick -> voice runs out */
    idle(16);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_STOPPING);
    sim_advance(600);
    idle(16);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);
    shot("done_new_best");

    /* tap on ALL CLEAR starts a fresh run right away */
    frame_ms(16, 1, 120, 300);
    frame_ms(16, 0, 120, 300);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.stage, 0);
    CHECK_INT(g_game.score, 0);
    CHECK(g_game.new_best == 0);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);

    /* a weaker run does not beat the saved best */
    idle(40);
    for (int st = 0; st < STAGE_COUNT; st++) {
        teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
        idle(16);
        idle(CLEAR_MS + 32);
    }
    CHECK_INT(g_game.state, G_DONE);
    CHECK_INT(g_game.score, 5 * 50);
    CHECK_INT(g_game.best, 560);
    CHECK_INT(g_game.new_best, 0);
    g_now += 16;
    shot("done_no_best");
    sim_advance(600);
    idle(16);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);

    /* reboot loads the saved best on the title */
    reset_sdk();                                   /* keep the files */
    boot();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.best, 560);
    CHECK(count_color(0xffd54a) > 30);
    shot("title_best");

    /* corrupt save: bad checksum -> ignored */
    f = file_find(SAVE_PATH);
    CHECK(f != NULL);
    if (f) f->data[7] ^= 0x55;
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    /* corrupt save: bad magic */
    if (f) { f->data[7] ^= 0x55; f->data[0] = 'X'; }
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    /* wrong sizes and huge scores are rejected */
    if (f) { f->data[0] = 'M'; f->size = 5; }
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    if (f) {
        f->size = SAVE_BYTES;
        f->data[3] = 0xff; f->data[4] = 0xff; f->data[5] = 0xff; f->data[6] = 0x0f;  /* > 999999 */
        uint8_t s = 0x5au;
        for (int i = 0; i < SAVE_BYTES - 1; i++)
            s = (uint8_t)((s + (uint8_t)(f->data[i] ^ (uint8_t)(i * 29))) * 5u + 11u);
        f->data[7] = s;
    }
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    /* save write failure does not crash and best stays in memory */
    fresh();
    g_save_fail = 1;
    start_run();
    idle(40);
    for (int st = 0; st < STAGE_COUNT; st++) {
        teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
        idle(16);
        idle(CLEAR_MS + 32);
    }
    CHECK_INT(g_game.state, G_DONE);
    CHECK_INT(g_game.best, 250);
    CHECK(file_find(SAVE_PATH) == NULL);
}

/* ---------- test: sfx module ---------- */
static void test_sfx(void)
{
    fresh();
    /* sfx_init copied the four wavs into DATA_DIR */
    CHECK(hb_fs_size(DATA_DIR "/banana.wav") > 3000);
    CHECK(hb_fs_size(DATA_DIR "/goal.wav") > 9000);
    CHECK(hb_fs_size(DATA_DIR "/fall.wav") > 8000);
    CHECK(hb_fs_size(DATA_DIR "/bump.wav") > 2000);
    /* each starts with RIFF / WAVE and has a sane fmt chunk */
    const char *names[4] = { "banana", "goal", "fall", "bump" };
    for (int i = 0; i < 4; i++) {
        char path[64];
        snprintf(path, sizeof path, DATA_DIR "/%s.wav", names[i]);
        HFile *f = file_find(path);
        CHECK(f != NULL);
        if (!f) continue;
        CHECK(memcmp(f->data, "RIFF", 4) == 0);
        CHECK(memcmp(f->data + 8, "WAVE", 4) == 0);
        uint32_t sr = get_le(f->data + 24);
        CHECK_INT((int)sr, 11025);
        CHECK_INT((int)(f->data[22] & 0xffff), 1);     /* mono */
        CHECK_INT(get_le(f->data + 40), f->size - 44); /* data size */
    }
    /* waiting sound is dropped while busy, GOAL waits its turn */
    idle(16);
    g_wav_count = 0;
    sfx_play(SFX_FALL);                            /* 480 ms WAV */
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(g_wav_played[0], DATA_DIR "/fall.wav");
    sfx_play(SFX_BANANA);                          /* dropped */
    sfx_play(SFX_BUMP);                            /* dropped */
    CHECK_INT(g_wav_count, 1);
    sfx_play(SFX_GOAL);                            /* waits its turn */
    CHECK_INT(g_wav_count, 1);
    sfx_tick(479);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(1);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/goal.wav");
    sfx_tick(1000);                                /* goal (530 ms WAV) done */
    g_wav_count = 0;
    sfx_play(SFX_BANANA);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(g_wav_played[0], DATA_DIR "/banana.wav");
    sfx_tick(169);
    sfx_play(SFX_BUMP);
    CHECK_INT(g_wav_count, 1);                     /* banana busy until 170 ms */
    sfx_tick(1);
    sfx_play(SFX_BUMP);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/bump.wav");
    sfx_tick(500);
    /* FALL waits its turn too, but a waiting GOAL keeps priority */
    g_wav_count = 0;
    sfx_play(SFX_BUMP);                            /* 120 ms */
    sfx_play(SFX_FALL);                            /* waits */
    CHECK_INT(g_wav_count, 1);
    sfx_tick(119);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(1);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/fall.wav");
    sfx_tick(600);
    g_wav_count = 0;
    sfx_play(SFX_BUMP);                            /* 120 ms */
    sfx_play(SFX_GOAL);                            /* waits */
    sfx_play(SFX_FALL);                            /* dropped: GOAL is first */
    sfx_play(SFX_GOAL);                            /* still one GOAL */
    sfx_tick(120);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/goal.wav");
    sfx_tick(1000);
    CHECK_INT(g_wav_count, 2);                     /* nothing else queued */
    /* a failed player call clears the busy timer and does not wedge */
    g_wav_fail = 1;
    sfx_play(SFX_BANANA);
    sfx_tick(200);
    CHECK_INT(g_wav_count, 2);                     /* player was called but failed */
    g_wav_fail = 0;
    g_wav_count = 0;
    sfx_play(SFX_BUMP);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(500);
    /* a wav that could not be written at init is never played */
    clear_files();
    reset_sdk();
    g_fail_bump = 1;
    boot();
    CHECK(file_find(DATA_DIR "/bump.wav") == NULL);
    CHECK(file_find(DATA_DIR "/fall.wav") != NULL);
    g_wav_count = 0;
    sfx_play(SFX_BUMP);
    CHECK_INT(g_wav_count, 0);
    sfx_play(SFX_FALL);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(g_wav_played[0], DATA_DIR "/fall.wav");
    sfx_tick(600);
    /* re-init with the write working copies the missing file and enables it */
    HFile *f = file_find(DATA_DIR "/bump.wav");
    CHECK(f == NULL);
    g_fail_bump = 0;
    sfx_init();
    g_wav_count = 0;
    sfx_play(SFX_BUMP);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(500);
}

/* ---------- test: music module ---------- */
static uint32_t pcm_hash(void)
{
    const int16_t *p = mb_test_music_pcm();
    int n = mb_test_music_frames();
    uint32_t h = 2166136261u;
    for (int i = 0; i < n * 2; i++) h = (h ^ (uint16_t)p[i]) * 16777619u;
    return h;
}

static void test_music(void)
{
    fresh();
    const uint8_t *d = mb_test_music_desc();
    CHECK_INT(mb_test_music_frames(), 84672);
    CHECK_INT(mb_test_music_clipped(), 0);
    CHECK_INT(mb_test_music_rebuilds(), 1);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_OFF);
    /* PCM sanity: stereo duplicate, no DC, good level, silent seams */
    const int16_t *p = mb_test_music_pcm();
    int n = mb_test_music_frames();
    int stereo_ok = 1, peak = 0;
    double sum = 0.0, sq = 0.0;
    for (int i = 0; i < n; i++) {
        int16_t l = p[i * 2], r = p[i * 2 + 1];
        if (l != r) stereo_ok = 0;
        int a = l < 0 ? -l : l;
        if (a > peak) peak = a;
        sum += l;
        sq += (double)l * l;
    }
    CHECK(stereo_ok);
    CHECK(peak <= 28000 && peak > 8000);
    CHECK(fabs(sum / n) < 60.0);
    CHECK(sqrt(sq / n) > 2500.0);
    CHECK_INT((int)p[0], 0);
    CHECK_INT((int)p[1], 0);
    CHECK_INT((int)p[(n - 1) * 2], 0);
    CHECK_INT((int)p[(n - 1) * 2 + 1], 0);
    /* count nonzero samples in the middle */
    int nz = 0;
    for (int i = 1000; i < n - 1000; i++) if (p[i * 2] != 0) nz++;
    CHECK(nz > (n - 2000) * 9 / 10);
    uint32_t h_clean = pcm_hash();

    /* starting the run starts the looped voice */
    start_run();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    CHECK((uint32_t)(uintptr_t)d == get_le(d + 0x54));      /* self loop */
    CHECK_INT(get_le(d + 0x0c), 84672 * 4);
    CHECK_INT(get_le(d + 0x14), 22050);
    CHECK_INT(get_le(d + 0x18), 2);
    CHECK_INT(get_le(d + 0x1c), 16);
    CHECK_INT(get_le(d + 0x24), 0x2200);
    CHECK_INT(get_le(d + 0x04), (uint32_t)(uintptr_t)mb_test_music_pcm());
    CHECK_INT(get_le(d + 0x08), (uint32_t)(uintptr_t)mb_test_music_pcm());
    CHECK_INT(get_le(d + 0x38), 0);
    CHECK_INT(get_le(d + 0x3c), 0);
    CHECK(d[0x51] == 1 && d[0x52] == 0);
    CHECK_INT(g_sim.first_count, 84672);
    CHECK_INT(mb_test_music_loop_ms(), 3840);
    CHECK_INT(get_le(d + 0x34), 3840);
    /* the voice loops with no gap: 3 passes over the buffer */
    sim_advance(3839);
    CHECK_INT(g_sim.loops, 0);
    sim_advance(2);
    CHECK_INT(g_sim.loops, 1);
    CHECK_INT(g_sim.last_rearm, 84672);            /* one full buffer again */
    sim_advance(3840 * 2 + 5);
    CHECK_INT(g_sim.loops, 3);
    CHECK_INT(g_sim.playing, 1);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);

    /* second call while running does nothing */
    music_play();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    CHECK_INT(g_sim.loops, 3);

    /* stop mid-loop: loop link cut, tail faded to zero, voice told to end */
    g_now += 1000;                                  /* 16 ms after start + 1000 ms */
    music_stop();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_STOPPING);
    CHECK_INT(get_le(d + 0x54), 0);
    CHECK(g_sim.cut > 0 && g_sim.cut < 84672);
    {
        int pos = (int)((1016u * 22050u) / 1000u);  /* 1016 ms at 22050 Hz */
        int cut = (int)g_sim.cut;
        int from = pos + 5512;                      /* safety 250 ms */
        int fade = 1764;                            /* 80 ms */
        int zero_cnt = 0;
        for (int i = pos + cut; i < n; i++) {
            if (p[i * 2] != 0 || p[i * 2 + 1] != 0) zero_cnt++;
        }
        CHECK_INT(zero_cnt, 0);
        CHECK(cut <= 5512 + fade + 2646 + 4);       /* safety + fade + tail */
        CHECK(cut >= 5512);
        /* the fade ends quiet near zero */
        int endv = p[(from + fade - 2) * 2] < 0 ? -p[(from + fade - 2) * 2] : p[(from + fade - 2) * 2];
        CHECK(endv < 600);
    }
    /* voice finishes before the full loop time: no second pass */
    sim_advance(500);
    CHECK_INT(g_sim.playing, 0);
    CHECK_INT(g_sim.loops, 3);
    idle(16);                                       /* tick notices and restores */
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);
    CHECK_INT(mb_test_music_rebuilds(), 2);
    CHECK_INT(pcm_hash(), h_clean);

    /* prepare_unload: busy while stopping, ready when done, stops a running tune */
    music_play();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    CHECK_INT(g_shared.prepare_unload(), 0);        /* asks to stop */
    CHECK_INT(mb_test_music_state(), MB_MUSIC_STOPPING);
    sim_advance(800);
    CHECK_INT(g_shared.prepare_unload(), 1);
    /* unload request without a running tune is ready at once */
    CHECK_INT(g_shared.prepare_unload(), 1);

    /* Home button stops the tune in music_tick */
    music_play();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    g_home_down = 1;
    g_now += 16;
    hb_raw_frame(NULL);
    g_home_down = 0;
    CHECK(mb_test_music_state() != MB_MUSIC_RUNNING);
    CHECK_INT(get_le(d + 0x54), 0);
    sim_advance(800);
    idle(16);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);

    /* a stuck voice times out after MUSIC_STOP_LIMIT ms */
    music_play();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    g_sim_stuck = 1;
    music_stop();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_STOPPING);
    g_now += 5100;
    music_tick();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);
    g_sim_stuck = 0;
    /* when voice_fix fails and the voice is not attached, stop only cuts the
       loop link: no duration, no tail rewrite, no early-end count, and the
       voice runs out at the buffer end by itself */
    fresh();
    g_sim_fix_fail = 1;
    int rb = mb_test_music_rebuilds();
    start_run();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_RUNNING);
    CHECK_INT(get_le(d + 0x34), 0);                 /* no duration written */
    CHECK_INT(g_sim.first_count, 84672);
    CHECK_INT(mb_test_music_loop_ms(), 0);
    sim_advance(1000);
    CHECK_INT(g_sim.loops, 0);
    music_stop();
    CHECK_INT(mb_test_music_state(), MB_MUSIC_STOPPING);
    CHECK_INT(get_le(d + 0x54), 0);
    CHECK_INT(g_sim.cut, 0);                        /* no early-end count sent */
    CHECK_INT(pcm_hash(), h_clean);                 /* buffer left untouched */
    sim_advance(3000);                              /* reaches the buffer end, no re-arm */
    CHECK_INT(g_sim.playing, 0);
    CHECK_INT(g_sim.loops, 0);
    idle(16);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);
    CHECK_INT(mb_test_music_rebuilds(), rb + 1);    /* restore pass done once */
    CHECK_INT(pcm_hash(), h_clean);

    /* music keeps going through stage changes and stops at ALL CLEAR */
    fresh();
    start_run();
    idle(40);
    for (int st = 0; st < STAGE_COUNT; st++) {
        teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
        idle(16);
        idle(CLEAR_MS + 32);
    }
    CHECK_INT(g_game.state, G_DONE);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_STOPPING);
    sim_advance(600);
    idle(16);
    CHECK_INT(mb_test_music_state(), MB_MUSIC_DONE);
}

/* ---------- test: rendering details ---------- */
static void test_draw(void)
{
    /* title: sky, sun, platform, ball, text, footer */
    fresh();
    g_now = 400000000;                              /* let clouds settle away from title */
    hb_raw_frame(NULL);
    CHECK(count_color(0xbfe6ff) > 400);             /* lower sky */
    CHECK(count_color(0x7bd660) > 1000);            /* stage top */
    CHECK(count_color(0x3a7a40) >= 500);            /* stage side */
    CHECK(count_color(0xffd23a) > 60);              /* bananas on the slab */
    CHECK(count_color(0xa86428) > 100);             /* monkey head */
    CHECK(count_color(0x5a3010) > 3);               /* smile strokes */
    CHECK(count_color(0xfff2b0) > 20 || count_color(0xffc84a) > 20);  /* TAP TO START */
    CHECK(count_color(0xd6ecff) > 100);             /* footer */

    /* play: HUD bar, tiles, ball, shadow, bananas, goal */
    fresh();
    start_run();
    idle(40);
    CHECK(count_color(0xffd23a) > 30);              /* bananas / goal ring */
    CHECK(count_color(0xff5a48) > 10 || count_color(0xffc832) > 20);  /* flag / goal */
    CHECK(count_color(0x0e1a2e) > 300 || count_color(0x2a4268) > 50); /* HUD */
    CHECK(count_color(0x3f97e4) > 100);             /* ball */
    /* the ball is near the bottom center on stage start (camera behind it) */
    int bx = -1, by = -1;
    for (int y = 250; y < 400 && by < 0; y++)
        for (int x = 60; x < 180; x++)
            if ((g_fb[y * 240 + x] & 0xffffffu) == 0x3f97e4u) { bx = x; by = y; break; }
    CHECK(bx > 90 && bx < 150 && by > 280 && by < 360);

    /* popup text and pill are drawn during the stage intro */
    fresh();
    start_run();                                    /* "FIRST ROLL" popup (scale 3) */
    CHECK(count_color(0xfff2b0) > 100);             /* popup text */
    /* toast "FALL!" appears in orange on top */
    fresh();
    start_run();
    idle(40);
    teleport(3.2f, 1.0f, 2.5f, 0.0f);
    g_game.joy_active = 0;
    while (!g_game.falling) idle(16);
    CHECK(count_color(0xff8a6a) > 60);
    /* joystick overlay: translucent ring and knob blend with the scene */
    fresh();
    start_run();
    idle(1500);
    frame_ms(16, 1, 120, 340);                      /* press: base at (120,340) */
    frame_ms(16, 1, 140, 330);                      /* knob at (140,330) */
    CHECK_INT(g_game.joy_active, 1);
    CHECK_INT(g_game.joy_dx, 20);
    CHECK_INT(g_game.joy_dy, -10);
    {
        /* the ring's left point (80,340) and the knob differ from no-stick */
        uint32_t with_ring = g_fb[340 * 240 + 80];
        uint32_t with_knob = g_fb[330 * 240 + 140];
        frame_ms(16, 0, 0, 0);
        uint32_t without_ring = g_fb[340 * 240 + 80];
        uint32_t without_knob = g_fb[330 * 240 + 140];
        CHECK(with_ring != without_ring);
        CHECK(with_knob != without_knob);
    }
    /* joystick is not drawn on the ALL CLEAR screen, even when active */
    fresh();
    frame_ms(16, 1, 120, 300);                      /* starts the run */
    frame_ms(16, 1, 120, 320);                      /* grabs the stick */
    CHECK_INT(g_game.joy_active, 1);
    for (int st = 0; st < STAGE_COUNT; st++) {
        g_game.px = g_game.goal_x;
        g_game.py = g_game.goal_y;
        g_game.vx = 0.0f;
        g_game.vy = 0.0f;
        idle(16);
        idle(CLEAR_MS + 32);
    }
    CHECK_INT(g_game.state, G_DONE);
    CHECK_INT(g_game.joy_active, 0);
    uint32_t h_done = 2166136261u;
    for (int i = 0; i < 240 * 432; i++) h_done = (h_done ^ g_fb[i]) * 16777619u;
    g_game.joy_active = 1;                          /* pretend the stick is held */
    g_game.joy_x0 = 120; g_game.joy_y0 = 320; g_game.joy_dx = 0; g_game.joy_dy = 0;
    draw_frame(&g_game, g_now);
    uint32_t h_done2 = 2166136261u;
    for (int i = 0; i < 240 * 432; i++) h_done2 = (h_done2 ^ g_fb[i]) * 16777619u;
    CHECK_INT(h_done2, h_done);                     /* no joystick overlay on DONE */
    shot("done_with_joy_held");
    g_game.joy_active = 0;
    frame_ms(16, 0, 0, 0);                          /* release on DONE does nothing */
    CHECK_INT(g_game.state, G_DONE);
    frame_ms(16, 1, 120, 300);                      /* tap on DONE restarts at once */
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.joy_active, 0);
    CHECK_INT(g_game.stage, 0);
    frame_ms(16, 0, 0, 0);

    /* long runs still show the time correctly (minutes print in full) */
    fresh();
    start_run();
    idle(40);
    for (int st = 0; st < STAGE_COUNT; st++) {
        teleport(g_game.goal_x, g_game.goal_y, 0.0f, 0.0f);
        idle(16);
        idle(CLEAR_MS + 32);
    }
    CHECK_INT(g_game.state, G_DONE);
    g_game.new_best = 0;
    g_game.run_ms = 100u * 60u * 1000u + 5000u;     /* 100:05 */
    draw_frame(&g_game, g_now);
    CHECK(count_color(0xeaf6ff) > 40);              /* TIME text drawn */
    shot("done_long_time");
}

/* ---------- main ---------- */
int main(void)
{
    test_stage_maps();
    test_title_and_touch();
    test_physics();
    test_items_and_fall();
    test_full_run_and_save();
    test_sfx();
    test_music();
    test_draw();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
