/* Host test harness for Flying Gorilla (fan clone). Builds the app for the
 * desktop with stubbed SDK calls, checks the flight physics, flap input,
 * obstacle pairs, scoring ramp, crash and retry flow, save file, sfx and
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
    uint32_t frames;
    uint32_t pos;
    uint32_t cut;
    uint32_t first_count;
    uint32_t last_rearm;
    int playing;
    int loops;
} HostVoice;
static HostVoice g_sim;
static int g_sim_stuck;
static int g_sim_fix_fail;
static uint32_t g_sim_rate = 22050u;

void fg_host_voice_ctor(void *d) { memset(d, 0, 0x80); }

int fg_host_voice_play(void *d)
{
    const uint8_t *b = (const uint8_t *)d;
    memset(&g_sim, 0, sizeof g_sim);
    g_sim.desc = b;
    g_sim.frames = get_le(b + 0x0c) / 4u;       /* stereo 16-bit: bytes / 4 */
    g_sim.playing = 1;
    ((uint8_t *)d)[0x64] = 1;
    return 1;
}

uint32_t fg_host_voice_fix(void *d, uint32_t frames)
{
    (void)d;
    g_sim.first_count = frames;
    if (g_sim_fix_fail) return 0;
    return g_sim_rate;
}

void fg_host_voice_cut(void *d, uint32_t frames)
{
    (void)d;
    if (g_sim_stuck) return;
    if (g_sim.playing && frames) g_sim.cut = frames;
}

int fg_host_voice_busy(void *d)
{
    (void)d;
    if (g_sim_stuck) return 1;
    return g_sim.playing;
}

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
static const char *g_fail_name;     /* writes to paths containing this fail */
static int g_mkdir_calls;

static void clear_files(void)
{
    memset(g_files, 0, sizeof g_files);
    g_save_fail = 0;
    g_fail_name = NULL;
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
    if (g_fail_name && strstr(path, g_fail_name)) return false;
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

static void tap_at(int x, int y)
{
    frame_ms(16, 1, x, y);
    frame_ms(16, 0, x, y);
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

static uint32_t fb_hash(void)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 240 * 432; i++) h = (h ^ g_fb[i]) * 16777619u;
    return h;
}

static long fb_brightness(void)
{
    long sum = 0;
    for (int i = 0; i < 240 * 432; i++) {
        uint32_t c = g_fb[i];
        sum += (long)((c >> 16) & 0xff) + (long)((c >> 8) & 0xff) + (long)(c & 0xff);
    }
    return sum;
}

/* ---------- screenshots ---------- */
static void shot(const char *name)
{
    mkdir("extra_apps/flyinggorilla/build", 0755);
    mkdir("extra_apps/flyinggorilla/build/shots", 0755);
    char path[128];
    snprintf(path, sizeof path, "extra_apps/flyinggorilla/build/shots/%s.ppm", name);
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

/* ---------- flight helpers ---------- */
/* Put the gorilla in the gap of the next pillar pair (test autopilot). */
static void steer_to_gap(void)
{
    float best = 1e9f;
    FgObstacle *pick = NULL;
    for (int i = 0; i < MAX_OBST; i++) {
        FgObstacle *o = &g_game.ob[i];
        if (!o->active) continue;
        if (o->x + (float)PILLAR_W <= (float)GORILLA_X - GORILLA_HIT_R) continue;
        if (o->x < best) { best = o->x; pick = o; }
    }
    if (pick) {
        g_game.gy = pick->gap_y;
        g_game.vy = 0.0f;
    }
}

static int fly_to_score(int target)
{
    int guard = 0;
    while (g_game.state == G_PLAY && g_game.score < target && guard < 6000) {
        steer_to_gap();
        frame_ms(16, 0, 0, 0);
        guard++;
    }
    return g_game.state == G_PLAY && g_game.score >= target;
}

static void start_and_fly(int score)
{
    tap_at(120, 250);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK(fly_to_score(score));
}

/* Fly safely until a pillar pair overlaps the gorilla, then step into its
   top pillar to crash. */
static void crash_into_pillar(void)
{
    for (int guard = 0; guard < 4000; guard++) {
        FgObstacle *o = NULL;
        for (int i = 0; i < MAX_OBST; i++) {
            FgObstacle *c = &g_game.ob[i];
            if (c->active && c->x >= 40.0f && c->x <= 68.0f) { o = c; break; }
        }
        if (o) {
            g_game.gy = o->gap_y - o->gap * 0.5f - 3.0f;
            g_game.vy = 0.0f;
            frame_ms(16, 0, 0, 0);
            return;
        }
        steer_to_gap();
        frame_ms(16, 0, 0, 0);
    }
}

/* ============================ title ============================ */
static void test_title(void)
{
    fresh();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.best, 0);
    CHECK_INT(g_mkdir_calls, 2);                       /* sfx_init and game_init */
    CHECK_INT(fg_test_music_state(), FG_MUSIC_OFF);
    CHECK(g_shared.prepare_unload != NULL);
    CHECK(count_color(0x2f7fe0) > 100);                /* sky top */
    CHECK(count_color(0xffd854) > 100);                /* sun */
    CHECK(count_color(0xf8fcff) > 200);                /* clouds */
    CHECK(count_color(0x86b6dc) > 50);                 /* far hills */
    CHECK(count_color(0x2f8f52) > 100);                /* jungle canopy */
    CHECK(count_color(0x9a6a34) > 1000);               /* dirt */
    CHECK(count_color(0x4fae48) > 500);                /* grass */
    CHECK(count_color(0xffd54a) > 40);                 /* FLYING gold */
    CHECK(count_color(0x3a3f4a) > 300);                /* hero gorilla fur */
    CHECK(count_color(0xc9b29a) > 100);                /* face / muzzle */
    CHECK(count_color(0xe8483c) > 80);                 /* red scarf */
    CHECK(count_color(0xffffff) > 100);                /* GORILLA title + eyes */
    CHECK(count_color(0xd6ecff) > 100);                /* footer */
    shot("title");
    /* the title animates: flap, bob and drifting scenery */
    uint32_t h0 = fb_hash();
    idle(300);
    CHECK(fb_hash() != h0);
    CHECK_INT(g_game.state, G_TITLE);
    CHECK(g_game.scroll > 0.0f);
    CHECK(fb_hash() != h0);

    /* first tap starts a run with one flap */
    frame_ms(16, 1, 120, 250);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.score, 0);
    CHECK_NEAR(g_game.gy, START_GY - 265.0f * 0.016f + 980.0f * 0.016f * 0.016f, 0.02f);
    CHECK_NEAR(g_game.vy, FLAP_V + GRAVITY * 0.016f, 0.01f);
    CHECK_INT(g_game.flap_ms, 16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/flap.wav");
    frame_ms(16, 0, 0, 0);
    CHECK_INT(g_game.state, G_PLAY);
}

