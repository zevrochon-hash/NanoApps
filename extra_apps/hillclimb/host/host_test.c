/* Host test harness for Hill Climb (fan clone). Builds the app for the desktop
 * with stubbed SDK calls, checks the terrain, the car physics, the game rules
 * (fuel, coins, flips, crash, save file, retry, touch zones, sounds), draws
 * PPM screenshots for visual review, and prints one line: checks N, fails F. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "game.h"
#include "layout.h"
#include "draw.h"
#include "sfx.h"
#include "music.h"
#include "hb_shared.h"

/* ---------- SDK stubs ---------- */
static uint32_t g_fb[240 * 432];
uint32_t *hb_raw_fb(void) { return g_fb; }

static uint32_t g_now = 700000;
uint32_t hb_time_uptime_ms(void) { return g_now; }

/* shared block + Home button + simulated OS sound-pool voice for music.c */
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

void hc_host_voice_ctor(void *d) { memset(d, 0, 0x80); }

int hc_host_voice_play(void *d)
{
    const uint8_t *b = (const uint8_t *)d;
    memset(&g_sim, 0, sizeof g_sim);
    g_sim.desc = b;
    g_sim.frames = get_le(b + 0x0c) / 4u;
    g_sim.playing = 1;
    ((uint8_t *)d)[0x64] = 1;
    return 1;
}

uint32_t hc_host_voice_fix(void *d, uint32_t frames)
{
    (void)d;
    g_sim.first_count = frames;
    return 44100u;          /* pretend the mixer runs at 44.1 kHz */
}

void hc_host_voice_cut(void *d, uint32_t frames)
{
    (void)d;
    if (g_sim.playing && frames) g_sim.cut = frames;
}

int hc_host_voice_busy(void *d) { (void)d; return g_sim.playing; }

/* advance simulated audio time in ms; models buffer end -> next descriptor */
static void sim_advance(uint32_t ms)
{
    uint32_t n = (uint32_t)(((uint64_t)ms * 44100u) / 1000u);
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
            g_sim.last_rearm = (get_le(g_sim.desc + 0x34) * 44100u) / 1000u;
        } else {
            g_sim.playing = 0;
            ((uint8_t *)g_sim.desc)[0x64] = 0;
        }
    }
}

static uint8_t g_save[SAVE_BYTES];
static int g_save_ok, g_save_writes, g_mkdir_calls, g_save_fail;
static uint32_t g_save_size = SAVE_BYTES;
static int g_wav_writes, g_wav_ok, g_sfx_plays;
static uint32_t g_wav_size[SFX_COUNT];
static const char *const WAV_NAMES[SFX_COUNT] = {
    DATA_DIR "/start.wav", DATA_DIR "/coin.wav", DATA_DIR "/fuel.wav",
    DATA_DIR "/flip.wav", DATA_DIR "/crash.wav", DATA_DIR "/empty.wav",
};
static int wav_id(const char *path)
{
    for (int i = 0; i < SFX_COUNT; i++) if (strcmp(path, WAV_NAMES[i]) == 0) return i;
    return -1;
}
static char g_last_wav[64];

bool hb_fs_mkdir(const char *path)
{
    if (strcmp(path, DATA_DIR) == 0) g_mkdir_calls++;
    return true;
}

uint32_t hb_fs_size(const char *path)
{
    if (strcmp(path, SAVE_PATH) == 0) return g_save_ok ? g_save_size : 0u;
    int w = wav_id(path);
    if (w >= 0) return g_wav_ok ? g_wav_size[w] : 0u;
    return 0;
}

bool hb_fs_write(const char *path, const void *data, uint32_t size)
{
    if (strcmp(path, SAVE_PATH) == 0) {
        if (g_save_fail || size != SAVE_BYTES) return false;
        memcpy(g_save, data, SAVE_BYTES);
        g_save_ok = 1;
        g_save_writes++;
        return true;
    }
    int w = wav_id(path);
    if (w >= 0 && size > 44) {
        g_wav_writes++;
        g_wav_ok = 1;
        g_wav_size[w] = size;
        return true;
    }
    return false;
}

uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size)
{
    if (strcmp(path, SAVE_PATH) == 0 && g_save_ok && max_size >= SAVE_BYTES) {
        memcpy(buf, g_save, SAVE_BYTES);
        return SAVE_BYTES;
    }
    return 0;
}

bool hb_audio_play_wav_main(const char *path, uint32_t volume)
{
    (void)volume;
    g_sfx_plays++;
    snprintf(g_last_wav, sizeof g_last_wav, "%s", path);
    return true;
}

