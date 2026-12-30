/* Host test harness for Subway Surfers (fan clone). Builds the app for the
 * desktop with stubbed SDK calls: in-memory filesystem, touch/frame driver,
 * WAV play log and PPM screenshots. Drives the real app code through boot,
 * swipes, jumps, rolls, crashes, pickups, pause and saved best score.
 * Prints one line: checks N, fails F. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "app.h"

/* ---------- SDK stubs ---------- */
static uint32_t g_fb[240 * 432];
uint32_t *hb_raw_fb(void) { return g_fb; }

static uint32_t g_now = 700000;
uint32_t hb_time_uptime_ms(void) { return g_now; }

static char g_wav_played[16][64];
static int g_wav_count;
bool hb_audio_play_wav_main(const char *path, uint32_t volume)
{
    (void)volume;
    if (g_wav_count < 16) snprintf(g_wav_played[g_wav_count], 64, "%s", path);
    g_wav_count++;
    return true;
}

/* ---------- in-memory filesystem ---------- */
#define HMAX_ENT  64
#define HMAX_PATH 160
#define HMAX_DATA 24576

typedef struct {
    int used;
    int is_dir;
    char path[HMAX_PATH];
    uint32_t size;
    uint8_t data[HMAX_DATA];
} HEnt;
static HEnt g_fs[HMAX_ENT];
static int g_writes;

static void h_reset(void)
{
    memset(g_fs, 0, sizeof g_fs);
    g_writes = 0;
}

static HEnt *h_find(const char *path)
{
    for (int i = 0; i < HMAX_ENT; i++)
        if (g_fs[i].used && strcmp(g_fs[i].path, path) == 0) return &g_fs[i];
    return NULL;
}

static HEnt *h_slot(const char *path)
{
    HEnt *e = h_find(path);
    if (e) return e;
    for (int i = 0; i < HMAX_ENT; i++)
        if (!g_fs[i].used) {
            g_fs[i].used = 1;
            snprintf(g_fs[i].path, sizeof g_fs[i].path, "%s", path);
            return &g_fs[i];
        }
    return NULL;
}