/* ============================ flight physics ============================ */
static void test_physics(void)
{
    fresh();
    frame_ms(16, 1, 120, 250);                         /* press starts the run and flaps */
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_NEAR(g_game.vy, FLAP_V + GRAVITY * 0.016f, 0.01f);
    CHECK_INT(g_game.flap_ms, 16);
    float vy0 = g_game.vy;
    /* holding the finger down does not flap again */
    frame_ms(16, 1, 120, 250);
    CHECK_NEAR(g_game.vy, vy0 + GRAVITY * 0.016f, 0.01f);
    CHECK_INT(g_game.flap_ms, 32);
    frame_ms(16, 1, 120, 250);
    CHECK_NEAR(g_game.vy, vy0 + 2.0f * GRAVITY * 0.016f, 0.02f);
    frame_ms(16, 0, 0, 0);                             /* release */
    /* a new press flaps again: upward speed is set fresh */
    frame_ms(16, 1, 120, 250);
    CHECK_NEAR(g_game.vy, FLAP_V + GRAVITY * 0.016f, 0.01f);
    CHECK_INT(g_game.flap_ms, 16);
    frame_ms(16, 0, 0, 0);

    /* free flight: rises, slows, then falls */
    fresh();
    tap_at(120, 250);
    float y_top = g_game.gy;
    int rising = 1, t = 0;
    while (t < 200) {
        idle(16);
        t++;
        if (g_game.vy < 0.0f) { if (g_game.gy < y_top) y_top = g_game.gy; }
        else { rising = 0; break; }
    }
    CHECK(rising == 0);
    CHECK(t > 10 && t < 40);                           /* about 0.27 s of rise */
    CHECK(y_top < START_GY - 15.0f && y_top > START_GY - 60.0f);  /* jumped about 35 px up */
    idle(300);                                         /* keep falling */
    CHECK(g_game.gy > START_GY);                       /* came back down */
    CHECK(g_game.vy > 0.0f);

    /* fall speed cap */
    g_game.gy = 250.0f;
    g_game.vy = 900.0f;
    idle(16);
    CHECK_NEAR(g_game.vy, MAX_FALL, 0.001f);

    /* ceiling clamp: the gorilla cannot leave the top of the screen */
    g_game.gy = 16.0f;
    g_game.vy = -265.0f;
    idle(16);
    CHECK_NEAR(g_game.gy, CEIL_Y, 0.001f);
    CHECK_NEAR(g_game.vy, 0.0f, 0.0001f);
    idle(16);
    CHECK(g_game.gy > CEIL_Y);
    CHECK(g_game.vy > 0.0f);
    CHECK_INT(g_game.state, G_PLAY);

    /* gorilla x never moves on its own */
    CHECK_INT(GORILLA_X, 70);
}