/* ---------- test framework ---------- */
static int g_checks, g_fails;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_INT(a, b) do { long _a = (long)(a), _b = (long)(b); g_checks++; if (_a != _b) { g_fails++; printf("FAIL %s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); g_checks++; if (strcmp(_a, _b) != 0) { g_fails++; printf("FAIL %s:%d: %s = '%s', want '%s'\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static double dbl(fx v) { return v / 65536.0; }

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

static void tap(int x, int y)
{
    frame_ms(16, 1, x, y);
    frame_ms(16, 0, x, y);
}

static void reset_sdk(void)
{
    g_save_ok = 0;
    g_save_writes = 0;
    g_mkdir_calls = 0;
    g_save_fail = 0;
    g_save_size = SAVE_BYTES;
    g_wav_writes = 0;
    g_wav_ok = 0;
    memset(g_wav_size, 0, sizeof g_wav_size);
    g_sfx_plays = 0;
    g_last_wav[0] = 0;
    memset(g_save, 0, sizeof g_save);
    memset(g_fb, 0, sizeof g_fb);
    g_shared.magic = HB_SHARED_MAGIC;
    g_shared.prepare_unload = NULL;
    g_home_down = 0;
    memset(&g_sim, 0, sizeof g_sim);
}

static void boot(void)
{
    hb_raw_init(240, 432);
    hb_raw_frame(0);                     /* NULL touch is accepted */
}

static uint32_t fb_hash(void)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 240 * 432; i++) h = (h ^ g_fb[i]) * 16777619u;
    return h;
}

static int fb_differs_from(const uint32_t *copy)
{
    for (int i = 0; i < 240 * 432; i++) if (g_fb[i] != copy[i]) return 1;
    return 0;
}

static void fb_copy(uint32_t *dst) { memcpy(dst, g_fb, sizeof g_fb); }

static int first_cell_of_type(int type, int from, int to)
{
    for (int c = from; c <= to; c++) if (terrain_item_type(c) == type) return c;
    return -1;
}

static void set_taken_bit(int cell)
{
    g_game.taken[cell >> 3] |= (uint8_t)(1u << (cell & 7));
}

static int taken_bit(int cell)
{
    return (g_game.taken[cell >> 3] >> (cell & 7)) & 1;
}

/* put the car at the center of the item in cell c and run one frame */
static void drive_onto_item(int c)
{
    car_reset(&g_game.car, FX(c * 32), terrain_item_y(c) + FX(15));
    g_game.last_x = g_game.car.x;
}

/* ============================ terrain ============================ */
static void test_terrain(void)
{
    CHECK_INT(terrain_height(0), 0);
    CHECK_INT(terrain_height(FX(40)), 0);
    CHECK_INT(terrain_height(FX(130)), 0);
    CHECK_INT(terrain_height(FX(-1)), 0);              /* wraps to the flat end */
    CHECK_INT(terrain_height(FX(32767)), 0);
    CHECK_INT(terrain_slope(FX(60)), 0);

    fx hi = 0, lo = 0, max_slope = 0;
    fx max_jump = 0, prev = terrain_height(FX(32767));
    for (int x = 0; x < 32768; x++) {
        fx h = terrain_height(FX(x));
        if (h > hi) hi = h;
        if (h < lo) lo = h;
        fx j = h - prev;
        if (j < 0) j = -j;
        if (j > max_jump) max_jump = j;
        prev = h;
    }
    CHECK(dbl(hi) > 80.0 && dbl(hi) < 130.0);
    CHECK(dbl(lo) < -80.0 && dbl(lo) > -130.0);
    CHECK(dbl(max_jump) < 1.2);                         /* no cliffs */
    for (int x = 0; x < 32768; x += 13) {
        fx s = terrain_slope(FX(x));
        if (s < 0) s = -s;
        if (s > max_slope) max_slope = s;
    }
    CHECK(dbl(max_slope) > 0.55 && dbl(max_slope) < 1.15);
    CHECK_INT(terrain_height(FX(5000)), terrain_height(FX(5000 - 32768)));
    CHECK_INT(terrain_height(FX(32768 - 600)), terrain_height(FX(-600)));

    /* items: one fuel can every 32 cells starting at cell 8, coins fill the rest */
    int coins = 0, fuels = 0;
    for (int c = 0; c < ITEM_CELLS; c++) {
        int t = terrain_item_type(c);
        fx iy = terrain_item_y(c);
        fx gy = terrain_height(FX(c * 32));
        if (c % FUEL_EVERY == FUEL_CELL) {
            CHECK_INT(t, ITEM_FUEL);
            fuels++;
            CHECK_INT(iy, gy - FX(16));
        } else {
            CHECK(t == ITEM_COIN || t == ITEM_NONE);
            if (t == ITEM_COIN) {
                coins++;
                CHECK_INT(iy, gy - FX(24));
            }
        }
    }
    CHECK_INT(fuels, 32);
    CHECK(coins > 550 && coins < 700);
    CHECK_INT(terrain_item_type(-1), terrain_item_type(1023));
    CHECK_INT(terrain_item_type(8 + ITEM_CELLS), terrain_item_type(8));
    CHECK_INT(terrain_item_y(5 + 2 * ITEM_CELLS), terrain_item_y(5));

    /* cells: 32 px each, wrapped */
    CHECK_INT(terrain_cell(0), 0);
    CHECK_INT(terrain_cell(FX(31)), 0);
    CHECK_INT(terrain_cell(FX(32)), 1);
    CHECK_INT(terrain_cell(FX(32767)), 1023);
    CHECK_INT(terrain_cell(FX(-1)), 1023);
    CHECK_INT(terrain_cell(FX(-32)), 1023);
    CHECK_INT(terrain_cell(FX(-33)), 1022);
}

/* ============================ physics ============================ */
static void test_physics(void)
{
    Car c;
    /* resting on flat ground: no drift, both wheels down, level */
    car_reset(&c, FX(40), -FX(9));
    for (int i = 0; i < 250; i++) car_step(&c, 0, 0);
    CHECK(dbl(c.x) > 39.5 && dbl(c.x) < 40.5);
    CHECK(dbl(c.y) > -9.6 && dbl(c.y) < -8.6);
    CHECK_INT(c.touch, TOUCH_REAR | TOUCH_FRONT);
    CHECK(c.uy > -FX(0.02) && c.uy < FX(0.02));
    CHECK(c.vx > -FX(2) && c.vx < FX(2));

    /* gas on flat: drives forward, reaches cruising speed, stays upright */
    for (int i = 0; i < 500; i++) car_step(&c, 1, 0);
    CHECK(dbl(c.x) > 300.0);
    CHECK(dbl(c.vx) > 200.0 && dbl(c.vx) <= 300.0);
    CHECK(c.uy > -FX(0.4) && c.uy < FX(0.4));
    CHECK(c.touch != 0);
    CHECK(dbl(c.w) > -10.0 && dbl(c.w) < 10.0);

    /* brake from rest: reverses */
    car_reset(&c, FX(200), -FX(9));
    for (int i = 0; i < 375; i++) car_step(&c, 0, 1);
    CHECK(dbl(c.x) < 100.0);
    CHECK(dbl(c.vx) < -80.0 && dbl(c.vx) >= -150.0);
    CHECK(c.touch != 0);

    /* facing vector stays unit length through rotation */
    car_reset(&c, FX(40), -FX(9));
    for (int i = 0; i < 200; i++) car_rotate(&c, FX(0.1));
    fx len2 = fmul(c.ux, c.ux) + fmul(c.uy, c.uy);
    CHECK(fx_abs(len2 - FX_ONE) < 16);

    /* in the air: GAS spins nose-up after the delay, BRAKE nose-down, idle holds */
    car_reset(&c, FX(40), -FX(1500));
    c.touch = 0;
    for (int i = 0; i < 15; i++) car_step(&c, 1, 0);       /* 0.06 s: inside the delay */
    CHECK_INT(c.w, 0);
    for (int i = 0; i < 85; i++) car_step(&c, 1, 0);       /* 0.4 s in total */
    CHECK(c.uy < -FX(0.3));                                /* nose up */
    CHECK(c.w > FX(5));
    car_reset(&c, FX(40), -FX(1500));
    c.touch = 0;
    for (int i = 0; i < 100; i++) car_step(&c, 0, 1);
    CHECK(c.uy > FX(0.3));                                 /* nose down */
    CHECK(c.w < -FX(5));
    car_reset(&c, FX(40), -FX(1500));
    c.touch = 0;
    for (int i = 0; i < 250; i++) car_step(&c, 0, 0);
    CHECK_INT(c.w, 0);
    CHECK(c.ux > FX(0.99));
    CHECK(dbl(car_head_y(&c) - terrain_height(car_head_x(&c))) < -400.0);

    /* spin cap and air momentum: release keeps the spin */
    car_reset(&c, FX(40), -FX(4000));
    c.touch = 0;
    for (int i = 0; i < 200; i++) car_step(&c, 1, 0);
    CHECK(c.w <= FX(10) && c.w >= FX(9));
    fx w_before = c.w;
    for (int i = 0; i < 50; i++) car_step(&c, 0, 0);
    CHECK(fx_abs(c.w - w_before) < FX(0.2));

    /* driving across real hills: no blow-up, the car keeps to the ground */
    car_reset(&c, FX(1500), terrain_height(FX(1500)) - FX(9));
    fx max_w = 0;
    int on_ground = 0;
    for (int i = 0; i < 250 * 8; i++) {
        car_step(&c, 1, 0);
        fx w = c.w < 0 ? -c.w : c.w;
        if (w > max_w) max_w = w;
        if (c.touch) on_ground++;
    }
    CHECK(dbl(c.x) > 2600.0);
    CHECK(max_w <= FX(10));
    CHECK(on_ground > 250 * 5);
    CHECK(c.uy >= -FX_ONE && c.uy <= FX_ONE && c.ux >= -FX_ONE && c.ux <= FX_ONE);
    fx len2b = fmul(c.ux, c.ux) + fmul(c.uy, c.uy);
    CHECK(fx_abs(len2b - FX_ONE) < 32);
    CHECK(dbl(c.y - terrain_height(c.x)) > -120.0 && dbl(c.y - terrain_height(c.x)) < 80.0);
}

/* ============================ game ============================ */
static void test_title_and_start(void)
{
    reset_sdk();
    boot();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.best_m, 0);
    CHECK_INT(g_game.best_coins, 0);
    CHECK_INT(g_save_writes, 0);
    CHECK(g_mkdir_calls >= 1);                     /* wav folder made on boot */
    CHECK(g_wav_writes >= SFX_COUNT);              /* effects copied on first launch */
    CHECK_INT(g_game.car.x / 65536, 60);
    CHECK_INT(g_game.car.y / 65536, -9);
    CHECK_INT(g_game.fuel, 0);                     /* no run yet */

    /* title screen is static: later idle frames are skipped */
    idle(16);
    uint32_t h0 = fb_hash();
    uint32_t copy[240 * 432];
    fb_copy(copy);
    idle(48);
    CHECK_INT(fb_differs_from(copy), 0);
    CHECK_INT(fb_hash(), h0);
    CHECK(h0 != 0);

    /* a tap anywhere starts the run on the press frame */
    frame_ms(16, 1, 120, 300);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.car.x / 65536, 48);
    CHECK(dbl(g_game.car.y) > -9.6 && dbl(g_game.car.y) < -8.6);
    CHECK_INT(g_game.fuel, FUEL_FULL);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(game_meters(&g_game), 0);
    CHECK_STR(g_last_wav, DATA_DIR "/start.wav");
    CHECK_INT(g_game.gas, 0);                      /* the tap was not on a pedal */
    CHECK_INT(g_game.brake, 0);
    frame_ms(16, 0, 120, 300);
    CHECK_INT(g_game.state, G_PLAY);

    /* the second launch does not copy the wav files again */
    g_wav_writes = 0;
    boot();
    CHECK_INT(g_wav_writes, 0);
    CHECK_INT(g_game.state, G_TITLE);
}