bool hb_fs_exists(const char *path) { return h_find(path) != NULL; }
bool hb_fs_is_dir(const char *path)
{
    HEnt *e = h_find(path);
    return e && e->is_dir;
}
bool hb_fs_mkdir(const char *path)
{
    HEnt *e = h_find(path);
    if (e) return e->is_dir ? true : false;
    e = h_slot(path);
    if (!e) return false;
    e->is_dir = 1;
    return true;
}
bool hb_fs_write(const char *path, const void *data, uint32_t size)
{
    if (size > HMAX_DATA) return false;
    HEnt *e = h_slot(path);
    if (!e) return false;
    e->is_dir = 0;
    memcpy(e->data, data, size);
    e->size = size;
    g_writes++;
    return true;
}
uint32_t hb_fs_size(const char *path)
{
    HEnt *e = h_find(path);
    if (!e || e->is_dir) return 0;
    return e->size;
}
uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size)
{
    HEnt *e = h_find(path);
    if (!e || e->is_dir) return 0;
    uint32_t n = e->size < max_size ? e->size : max_size;
    memcpy(buf, e->data, n);
    return n;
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

static void run_ms(int ms)
{
    int n = ms / 16;
    for (int i = 0; i < n; i++) frame_ms(16, 0, 0, 0);
}

static void tap_at(int x, int y)
{
    frame_ms(16, 1, x, y);
    frame_ms(16, 0, x, y);
}

static void swipe(int x0, int y0, int dx, int dy)
{
    frame_ms(16, 1, x0, y0);
    frame_ms(16, 1, x0 + dx, y0 + dy);
    frame_ms(16, 0, x0 + dx, y0 + dy);
}

static void swipe_left(void)  { swipe(150, 300, -40, 0); }
static void swipe_right(void) { swipe(90, 300, 40, 0); }
static void swipe_up(void)    { swipe(120, 300, 0, -40); }
static void swipe_down(void)  { swipe(120, 260, 0, 40); }

static int count_color(uint32_t rgb)
{
    rgb &= 0xffffffu;
    int n = 0;
    for (int i = 0; i < 240 * 432; i++)
        if ((g_fb[i] & 0xffffffu) == rgb) n++;
    return n;
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void shot(const char *name)
{
    mkdir("extra_apps/subwaysurfers/build", 0755);
    mkdir("extra_apps/subwaysurfers/build/shots", 0755);
    char path[128];
    snprintf(path, sizeof path, "extra_apps/subwaysurfers/build/shots/%s.ppm", name);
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

static void boot_fresh(void)
{
    h_reset();
    memset(g_fb, 0, sizeof g_fb);
    g_now = 700000;
    g_wav_count = 0;
    hb_raw_init(240, 432);
}

static void start_play(void)
{
    tap_at(120, 305);                    /* START button */
    SubApp *a = sub_test_app();
    a->boards = 0; a->jets = 0;          /* tests opt in to gear themselves */
    a->board_t = a->jet_t = a->land_t = 0.0f;
    sub_test_autospawn(0);
    sub_test_clear_ents();
    sub_test_sfx_reset();
    app_seed_rng(0x1234567u);
}

static void new_run(void)
{
    SubApp *a = sub_test_app();
    if (a->screen == ST_OVER) {
        tap_at(120, 251);                /* RETRY button */
    } else if (a->screen == ST_PLAY) {
        tap_at(218, 18);                 /* pause */
        tap_at(120, 267);                /* END RUN */
        tap_at(120, 305);                /* START */
    } else if (a->screen == ST_PAUSED) {
        tap_at(120, 267);                /* END RUN */
        tap_at(120, 305);                /* START */
    } else if (a->screen == ST_TITLE) {
        tap_at(120, 305);                /* START */
    }
    a->boards = 0; a->jets = 0;
    a->board_t = a->jet_t = a->land_t = 0.0f;
    sub_test_autospawn(0);
    sub_test_clear_ents();
    sub_test_sfx_reset();
    app_seed_rng(0x1234567u);
}

/* ================================ tests ================================= */

static void test_boot(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    CHECK_INT(g_writes, 8);              /* 7 WAVs + version file */
    CHECK(hb_fs_is_dir(SUB_DATA_DIR));
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/click.wav"), 1256);
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/jump.wav"), 3792);
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/roll.wav"), 3572);
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/lane.wav"), 1808);
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/coin.wav"), 3572);
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/power.wav"), 7982);
    CHECK_INT(hb_fs_size(SUB_DATA_DIR "/crash.wav"), 11510);
    CHECK_INT(hb_fs_size(SUB_SFX_VER_PATH), 4);
    uint8_t hdr[12];
    CHECK_INT(hb_fs_read(SUB_DATA_DIR "/crash.wav", hdr, 12), 12);
    CHECK(memcmp(hdr, "RIFF", 4) == 0);
    CHECK(memcmp(hdr + 8, "WAVE", 4) == 0);
    CHECK_INT(a->screen, ST_TITLE);
    CHECK_INT(a->best, 0);
    CHECK_INT(a->bank, 0);
    CHECK_INT(a->boards, 1);             /* free starter hoverboard */
    CHECK_INT(a->jets, 1);               /* free starter jetpack */
    CHECK(count_color(0x1a2d47) > 20000);   /* title card */
    CHECK(count_color(0xffd23f) > 200);     /* title letters + accents */
    CHECK(count_color(0xff8c2b) > 1000);    /* START button */
    shot("title");

    /* second boot: version file matches, so nothing is rewritten */
    g_writes = 0;
    memset(g_fb, 0, sizeof g_fb);
    hb_raw_init(240, 432);
    CHECK_INT(g_writes, 0);
    CHECK_INT(a->screen, ST_TITLE);
    CHECK_INT(a->boards, 1);
    CHECK_INT(a->jets, 1);
}

static void test_help_and_nav(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    sub_test_sfx_reset();
    tap_at(120, 383);                    /* HOW TO PLAY */
    CHECK_INT(a->screen, ST_HELP);
    CHECK(sub_test_sfx_count(SFX_CLICK) >= 1);
    shot("help");
    tap_at(120, 355);                    /* GOT IT */
    CHECK_INT(a->screen, ST_TITLE);
    tap_at(20, 20);                      /* outside a button: nothing */
    CHECK_INT(a->screen, ST_TITLE);
    swipe_left();                        /* swipes do nothing on the title */
    CHECK_INT(a->screen, ST_TITLE);
    tap_at(120, 305);                    /* START */
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->lane, 0);
    CHECK_INT(a->score, 0);
    CHECK(a->hint_t > 0.0f);
}

static void test_controls(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();

    swipe_left();
    CHECK_INT(a->lane, -1);
    swipe_left();
    CHECK_INT(a->lane, -1);              /* clamped at the left lane */
    swipe_right();
    CHECK_INT(a->lane, 0);
    swipe_right();
    CHECK_INT(a->lane, 1);
    swipe_right();
    CHECK_INT(a->lane, 1);               /* clamped at the right lane */
    CHECK(a->hint_t == 0.0f);            /* first move hides the hint */
    CHECK(sub_test_sfx_count(SFX_LANE) >= 3);

    /* swipe up: jump, lands after ~0.62 s */
    swipe_up();
    CHECK(a->jump_t > 0.0f);
    CHECK(sub_test_sfx_count(SFX_JUMP) == 1);
    run_ms(760);
    CHECK(a->jump_t == 0.0f);

    /* swipe down: roll, ends after ~0.46 s */
    swipe_down();
    CHECK(a->roll_t > 0.0f);
    CHECK(sub_test_sfx_count(SFX_ROLL) == 1);
    run_ms(560);
    CHECK(a->roll_t == 0.0f);

    /* tap in play: jump; swipe down in the air dives into a roll */
    tap_at(120, 200);
    CHECK(a->jump_t > 0.0f);
    swipe_down();
    CHECK(a->jump_t == 0.0f);
    CHECK(a->roll_t > 0.0f);
    /* swipe up cancels the roll into a jump */
    swipe_up();
    CHECK(a->roll_t == 0.0f);
    CHECK(a->jump_t > 0.0f);
    run_ms(800);
    CHECK(a->jump_t == 0.0f);

    /* pause freezes the run, resume continues it */
    tap_at(218, 18);                     /* pause button */
    CHECK_INT(a->screen, ST_PAUSED);
    float d0 = a->dist;
    run_ms(320);
    CHECK(a->dist == d0);
    tap_at(120, 217);                    /* RESUME */
    CHECK_INT(a->screen, ST_PLAY);
    run_ms(160);
    CHECK(a->dist > d0);

    /* pause then END RUN returns to the title */
    tap_at(218, 18);
    CHECK_INT(a->screen, ST_PAUSED);
    tap_at(120, 267);                    /* END RUN */
    CHECK_INT(a->screen, ST_TITLE);
    CHECK(a->runs == 1);
}

static void test_obstacles(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();

    /* jump clears a low barrier */
    sub_test_spawn(ENT_BARRIER, 0, 1.8f, 0.9f, 0.0f, 0);
    swipe_up();
    run_ms(700);
    CHECK_INT(a->screen, ST_PLAY);

    /* running into a barrier crashes */
    sub_test_clear_ents();
    sub_test_spawn(ENT_BARRIER, 0, 1.0f, 0.9f, 0.0f, 0);
    run_ms(400);
    CHECK_INT(a->screen, ST_OVER);
    CHECK(a->best > 0);
    CHECK(a->new_best == 1);
    shot("over");

    /* retry works from the game-over screen */
    new_run();
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->score, 0);
    CHECK(a->best > 0);                  /* best survives the retry */

    /* rolling clears an overhead sign */
    sub_test_spawn(ENT_SIGN, 0, 1.6f, 0.9f, 0.0f, 0);
    swipe_down();
    run_ms(600);
    CHECK_INT(a->screen, ST_PLAY);

    /* sign without rolling crashes */
    sub_test_clear_ents();
    sub_test_spawn(ENT_SIGN, 0, 1.2f, 0.9f, 0.0f, 0);
    run_ms(500);
    CHECK_INT(a->screen, ST_OVER);

    /* jumping into a sign still crashes */
    new_run();
    sub_test_spawn(ENT_SIGN, 0, 1.6f, 0.9f, 0.0f, 0);
    swipe_up();
    run_ms(500);
    CHECK_INT(a->screen, ST_OVER);

    /* a barrier cannot be rolled through */
    new_run();
    sub_test_spawn(ENT_BARRIER, 0, 1.2f, 0.9f, 0.0f, 0);
    swipe_down();
    run_ms(400);
    CHECK_INT(a->screen, ST_OVER);

    /* switching lane dodges an obstacle in the old lane */
    new_run();
    sub_test_spawn(ENT_BARRIER, 0, 1.4f, 0.9f, 0.0f, 0);
    swipe_left();
    run_ms(600);
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->lane, -1);

    /* trains always crash, even mid-jump */
    new_run();
    sub_test_spawn(ENT_TRAIN, 0, 1.6f, 6.0f, 0.0f, 0);
    swipe_up();
    run_ms(500);
    CHECK_INT(a->screen, ST_OVER);

    /* a train in another lane is safe */
    new_run();
    sub_test_spawn(ENT_TRAIN, -1, 1.2f, 7.0f, 0.0f, 1);
    run_ms(600);
    CHECK_INT(a->screen, ST_PLAY);

    /* no keyboard/input means a second crash still lands on ST_OVER */
    sub_test_clear_ents();
    sub_test_spawn(ENT_TRAIN, 0, 0.8f, 5.0f, 0.0f, 2);
    run_ms(300);
    CHECK_INT(a->screen, ST_OVER);
}

