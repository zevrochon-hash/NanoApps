/* Host test harness for iTunes EQ (fan clone). Builds the app for the desktop
 * with stubbed SDK calls, checks the presets, touch controls, eq.txt import,
 * save file, filter coefficients and render, demo tracks, the looped voice
 * music module, draws PPM screenshots for visual review, and prints one line:
 * checks N, fails F. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <sys/stat.h>
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "eq.h"
#include "dsp.h"
#include "music.h"
#include "draw.h"
#include "hb_shared.h"
#include "eq_coeffs.h"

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
static int g_sim_stuck;     /* busy forever: exercises the stop timeout */

void eq_host_voice_ctor(void *d) { memset(d, 0, 0x80); }

int eq_host_voice_play(void *d)
{
    const uint8_t *b = (const uint8_t *)d;
    memset(&g_sim, 0, sizeof g_sim);
    g_sim.desc = b;
    g_sim.frames = get_le(b + 0x0c) / 2u;       /* mono 16-bit: bytes / 2 */
    g_sim.playing = 1;
    ((uint8_t *)d)[0x64] = 1;
    return 1;
}

uint32_t eq_host_voice_fix(void *d, uint32_t frames)
{
    (void)d;
    g_sim.first_count = frames;
    return 44100u;
}

void eq_host_voice_cut(void *d, uint32_t frames)
{
    (void)d;
    if (g_sim_stuck) return;
    if (g_sim.playing && frames) g_sim.cut = frames;
}

int eq_host_voice_busy(void *d)
{
    (void)d;
    if (g_sim_stuck) return 1;
    return g_sim.playing;
}

/* advance simulated audio time in ms; models buffer end -> next descriptor */
static void sim_advance(uint32_t ms)
{
    uint32_t n = (uint32_t)(((uint64_t)ms * 44100u) / 1000u);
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
            g_sim.last_rearm = (get_le(g_sim.desc + 0x34) * 44100u) / 1000u;
        } else {
            g_sim.playing = 0;
            ((uint8_t *)g_sim.desc)[0x64] = 0;
        }
    }
}

/* ---------- filesystem stubs ---------- */
static uint8_t g_save[SAVE_BYTES];
static int g_save_ok, g_save_writes, g_mkdir_calls, g_save_fail;
static uint32_t g_save_size = SAVE_BYTES;
static char g_imp[IMPORT_MAX];
static uint32_t g_imp_len;
static int g_imp_present;

static void clear_files(void)
{
    memset(g_save, 0, sizeof g_save);
    g_save_ok = 0;
    g_save_size = SAVE_BYTES;
    g_save_writes = 0;
    g_save_fail = 0;
    g_imp_len = 0;
    g_imp_present = 0;
    memset(g_imp, 0, sizeof g_imp);
}

static void set_import(const char *text)
{
    size_t n = strlen(text);
    if (n > sizeof g_imp) n = sizeof g_imp;
    memcpy(g_imp, text, n);
    g_imp_len = (uint32_t)n;
    g_imp_present = 1;
}

bool hb_fs_mkdir(const char *path)
{
    if (strcmp(path, DATA_DIR) == 0) g_mkdir_calls++;
    return true;
}

uint32_t hb_fs_size(const char *path)
{
    if (strcmp(path, SAVE_PATH) == 0) return g_save_ok ? g_save_size : 0u;
    if (strcmp(path, IMPORT_PATH) == 0) return g_imp_present ? g_imp_len : 0u;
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
    return false;
}

uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size)
{
    if (strcmp(path, SAVE_PATH) == 0 && g_save_ok && max_size >= SAVE_BYTES) {
        if (g_save_size != SAVE_BYTES) return 0;
        memcpy(buf, g_save, SAVE_BYTES);
        return SAVE_BYTES;
    }
    if (strcmp(path, IMPORT_PATH) == 0 && g_imp_present) {
        uint32_t n = g_imp_len < max_size ? g_imp_len : max_size;
        memcpy(buf, g_imp, n);
        return n;
    }
    return 0;
}