/* ============================ obstacles and scoring ============================ */
static void test_obstacles(void)
{
    fresh();
    tap_at(120, 250);
    /* first frame already spawned the first pair just off the right edge */
    CHECK_INT(g_game.state, G_PLAY);
    int act = 0;
    FgObstacle first;
    memset(&first, 0, sizeof first);
    for (int i = 0; i < MAX_OBST; i++) {
        if (g_game.ob[i].active) {
            act++;
            if (g_game.ob[i].x > first.x) first = g_game.ob[i];
        }
    }
    CHECK_INT(act, 1);
    CHECK(first.x > 240.0f && first.x <= FIRST_X + 1.0f);
    CHECK_NEAR(first.gap, GAP_START, 0.001f);
    CHECK(first.gap_y >= GAP_START * 0.5f + GAP_MARGIN);
    CHECK(first.gap_y <= (float)GROUND_Y - GAP_START * 0.5f - GAP_MARGIN);
    CHECK(first.scored == 0);

    /* the pillars move left at the run speed */
    float x0 = first.x;
    steer_to_gap();
    idle(160);                                         /* 10 frames = 160 ms */
    FgObstacle *o = NULL;
    for (int i = 0; i < MAX_OBST; i++)
        if (g_game.ob[i].active && g_game.ob[i].x < x0 && g_game.ob[i].x > x0 - 20.0f) o = &g_game.ob[i];
    CHECK(o != NULL);
    if (o) CHECK_NEAR(x0 - o->x, SPEED_START * 0.160f, 0.2f);

    /* second pair spawns one spacing behind the first */
    {
        int guard = 0, two = 0;
        while (!two && guard < 400) {
            steer_to_gap();
            frame_ms(16, 0, 0, 0);
            guard++;
            int n = 0;
            for (int i = 0; i < MAX_OBST; i++) if (g_game.ob[i].active) n++;
            if (n >= 2) two = 1;
        }
        CHECK(two == 1);
        float xa = -1, xb = -1;
        for (int i = 0; i < MAX_OBST; i++) {
            if (!g_game.ob[i].active) continue;
            if (g_game.ob[i].x > xa) { xb = xa; xa = g_game.ob[i].x; }
            else if (g_game.ob[i].x > xb) xb = g_game.ob[i].x;
        }
        CHECK(xb > 0.0f);
        CHECK_NEAR(xa - xb, OBST_SPACING, 2.0f);
        CHECK(g_game.score == 0);
    }

    /* flying through the first gap scores 1 and speeds up a little */
    fresh();
    tap_at(120, 250);
    CHECK(fly_to_score(1));
    CHECK_INT(g_game.score, 1);
    CHECK_NEAR(g_game.speed, SPEED_START + SPEED_ACC, 0.001f);
    CHECK_NEAR(g_game.gap, GAP_START - GAP_SHRINK, 0.001f);
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/point.wav");
    /* the passed pair is marked and then recycled */
    CHECK(fly_to_score(3));
    CHECK_INT(g_game.score, 3);
    CHECK_NEAR(g_game.speed, SPEED_START + 3.0f * SPEED_ACC, 0.001f);
    CHECK_NEAR(g_game.gap, GAP_START - 3.0f * GAP_SHRINK, 0.001f);
    for (int i = 0; i < MAX_OBST; i++) {
        if (!g_game.ob[i].active) continue;
        CHECK(g_game.ob[i].x + (float)PILLAR_W > -8.0f);
        if (g_game.ob[i].x + (float)PILLAR_W < (float)GORILLA_X - GORILLA_HIT_R)
            CHECK(g_game.ob[i].scored == 1);
    }

    /* speed cap and gap floor at high scores */
    g_game.score = 39;
    CHECK(fly_to_score(40));
    CHECK_INT(g_game.score, 40);
    CHECK_NEAR(g_game.speed, SPEED_MAX, 0.001f);
    CHECK_NEAR(g_game.gap, GAP_MIN, 0.001f);
    /* new pairs at the minimum gap still fit between the margins */
    {
        int guard = 0;
        float gx = 0;
        int found = 0;
        while (!found && guard < 400) {
            steer_to_gap();
            frame_ms(16, 0, 0, 0);
            guard++;
            for (int i = 0; i < MAX_OBST; i++) {
                FgObstacle *c = &g_game.ob[i];
                if (c->active && c->gap_y != 0.0f && c->x > 200.0f && fabsf(c->gap - GAP_MIN) < 0.001f) {
                    gx = c->gap_y;
                    found = 1;
                }
            }
        }
        CHECK(found);
        if (found) {
            CHECK(gx >= GAP_MIN * 0.5f + GAP_MARGIN - 0.001f);
            CHECK(gx <= (float)GROUND_Y - GAP_MIN * 0.5f - GAP_MARGIN + 0.001f);
        }
    }
    CHECK_INT(g_game.state, G_PLAY);
}