static void test_coins_and_pickups(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();

    /* ground coins are collected in the player's lane */
    sub_test_spawn(ENT_COIN, 0, 1.0f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, 0, 1.9f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, 0, 2.8f, 0.4f, 0.0f, 0);
    run_ms(800);
    CHECK_INT(a->coins, 3);
    CHECK(a->last_coin_pts == 10);
    CHECK(a->score >= 30);
    CHECK(a->screen == ST_PLAY);

    /* a coin in another lane is missed */
    sub_test_clear_ents();
    sub_test_spawn(ENT_COIN, 1, 1.0f, 0.4f, 0.0f, 0);
    run_ms(400);
    CHECK_INT(a->coins, 3);

    /* a high arc coin needs a jump */
    new_run();
    sub_test_clear_ents();
    sub_test_spawn(ENT_COIN, 0, 1.6f, 0.4f, 42.0f, 0);
    run_ms(500);
    CHECK_INT(a->coins, 0);
    sub_test_clear_ents();
    sub_test_spawn(ENT_COIN, 0, 1.6f, 0.4f, 42.0f, 0);
    swipe_up();
    run_ms(500);
    CHECK_INT(a->coins, 1);

    /* magnet pickup pulls coins from both other lanes */
    new_run();
    sub_test_clear_ents();
    sub_test_spawn(ENT_MAGNET, 0, 0.9f, 0.9f, 0.0f, 0);
    run_ms(300);
    CHECK(a->magnet_t > 0.0f);
    CHECK(sub_test_sfx_count(SFX_POWER) == 1);
    sub_test_spawn(ENT_COIN, 1, 6.0f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, -1, 5.0f, 0.4f, 0.0f, 0);
    run_ms(300);
    CHECK_INT(a->coins, 2);

    /* a pickup in the wrong lane does nothing */
    new_run();
    sub_test_spawn(ENT_MAGNET, 1, 0.9f, 0.9f, 0.0f, 0);
    run_ms(300);
    CHECK(a->magnet_t == 0.0f);

    /* double pickup doubles coin points */
    new_run();
    sub_test_clear_ents();
    sub_test_spawn(ENT_DOUBLE, 0, 0.9f, 0.9f, 0.0f, 0);
    run_ms(300);
    CHECK(a->double_t > 0.0f);
    sub_test_clear_ents();
    sub_test_spawn(ENT_COIN, 0, 1.2f, 0.4f, 0.0f, 0);
    run_ms(400);
    CHECK_INT(a->coins, 1);
    CHECK(a->last_coin_pts == 20);

    /* power-up timers count down while running */
    float d0 = a->double_t;
    run_ms(1000);
    CHECK(a->double_t < d0);
    CHECK(a->double_t > 0.0f);
}