static void test_touch_pedals(void)
{
    reset_sdk();
    boot();
    tap(120, 100);                                 /* start */
    CHECK_INT(g_game.state, G_PLAY);

    /* hold GAS: right half of the bottom strip */
    int gas_x = GAS_X + PED_W / 2, gas_y = PED_Y + PED_H / 2;
    for (int i = 0; i < 60; i++) frame_ms(16, 1, gas_x, gas_y);
    CHECK_INT(g_game.gas, 1);
    CHECK_INT(g_game.brake, 0);
    CHECK(dbl(g_game.car.x) > 60.0);
    CHECK(game_meters(&g_game) > 0);

    /* slide the finger to the left half: brake now, gas released */
    frame_ms(16, 1, 40, gas_y);
    CHECK_INT(g_game.gas, 0);
    CHECK_INT(g_game.brake, 1);

    /* slide up out of the pedal strip: nothing pressed */
    frame_ms(16, 1, 40, PED_ZONE_Y - 10);
    CHECK_INT(g_game.gas, 0);
    CHECK_INT(g_game.brake, 0);

    /* lift the finger: still nothing */
    frame_ms(16, 0, 40, PED_ZONE_Y - 10);
    CHECK_INT(g_game.gas, 0);
    CHECK_INT(g_game.brake, 0);

    /* boundary: x=119 is brake, x=120 is gas, y=335 is outside, y=336 inside */
    frame_ms(16, 1, 119, 336);
    CHECK_INT(g_game.brake, 1);
    CHECK_INT(g_game.gas, 0);
    frame_ms(16, 1, 120, 336);
    CHECK_INT(g_game.brake, 0);
    CHECK_INT(g_game.gas, 1);
    frame_ms(16, 1, 180, 335);
    CHECK_INT(g_game.gas, 0);
    CHECK_INT(g_game.brake, 0);
    frame_ms(16, 0, 0, 0);
}