/* ============================ crash, panel, retry ============================ */
static void test_crash_flow(void)
{
    fresh();
    start_and_fly(2);
    CHECK_INT(g_game.score, 2);
    CHECK_INT(g_game.best, 0);                         /* best is only saved at a crash */
    CHECK(file_find(SAVE_PATH) == NULL);
    CHECK_INT(g_game.state, G_PLAY);

    /* crash into a top pillar */
    crash_into_pillar();
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(g_game.dead_ms, 0);
    CHECK_INT(g_game.flash_ms, HIT_FLASH_MS);
    CHECK_INT(g_game.new_best, 1);
    CHECK_INT(g_game.best, 2);
    CHECK_INT(g_game.score, 2);
    CHECK(fg_test_music_state() != FG_MUSIC_RUNNING);
    /* the crash sound waits its turn if the point sound still runs, then plays */
    idle(32);
    CHECK_STR(g_wav_played[g_wav_count - 1], DATA_DIR "/crash.wav");
    /* save file holds the new best */
    HFile *f = file_find(SAVE_PATH);
    CHECK(f != NULL);
    if (f) {
        CHECK_INT(f->size, SAVE_BYTES);
        CHECK_INT(f->data[0], 'F');
        CHECK_INT(f->data[1], 'G');
        CHECK_INT(f->data[2], 1);
        CHECK_INT(get_le(f->data + 3), 2);
        uint8_t s = 0x5au;
        for (int i = 0; i < SAVE_BYTES - 1; i++)
            s = (uint8_t)((s + (uint8_t)(f->data[i] ^ (uint8_t)(i * 29))) * 5u + 11u);
        CHECK_INT(f->data[7], s);
    }

    /* the gorilla drops to the ground and rests there while dead */
    idle(900);
    CHECK_NEAR(g_game.gy, (float)REST_GY, 0.001f);
    CHECK_NEAR(g_game.vy, 0.0f, 0.0001f);
    CHECK_INT(g_game.flash_ms, 0);
    CHECK_INT(g_game.dead_ms, 932);
    CHECK_INT(g_game.state, G_DEAD);
    /* frozen scenery: obstacles do not move while dead */
    float ox = -1;
    for (int i = 0; i < MAX_OBST; i++) if (g_game.ob[i].active) { ox = g_game.ob[i].x; break; }
    idle(160);
    {
        float nx = -1;
        for (int i = 0; i < MAX_OBST; i++) if (g_game.ob[i].active) { nx = g_game.ob[i].x; break; }
        CHECK_NEAR(nx, ox, 0.0001f);
    }

    /* a tap on the GAME OVER panel starts a fresh run with a flap */
    float scroll0 = g_game.scroll;
    sim_advance(800);
    idle(16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);
    frame_ms(16, 1, 120, 250);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.score, 0);
    CHECK_INT(g_game.new_best, 0);
    CHECK_NEAR(g_game.gy, START_GY - 265.0f * 0.016f + 980.0f * 0.016f * 0.016f, 0.02f);
    CHECK_NEAR(g_game.vy, FLAP_V + GRAVITY * 0.016f, 0.01f);
    CHECK_NEAR(g_game.speed, SPEED_START, 0.001f);
    CHECK_NEAR(g_game.gap, GAP_START, 0.001f);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    CHECK(g_game.scroll > scroll0);                    /* scenery keeps drifting */
    {
        int act = 0;
        for (int i = 0; i < MAX_OBST; i++) if (g_game.ob[i].active) act++;
        CHECK(act <= 1);                               /* old obstacles were cleared */
    }
    frame_ms(16, 0, 0, 0);

    /* taps during the short panel delay are ignored */
    fresh();
    tap_at(120, 250);
    /* stay safe until an obstacle passes, then die in the air */
    CHECK(fly_to_score(1));
    crash_into_pillar();
    CHECK_INT(g_game.state, G_DEAD);
    idle(32);
    CHECK_INT(g_game.dead_ms, 32);
    frame_ms(16, 1, 120, 250);                         /* too early: ignored */
    CHECK_INT(g_game.state, G_DEAD);
    frame_ms(16, 0, 120, 250);
    idle(280);                                         /* 32 + 16 + 16 + 280 = 344 ms */
    CHECK_INT(g_game.state, G_DEAD);
    frame_ms(16, 1, 120, 250);
    CHECK_INT(g_game.state, G_DEAD);
    frame_ms(16, 0, 120, 250);
    idle(80);                                          /* now past 450 ms */
    CHECK(g_game.dead_ms >= DEAD_PANEL_MS);
    frame_ms(16, 1, 120, 250);
    CHECK_INT(g_game.state, G_PLAY);
    frame_ms(16, 0, 120, 250);

    /* ground crash */
    fresh();
    tap_at(120, 250);
    g_game.gy = GROUND_Y - 8.0f;
    g_game.vy = 150.0f;
    frame_ms(16, 0, 0, 0);
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_NEAR(g_game.gy, (float)REST_GY, 0.001f);
    CHECK_NEAR(g_game.vy, 0.0f, 0.0001f);
    CHECK_INT(g_game.dead_ms, 0);
    CHECK_INT(g_game.new_best, 0);                     /* score 0 is no new best */
    CHECK_INT(g_game.best, 0);
    CHECK(file_find(SAVE_PATH) == NULL);

    /* flying exactly through the middle of a gap is safe */
    fresh();
    tap_at(120, 250);
    CHECK(fly_to_score(1));
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.score, 1);
}