static void test_spawner(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();

    /* across many seeds the first pattern always leaves one lane free */
    for (int k = 0; k < 14; k++) {
        new_run();
        app_seed_rng(0xabcdu + (uint32_t)k * 7919u);
        sub_test_autospawn(1);
        run_ms(32);
        int blocks[3] = { 0, 0, 0 };
        int n = 0;
        for (int i = 0; i < SUB_ENT_MAX; i++) {
            SubEnt *e = &a->ent[i];
            if (e->type == ENT_NONE) continue;
            n++;
            if (e->type != ENT_COIN) blocks[e->lane + 1] = 1;
        }
        CHECK(n > 0);
        CHECK(blocks[0] + blocks[1] + blocks[2] <= 2);
        sub_test_autospawn(0);
    }

    /* the run speeds up and the world scrolls with distance */
    new_run();
    app_seed_rng(0xabcdu);
    sub_test_autospawn(1);
    float s0 = a->speed;
    run_ms(960);
    CHECK(a->dist > 6.0f);
    CHECK(a->speed > s0);
    CHECK(a->scroll > 6.0f);
    CHECK(a->score > 0);
    CHECK_INT(a->screen, ST_PLAY);
}

static void test_save_and_reboot(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();
    sub_test_clear_ents();
    sub_test_spawn(ENT_COIN, 0, 1.0f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, 0, 2.2f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, 0, 4.0f, 0.4f, 0.0f, 0);
    run_ms(400);
    int coins = a->coins;
    CHECK_INT(coins, 2);                 /* third coin still ahead */
    sub_test_clear_ents();
    sub_test_spawn(ENT_BARRIER, 0, 0.8f, 0.9f, 0.0f, 0);
    run_ms(300);
    CHECK_INT(a->screen, ST_OVER);
    int best = a->best;
    CHECK(best > 0);
    CHECK_INT(a->bank, coins);

    CHECK_INT(hb_fs_size(SUB_SAVE_PATH), 24);
    uint8_t save[16];
    CHECK_INT(hb_fs_read(SUB_SAVE_PATH, save, 16), 16);
    uint32_t magic = (uint32_t)save[0] | ((uint32_t)save[1] << 8) |
                     ((uint32_t)save[2] << 16) | ((uint32_t)save[3] << 24);
    uint32_t sbest = (uint32_t)save[4] | ((uint32_t)save[5] << 8) |
                     ((uint32_t)save[6] << 16) | ((uint32_t)save[7] << 24);
    uint32_t sbank = (uint32_t)save[8] | ((uint32_t)save[9] << 8) |
                     ((uint32_t)save[10] << 16) | ((uint32_t)save[11] << 24);
    CHECK_INT(magic, 0x53554257u);
    CHECK_INT((int)sbest, best);
    CHECK_INT((int)sbank, coins);

    /* reboot keeps files: best and bank load from disk, WAVs are not rewritten */
    g_writes = 0;
    g_now += 5000;
    memset(g_fb, 0, sizeof g_fb);
    hb_raw_init(240, 432);
    CHECK_INT(g_writes, 0);
    CHECK_INT(a->best, best);
    CHECK_INT(a->bank, coins);
    CHECK_INT(a->boards, 0);
    CHECK_INT(a->jets, 0);
    CHECK_INT(a->screen, ST_TITLE);
    CHECK(a->runs == 1);

    /* second run that beats the best updates it and adds to the bank */
    start_play();
    sub_test_set_stats(0, 0);
    sub_test_clear_ents();
    sub_test_spawn(ENT_BARRIER, 0, 0.8f, 0.9f, 0.0f, 0);
    run_ms(300);
    CHECK_INT(a->screen, ST_OVER);
    CHECK(a->runs == 2);

    /* MENU returns to title */
    tap_at(120, 299);
    CHECK_INT(a->screen, ST_TITLE);
    CHECK_INT(a->crash_flash, 0);

    /* an old 16-byte save (no gear fields) loads and keeps starter gear */
    uint8_t old[16];
    wr32(old + 0, 0x53554257u);
    wr32(old + 4, 777);
    wr32(old + 8, 123);
    wr32(old + 12, 3);
    CHECK(hb_fs_write(SUB_SAVE_PATH, old, 16));
    hb_raw_init(240, 432);
    CHECK_INT(a->best, 777);
    CHECK_INT(a->bank, 123);
    CHECK(a->runs == 3);
    CHECK_INT(a->boards, 1);
    CHECK_INT(a->jets, 1);
}