/* ---------- test framework ---------- */
static int g_checks, g_fails;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_INT(a, b) do { long _a = (long)(a), _b = (long)(b); g_checks++; if (_a != _b) { g_fails++; printf("FAIL %s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); g_checks++; if (strcmp(_a, _b) != 0) { g_fails++; printf("FAIL %s:%d: %s = '%s', want '%s'\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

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
    g_save_writes = 0;
    g_mkdir_calls = 0;
    memset(g_fb, 0, sizeof g_fb);
    g_shared.magic = HB_SHARED_MAGIC;
    g_shared.prepare_unload = NULL;
    g_home_down = 0;
    g_sim_stuck = 0;
    memset(&g_sim, 0, sizeof g_sim);
    g_now = 700000;
}

static void boot(void)
{
    hb_raw_init(240, 432);
    hb_raw_frame(0);                 /* NULL touch is accepted */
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

/* ============================ presets and state ============================ */
static void test_presets(void)
{
    fresh();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    CHECK_INT(g_eq.on, 1);
    CHECK_INT(g_eq.track, 0);
    CHECK_INT(g_eq.playing, 1);
    CHECK_INT(g_eq.pre, 0);
    CHECK_INT(g_eq.imp_ok, 0);
    CHECK_INT(g_eq.drag_col, -1);
    for (int i = 0; i < EQ_BANDS; i++) CHECK_INT(g_eq.band[i], 0);
    CHECK(g_mkdir_calls >= 1);
    CHECK_INT(preset_count(), 15);
    CHECK_STR(preset_name(PRESET_FLAT), "FLAT");
    CHECK_STR(preset_name(PRESET_ROCK), "ROCK");
    CHECK_STR(preset_name(PRESET_MY), "MY EQ");
    CHECK_STR(preset_name(PRESET_IMPORT), "IMPORTED");
    CHECK_STR(track_name(0), "GROOVE");
    CHECK_STR(track_name(1), "CHILL");
    CHECK_STR(track_name(9), "GROOVE");

    /* walk the whole preset ring forward and back */
    int seen[16];
    memset(seen, 0, sizeof seen);
    for (int k = 0; k < 14; k++) {
        CHECK(g_eq.preset == k);
        CHECK_STR(preset_name(g_eq.preset), preset_get(k)->name);
        CHECK_INT(g_eq.pre, preset_get(k)->pre);
        for (int b = 0; b < EQ_BANDS; b++) CHECK_INT(g_eq.band[b], preset_get(k)->band[b]);
        /* every built-in curve stays in range and is not all zero except FLAT */
        int nz = (g_eq.pre != 0);
        for (int b = 0; b < EQ_BANDS; b++) {
            CHECK(g_eq.band[b] >= -12 && g_eq.band[b] <= 12);
            if (g_eq.band[b]) nz = 1;
        }
        if (k == PRESET_FLAT) CHECK_INT(nz, 0);
        else CHECK(nz);
        CHECK(g_eq.pre >= -12 && g_eq.pre <= 12);
        /* render headroom: every built-in preset needs a preamp <= 0 */
        CHECK(g_eq.pre <= 0);
        seen[g_eq.preset]++;
        eq_cycle_preset(1);
    }
    CHECK_INT(g_eq.preset, PRESET_MY);          /* slot 14 */
    CHECK_INT(g_eq.pre, 0);
    for (int i = 0; i < EQ_BANDS; i++) CHECK_INT(g_eq.band[i], 0);
    seen[PRESET_MY]++;
    eq_cycle_preset(1);
    CHECK_INT(g_eq.preset, PRESET_FLAT);        /* wrapped */
    for (int k = 0; k < 15; k++) CHECK_INT(seen[k], 1);
    CHECK_INT(seen[PRESET_IMPORT], 0);

    /* backward step wraps to MY EQ (IMPORT is not loaded) */
    eq_cycle_preset(-1);
    CHECK_INT(g_eq.preset, PRESET_MY);
    eq_cycle_preset(1);
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    CHECK(g_save_writes >= 17);                 /* each cycle saved */
    CHECK_INT(g_save[3], PRESET_FLAT);

    /* eq_set_value: copies the preset into MY EQ, clamps, reports changes */
    eq_cycle_preset(1);                         /* ROCK: pre -2, 2K (idx 6) = 1 */
    CHECK_INT(g_eq.preset, PRESET_ROCK);
    CHECK_INT(eq_value(0), -2);
    CHECK_INT(eq_value(7), 1);
    CHECK_INT(eq_value(10), 5);                 /* 16K = +5 */
    CHECK_INT(eq_set_value(7, 9), 1);
    CHECK_INT(g_eq.preset, PRESET_MY);
    CHECK_INT(g_eq.my_pre, -2);
    CHECK_INT(g_eq.my_band[6], 9);
    CHECK_INT(g_eq.my_band[0], 5);              /* rest of ROCK copied */
    CHECK_INT(g_eq.band[6], 9);
    CHECK_INT(eq_set_value(7, 9), 0);           /* same value: no change */
    CHECK_INT(eq_set_value(0, 99), 1);
    CHECK_INT(eq_value(0), 12);
    CHECK_INT(g_eq.my_pre, 12);
    CHECK_INT(eq_set_value(1, -99), 1);
    CHECK_INT(eq_value(1), -12);
    CHECK_INT(g_eq.my_band[0], -12);
    CHECK_INT(eq_set_value(10, 4), 1);          /* col 10 = 16K */
    CHECK_INT(g_eq.my_band[9], 4);
    CHECK_INT(eq_set_value(11, 4), 0);          /* no such slider */
    CHECK_INT(eq_set_value(-1, 4), 0);
    CHECK_INT(eq_value(11), 0);
}

/* ============================ touch: sliders ============================ */
static void test_touch_sliders(void)
{
    fresh();
    /* press exactly on the preamp knob at 0 dB: value stays, preset stays FLAT */
    frame_ms(16, 1, 37, 220);
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    CHECK_INT(g_eq.drag_col, 0);
    /* drag up to y = 180 -> +4 dB: becomes MY EQ */
    frame_ms(16, 1, 37, 180);
    CHECK_INT(g_eq.preset, PRESET_MY);
    CHECK_INT(g_eq.pre, 4);
    CHECK_INT(g_eq.my_pre, 4);
    CHECK_INT(g_eq.band[0], 0);
    /* drag beyond the top: clamps at +12 */
    frame_ms(16, 1, 37, 40);
    CHECK_INT(g_eq.pre, 12);
    CHECK_INT(g_eq.drag_col, 0);
    /* down to -3 dB */
    frame_ms(16, 1, 37, 250);
    CHECK_INT(g_eq.pre, -3);
    /* release: knob let go, saved */
    int writes = g_save_writes;
    frame_ms(16, 0, 37, 250);
    CHECK_INT(g_eq.drag_col, -1);
    CHECK_INT(g_save_writes, writes + 1);
    CHECK_INT(g_save[3], PRESET_MY);
    CHECK_INT((int8_t)g_save[5], -3);

    /* a plain tap on the 16K track jumps the knob: y = 250 -> -3 dB */
    tap(227, 250);
    CHECK_INT(g_eq.band[9], -3);
    CHECK_INT(g_eq.my_band[9], -3);
    CHECK_INT(g_eq.drag_col, -1);
    /* 64 Hz column (cx 75) at y = 160 -> +6 dB */
    tap(75, 160);
    CHECK_INT(g_eq.band[1], 6);
    /* 250 Hz column (cx 113) at y = 100 -> +12; at y = 340 -> -12 */
    tap(113, 100);
    CHECK_INT(g_eq.band[3], 12);
    tap(113, 340);
    CHECK_INT(g_eq.band[3], -12);
    /* rounding boundaries: y = 214 -> +1, y = 220 -> 0, y = 226 -> -1 */
    tap(132, 214);
    CHECK_INT(g_eq.band[4], 1);
    tap(132, 220);
    CHECK_INT(g_eq.band[4], 0);
    tap(132, 226);
    CHECK_INT(g_eq.band[4], -1);
    tap(132, 220);
    CHECK_INT(g_eq.band[4], 0);
    /* y = 95 (above +12 knob center) clamps to +12 */
    tap(151, 95);
    CHECK_INT(g_eq.band[5], 12);
    /* pressing between labels or on the bottom strip is not a slider */
    int saved[10];
    for (int i = 0; i < 10; i++) saved[i] = g_eq.band[i];
    frame_ms(16, 1, 120, 88);                   /* zone: tap, not slider */
    frame_ms(16, 0, 120, 88);
    for (int i = 0; i < 10; i++) CHECK_INT(g_eq.band[i], saved[i]);
    /* drag starting on a slider keeps editing even when the finger leaves the zone */
    frame_ms(16, 1, 189, 220);                  /* 4K at 0 dB */
    CHECK_INT(g_eq.drag_col, 8);
    frame_ms(16, 1, 30, 390);                   /* far away, y = 390 -> -12 */
    CHECK_INT(g_eq.band[7], -12);
    frame_ms(16, 0, 30, 390);
    CHECK_INT(g_eq.drag_col, -1);
}

/* ============================ touch: buttons ============================ */
static void test_touch_buttons(void)
{
    fresh();
    /* ON box toggles and saves */
    tap(30, 40);
    CHECK_INT(g_eq.on, 0);
    CHECK_INT(g_save[4] & 1, 0);
    tap(14, 34);                                /* hit the box itself */
    CHECK_INT(g_eq.on, 1);
    CHECK_INT(g_save[4] & 1, 1);

    /* preset arrows */
    tap(220, 40);                               /* next: FLAT -> ROCK */
    CHECK_INT(g_eq.preset, PRESET_ROCK);
    tap(70, 40);                                /* prev: ROCK -> FLAT */
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    tap(70, 40);                                /* prev from FLAT wraps to MY EQ */
    CHECK_INT(g_eq.preset, PRESET_MY);
    tap(145, 40);                               /* tap on the name: next */
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    tap(145, 40);
    CHECK_INT(g_eq.preset, PRESET_ROCK);

    /* track box and play button */
    tap(60, 382);
    CHECK_INT(g_eq.track, 1);
    CHECK_INT((g_save[4] >> 1) & 1, 1);
    tap(60, 382);
    CHECK_INT(g_eq.track, 0);
    tap(190, 382);
    CHECK_INT(g_eq.playing, 0);
    tap(190, 382);
    CHECK_INT(g_eq.playing, 1);

    /* a press that slides away cancels the tap (box not toggled) */
    frame_ms(16, 1, 30, 40);
    CHECK_INT(g_eq.on, 1);
    frame_ms(16, 1, 60, 90);                    /* 30 px away: canceled */
    frame_ms(16, 0, 60, 90);
    CHECK_INT(g_eq.on, 1);
    CHECK_INT(g_eq.drag_col, -1);
    /* small wobble inside the box still counts as a tap */
    frame_ms(16, 1, 30, 40);
    frame_ms(16, 1, 34, 43);
    frame_ms(16, 0, 34, 43);
    CHECK_INT(g_eq.on, 0);
    /* taps in empty areas do nothing */
    tap(120, 365);
    tap(60, 20);
    tap(120, 60);
    CHECK_INT(g_eq.preset, PRESET_ROCK);
    CHECK_INT(g_eq.track, 0);
    CHECK_INT(g_eq.playing, 1);
    CHECK_INT(g_eq.on, 0);
}

/* ============================ eq.txt import ============================ */
static void test_import_parse(void)
{
    int8_t pre = 99, band[10];
    const char *akg = "-4 -6 -1 -7 -2 1 -1 7 1 -3 -1\n";
    CHECK_INT(eq_test_parse_import(akg, (int)strlen(akg), &pre, band), 1);
    CHECK_INT(pre, -4);
    static const int8_t want[10] = { -6, -1, -7, -2, 1, -1, 7, 1, -3, -1 };
    for (int i = 0; i < 10; i++) CHECK_INT(band[i], want[i]);

    const char *messy = "  +3 0\t0\r\n0 0 0 0 0 0 0 0   ";
    CHECK_INT(eq_test_parse_import(messy, (int)strlen(messy), &pre, band), 1);
    CHECK_INT(pre, 3);
    for (int i = 0; i < 10; i++) CHECK_INT(band[i], 0);

    const char *edges = "12 -12 12 -12 12 -12 12 -12 12 -12 12";
    CHECK_INT(eq_test_parse_import(edges, (int)strlen(edges), &pre, band), 1);
    CHECK_INT(pre, 12);
    CHECK_INT(band[0], -12);
    CHECK_INT(band[9], 12);

    const char *bad[] = {
        "",
        "   \n",
        "0 0 0 0 0 0 0 0 0 0",                   /* only 10 numbers */
        "0 0 0 0 0 0 0 0 0 0 0 0",               /* 12 numbers */
        "0 0 0 0 0 0 0 0 0 0 13",                /* out of range */
        "0 0 0 0 0 0 0 0 0 0 -13",
        "-13 0 0 0 0 0 0 0 0 0 0",
        "0 0 0 0 0 0 0 0 0 0 0 x",               /* trailing junk */
        "0 0 0 0 0 0 0 0 0 0 0 0x",
        "1.5 0 0 0 0 0 0 0 0 0 0",               /* decimal point */
        "0 0 0 0 0 0 0 0 0 0 0,",                /* comma */
        "0 0 0 0 0 0 0 0 0 0 +",                 /* sign with no digits */
        "0 0 0 0 0 0 0 0 0 0 --1",
        "999 0 0 0 0 0 0 0 0 0 0",
    };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        int ok = eq_test_parse_import(bad[i], (int)strlen(bad[i]), &pre, band);
        if (ok) printf("bad case %u accepted: '%s'\n", i, bad[i]);
        CHECK_INT(ok, 0);
    }
    CHECK_INT(eq_test_parse_import(NULL, 5, &pre, band), 0);
    CHECK_INT(eq_test_parse_import(akg, 0, &pre, band), 0);
    /* length-limited parse: stops cleanly at the end of the buffer */
    CHECK_INT(eq_test_parse_import(" -4", 3, &pre, band), 0);
}

static void test_import_file(void)
{
    /* valid eq.txt: becomes the IMPORTED preset after MY EQ */
    clear_files();
    set_import("-4 -6 -1 -7 -2 1 -1 7 1 -3 -1\n");
    reset_sdk();
    boot();
    CHECK_INT(g_eq.imp_ok, 1);
    CHECK_INT(preset_count(), 16);
    CHECK_INT(preset_id_at(15), PRESET_IMPORT);
    CHECK_INT(preset_id_at(14), PRESET_MY);
    CHECK_INT(preset_id_at(99), PRESET_IMPORT);
    CHECK_INT(preset_id_at(-3), 0);
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    CHECK_INT(g_eq.pre, 0);
    eq_cycle_preset(-1);                         /* FLAT <- wraps to IMPORTED */
    CHECK_INT(g_eq.preset, PRESET_IMPORT);
    CHECK_STR(preset_name(g_eq.preset), "IMPORTED");
    CHECK_INT(g_eq.pre, -4);
    static const int8_t want[10] = { -6, -1, -7, -2, 1, -1, 7, 1, -3, -1 };
    for (int i = 0; i < 10; i++) CHECK_INT(g_eq.band[i], want[i]);
    eq_cycle_preset(-1);                         /* IMPORTED <- MY EQ */
    CHECK_INT(g_eq.preset, PRESET_MY);
    eq_cycle_preset(1);                          /* MY EQ -> IMPORTED */
    CHECK_INT(g_eq.preset, PRESET_IMPORT);
    eq_cycle_preset(1);                          /* IMPORTED -> wraps to FLAT */
    CHECK_INT(g_eq.preset, PRESET_FLAT);

    /* ring has 16 distinct presets */
    int seen[16];
    memset(seen, 0, sizeof seen);
    for (int k = 0; k < 16; k++) {
        seen[g_eq.preset]++;
        eq_cycle_preset(1);
    }
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    for (int k = 0; k < 16; k++) CHECK_INT(seen[k], 1);

    /* dragging while IMPORTED is selected copies it into MY EQ */
    eq_cycle_preset(-1);
    CHECK_INT(g_eq.preset, PRESET_IMPORT);
    CHECK_INT(eq_set_value(0, -4), 0);           /* same preamp: no change */
    CHECK_INT(g_eq.preset, PRESET_IMPORT);
    CHECK_INT(eq_set_value(7, 9), 1);            /* 2K: 7 -> 9 */
    CHECK_INT(g_eq.preset, PRESET_MY);
    CHECK_INT(g_eq.my_pre, -4);
    CHECK_INT(g_eq.my_band[0], -6);
    CHECK_INT(g_eq.my_band[6], 9);
    CHECK_INT(g_eq.my_band[9], -1);

    /* save referencing IMPORTED reloads with the same file... */
    eq_cycle_preset(-1);
    eq_cycle_preset(-1);                         /* MY -> IMPORTED? slot 15-? */
    /* from MY (14): -1 -> 13 SPOKEN, +1 -> 14 MY ... go forward to IMPORTED */
    while (g_eq.preset != PRESET_IMPORT) eq_cycle_preset(1);
    eq_save();
    CHECK_INT(g_save[3], PRESET_IMPORT);
    reset_sdk();
    boot();
    CHECK_INT(g_eq.preset, PRESET_IMPORT);
    CHECK_INT(g_eq.pre, -4);
    CHECK_INT(g_eq.band[6], 7);
    /* ...and falls back to MY EQ when eq.txt is gone */
    g_imp_present = 0;
    reset_sdk();
    boot();
    CHECK_INT(g_eq.imp_ok, 0);
    CHECK_INT(preset_count(), 15);
    CHECK_INT(g_eq.preset, PRESET_MY);
    CHECK_INT(g_eq.my_pre, -4);
    CHECK_INT(g_eq.my_band[6], 9);

    /* invalid eq.txt is ignored */
    clear_files();
    set_import("this is not an eq file\n");
    reset_sdk();
    boot();
    CHECK_INT(g_eq.imp_ok, 0);
    CHECK_INT(preset_count(), 15);
    /* empty file, oversized file */
    clear_files();
    g_imp_present = 1;
    g_imp_len = 0;
    reset_sdk();
    boot();
    CHECK_INT(g_eq.imp_ok, 0);
    clear_files();
    g_imp_present = 1;
    g_imp_len = IMPORT_MAX + 1;
    reset_sdk();
    boot();
    CHECK_INT(g_eq.imp_ok, 0);
    /* out-of-range numbers rejected by the file loader too */
    clear_files();
    set_import("-4 -6 -1 -7 -2 1 -1 7 1 -3 13\n");
    reset_sdk();
    boot();
    CHECK_INT(g_eq.imp_ok, 0);
}

/* ============================ save file ============================ */
static void test_save_load(void)
{
    clear_files();
    reset_sdk();
    boot();
    /* build a MY EQ curve and save */
    eq_cycle_preset(1);                          /* ROCK */
    CHECK_INT(eq_set_value(0, -5), 1);           /* preamp -5, becomes MY */
    CHECK_INT(eq_set_value(7, 9), 1);            /* 2K +9 */
    CHECK_INT(eq_set_value(10, -12), 1);         /* 16K -12 */
    g_eq.on = 0;
    g_eq.track = 1;
    eq_save();
    CHECK_INT(g_save[0], 'E');
    CHECK_INT(g_save[1], 'Q');
    CHECK_INT(g_save[2], 1);
    CHECK_INT(g_save[3], PRESET_MY);
    CHECK_INT(g_save[4], 0x02);                  /* on = 0, track = 1 */
    CHECK_INT((int8_t)g_save[5], -5);
    CHECK_INT((int8_t)g_save[6 + 6], 9);
    CHECK_INT((int8_t)g_save[6 + 9], -12);

    /* next launch restores it (and always starts playing) */
    reset_sdk();
    boot();
    CHECK_INT(g_eq.on, 0);
    CHECK_INT(g_eq.track, 1);
    CHECK_INT(g_eq.preset, PRESET_MY);
    CHECK_INT(g_eq.pre, -5);
    CHECK_INT(g_eq.band[6], 9);
    CHECK_INT(g_eq.band[9], -12);
    CHECK_INT(g_eq.band[0], 5);                  /* ROCK 32 Hz kept */
    CHECK_INT(g_eq.my_band[0], 5);
    CHECK_INT(g_eq.my_pre, -5);
    CHECK_INT(g_eq.playing, 1);
    CHECK_INT(g_eq.drag_col, -1);
    CHECK_INT(g_eq.imp_ok, 0);

    /* defaults when nothing is saved */
    clear_files();
    reset_sdk();
    boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    CHECK_INT(g_eq.on, 1);
    CHECK_INT(g_eq.track, 0);
    CHECK_INT(g_eq.pre, 0);
    for (int i = 0; i < EQ_BANDS; i++) CHECK_INT(g_eq.my_band[i], 0);

    /* corrupt saves are rejected, defaults kept */
    clear_files();
    reset_sdk();
    boot();
    eq_cycle_preset(3);                          /* JAZZ */
    eq_set_value(2, 8);                          /* becomes MY */
    eq_save();
    g_save[SAVE_BYTES - 1] ^= 0x55;              /* checksum */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    CHECK_INT(g_eq.my_band[1], 0);
    g_save[SAVE_BYTES - 1] ^= 0x55;
    g_save[0] = 'X';                             /* magic */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    g_save[0] = 'E';
    g_save[2] = 2;                               /* version */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    g_save[2] = 1;
    g_save[3] = 200;                             /* preset id */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    g_save[3] = PRESET_MY;
    g_save[6] = 99;                              /* my band out of range */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    g_save[6] = 0;
    g_save[5] = (uint8_t)(-40);                  /* preamp out of range */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    g_save[5] = 1;
    g_save_size = 7;                             /* short file */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);
    g_save_size = SAVE_BYTES;
    g_save_ok = 0;                               /* no file at all */
    reset_sdk(); boot();
    CHECK_INT(g_eq.preset, PRESET_FLAT);

    /* a failed write keeps the old save and does not crash */
    clear_files();
    reset_sdk();
    boot();
    tap(220, 40);                                /* ROCK, saved */
    CHECK_INT(g_save[3], PRESET_ROCK);
    g_save_fail = 1;
    tap(220, 40);                                /* POP: save fails */
    CHECK_INT(g_eq.preset, PRESET_POP);
    CHECK_INT(g_save[3], PRESET_ROCK);
    g_save_fail = 0;
    reset_sdk();
    boot();
    CHECK_INT(g_eq.preset, PRESET_ROCK);
}

/* ============================ filter coefficients ============================ */
#define PI_D 3.14159265358979323846
#define Q28_D 268435456.0

static double bq_resp_db(const int32_t c[5], double f)
{
    double w = 2.0 * PI_D * f / 44100.0;
    double c1r = cos(w), c1i = -sin(w);
    double c2r = cos(2.0 * w), c2i = -sin(2.0 * w);
    double nr = (double)c[0] + (double)c[1] * c1r + (double)c[2] * c2r;
    double ni = (double)c[1] * c1i + (double)c[2] * c2i;
    double dr = Q28_D + (double)c[3] * c1r + (double)c[4] * c2r;
    double di = (double)c[3] * c1i + (double)c[4] * c2i;
    double mag = sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    return 20.0 * log10(mag);
}

static double curve_gain_db(int pre, const int8_t *bands, double f)
{
    double db = 20.0 * log10((double)EQ_PRE[pre + 12] / Q28_D);
    for (int b = 0; b < EQ_BANDS; b++) {
        if (!bands[b]) continue;
        db += bq_resp_db(EQ_BQ[b][bands[b] + 12], f);
    }
    return db;
}

static const double BAND_F[EQ_BANDS] = { 32, 64, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };

static void test_dsp_coeffs(void)
{
    int checked = 0;
    for (int b = 0; b < EQ_BANDS; b++) {
        for (int g = -12; g <= 12; g++) {
            const int32_t *c = EQ_BQ[b][g + 12];
            if (g == 0) {
                CHECK_INT(c[0], 1 << 28);
                CHECK_INT(c[1], 0);
                CHECK_INT(c[2], 0);
                CHECK_INT(c[3], 0);
                CHECK_INT(c[4], 0);
                continue;
            }
            /* stable poles: inside the unit circle */
            double a1 = (double)c[3] / Q28_D, a2 = (double)c[4] / Q28_D;
            double disc = a1 * a1 - 4.0 * a2;
            double rho;
            if (disc < 0) rho = sqrt(a2);
            else {
                double r1 = fabs((-a1 + sqrt(disc)) / 2.0);
                double r2 = fabs((-a1 - sqrt(disc)) / 2.0);
                rho = r1 > r2 ? r1 : r2;
            }
            CHECK(rho < 0.9998);
            /* unity gain at DC */
            double dc = ((double)c[0] + c[1] + c[2]) / (Q28_D + c[3] + c[4]);
            CHECK(fabs(dc - 1.0) < 0.002);
            /* center frequency hits the requested gain */
            double got = bq_resp_db(c, BAND_F[b]);
            CHECK(fabs(got - (double)g) < 0.05);
            checked++;
        }
    }
    CHECK_INT(checked, 10 * 24);

    /* preamp table: exact unity at 0 dB, 10^(dB/20) elsewhere, monotonic */
    CHECK_INT(EQ_PRE[12], 1 << 28);
    for (int g = -12; g <= 12; g++) {
        double v = (double)EQ_PRE[g + 12] / Q28_D;
        double want = pow(10.0, g / 20.0);
        CHECK(fabs(v - want) < 2e-6 * want + 1e-6);
        if (g > -12) CHECK(EQ_PRE[g + 12] > EQ_PRE[g + 11]);
    }
    /* band curves are symmetric: +g around 1.0 mirrors -g */
    for (int b = 0; b < EQ_BANDS; b += 3) {
        double up = bq_resp_db(EQ_BQ[b][24], BAND_F[b]);
        double dn = bq_resp_db(EQ_BQ[b][0], BAND_F[b]);
        CHECK(fabs(up + dn) < 0.05);
        CHECK(fabs(up - 12.0) < 0.05);
    }
    /* the imported AKG-style curve peaks near 2K and dips at 125 */
    static const int8_t akg[10] = { -6, -1, -7, -2, 1, -1, 7, 1, -3, -1 };
    CHECK(curve_gain_db(-4, akg, 2000.0) > 2.0);
    CHECK(curve_gain_db(-4, akg, 2000.0) < 3.6);
    CHECK(curve_gain_db(-4, akg, 125.0) < -10.0);
}

/* ============================ render ============================ */
static int16_t g_tbuf[8192];
static int16_t g_tcopy[8192];

static void make_sine(int16_t *buf, int n, double f, double amp)
{
    for (int i = 0; i < n; i++)
        buf[i] = (int16_t)(int)floor(amp * sin(2.0 * PI_D * f * (double)i / 44100.0) + 0.5);
}

static int peak_last_half(const int16_t *buf, int n)
{
    int p = 0;
    for (int i = n / 2; i < n; i++) {
        int v = buf[i];
        if (v < 0) v = -v;
        if (v > p) p = v;
    }
    return p;
}

static void render_gain_case(double f, int pre, const int8_t *bands, double amp)
{
    make_sine(g_tbuf, 8192, f, amp);
    eq_render(g_tbuf, 8192, pre, bands);
    double want_db = curve_gain_db(pre, bands, f);
    double want_amp = amp * pow(10.0, want_db / 20.0);
    double got = peak_last_half(g_tbuf, 8192);
    double tol = want_amp * 0.035 + 4.0;
    if (fabs(got - want_amp) > tol) {
        printf("gain case f=%.0f pre=%d: got %.1f want %.1f (%.2f dB)\n", f, pre, got, want_amp, want_db);
    }
    CHECK(fabs(got - want_amp) <= tol);
    CHECK_INT(eq_last_clipped(), 0);
}

static void test_dsp_render(void)
{
    static const int8_t zeros[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

    /* flat curve + 0 dB preamp: exact bypass */
    for (int i = 0; i < 8192; i++) g_tbuf[i] = (int16_t)((i * 37) % 20001 - 10000);
    memcpy(g_tcopy, g_tbuf, sizeof g_tcopy);
    uint32_t r0 = eq_render_count();
    eq_render(g_tbuf, 8192, 0, zeros);
    CHECK(memcmp(g_tbuf, g_tcopy, sizeof g_tcopy) == 0);
    CHECK_INT(eq_last_clipped(), 0);
    CHECK_INT(eq_render_count(), (int)r0 + 1);

    /* single bands at full boost and cut, preamp only, cascade */
    int8_t one[10] = { 0 };
    one[5] = 12;                                  /* 1K +12 dB */
    render_gain_case(1000.0, 0, one, 4000.0);
    one[5] = -12;
    render_gain_case(1000.0, 0, one, 4000.0);
    render_gain_case(1000.0, -6, zeros, 8000.0);
    render_gain_case(1000.0, 6, zeros, 8000.0);
    render_gain_case(100.0, -3, zeros, 5000.0);
    /* a band far from the tone moves it only a little */
    one[5] = 0;
    one[0] = 12;                                  /* 32 Hz +12 then 1 kHz tone */
    render_gain_case(1000.0, 0, one, 4000.0);
    render_gain_case(250.0, 0, one, 4000.0);
    one[0] = 0;
    one[9] = 12;                                  /* 16K +12 then 250 Hz tone */
    render_gain_case(250.0, 0, one, 4000.0);
    one[9] = 0;

    /* the imported AKG-style curve at several frequencies */
    static const int8_t akg[10] = { -6, -1, -7, -2, 1, -1, 7, 1, -3, -1 };
    render_gain_case(2000.0, -4, akg, 5000.0);
    render_gain_case(1000.0, -4, akg, 5000.0);
    render_gain_case(250.0, -4, akg, 5000.0);
    render_gain_case(8000.0, -4, akg, 5000.0);
    /* heavy boost and cut stack */
    static const int8_t rock[10] = { 5, 4, 2, 0, -1, 0, 1, 3, 4, 5 };
    render_gain_case(200.0, -2, rock, 4000.0);
    render_gain_case(2000.0, -2, rock, 4000.0);
    render_gain_case(8000.0, -2, rock, 4000.0);

    /* DC passes at unity through a full boost curve (peaking filters) */
    for (int i = 0; i < 8192; i++) g_tbuf[i] = 800;
    {
        int8_t allup[10];
        for (int b = 0; b < 10; b++) allup[b] = 12;
        eq_render(g_tbuf, 8192, 0, allup);
        CHECK_INT(eq_last_clipped(), 0);
        CHECK(abs((int)g_tbuf[8191] - 800) < 10);
        for (int i = 0; i < 8192; i++) g_tbuf[i] = 800;
        eq_render(g_tbuf, 8192, -6, allup);
        CHECK_INT(eq_last_clipped(), 0);
        CHECK(abs((int)g_tbuf[8191] - 401) < 8);
    }

    /* the clamp catches a blown-up signal without wrapping */
    make_sine(g_tbuf, 8192, 1000.0, 12000.0);
    {
        int8_t allup[10];
        for (int b = 0; b < 10; b++) allup[b] = 12;
        eq_render(g_tbuf, 8192, 12, allup);
        CHECK(eq_last_clipped() > 500);
        int sat = 0;
        for (int i = 0; i < 8192; i++) {
            CHECK(g_tbuf[i] >= -32768 && g_tbuf[i] <= 32767);
            if (g_tbuf[i] == 32767 || g_tbuf[i] == -32768) sat++;
        }
        CHECK(sat > 500);
        /* sign of the wave is kept: first big positive half stays positive */
        CHECK(g_tbuf[20] > 0);
    }

    /* every render starts from clean filter state */
    {
        int8_t c1[10] = { 0, 0, 0, 0, 0, 12, 0, 0, 0, 0 };
        make_sine(g_tcopy, 8192, 1000.0, 3000.0);
        memcpy(g_tbuf, g_tcopy, sizeof g_tcopy);
        eq_render(g_tbuf, 4096, 0, c1);
        memcpy(g_tbuf, g_tcopy, sizeof g_tcopy);
        eq_render(g_tbuf, 8192, 0, c1);
        int16_t ref[8192];
        memcpy(ref, g_tcopy, sizeof ref);
        eq_render(ref, 8192, 0, c1);
        CHECK(memcmp(g_tbuf, ref, sizeof ref) == 0);
    }
}

/* ============================ demo tracks ============================ */
static int16_t g_tr1[EQ_FRAMES];
static int16_t g_tr2[EQ_FRAMES];
static int16_t g_tr3[EQ_FRAMES];

typedef struct { int peak; int64_t mean; int64_t rms; int zc; } TrackStat;

static TrackStat track_stat(const int16_t *b, int n)
{
    TrackStat s = { 0, 0, 0, 0 };
    int64_t sq = 0;
    for (int i = 0; i < n; i++) {
        int v = b[i];
        if (v < 0) v = -v;
        if (v > s.peak) s.peak = v;
        s.mean += b[i];
        sq += (int64_t)b[i] * b[i];
        if (i && ((b[i] < 0) != (b[i - 1] < 0))) s.zc++;
    }
    s.rms = sq / n;
    return s;
}

static void test_tracks(void)
{
    track_synth(0, g_tr1, (int)EQ_FRAMES);
    track_synth(1, g_tr2, (int)EQ_FRAMES);
    track_synth(0, g_tr3, (int)EQ_FRAMES);
    CHECK(memcmp(g_tr1, g_tr3, sizeof g_tr1) == 0);   /* deterministic */

    TrackStat s0 = track_stat(g_tr1, (int)EQ_FRAMES);
    TrackStat s1 = track_stat(g_tr2, (int)EQ_FRAMES);
    for (int t = 0; t < 2; t++) {
        TrackStat *s = t ? &s1 : &s0;
        int64_t mean = s->mean / (int64_t)EQ_FRAMES;
        CHECK(s->peak >= 10000 && s->peak <= 27000);
        CHECK(mean > -4 && mean < 4);                     /* DC removed */
        CHECK(s->rms > (int64_t)2200 * 2200 && s->rms < (int64_t)12000 * 12000);
        CHECK(s->zc > 3000);
    }
    const int16_t *t0 = g_tr1, *t1 = g_tr2;
    CHECK_INT(t0[0], 0);
    CHECK_INT(t0[EQ_FRAMES - 1], 0);
    CHECK_INT(t1[0], 0);
    CHECK_INT(t1[EQ_FRAMES - 1], 0);
    /* the ends are faded: the second sample is tiny */
    CHECK(abs((int)t0[1]) < 200 && abs((int)t0[EQ_FRAMES - 2]) < 200);
    CHECK(abs((int)t1[1]) < 800 && abs((int)t1[EQ_FRAMES - 2]) < 800);
    /* the two songs are different material: the groove has more treble */
    CHECK(s0.zc > s1.zc * 4 / 3);
    int64_t diff = 0;
    for (int i = 0; i < (int)EQ_FRAMES; i += 7) {
        int d = (int)t0[i] - (int)t1[i];
        diff += d < 0 ? -d : d;
    }
    CHECK(diff / ((int)EQ_FRAMES / 7) > 1000);
    /* active all the way through, not just the first bar */
    for (int half = 0; half < 4; half++) {
        int a = half * (int)EQ_FRAMES / 4;
        int p = 0;
        for (int i = a; i < a + (int)EQ_FRAMES / 4; i++) {
            int v = t0[i] < 0 ? -t0[i] : t0[i];
            if (v > p) p = v;
        }
        CHECK(p > 8000);
    }

    /* wrong frame count is ignored */
    int16_t small[16];
    for (int i = 0; i < 16; i++) small[i] = 1234;
    track_synth(0, small, 16);
    CHECK_INT(small[0], 1234);

    /* every built-in preset renders both songs cleanly (no clipping) */
    fresh();
    eq_cycle_preset(0);                           /* FLAT */
    for (int p = 0; p < 14; p++) {
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        for (int t = 0; t < 2; t++) {
            track_synth(t, g_tr3, (int)EQ_FRAMES);
            eq_render(g_tr3, (int)EQ_FRAMES, g_eq.pre, bands);
            uint32_t cl = eq_last_clipped();
            if (cl) printf("preset %s track %d clipped %u samples\n", preset_name(g_eq.preset), t, cl);
            CHECK_INT(cl, 0);
            TrackStat s = track_stat(g_tr3, (int)EQ_FRAMES);
            CHECK(s.peak >= 9000 && s.peak <= 32767);
        }
        eq_cycle_preset(1);
    }
    /* the EQ really changes the output: ROCK vs flat differs a lot */
    {
        int8_t bands[10];
        eq_cycle_preset(0);
        while (g_eq.preset != PRESET_ROCK) eq_cycle_preset(1);
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        track_synth(0, g_tr3, (int)EQ_FRAMES);
        eq_render(g_tr3, (int)EQ_FRAMES, g_eq.pre, bands);
        CHECK_INT(eq_last_clipped(), 0);
        int64_t diff2 = 0;
        for (int i = 0; i < (int)EQ_FRAMES; i += 5) {
            int d = (int)g_tr3[i] - (int)g_tr1[i];
            diff2 += d < 0 ? -d : d;
        }
        CHECK(diff2 / ((int)EQ_FRAMES / 5) > 500);
    }
}

/* ============================ music module ============================ */
static int16_t g_exp[EQ_FRAMES];

static int pcm_matches(int track, int on, int pre, const int8_t *bands)
{
    track_synth(track, g_exp, (int)EQ_FRAMES);
    if (on) eq_render(g_exp, (int)EQ_FRAMES, pre, bands);
    return memcmp(g_exp, eq_test_music_pcm(), EQ_FRAMES * 2) == 0;
}

static void test_music(void)
{
    static const int8_t zeros[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    fresh();
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);   /* plays on launch */
    CHECK(g_shared.prepare_unload != NULL);
    CHECK_INT(eq_test_music_frames(), 141120);
    CHECK_INT(eq_test_music_loop_ms(), 3200);
    CHECK_INT(eq_test_music_rebuilds(), 1);
    CHECK_INT(g_sim.playing, 1);
    const uint8_t *d = eq_test_music_desc();
    const int16_t *pcm = eq_test_music_pcm();
    uint32_t buf = (uint32_t)(uintptr_t)d;
    CHECK(get_le(d + 0x04) == get_le(d + 0x08));
    CHECK(get_le(d + 0x04) == (uint32_t)(uintptr_t)pcm);
    CHECK(get_le(d + 0x04) % 4 == 0);
    CHECK(get_le(d + 0x0c) == 141120u * 2u);
    CHECK_INT(d[0x10], 0);                        /* linear PCM */
    CHECK(get_le(d + 0x14) == 44100u);
    CHECK(get_le(d + 0x18) == 1u && get_le(d + 0x1c) == 16u);
    CHECK(get_le(d + 0x24) == 0x2600u);
    CHECK(get_le(d + 0x34) == 3200u);             /* exact at a 44.1 kHz mixer */
    CHECK(d[0x51] == 1 && d[0x52] == 0);
    CHECK(get_le(d + 0x54) == buf);               /* loops on itself */
    CHECK(d[0x64] == 1);
    CHECK(g_sim.frames == 141120u && g_sim.first_count == 141120u);
    CHECK(pcm_matches(0, 1, 0, zeros));           /* flat launch: dry song */

    /* the voice re-arms itself from the descriptor */
    sim_advance(3200);
    CHECK(g_sim.playing == 1 && g_sim.loops == 1);
    CHECK(g_sim.last_rearm == 141120u);
    sim_advance(1600);
    CHECK(g_sim.playing == 1 && g_sim.pos > 60 * 1024);

    /* preset change while playing: stop, rebuild, restart with new curve */
    tap(220, 40);                                 /* FLAT -> ROCK */
    CHECK_INT(g_eq.preset, PRESET_ROCK);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    CHECK(get_le(d + 0x54) == 0);                 /* loop link cut */
    CHECK(g_sim.cut > 0 && g_sim.cut <= 19845);   /* 450 ms at 44.1 kHz */
    CHECK_INT(pcm[EQ_FRAMES - 1], 0);             /* unread tail silenced */
    sim_advance(500);
    CHECK(g_sim.playing == 0 && d[0x64] == 0);
    int rebuilds = eq_test_music_rebuilds();
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
    CHECK(g_sim.playing == 1 && g_sim.loops == 0);
    CHECK_INT(g_sim.first_count, 141120);
    CHECK_INT(eq_last_clipped(), 0);
    {
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        CHECK(pcm_matches(0, 1, g_eq.pre, bands));
    }

    /* dragging a knob (tap on the 2K track) switches to MY EQ and re-renders */
    rebuilds = eq_test_music_rebuilds();
    frame_ms(16, 1, 170, 150);                    /* 2K +7 dB */
    CHECK_INT(g_eq.preset, PRESET_MY);
    CHECK_INT(g_eq.band[6], 7);
    CHECK_INT(g_eq.drag_col, 7);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    CHECK(get_le(d + 0x54) == 0);
    frame_ms(16, 0, 170, 150);                    /* release: saved */
    CHECK_INT(g_eq.drag_col, -1);
    CHECK(g_save_writes >= 1);
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
    {
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        CHECK(pcm_matches(0, 1, g_eq.pre, bands));
    }

    /* pause: stops the voice and stays quiet */
    tap(190, 382);
    CHECK_INT(g_eq.playing, 0);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_OFF);
    CHECK_INT(g_sim.playing, 0);
    rebuilds = eq_test_music_rebuilds();
    idle(300);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_OFF);
    CHECK_INT(g_sim.playing, 0);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds);

    /* a change while paused waits for PLAY */
    tap(220, 40);                                 /* MY EQ -> IMPORT/presets */
    idle(64);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_OFF);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds);
    tap(190, 382);                                /* play */
    CHECK_INT(g_eq.playing, 1);
    {
        /* the release frame of the tap already restarted the voice */
        int guard = 0;
        while (eq_test_music_state() != EQ_MUSIC_RUNNING && guard++ < 40) {
            sim_advance(100);
            idle(16);
        }
        CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
        CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        CHECK(pcm_matches(0, 1, g_eq.pre, bands));
    }

    /* track switch: rebuilds with the other demo song */
    rebuilds = eq_test_music_rebuilds();
    tap(60, 382);
    CHECK_INT(g_eq.track, 1);
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
    {
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        CHECK(pcm_matches(1, 1, g_eq.pre, bands));
    }

    /* EQ off: plays the dry song, still loops */
    rebuilds = eq_test_music_rebuilds();
    tap(30, 40);
    CHECK_INT(g_eq.on, 0);
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
    CHECK(pcm_matches(1, 0, 0, zeros));
    sim_advance(3200);
    CHECK(g_sim.playing == 1 && g_sim.loops == 1);

    /* EQ on again: equalized song comes back */
    rebuilds = eq_test_music_rebuilds();
    tap(30, 40);
    CHECK_INT(g_eq.on, 1);
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
    {
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        CHECK(pcm_matches(1, 1, g_eq.pre, bands));
    }

    /* Home press: stops the loop and clears the play flag */
    g_home_down = 1;
    idle(20);
    CHECK_INT(g_eq.playing, 0);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    CHECK(get_le(d + 0x54) == 0);
    g_home_down = 0;
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_OFF);
    CHECK(g_shared.prepare_unload() == 1);

    /* unload while the loop plays: cut first, wait for the voice */
    fresh();
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK(g_shared.prepare_unload() == 0);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    d = eq_test_music_desc();
    CHECK(get_le(d + 0x54) == 0);
    CHECK(g_shared.prepare_unload() == 0);        /* still sounding */
    sim_advance(500);
    CHECK(g_shared.prepare_unload() == 1);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_OFF);
    CHECK_INT(g_eq.playing, 0);

    /* retry while the old voice is still letting go: start waits, then runs */
    fresh();
    tap(220, 40);                                 /* change -> STOPPING */
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    idle(48);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    sim_advance(500);
    idle(16);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK(g_sim.playing == 1 && g_sim.loops == 0);

    /* a voice that never lets go is escaped after the stop timeout */
    clear_files();
    reset_sdk();
    g_sim_stuck = 1;
    boot();
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    rebuilds = eq_test_music_rebuilds();
    tap(220, 40);                                 /* FLAT -> ROCK */
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    idle(200);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_STOPPING);
    idle(5000);
    CHECK_INT(eq_test_music_state(), EQ_MUSIC_RUNNING);
    CHECK_INT(eq_test_music_rebuilds(), rebuilds + 1);
    {
        int8_t bands[10];
        for (int b = 0; b < EQ_BANDS; b++) bands[b] = g_eq.band[b];
        CHECK(pcm_matches(0, 1, g_eq.pre, bands));
    }
    g_sim_stuck = 0;
}