/* ============================ save and load ============================ */
static void test_save(void)
{
    /* make a best of 2, reboot, and check the title shows it */
    fresh();
    start_and_fly(2);
    crash_into_pillar();
    CHECK_INT(g_game.best, 2);
    reset_sdk();                                       /* keep the files */
    boot();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.best, 2);
    CHECK(count_color(0xffd54a) > 40);
    shot("title_best");

    /* a weaker run keeps the old best and does not rewrite the save */
    tap_at(120, 250);
    CHECK(fly_to_score(1));
    crash_into_pillar();
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(g_game.score, 1);
    CHECK_INT(g_game.best, 2);
    CHECK_INT(g_game.new_best, 0);
    HFile *f = file_find(SAVE_PATH);
    CHECK(f != NULL && get_le(f->data + 3) == 2);

    /* a stronger run saves the new best */
    reset_sdk();
    boot();
    tap_at(120, 250);
    CHECK(fly_to_score(3));
    crash_into_pillar();
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(g_game.best, 3);
    CHECK_INT(g_game.new_best, 1);
    f = file_find(SAVE_PATH);
    CHECK(f != NULL && get_le(f->data + 3) == 3);

    /* corrupt saves are ignored */
    uint8_t good[SAVE_BYTES] = { 0 };
    CHECK(f != NULL);
    if (f) memcpy(good, f->data, SAVE_BYTES);
    if (f) f->data[7] ^= 0x55;                         /* bad checksum */
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    if (f) { memcpy(f->data, good, SAVE_BYTES); f->data[0] = 'X'; }  /* bad magic */
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    if (f) { memcpy(f->data, good, SAVE_BYTES); f->data[2] = 2; }    /* bad version */
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    if (f) { memcpy(f->data, good, SAVE_BYTES); f->size = 5; }       /* short file */
    reset_sdk();
    boot();
    CHECK_INT(g_game.best, 0);
    if (f) {
        memcpy(f->data, good, SAVE_BYTES);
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

    /* a failed save write does not crash; the best stays in memory */
    fresh();
    g_save_fail = 1;
    tap_at(120, 250);
    CHECK(fly_to_score(1));
    crash_into_pillar();
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(g_game.best, 1);
    CHECK_INT(g_game.new_best, 1);
    CHECK(file_find(SAVE_PATH) == NULL);
}