static void test_shop(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    CHECK_INT(a->screen, ST_TITLE);
    CHECK_INT(a->boards, 1);             /* free starter hoverboard */
    CHECK_INT(a->jets, 1);               /* free starter jetpack */
    CHECK_INT(a->bank, 0);

    tap_at(120, 347);                    /* SHOP button */
    CHECK_INT(a->screen, ST_SHOP);

    /* no coins: both buy buttons do nothing */
    tap_at(156, 170);                    /* BUY hoverboard */
    tap_at(156, 284);                    /* BUY jetpack */
    CHECK_INT(a->boards, 1);
    CHECK_INT(a->jets, 1);
    CHECK_INT(a->bank, 0);

    /* with coins both purchases work */
    a->bank = 300;
    g_now += 16;
    hb_raw_frame(NULL);
    shot("shop");
    tap_at(156, 170);
    CHECK_INT(a->boards, 2);
    CHECK_INT(a->bank, 200);
    tap_at(156, 284);
    CHECK_INT(a->jets, 2);
    CHECK_INT(a->bank, 50);
    tap_at(156, 170);                    /* not enough coins now */
    CHECK_INT(a->boards, 2);
    CHECK_INT(a->bank, 50);

    /* the shop saves the bank and the gear at once */
    uint8_t raw[24];
    CHECK_INT(hb_fs_size(SUB_SAVE_PATH), 24);
    CHECK_INT(hb_fs_read(SUB_SAVE_PATH, raw, 24), 24);
    CHECK_INT((int)rd32(raw + 8), 50);
    CHECK_INT((int)rd32(raw + 16), 2);
    CHECK_INT((int)rd32(raw + 20), 2);

    /* reboot keeps the bought gear */
    g_writes = 0;
    g_now += 5000;
    memset(g_fb, 0, sizeof g_fb);
    hb_raw_init(240, 432);
    CHECK_INT(g_writes, 0);
    CHECK_INT(a->screen, ST_TITLE);
    CHECK_INT(a->bank, 50);
    CHECK_INT(a->boards, 2);
    CHECK_INT(a->jets, 2);

    /* BACK returns to the title */
    tap_at(120, 347);
    CHECK_INT(a->screen, ST_SHOP);
    tap_at(120, 359);
    CHECK_INT(a->screen, ST_TITLE);

    /* each item stops at 9 */
    boot_fresh();
    a = sub_test_app();
    a->bank = 5000;
    tap_at(120, 347);
    for (int i = 0; i < 12; i++) tap_at(156, 170);
    CHECK_INT(a->boards, 9);
    CHECK_INT(a->bank, 5000 - 8 * HOVER_PRICE);
    for (int i = 0; i < 12; i++) tap_at(156, 284);
    CHECK_INT(a->jets, 9);
    CHECK_INT(a->bank, 5000 - 8 * HOVER_PRICE - 8 * JET_PRICE);
}