static void test_driving(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    /* mark the items of the first stretch taken so this test sees fuel only */
    for (int c = 0; c < 25; c++) set_taken_bit(c);
    CHECK_INT(g_game.fuel, FUEL_FULL - 72);        /* the release frame of the tap burns 0.072 % */
    /* hold gas 1 s: distance grows, fuel burns at 7 %/s (0.112 % per 16 ms frame) */
    for (int i = 0; i < 63; i++) frame_ms(16, 1, 180, 380);
    int m1 = game_meters(&g_game);
    CHECK(m1 > 10 && m1 < 40);
    CHECK_INT(g_game.fuel, FUEL_FULL - 72 - 63 * 112);
    int f1 = g_game.fuel;
    /* release for 1 s: burns slower (4.5 %/s = 0.072 % per frame), car coasts on */
    for (int i = 0; i < 63; i++) frame_ms(16, 0, 0, 0);
    CHECK_INT(f1 - g_game.fuel, 63 * 72);
    CHECK(game_meters(&g_game) > m1);

    /* brake back to the start wall: reversing gives no distance, the wall holds */
    for (int i = 0; i < 250; i++) frame_ms(16, 1, 60, 380);
    CHECK_INT(g_game.brake, 1);
    int m_wall = game_meters(&g_game);
    for (int i = 0; i < 150; i++) frame_ms(16, 1, 60, 380);
    CHECK_INT(game_meters(&g_game), m_wall);
    CHECK(dbl(g_game.car.x) >= 19.5);
    CHECK(dbl(g_game.car.x) <= 22.0);
    CHECK(dbl(g_game.car.vx) <= 0.5);
    CHECK_INT(g_game.state, G_PLAY);
    frame_ms(16, 0, 0, 0);
}

static void test_items(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    idle(320);                                     /* let the start sound finish */

    /* coin: collected once, bit set, coin sound */
    int cc = first_cell_of_type(ITEM_COIN, 5, 20);
    CHECK(cc >= 0);
    drive_onto_item(cc);
    int coins0 = g_game.coins;
    idle(16);
    CHECK_INT(g_game.coins, coins0 + 1);
    CHECK_INT(taken_bit(cc), 1);
    CHECK_STR(g_last_wav, DATA_DIR "/coin.wav");
    idle(64);
    CHECK_INT(g_game.coins, coins0 + 1);           /* not again */

    /* fuel can: +30 %, popup, sound (coin sound is over by now) */
    idle(200);
    int fc = FUEL_CELL;
    car_reset(&g_game.car, FX(fc * 32), terrain_item_y(fc) + FX(2));
    g_game.last_x = g_game.car.x;
    g_game.fuel = 50000;
    idle(16);
    CHECK(g_game.fuel > 50000 + FUEL_CAN - 120 && g_game.fuel <= 50000 + FUEL_CAN);
    CHECK_STR(g_game.popup, "FUEL +30");
    CHECK_STR(g_last_wav, DATA_DIR "/fuel.wav");
    CHECK_INT(taken_bit(fc), 1);

    /* the top of the tank is capped */
    idle(220);
    int fc2 = fc + FUEL_EVERY;
    car_reset(&g_game.car, FX(fc2 * 32), terrain_item_y(fc2) + FX(2));
    g_game.last_x = g_game.car.x;
    g_game.fuel = FUEL_FULL - 1000;
    idle(16);
    CHECK(g_game.fuel <= FUEL_FULL && g_game.fuel > FUEL_FULL - 150);

    /* a coin 22 px to the side is out of reach (pickup radius 17) */
    int cc2 = first_cell_of_type(ITEM_COIN, 40, 80);
    CHECK(cc2 >= 0);
    car_reset(&g_game.car, FX(cc2 * 32) + FX(22), terrain_item_y(cc2) + FX(15));
    g_game.last_x = g_game.car.x;
    int c_before = g_game.coins;
    idle(16);
    CHECK_INT(g_game.coins, c_before);
    CHECK_INT(taken_bit(cc2), 0);
    CHECK_INT(g_game.state, G_PLAY);
}