/* ============================ sfx module ============================ */
static void test_sfx(void)
{
    fresh();
    CHECK(hb_fs_size(DATA_DIR "/flap.wav") > 1900);
    CHECK(hb_fs_size(DATA_DIR "/point.wav") > 3000);
    CHECK(hb_fs_size(DATA_DIR "/crash.wav") > 6500);
    const char *names[3] = { "flap", "point", "crash" };
    static const uint32_t lens[3] = { 90u, 140u, 300u };
    for (int i = 0; i < 3; i++) {
        char path[64];
        snprintf(path, sizeof path, DATA_DIR "/%s.wav", names[i]);
        HFile *f = file_find(path);
        CHECK(f != NULL);
        if (!f) continue;
        CHECK(memcmp(f->data, "RIFF", 4) == 0);
        CHECK(memcmp(f->data + 8, "WAVE", 4) == 0);
        CHECK_INT((int)get_le(f->data + 24), 11025);
        CHECK_INT((int)(f->data[22] & 0xffff), 1);
        uint32_t dsize = get_le(f->data + 40);
        CHECK_INT(dsize, f->size - 44);
        CHECK_INT((int)((dsize / 2 * 1000u + 5512u) / 11025u), (int)lens[i]);  /* busy time = WAV length */
    }

    idle(16);
    /* flap plays at once; POINT waits; CRASH jumps ahead of a waiting POINT */
    g_wav_count = 0;
    sfx_play(SFX_FLAP);                                /* 90 ms */
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(g_wav_played[0], DATA_DIR "/flap.wav");
    sfx_play(SFX_POINT);                               /* waits */
    sfx_play(SFX_FLAP);                                /* dropped */
    CHECK_INT(g_wav_count, 1);
    sfx_play(SFX_CRASH);                               /* takes the waiting slot */
    CHECK_INT(g_wav_count, 1);
    sfx_tick(89);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(1);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/crash.wav");
    sfx_tick(1000);                                    /* crash (300 ms) done */
    CHECK_INT(g_wav_count, 2);                         /* the point sound was replaced */
    /* POINT waits for a running sound and then plays */
    g_wav_count = 0;
    sfx_play(SFX_CRASH);                               /* 300 ms */
    sfx_play(SFX_POINT);                               /* waits */
    sfx_play(SFX_CRASH);                               /* takes the slot again */
    sfx_tick(299);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(1);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/crash.wav");
    sfx_tick(1000);
    g_wav_count = 0;
    sfx_play(SFX_FLAP);                                /* 90 ms */
    sfx_play(SFX_POINT);                               /* waits */
    sfx_tick(90);
    CHECK_INT(g_wav_count, 2);
    CHECK_STR(g_wav_played[1], DATA_DIR "/point.wav");
    sfx_tick(1000);
    CHECK_INT(g_wav_count, 2);

    /* a failed player call clears the busy timer and does not wedge */
    g_wav_fail = 1;
    sfx_play(SFX_FLAP);
    sfx_tick(200);
    CHECK_INT(g_wav_count, 2);
    g_wav_fail = 0;
    g_wav_count = 0;
    sfx_play(SFX_POINT);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(1000);

    /* a wav that could not be written at init is never played */
    clear_files();
    reset_sdk();
    g_fail_name = "point.wav";
    boot();
    CHECK(file_find(DATA_DIR "/point.wav") == NULL);
    CHECK(file_find(DATA_DIR "/flap.wav") != NULL);
    g_wav_count = 0;
    sfx_play(SFX_POINT);
    CHECK_INT(g_wav_count, 0);
    sfx_play(SFX_FLAP);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(200);
    g_fail_name = NULL;
    sfx_init();                                        /* copies the missing file */
    g_wav_count = 0;
    sfx_play(SFX_POINT);
    CHECK_INT(g_wav_count, 1);
    sfx_tick(200);
}

/* ============================ music module ============================ */
static uint32_t pcm_hash(void)
{
    const int16_t *p = fg_test_music_pcm();
    int n = fg_test_music_frames();
    uint32_t h = 2166136261u;
    for (int i = 0; i < n * 2; i++) h = (h ^ (uint16_t)p[i]) * 16777619u;
    return h;
}