/* ============================ drawing ============================ */
static void test_drawing(void)
{
    fresh();
    idle(16);
    /* title bar, light Aqua panel, blue preset button, blue knobs */
    CHECK(count_color(0x26344c) > 3000);
    CHECK(count_color(0xd9dee6) > 100);
    CHECK(count_color(0xbac2cf) > 800);
    CHECK(count_color(0x5b94e8) > 800);
    CHECK(count_color(0x3f8ee8) > 150);
    CHECK(count_color(0x2f9a5e) > 300);           /* playing: green PAUSE */
    CHECK_INT(count_color(0xffd54a), 0);          /* no drag halo at rest */
    CHECK_INT(count_color(0xffe9a8), 0);          /* no value bubble at rest */
    CHECK_INT(count_color(0x2f74d8), 0);          /* not paused */

    /* drag halo + value bubble while the finger is down */
    frame_ms(16, 1, 170, 150);                    /* 2K +7 dB */
    CHECK(count_color(0xffd54a) > 20);
    CHECK(count_color(0x1e2c44) > 60);            /* bubble body */
    CHECK(count_color(0xffe9a8) > 15);            /* "+7 DB" text */
    frame_ms(16, 0, 170, 150);
    CHECK_INT(count_color(0xffd54a), 0);
    CHECK_INT(count_color(0xffe9a8), 0);

    /* preset name change redraws */
    uint32_t h1 = fb_hash();
    tap(220, 40);
    CHECK(fb_hash() != h1);

    /* OFF: grey knobs, no blue knob colour, empty box */
    tap(30, 40);
    CHECK_INT(g_eq.on, 0);
    CHECK_INT(count_color(0x3f8ee8), 0);
    CHECK(count_color(0x9aa4b2) > 150);
    /* paused: PLAY button is blue, green is gone */
    tap(190, 382);
    CHECK_INT(count_color(0x2f9a5e), 0);
    CHECK(count_color(0x2f74d8) > 300);
    tap(190, 382);
    tap(30, 40);
    CHECK_INT(g_eq.on, 1);
    /* track switch redraws the label and pauses nothing */
    h1 = fb_hash();
    tap(60, 382);
    CHECK(fb_hash() != h1);
    CHECK_INT(g_eq.track, 1);
    /* OFF and ON screens differ cleanly */
    uint32_t h_on = fb_hash();
    tap(30, 40);
    CHECK(fb_hash() != h_on);
    tap(30, 40);
    CHECK_INT(fb_hash(), h_on);
}