static void test_flips(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    idle(320);

    /* backflip: jump high, hold GAS until the flip registers */
    car_reset(&g_game.car, FX(90), -FX(900));
    g_game.car.touch = 0;
    g_game.airborne = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    int coins0 = g_game.coins;
    int flips_seen = 0;
    for (int i = 0; i < 70 && !flips_seen; i++) {
        frame_ms(16, 1, 180, 380);
        flips_seen = g_game.air_flips;
    }
    CHECK(flips_seen >= 1);
    CHECK_INT(g_game.coins, coins0 + FLIP_WORTH * flips_seen);
    CHECK_STR(g_game.popup, "BACKFLIP! +10");
    CHECK_STR(g_last_wav, DATA_DIR "/flip.wav");
    int coins1 = g_game.coins;

    /* come down level from a short drop: a flip was done, so no air bonus */
    g_game.car.x = FX(68);
    g_game.car.y = -FX(60);
    g_game.car.vx = 0;
    g_game.car.vy = 0;
    g_game.car.ux = FX_ONE;
    g_game.car.uy = 0;
    g_game.car.w = 0;
    g_game.car.touch = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.spin = 0;
    g_game.last_x = g_game.car.x;
    idle(600);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.airborne, 0);
    CHECK_INT(g_game.coins, coins1);

    /* frontflip with BRAKE */
    car_reset(&g_game.car, FX(90), -FX(900));
    g_game.car.touch = 0;
    g_game.airborne = 0;
    g_game.air_flips = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    coins0 = g_game.coins;
    flips_seen = 0;
    for (int i = 0; i < 70 && !flips_seen; i++) {
        frame_ms(16, 1, 60, 380);
        flips_seen = g_game.air_flips;
    }
    CHECK(flips_seen >= 1);
    CHECK_INT(g_game.coins, coins0 + FLIP_WORTH * flips_seen);
    CHECK_STR(g_game.popup, "FRONTFLIP! +10");
    CHECK_STR(g_last_wav, DATA_DIR "/flip.wav");

    /* long air without a flip earns the air bonus: drop 430 px on no input */
    car_reset(&g_game.car, FX(68), -FX(430));
    g_game.car.touch = 0;
    g_game.airborne = 0;
    g_game.air_flips = 0;
    g_game.spin = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    coins0 = g_game.coins;
    int bonus = 0, frames = 0;
    while (bonus == 0 && frames++ < 110) {
        frame_ms(16, 0, 0, 0);
        if (g_game.coins > coins0) bonus = g_game.coins - coins0;
    }
    CHECK_INT(bonus, AIR_WORTH);
    CHECK_STR(g_game.popup, "AIR +5");
    CHECK_STR(g_last_wav, DATA_DIR "/flip.wav");
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.airborne, 0);
    CHECK(frames > 60 && frames < 75);             /* ~1.08 s of air for 421 px */
}

static void test_crash_and_save(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    idle(300);
    /* drive 2 s, collect what comes */
    for (int i = 0; i < 125; i++) frame_ms(16, 1, 180, 380);
    int m = game_meters(&g_game);
    int coins = g_game.coins;
    CHECK(m > 30);
    CHECK(coins > 5);

    /* upside down just above the flat start: the head goes below ground */
    car_reset(&g_game.car, FX(80), -FX(20));
    g_game.car.ux = -FX_ONE;
    g_game.car.uy = 0;
    g_game.car.touch = 0;
    g_game.airborne = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    int coins_before = g_game.coins;
    int writes = g_save_writes;
    for (int i = 0; i < 30 && g_game.state == G_PLAY; i++) frame_ms(16, 0, 0, 0);
    CHECK_INT(g_game.state, G_OVER);
    CHECK_INT(g_game.over_reason, OVER_CRASH);
    CHECK_INT(g_save_writes, writes + 1);
    CHECK_INT(g_game.new_best, 1);
    CHECK_INT(g_game.best_m, game_meters(&g_game));
    CHECK(g_game.best_m >= m);
    CHECK_INT(g_game.best_coins, g_game.coins);
    CHECK(g_game.coins >= coins_before);
    CHECK_INT(g_game.gas, 0);
    CHECK_INT(g_save[0], 'H');
    CHECK_INT(g_save[1], 'C');
    CHECK_INT(g_save[2], 1);
    idle(500);                                     /* queued crash sound gets its turn */
    CHECK_STR(g_last_wav, DATA_DIR "/crash.wav");

    /* the save loads on the next launch */
    int bm = g_game.best_m, bc = g_game.best_coins;
    boot();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.best_m, bm);
    CHECK_INT(g_game.best_coins, bc);

    /* corrupt saves are rejected, defaults kept */
    g_save[7] ^= 0x55;                             /* checksum */
    boot();
    CHECK_INT(g_game.best_m, 0);
    CHECK_INT(g_game.best_coins, 0);
    g_save[7] ^= 0x55;
    g_save[0] = 'X';                               /* magic */
    boot();
    CHECK_INT(g_game.best_m, 0);
    g_save[0] = 'H';
    g_save[2] = 2;                                 /* version */
    boot();
    CHECK_INT(g_game.best_m, 0);
    g_save[2] = 1;
    g_save_size = 7;                               /* short file */
    boot();
    CHECK_INT(g_game.best_m, 0);
    g_save_size = SAVE_BYTES;
    g_save_ok = 0;                                 /* no file at all */
    boot();
    CHECK_INT(g_game.best_m, 0);
    CHECK_INT(g_game.best_coins, 0);

    /* a failed write keeps the old save and does not crash */
    reset_sdk();
    boot();
    idle(16);
    tap(120, 100);
    idle(300);
    for (int i = 0; i < 40; i++) frame_ms(16, 1, 180, 380);
    CHECK(g_game.new_best >= 1);
    g_save_fail = 1;
    car_reset(&g_game.car, FX(80), -FX(20));
    g_game.car.ux = -FX_ONE;
    g_game.car.uy = 0;
    g_game.car.touch = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    for (int i = 0; i < 30 && g_game.state == G_PLAY; i++) frame_ms(16, 0, 0, 0);
    CHECK_INT(g_game.state, G_OVER);
    CHECK_INT(g_game.new_best, 1);                 /* in memory even if the disk write fails */
    CHECK_INT(g_save_writes, 0);
    CHECK_INT(g_save_ok, 0);
    g_save_fail = 0;
    boot();
    CHECK_INT(g_game.best_m, 0);                   /* nothing was stored */
}