static void test_music(void)
{
    fresh();
    const uint8_t *d = fg_test_music_desc();
    CHECK_INT(fg_test_music_frames(), 84672);
    CHECK_INT(fg_test_music_clipped(), 0);
    CHECK_INT(fg_test_music_rebuilds(), 1);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_OFF);
    const int16_t *p = fg_test_music_pcm();
    int n = fg_test_music_frames();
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
    int nz = 0;
    for (int i = 1000; i < n - 1000; i++) if (p[i * 2] != 0) nz++;
    CHECK(nz > (n - 2000) * 9 / 10);
    uint32_t h_clean = pcm_hash();

    /* starting a run starts the looped voice */
    tap_at(120, 250);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    CHECK((uint32_t)(uintptr_t)d == get_le(d + 0x54));      /* self loop */
    CHECK_INT(get_le(d + 0x0c), 84672 * 4);
    CHECK_INT(get_le(d + 0x14), 22050);
    CHECK_INT(get_le(d + 0x18), 2);
    CHECK_INT(get_le(d + 0x1c), 16);
    CHECK_INT(get_le(d + 0x24), 0x2200);
    CHECK_INT(get_le(d + 0x04), (uint32_t)(uintptr_t)fg_test_music_pcm());
    CHECK_INT(get_le(d + 0x08), (uint32_t)(uintptr_t)fg_test_music_pcm());
    CHECK_INT(get_le(d + 0x38), 0);
    CHECK_INT(get_le(d + 0x3c), 0);
    CHECK(d[0x51] == 1 && d[0x52] == 0);
    CHECK_INT(g_sim.first_count, 84672);
    CHECK_INT(fg_test_music_loop_ms(), 3840);
    CHECK_INT(get_le(d + 0x34), 3840);
    /* the voice loops with no gap: 3 passes over the buffer */
    sim_advance(3839);
    CHECK_INT(g_sim.loops, 0);
    sim_advance(2);
    CHECK_INT(g_sim.loops, 1);
    CHECK_INT(g_sim.last_rearm, 84672);
    sim_advance(3840 * 2 + 5);
    CHECK_INT(g_sim.loops, 3);
    CHECK_INT(g_sim.playing, 1);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    music_play();                                       /* second call does nothing */
    CHECK_INT(g_sim.loops, 3);

    /* stop mid-loop (16 ms after start + 1000 ms): loop link cut, tail
       faded to zero, voice told to end early */
    g_now += 1000;
    music_stop();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    CHECK_INT(get_le(d + 0x54), 0);
    CHECK(g_sim.cut > 0 && g_sim.cut < 84672);
    {
        int pos = (int)((1016u * 22050u) / 1000u);
        int cut = (int)g_sim.cut;
        int from = pos + 5512;
        int fade = 1764;
        int zero_cnt = 0;
        for (int i = pos + cut; i < n; i++)
            if (p[i * 2] != 0 || p[i * 2 + 1] != 0) zero_cnt++;
        CHECK_INT(zero_cnt, 0);
        CHECK(cut <= 5512 + fade + 2646 + 4);
        CHECK(cut >= 5512);
        int endv = p[(from + fade - 2) * 2] < 0 ? -p[(from + fade - 2) * 2] : p[(from + fade - 2) * 2];
        CHECK(endv < 600);
    }
    sim_advance(500);
    CHECK_INT(g_sim.playing, 0);
    CHECK_INT(g_sim.loops, 3);
    idle(16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);
    CHECK_INT(fg_test_music_rebuilds(), 2);
    CHECK_INT(pcm_hash(), h_clean);

    /* prepare_unload: busy while stopping, ready when done, stops a running tune */
    music_play();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    CHECK_INT(g_shared.prepare_unload(), 0);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    sim_advance(800);
    CHECK_INT(g_shared.prepare_unload(), 1);
    CHECK_INT(g_shared.prepare_unload(), 1);

    /* Home button stops the tune in music_tick */
    music_play();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    g_home_down = 1;
    g_now += 16;
    hb_raw_frame(NULL);
    g_home_down = 0;
    CHECK(fg_test_music_state() != FG_MUSIC_RUNNING);
    CHECK_INT(get_le(d + 0x54), 0);
    sim_advance(800);
    idle(16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);

    /* a stuck voice times out after MUSIC_STOP_LIMIT ms */
    music_play();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    g_sim_stuck = 1;
    music_stop();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    g_now += 5100;
    music_tick();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);
    g_sim_stuck = 0;

    /* when voice_fix fails and the voice is not attached, stop only cuts the
       loop link: no duration, no tail rewrite, no early-end count */
    fresh();
    g_sim_fix_fail = 1;
    int rb = fg_test_music_rebuilds();
    tap_at(120, 250);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    CHECK_INT(get_le(d + 0x34), 0);
    CHECK_INT(g_sim.first_count, 84672);
    CHECK_INT(fg_test_music_loop_ms(), 0);
    sim_advance(1000);
    CHECK_INT(g_sim.loops, 0);
    music_stop();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    CHECK_INT(get_le(d + 0x54), 0);
    CHECK_INT(g_sim.cut, 0);
    CHECK_INT(pcm_hash(), h_clean);
    sim_advance(3000);
    CHECK_INT(g_sim.playing, 0);
    CHECK_INT(g_sim.loops, 0);
    idle(16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);
    CHECK_INT(fg_test_music_rebuilds(), rb + 1);
    CHECK_INT(pcm_hash(), h_clean);

    /* a retry tap during the stop fade starts the tune once the voice lets go */
    fresh();
    tap_at(120, 250);
    CHECK(fly_to_score(1));
    crash_into_pillar();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    idle(464);                                         /* panel accepts taps; voice still holds */
    CHECK(g_game.dead_ms >= DEAD_PANEL_MS);
    frame_ms(16, 1, 120, 250);                         /* retry: deferred start */
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    frame_ms(16, 0, 120, 250);
    sim_advance(800);                                  /* voice lets go */
    idle(16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);

    /* a crash before the voice lets go cancels the deferred start */
    g_game.gy = GROUND_Y - 6.0f;
    g_game.vy = 150.0f;
    idle(16);                                          /* crash -> STOPPING */
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    idle(464);
    frame_ms(16, 1, 120, 250);                         /* retry while the voice still holds */
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    frame_ms(16, 0, 120, 250);
    g_game.gy = GROUND_Y - 6.0f;
    g_game.vy = 150.0f;
    idle(16);                                          /* crash again: start is cancelled */
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    sim_advance(800);
    idle(16);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);
    idle(64);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);

    /* music plays through the run and stops at the crash; retry restarts it */
    fresh();
    tap_at(120, 250);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    CHECK(fly_to_score(1));
    sim_advance(1500);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    crash_into_pillar();
    CHECK_INT(fg_test_music_state(), FG_MUSIC_STOPPING);
    sim_advance(600);
    idle(500);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_DONE);
    frame_ms(16, 1, 120, 250);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(fg_test_music_state(), FG_MUSIC_RUNNING);
    frame_ms(16, 0, 120, 250);
}