static void test_hoverboard(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();
    a->boards = 1;

    /* a train in another lane does not use the board */
    sub_test_spawn(ENT_TRAIN, 1, 1.0f, 6.0f, 0.0f, 0);
    run_ms(300);
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->boards, 1);
    sub_test_clear_ents();

    /* a train crash is blocked and uses up one board */
    sub_test_spawn(ENT_TRAIN, 0, 1.2f, 6.0f, 0.0f, 0);
    run_ms(400);
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->boards, 0);
    CHECK(a->board_t > 0.0f);
    CHECK_INT(a->best, 0);               /* the run did not end */
    CHECK(sub_test_sfx_count(SFX_POWER) >= 1);

    /* the used board is saved at once */
    uint8_t raw[24];
    CHECK_INT(hb_fs_read(SUB_SAVE_PATH, raw, 24), 24);
    CHECK_INT((int)rd32(raw + 16), 0);

    g_now += 16;
    hb_raw_frame(NULL);
    shot("board");

    /* during the ride, jump and roll are ignored but lane changes work */
    swipe_up();
    CHECK(a->jump_t == 0.0f);
    swipe_down();
    CHECK(a->roll_t == 0.0f);
    swipe_left();
    CHECK_INT(a->lane, -1);
    swipe_right();
    CHECK_INT(a->lane, 0);

    /* the ride blocks a sign too, without using a second board */
    a->boards = 1;
    sub_test_clear_ents();
    sub_test_spawn(ENT_SIGN, 0, 0.95f, 0.9f, 0.0f, 0);
    run_ms(220);
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->boards, 1);

    /* after the ride ends the next crash uses the next board */
    run_ms(1600);
    CHECK(a->board_t == 0.0f);
    sub_test_clear_ents();
    sub_test_spawn(ENT_BARRIER, 0, 0.9f, 0.9f, 0.0f, 0);
    run_ms(300);
    CHECK_INT(a->screen, ST_PLAY);
    CHECK_INT(a->boards, 0);
    CHECK(a->board_t > 0.0f);

    /* with no boards left the same crash ends the run */
    run_ms(1800);
    CHECK(a->board_t == 0.0f);
    sub_test_clear_ents();
    sub_test_spawn(ENT_BARRIER, 0, 1.0f, 0.9f, 0.0f, 0);
    run_ms(400);
    CHECK_INT(a->screen, ST_OVER);
    CHECK_INT(a->boards, 0);
    CHECK(a->best > 0);
}