static void test_fuel_and_retry(void)
{
    reset_sdk();
    boot();
    idle(16);
    tap(120, 100);
    g_game.fuel = 800;                             /* 0.8 %: lasts ~0.19 s coasting */
    uint32_t t0 = g_game.now_ms;
    idle(300);
    CHECK_INT(g_game.state, G_OVER);
    CHECK_INT(g_game.over_reason, OVER_FUEL);
    CHECK_INT(g_game.fuel, 0);
    CHECK(g_game.over_ms >= t0 && g_game.over_ms < t0 + 300u);
    CHECK_STR(g_last_wav, DATA_DIR "/empty.wav");
    CHECK_INT(g_game.gas, 0);

    /* retry is locked for RETRY_WAIT_MS after the run ends */
    uint32_t dt_over = g_game.now_ms - g_game.over_ms;
    CHECK(dt_over < RETRY_WAIT_MS);
    tap(180, 380);                                 /* too early */
    CHECK_INT(g_game.state, G_OVER);
    idle(700);
    tap(180, 380);                                 /* now it restarts */
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.coins, 0);
    CHECK(g_game.fuel >= FUEL_FULL - 100 && g_game.fuel <= FUEL_FULL);
    CHECK_INT(game_meters(&g_game), 0);
    CHECK_INT(g_game.car.x / 65536, 48);
    CHECK(dbl(g_game.car.y) > -9.6 && dbl(g_game.car.y) < -8.6);
    CHECK_INT(g_game.airborne, 0);
    CHECK_INT(g_game.new_best, 0);
    CHECK_STR(g_game.toast, "");
    CHECK_STR(g_game.popup, "");
    idle(750);                                     /* parked at the start: no pickups */
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.state, G_PLAY);

    /* items are back after the restart: the coin can be collected again */
    int cc = first_cell_of_type(ITEM_COIN, 5, 20);
    drive_onto_item(cc);
    idle(16);
    CHECK_INT(g_game.coins, 1);
}

static void test_new_best_live(void)
{
    reset_sdk();
    /* seed a valid save: best 5 m, best coins 2 */
    g_save[0] = 'H'; g_save[1] = 'C'; g_save[2] = 1;
    g_save[3] = 5; g_save[4] = 0;
    g_save[5] = 2; g_save[6] = 0;
    {
        uint8_t cs = 0x5au;
        for (int i = 0; i < 7; i++) cs = (uint8_t)(((cs + (uint8_t)(g_save[i] ^ (uint8_t)(i * 29))) * 5u) + 11u);
        g_save[7] = cs;
    }
    g_save_ok = 1;
    boot();
    CHECK_INT(g_game.best_m, 5);
    CHECK_INT(g_game.best_coins, 2);
    tap(120, 100);
    CHECK_INT(g_game.new_best, 0);
    CHECK_STR(g_game.toast, "");
    int frames = 0;
    while (g_game.new_best == 0 && frames++ < 300) frame_ms(16, 1, 180, 380);
    CHECK(frames < 300);
    CHECK_STR(g_game.toast, "NEW BEST!");
    CHECK(g_game.toast_until > g_game.now_ms);
    CHECK(g_game.best_m > 5);
    /* the toast is raised only once */
    uint32_t to = g_game.toast_until;
    for (int i = 0; i < 10; i++) frame_ms(16, 1, 180, 380);
    CHECK_INT((int)g_game.toast_until, (int)to);
    /* end the run with the tank dry: the new best is written */
    int writes = g_save_writes;
    g_game.fuel = 100;
    idle(64);
    CHECK_INT(g_game.state, G_OVER);
    CHECK_INT(g_game.over_reason, OVER_FUEL);
    CHECK_INT(g_save_writes, writes + 1);
    CHECK_INT(g_save[3] | (g_save[4] << 8), g_game.best_m);
    CHECK_INT(g_save[5] | (g_save[6] << 8), g_game.best_coins);
    CHECK(g_game.best_m >= 6);
    int bm = g_game.best_m;
    boot();
    CHECK_INT(g_game.best_m, bm);
    CHECK(g_game.best_m >= 6);
}

static void test_wrap(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    /* place the car just before the loop point, odometer at 3276 m */
    fx x0 = FX(-130);                              /* 32638 px: flat end zone */
    car_reset(&g_game.car, x0, -FX(9));
    g_game.car.vx = FX(250);
    g_game.last_x = x0;
    g_game.odo = 3276u * 2560u;
    g_game.last_cell = terrain_cell(x0);
    set_taken_bit(5);
    set_taken_bit(6);
    set_taken_bit(FUEL_CELL);
    for (int i = 0; i < 40; i++) frame_ms(16, 1, 180, 380);
    /* x wrapped to the start of the course; distance kept counting forwards */
    CHECK_INT(g_game.state, G_PLAY);
    CHECK(dbl(g_game.car.x) > -130.0);
    CHECK(dbl(g_game.car.x) < 200.0);
    CHECK(game_meters(&g_game) > 3276);
    CHECK(game_meters(&g_game) < 3300);
    /* the lap reset cleared the taken flags so the items come back */
    CHECK_INT(taken_bit(5), 0);
    CHECK_INT(taken_bit(6), 0);
    CHECK(g_game.last_cell < 100);
    /* the seam is perfectly flat: the car does not crash crossing it */
    CHECK_INT(terrain_height(FX(-1)), terrain_height(0));
    CHECK_INT(terrain_height(FX(-1)), 0);
}