/* ============================ screenshots ============================ */
static void shot(const char *name)
{
    char path[200];
    snprintf(path, sizeof path, "extra_apps/ituneseq/build/shots/%s.ppm", name);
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
    fresh();
    idle(16);
    shot("01_flat");

    tap(220, 40);                                 /* ROCK */
    idle(16);
    shot("02_rock");

    frame_ms(16, 1, 170, 150);                    /* dragging 2K +7 dB */
    shot("03_drag");

    frame_ms(16, 0, 170, 150);
    tap(56, 250);                                 /* 32 Hz -3 dB */
    tap(94, 130);                                 /* 125 Hz +9 dB */
    tap(208, 270);                                /* 8K -5 dB */
    idle(16);
    shot("04_my");

    tap(30, 40);                                  /* EQ OFF */
    idle(16);
    shot("05_off");

    tap(30, 40);
    tap(60, 382);                                 /* CHILL track */
    tap(190, 382);                                /* paused */
    idle(16);
    shot("06_chill_paused");

    /* imported curve from eq.txt */
    clear_files();
    set_import("-4 -6 -1 -7 -2 1 -1 7 1 -3 -1\n");
    reset_sdk();
    boot();
    idle(16);
    eq_cycle_preset(-1);                          /* FLAT <- IMPORTED */
    idle(16);
    shot("07_imported");
}

int main(void)
{
    test_presets();
    test_touch_sliders();
    test_touch_buttons();
    test_import_parse();
    test_import_file();
    test_save_load();
    test_dsp_coeffs();
    test_dsp_render();
    test_tracks();
    test_music();
    test_drawing();
    mkdir("extra_apps/ituneseq/build", 0777);
    mkdir("extra_apps/ituneseq/build/shots", 0777);
    shots();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