/* ============================ rendering ============================ */
static void test_draw(void)
{
    /* clouds keep wrapping after a long scroll (the modulo operand stays positive) */
    fresh();
    g_game.scroll = 300000.0f;
    idle(16);
    CHECK_INT(g_game.state, G_TITLE);
    CHECK(count_color(0xf8fcff) > 200);
    CHECK(g_game.scroll > 300000.0f);

    /* play screen: gorilla, ground, HUD, pillar pair */
    fresh();
    tap_at(120, 250);
    shot("play_start");
    CHECK(count_color(0x3a3f4a) > 100);                /* gorilla fur */
    CHECK(count_color(0xe8483c) > 20);                 /* scarf */
    CHECK(count_color(0x4fae48) > 500);                /* grass */
    CHECK(count_color(0x9a6a34) > 1000);               /* dirt */
    CHECK(count_color(0xffe9a8) > 10);                 /* BEST n HUD text */

    /* fly safely until the first pillar pair is fully on screen */
    {
        int guard = 0;
        while (guard < 400) {
            int on = 0;
            for (int i = 0; i < MAX_OBST; i++)
                if (g_game.ob[i].active && g_game.ob[i].x < 150.0f && g_game.ob[i].x > 60.0f) on = 1;
            if (on) break;
            steer_to_gap();
            frame_ms(16, 0, 0, 0);
            guard++;
        }
        CHECK(guard < 400);
    }
    CHECK(count_color(0x9a8a6a) > 300);                /* stone pillar body */
    CHECK(count_color(0xb8a888) > 100);                /* pillar highlight */
    CHECK(count_color(0x7bd660) > 100);                /* moss highlight + grass */
    shot("play_pillars");

    /* flap pose: arms high right after a flap */
    g_game.gy = 200.0f;
    g_game.vy = 0.0f;
    frame_ms(16, 1, 120, 300);
    CHECK_INT(g_game.flap_ms, 16);
    shot("play_flap");
    frame_ms(16, 0, 0, 0);

    /* HUD score text appears in white once a point is scored */
    fresh();
    tap_at(120, 250);
    CHECK(fly_to_score(2));
    {
        /* white text pixels in the score band (top center) */
        int white = 0;
        for (int y = 24; y < 46; y++)
            for (int x = 95; x < 145; x++)
                if ((g_fb[y * 240 + x] & 0xffffffu) == 0xffffffu) white++;
        CHECK(white > 20);
    }
    shot("play_score");

    /* the backdrop scrolls: two frames a moment apart differ */
    uint32_t h0 = fb_hash();
    idle(16);
    CHECK(fb_hash() != h0);

    /* hit flash brightens the whole screen, then fades */
    fresh();
    tap_at(120, 250);
    idle(64);
    long before = fb_brightness();
    g_game.gy = GROUND_Y - 6.0f;
    g_game.vy = 100.0f;
    frame_ms(16, 0, 0, 0);                             /* crash */
    CHECK_INT(g_game.state, G_DEAD);
    CHECK_INT(g_game.flash_ms, HIT_FLASH_MS);
    long flashed = fb_brightness();
    CHECK(flashed > before);
    shot("dead_flash");
    idle(200);
    CHECK_INT(g_game.flash_ms, 0);
    long after = fb_brightness();
    CHECK(after < flashed);

    /* GAME OVER panel with score, best and NEW BEST */
    fresh();
    start_and_fly(2);
    crash_into_pillar();
    idle(500);
    CHECK(g_game.dead_ms >= DEAD_PANEL_MS);
    CHECK_INT(g_game.new_best, 1);
    CHECK(count_color(0xffd54a) > 30);                 /* GAME OVER gold */
    CHECK(count_color(0xffe066) > 30 || count_color(0xff8a5a) > 30);  /* NEW BEST blink */
    CHECK(count_color(0xbfe8ff) > 20);                 /* BEST line */
    CHECK(count_color(0xffffff) > 30);                 /* big score */
    shot("dead_new_best");

    /* panel without a new best: no NEW BEST text, time.. retry hint present */
    reset_sdk();
    boot();
    tap_at(120, 250);
    CHECK(fly_to_score(1));
    crash_into_pillar();
    idle(500);
    CHECK_INT(g_game.new_best, 0);
    CHECK(count_color(0xffd54a) > 30);
    shot("dead_panel");
    idle(900);

    /* the dead gorilla rests on the ground at the bottom of the play field */
    CHECK_NEAR(g_game.gy, (float)REST_GY, 0.001f);
    CHECK(g_game.gy > 300.0f && g_game.gy < GROUND_Y);
}

/* ---------- main ---------- */
int main(void)
{
    test_title();
    test_physics();
    test_obstacles();
    test_crash_flow();
    test_save();
    test_sfx();
    test_music();
    test_draw();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