/* ============================ drawing ============================ */
static void test_drawing(void)
{
    reset_sdk();
    boot();
    idle(16);
    /* title pixels: red jeep and white logo text are on screen */
    int red = 0, white = 0;
    for (int i = 0; i < 240 * 432; i++) {
        uint32_t c = g_fb[i] & 0xffffff;
        int r = (int)((c >> 16) & 255), g = (int)((c >> 8) & 255), b = (int)(c & 255);
        if (r > 190 && g < 110 && b < 95) red++;
        if (c == 0xffffff) white++;
    }
    CHECK(red > 150);
    CHECK(white > 200);

    /* play: frames redraw, the pressed GAS pedal turns bright green */
    tap(120, 300);
    uint32_t copy[240 * 432];
    idle(16);
    fb_copy(copy);
    frame_ms(16, 1, 180, 380);
    CHECK_INT(fb_differs_from(copy), 1);
    int green = 0;
    for (int i = 0; i < 240 * 432; i++) if ((g_fb[i] & 0xffffff) == 0x2f9a46) green++;
    CHECK(green > 500);
    frame_ms(16, 1, 60, 380);                      /* slide to BRAKE: red fill */
    int dred = 0;
    for (int i = 0; i < 240 * 432; i++) if ((g_fb[i] & 0xffffff) == 0xc23c2a) dred++;
    CHECK(dred > 500);
    frame_ms(16, 0, 0, 0);

    /* over screen: static once the toast is gone (frame skip works there too) */
    g_game.fuel = 50;
    idle(150);
    CHECK_INT(g_game.state, G_OVER);
    idle(2600);                                    /* let any toast expire */
    fb_copy(copy);
    idle(64);
    CHECK_INT(fb_differs_from(copy), 0);
    /* tap after the wait restarts the run */
    tap(120, 150);
    CHECK_INT(g_game.state, G_PLAY);
}

/* ============================ music ============================ */
static void test_music(void)
{
    reset_sdk();
    boot();
    idle(16);
    /* the tune is built at launch but silent on the title screen */
    CHECK_INT(hc_test_music_state(), HC_MUSIC_OFF);
    CHECK(g_shared.prepare_unload != NULL);
    CHECK_INT(g_sim.playing, 0);
    int n = hc_test_music_frames();
    CHECK_INT(n, 84672);
    CHECK_INT(hc_test_music_loop_ms(), 3840);
    CHECK_INT(hc_test_music_rebuilds(), 1);

    /* start a run: the loop plays on its own voice */
    tap(120, 100);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_RUNNING);
    const uint8_t *d = hc_test_music_desc();
    uint32_t buf = (uint32_t)(uintptr_t)d;
    CHECK((buf & 3u) == 0);
    CHECK(get_le(d + 0x04) == get_le(d + 0x08));
    CHECK(get_le(d + 0x04) == (uint32_t)(uintptr_t)hc_test_music_pcm());
    CHECK(get_le(d + 0x04) % 4 == 0);
    CHECK(get_le(d + 0x0c) == (uint32_t)n * 4u);
    CHECK_INT(d[0x10], 0);                        /* linear PCM */
    CHECK(get_le(d + 0x14) == 22050u);
    CHECK(get_le(d + 0x18) == 2u && get_le(d + 0x1c) == 16u);
    CHECK(get_le(d + 0x24) == 0x2200u);
    CHECK(get_le(d + 0x34) == 1920u);             /* exact at a 44.1 kHz mixer */
    CHECK(d[0x51] == 1 && d[0x52] == 0);
    CHECK(get_le(d + 0x54) == buf);               /* loops on itself */
    CHECK(d[0x64] == 1);
    CHECK(g_sim.playing == 1 && g_sim.frames == (uint32_t)n);
    CHECK(g_sim.first_count == (uint32_t)n);
    CHECK_INT(hc_test_music_clipped(), 0);

    /* buffer: loud enough, no hard clipping, silent ends, little DC offset */
    const int16_t *pcm = hc_test_music_pcm();
    int peak = 0;
    int64_t sum = 0, sq = 0;
    for (int i = 0; i < n * 2; i++) {
        int v = pcm[i];
        if (v < 0) v = -v;
        if (v > peak) peak = v;
        sum += pcm[i];
        sq += (int64_t)pcm[i] * pcm[i];
    }
    CHECK(peak >= 8000 && peak <= 28000);
    int64_t mean = sum / (n * 2);
    CHECK(mean > -600 && mean < 600);
    int64_t rms2 = sq / (n * 2);
    CHECK(rms2 > (int64_t)2500 * 2500 && rms2 < (int64_t)12000 * 12000);
    CHECK(pcm[0] == 0 && pcm[1] == 0);
    CHECK(pcm[(n - 1) * 2] == 0 && pcm[(n - 1) * 2 + 1] == 0);
    CHECK(pcm[(n / 2) * 2] != 0 || pcm[(n / 2) * 2 + 2] != 0);

    /* the voice re-arms itself from the descriptor: the loop join is exact */
    sim_advance(1920);
    CHECK(g_sim.playing == 1 && g_sim.loops == 1);
    CHECK(g_sim.last_rearm == (uint32_t)n);
    sim_advance(1920);
    CHECK(g_sim.playing == 1 && g_sim.loops == 2);

    /* driving: the tune loops on, and the one-shot effects still play */
    int plays0 = g_sfx_plays;
    for (int i = 0; i < 64; i++) {
        g_now += 16;
        sim_advance(16);
        hb_spoint_t t = { 180, 380, 1 };
        hb_raw_frame(&t);
    }
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_RUNNING);
    CHECK(g_sim.playing == 1);
    CHECK(g_sfx_plays > plays0);
    CHECK(g_sim.playing == 1 && g_sim.pos > 0);
    int rebuilds = hc_test_music_rebuilds();

    /* end the run with an empty tank: the loop stops after a short fade */
    g_game.fuel = 100;
    idle(80);
    CHECK_INT(g_game.state, G_OVER);
    CHECK_INT(g_game.over_reason, OVER_FUEL);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_STOPPING);
    CHECK(get_le(d + 0x54) == 0);                 /* loop link cut */
    CHECK(g_sim.cut > 0 && g_sim.cut <= 9922);    /* 225 ms at 44.1 kHz */
    CHECK(pcm[(n - 200) * 2] == 0);               /* unread tail silenced */
    CHECK(pcm[0] != 0 || pcm[2] != 0);            /* head already played stays */
    sim_advance(500);
    CHECK(g_sim.playing == 0 && d[0x64] == 0);
    idle(16);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_DONE);
    CHECK_INT(hc_test_music_rebuilds(), rebuilds + 1);   /* tune rebuilt for the next run */
    CHECK(pcm[(n - 200) * 2] != 0 || pcm[(n - 200) * 2 + 2] != 0 || pcm[(n - 400) * 2] != 0);

    /* retry after the cooldown: the loop starts again from the top */
    idle(700);
    tap(180, 380);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_RUNNING);
    CHECK(g_sim.playing == 1 && g_sim.loops == 0 && g_sim.first_count == (uint32_t)n);
    CHECK_INT(hc_test_music_rebuilds(), rebuilds + 1);

    /* Home press during a run: loop link cut, voice cut short, tune restored */
    g_home_down = 1;
    idle(20);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_STOPPING);
    CHECK(get_le(d + 0x54) == 0);
    CHECK(g_sim.cut > 0 && g_sim.cut <= 9922);
    g_home_down = 0;
    sim_advance(500);
    idle(16);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_DONE);
    CHECK(g_shared.prepare_unload() == 1);

    /* a launch while the loop still runs stops it first and waits for it */
    reset_sdk();
    boot();
    idle(16);
    tap(120, 100);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_RUNNING);
    CHECK(g_shared.prepare_unload() == 0);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_STOPPING);
    d = hc_test_music_desc();
    CHECK(get_le(d + 0x54) == 0);
    CHECK(g_shared.prepare_unload() == 0);        /* still sounding */
    sim_advance(500);
    CHECK(g_shared.prepare_unload() == 1);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_DONE);

    /* retry while the old voice is still letting go: the tune waits, then joins */
    reset_sdk();
    boot();
    idle(16);
    tap(120, 100);
    g_game.fuel = 100;
    idle(80);
    CHECK_INT(g_game.state, G_OVER);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_STOPPING);
    idle(640);                                    /* retry cooldown is over */
    tap(180, 380);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_STOPPING);
    sim_advance(500);                             /* the old pass runs out */
    idle(16);
    CHECK_INT(hc_test_music_state(), HC_MUSIC_RUNNING);
    CHECK(g_sim.playing == 1 && g_sim.loops == 0);
}