static void test_jetpack(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();

    /* the jet button does nothing with no jetpacks, and does not jump */
    tap_at(186, 18);
    CHECK(a->jet_t == 0.0f);
    CHECK(a->jump_t == 0.0f);
    CHECK_INT(a->jets, 0);

    /* one jetpack: tap the jet button to fly */
    a->jets = 1;
    sub_test_sfx_reset();
    tap_at(186, 18);
    CHECK_INT(a->jets, 0);
    CHECK(a->jet_t > 0.0f);
    CHECK(a->jump_t == 0.0f);
    CHECK_INT(sub_test_sfx_count(SFX_POWER), 1);

    /* using it saves at once */
    uint8_t raw[24];
    CHECK_INT(hb_fs_read(SUB_SAVE_PATH, raw, 24), 24);
    CHECK_INT((int)rd32(raw + 20), 0);

    /* jump and roll are ignored in flight; lane changes still work */
    swipe_up();
    CHECK(a->jump_t == 0.0f);
    swipe_down();
    CHECK(a->roll_t == 0.0f);
    swipe_left();
    CHECK_INT(a->lane, -1);
    swipe_right();
    CHECK_INT(a->lane, 0);

    /* barriers, signs and trains pass under the flight */
    sub_test_spawn(ENT_BARRIER, 0, 1.2f, 0.9f, 0.0f, 0);
    sub_test_spawn(ENT_SIGN, 0, 1.5f, 0.9f, 0.0f, 0);
    sub_test_spawn(ENT_TRAIN, 0, 2.2f, 6.0f, 0.0f, 0);
    run_ms(240);
    CHECK_INT(a->screen, ST_PLAY);
    a->hint_t = 0.0f;
    g_now += 16;
    hb_raw_frame(NULL);
    shot("jet");
    run_ms(560);
    CHECK_INT(a->screen, ST_PLAY);
    sub_test_clear_ents();

    /* in flight, coins in every lane and high arc coins are grabbed */
    int c0 = a->coins;
    sub_test_spawn(ENT_COIN, -1, 1.0f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, 1, 1.3f, 0.4f, 0.0f, 0);
    sub_test_spawn(ENT_COIN, 0, 1.6f, 0.4f, 42.0f, 0);
    sub_test_spawn(ENT_COIN, -1, 1.9f, 0.4f, 0.0f, 0);
    run_ms(500);
    CHECK_INT(a->coins, c0 + 4);
    sub_test_clear_ents();

    /* the flight ends and a short landing grace protects the runner */
    float t_left = a->jet_t;
    run_ms((int)(t_left * 1000.0f) + 100);
    CHECK(a->jet_t == 0.0f);
    CHECK(a->land_t > 0.0f);
    sub_test_spawn(ENT_BARRIER, 0, 0.7f, 0.9f, 0.0f, 0);
    run_ms(160);
    CHECK_INT(a->screen, ST_PLAY);

    /* after the grace period a crash is real again */
    run_ms(700);
    sub_test_clear_ents();
    sub_test_spawn(ENT_BARRIER, 0, 1.0f, 0.9f, 0.0f, 0);
    run_ms(400);
    CHECK_INT(a->screen, ST_OVER);
    CHECK_INT(a->jets, 0);
}