/* ============================ screenshots ============================ */
static void shot(const char *name)
{
    char path[200];
    snprintf(path, sizeof path, "extra_apps/hillclimb/build/shots/%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n240 432\n255\n");
    for (int i = 0; i < 240 * 432; i++) {
        uint32_t c = g_fb[i];
        uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void shots(void)
{
    reset_sdk();
    boot();
    idle(16);
    shot("01_title");

    tap(120, 100);
    for (int i = 0; i < 180; i++) frame_ms(16, 1, 180, 380);
    shot("02_drive");

    for (int i = 0; i < 520; i++) frame_ms(16, 1, 180, 380);
    shot("03_hills");

    /* fuel pickup popup: teleport onto a can that is still there (cell 104) */
    int fc = FUEL_CELL + 3 * FUEL_EVERY;
    g_game.fuel = 40000;
    car_reset(&g_game.car, FX(fc * 32), terrain_item_y(fc) + FX(2));
    g_game.last_x = g_game.car.x;
    g_game.cam_x = g_game.car.x - FX(CAM_X_PX);
    g_game.cam_y = g_game.car.y - FX(CAM_Y_PX);
    frame_ms(16, 1, 180, 380);
    frame_ms(16, 1, 180, 380);
    shot("04_fuel");

    /* mid-air backflip: high jump, hold gas; catch it just after the flip */
    car_reset(&g_game.car, FX(900), -FX(1000));
    g_game.car.touch = 0;
    g_game.airborne = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    g_game.cam_x = g_game.car.x - FX(CAM_X_PX);
    g_game.cam_y = g_game.car.y - FX(CAM_Y_PX);
    for (int i = 0; i < 80; i++) {
        frame_ms(16, 1, 180, 380);
        if (g_game.air_flips > 0) { frame_ms(16, 1, 180, 380); frame_ms(16, 1, 180, 380); break; }
    }
    shot("05_flip");

    /* crash on the roof */
    car_reset(&g_game.car, FX(120), -FX(20));
    g_game.car.ux = -FX_ONE;
    g_game.car.uy = 0;
    g_game.car.touch = 0;
    g_game.airborne = 0;
    g_game.last_ux = FX_ONE;
    g_game.last_uy = 0;
    g_game.last_x = g_game.car.x;
    for (int i = 0; i < 30 && g_game.state == G_PLAY; i++) frame_ms(16, 0, 0, 0);
    idle(200);
    shot("06_over");
}

int main(void)
{
    test_terrain();
    test_physics();
    test_title_and_start();
    test_touch_pedals();
    test_driving();
    test_items();
    test_flips();
    test_crash_and_save();
    test_fuel_and_retry();
    test_new_best_live();
    test_wrap();
    test_drawing();
    test_music();
    mkdir("extra_apps/hillclimb/build", 0777);
    mkdir("extra_apps/hillclimb/build/shots", 0777);
    shots();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