static void test_screens(void)
{
    boot_fresh();
    SubApp *a = sub_test_app();
    start_play();

    /* showcase scene: trains, sign, barrier, coin arc, magnet + timers */
    a->lane = 0; a->lane_x = 0.0f;
    sub_test_set_stats(1240, 37);
    a->magnet_t = 0.0f;
    a->double_t = 2.6f;
    a->hint_t = 0.0f;
    sub_test_spawn(ENT_TRAIN, -1, 3.2f, 8.0f, 0.0f, 0);
    sub_test_spawn(ENT_TRAIN, 1, 12.5f, 7.0f, 0.0f, 1);
    sub_test_spawn(ENT_SIGN, 1, 8.5f, 0.9f, 0.0f, 0);
    sub_test_spawn(ENT_MAGNET, 1, 2.2f, 0.9f, 0.0f, 0);
    sub_test_spawn(ENT_BARRIER, 0, 5.4f, 0.9f, 0.0f, 0);
    static const float ARC[5] = { 8.0f, 26.0f, 42.0f, 26.0f, 8.0f };
    for (int i = 0; i < 5; i++)
        sub_test_spawn(ENT_COIN, 0, 3.6f + (float)i * 0.9f, 0.4f, ARC[i], 0);
    g_now += 16;
    hb_raw_frame(NULL);
    shot("play");

    /* running with the tutorial hint */
    new_run();
    sub_test_set_stats(120, 3);
    run_ms(32);
    shot("play_hint");

    /* jump over a barrier */
    sub_test_clear_ents();
    sub_test_autospawn(0);
    a->lane = 0; a->lane_x = 0.0f;
    a->hint_t = 0.0f;
    a->jump_t = 0.52f;
    sub_test_spawn(ENT_BARRIER, 0, 0.45f, 0.9f, 0.0f, 0);
    g_now += 16;
    hb_raw_frame(NULL);
    shot("jump");

    /* roll under a sign */
    a->jump_t = 0.0f;
    a->roll_t = 0.36f;
    a->hint_t = 0.0f;
    sub_test_clear_ents();
    sub_test_spawn(ENT_SIGN, 0, 0.9f, 0.9f, 0.0f, 1);
    g_now += 16;
    hb_raw_frame(NULL);
    shot("roll");

    /* pause overlay */
    sub_test_clear_ents();
    sub_test_spawn(ENT_TRAIN, -1, 4.5f, 8.0f, 0.0f, 2);
    g_now += 16;
    hb_raw_frame(NULL);
    tap_at(218, 18);
    shot("pause");

    /* game over with a new best */
    tap_at(120, 217);                    /* resume */
    sub_test_clear_ents();
    sub_test_autospawn(0);
    sub_test_set_stats(4321, 55);
    a->jump_t = 0.0f;
    a->roll_t = 0.0f;
    sub_test_spawn(ENT_BARRIER, 0, 0.7f, 0.9f, 0.0f, 0);
    run_ms(200);
    CHECK_INT(a->screen, ST_OVER);
    g_now += 16;
    hb_raw_frame(NULL);
    shot("over_new");
}

int main(void)
{
    test_boot();
    test_help_and_nav();
    test_controls();
    test_obstacles();
    test_coins_and_pickups();
    test_spawner();
    test_save_and_reboot();
    test_shop();
    test_hoverboard();
    test_jetpack();
    test_screens();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
