/*
 * host_test.c - Tiny Tower (fan clone) host test harness.
 * Builds against the host SDK stubs, injects touch frames and checks rules,
 * elevator, scrolling, save/load, drawing, and a bot run to the full tower.
 *
 *   gcc -std=gnu11 -O1 -Wall -Wextra -I extra_apps/tinytower/host -I extra_apps/tinytower \
 *       extra_apps/tinytower/host/host_test.c extra_apps/tinytower/tinytower.c \
 *       extra_apps/tinytower/game.c extra_apps/tinytower/draw.c extra_apps/tinytower/sfx.c \
 *       -o /tmp/tt_host_test && /tmp/tt_host_test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "game.h"
#include "draw.h"
#include "sfx.h"

/* ---------- host framebuffer and SDK stubs ---------- */
static uint32_t g_fb[240 * 432];

uint32_t *hb_raw_fb(void) { return g_fb; }

static uint32_t g_now = 700000;
uint32_t hb_time_uptime_ms(void) { return g_now; }

static uint8_t g_save[SAVE_BYTES];
static int g_save_ok, g_save_writes, g_mkdir_calls, g_save_fail;
static uint32_t g_save_size = SAVE_BYTES;
static int g_wav_writes, g_wav_ok, g_sfx_plays;
static uint32_t g_wav_size[SFX_COUNT];
static const char *const WAV_NAMES[SFX_COUNT] = {
    DATA_DIR "/sell.wav", DATA_DIR "/stock.wav", DATA_DIR "/build.wav",
    DATA_DIR "/ding.wav", DATA_DIR "/movein.wav", DATA_DIR "/deny.wav",
};
static char g_last_wav[64];
static uint32_t g_last_volume;

static int wav_id(const char *path)
{
    for (int i = 0; i < SFX_COUNT; i++) if (strcmp(path, WAV_NAMES[i]) == 0) return i;
    return -1;
}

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
    if (strcmp(path, SAVE_PATH) == 0 && g_save_ok) {
        uint32_t n = g_save_size < max_size ? g_save_size : max_size;
        if (n > SAVE_BYTES) n = SAVE_BYTES;
        memcpy(buf, g_save, n);
        return n;
    }
    return 0;
}

bool hb_audio_play_wav_main(const char *path, uint32_t volume)
{
    g_sfx_plays++;
    g_last_volume = volume;
    snprintf(g_last_wav, sizeof g_last_wav, "%s", path);
    return true;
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

/* drag from y0 to y1 in a few steps (keeps the finger down, then releases) */
static void drag(int x, int y0, int y1)
{
    frame_ms(16, 1, x, y0);
    for (int i = 1; i <= 4; i++) frame_ms(16, 1, x, y0 + (y1 - y0) * i / 4);
    frame_ms(16, 0, x, y1);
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
    g_last_volume = 0;
    memset(g_save, 0, sizeof g_save);
    memset(g_fb, 0, sizeof g_fb);
}

static void boot(void)
{
    hb_raw_init(240, 432);
    hb_raw_frame(0);                     /* NULL touch is accepted */
}

/* a fresh device with the app on its title screen, then start play */
static void fresh_play(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
}

static int floor_y(int f) { return floor_screen_top(&g_game, f) + 20; }

static void tap_floor(int f) { tap(ROOM_CX, floor_y(f)); }

static void tap50(int x, int y) { frame_ms(50, 1, x, y); frame_ms(50, 0, x, y); }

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

static uint32_t px(int x, int y) { return g_fb[y * 240 + x] & 0xffffffu; }

static int active_popups(void)
{
    int n = 0;
    for (int i = 0; i < POPUP_N; i++) if (g_game.popups[i].active) n++;
    return n;
}

static const Popup *find_popup(const char *text)
{
    for (int i = 0; i < POPUP_N; i++)
        if (g_game.popups[i].active && strcmp(g_game.popups[i].text, text) == 0) return &g_game.popups[i];
    return NULL;
}

static uint8_t save_check_ref(const uint8_t *b)
{
    uint32_t s = 0x3cu;
    for (int i = 0; i < SAVE_BYTES - 1; i++) s += b[i];
    s ^= s >> 7;
    return (uint8_t)((s ^ 0xa5u) & 0xffu);
}

static uint32_t le32(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

/* ============================ rules and tables ============================ */
static void test_rules(void)
{
    CHECK_INT(floor_kind(0), FT_NONE);
    CHECK_INT(floor_kind(1), FT_LOBBY);
    CHECK_INT(floor_kind(2), FT_SHOP);
    CHECK_INT(floor_kind(3), FT_APT);
    CHECK_INT(floor_kind(4), FT_SHOP);
    CHECK_INT(floor_kind(15), FT_APT);
    CHECK_INT(floor_kind(16), FT_SHOP);
    CHECK_INT(floor_kind(17), FT_NONE);

    CHECK_STR(shop_name(2), "TACOS");
    CHECK_STR(shop_name(4), "BOOKS");
    CHECK_STR(shop_name(6), "GAMES");
    CHECK_STR(shop_name(8), "PIZZA");
    CHECK_STR(shop_name(10), "FLOWERS");
    CHECK_STR(shop_name(12), "MUSIC");
    CHECK_STR(shop_name(14), "TACOS");
    CHECK_STR(shop_name(16), "BOOKS");
    CHECK_INT(shop_index(2), 0);
    CHECK_INT(shop_index(14), 0);

    CHECK_INT(floor_price(2), 6);
    CHECK_INT(floor_price(4), 10);
    CHECK_INT(floor_price(6), 14);
    CHECK_INT(floor_price(8), 18);
    CHECK_INT(floor_price(16), 34);
    CHECK_INT(floor_cost(2), 25);
    CHECK_INT(floor_cost(3), 37);
    CHECK_INT(floor_cost(4), 73);
    CHECK_INT(floor_cost(5), 133);
    CHECK_INT(floor_cost(16), 2377);
    for (int f = 4; f <= MAX_FLOORS; f++) CHECK(floor_cost(f) > floor_cost(f - 1));
    for (int f = 4; f <= MAX_FLOORS; f += 2) CHECK(floor_price(f) > floor_price(f - 2));

    CHECK_INT(apt_count(2), 0);
    CHECK_INT(apt_count(3), 1);
    CHECK_INT(apt_count(4), 1);
    CHECK_INT(apt_count(5), 2);
    CHECK_INT(apt_count(16), 7);
}

/* ============================ boot and title ============================ */
static void test_boot_and_title(void)
{
    reset_sdk();
    boot();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.floors, 2);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.stock[2], STOCK_MAX);
    CHECK_INT(g_game.residents[3], 0);
    CHECK_INT(game_pop(&g_game), 0);
    CHECK_INT(g_game.scroll, 0);
    CHECK_INT(g_game.builds, 0);
    CHECK_INT(g_game.sales, 0);
    CHECK_INT(g_game.restocks, 0);
    CHECK_INT(g_mkdir_calls, 1);                    /* wav folder made on boot */
    CHECK_INT(g_wav_writes, SFX_COUNT);             /* 6 effects copied on first launch */
    CHECK_INT(g_sfx_plays, 0);
    CHECK_INT(g_save_writes, 0);                    /* nothing saved from the title screen */
    CHECK_INT(g_save_ok, 0);

    /* title screen: sky at the top left, animated clouds */
    uint32_t h0 = fb_hash();
    CHECK(h0 != 0);
    CHECK_INT(px(0, 0), 0x2b62c4);
    uint32_t copy[240 * 432];
    memcpy(copy, g_fb, sizeof copy);
    idle(64);
    CHECK(fb_differs_from(copy));

    /* title just runs the clock: no timers, no saves */
    idle(6000);
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_save_writes, 0);
    CHECK_INT(g_game.sales, 0);

    /* a tap starts play, and the frame shows the HUD */
    tap(120, 100);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.floors, 2);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(px(2, 2), 0x141c2e);
    CHECK_INT(px(2, 405), 0x141c2e);
    CHECK_INT(g_save_writes, 0);

    /* the tap that starts play does not also work a floor under it */
    reset_sdk();
    boot();
    int site_y = floor_screen_top(&g_game, 3) + 20;
    CHECK_INT(site_y, 280);
    frame_ms(16, 1, ROOM_CX, site_y);
    CHECK_INT(g_game.state, G_PLAY);
    frame_ms(16, 0, ROOM_CX, site_y);
    CHECK_INT(g_game.floors, 2);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.builds, 0);
    CHECK_INT(active_popups(), 0);

    /* the second launch does not copy the wav files again */
    g_wav_writes = 0;
    g_mkdir_calls = 0;
    boot();
    CHECK_INT(g_wav_writes, 0);
    CHECK_INT(g_mkdir_calls, 1);
    CHECK_INT(g_game.state, G_TITLE);
}

/* ============================ shop taps ============================ */
static void test_shop_taps(void)
{
    fresh_play();
    CHECK_INT(g_game.state, G_PLAY);

    /* a tap on the shop sells one unit: +6 coins */
    tap_floor(2);
    CHECK_INT(g_game.coins, 6);
    CHECK_INT(g_game.stock[2], 2);
    CHECK_INT(g_game.sales, 1);
    CHECK_STR(g_last_wav, DATA_DIR "/sell.wav");
    const Popup *p = find_popup("+6");
    CHECK(p != NULL && p->floor == 2 && p->col == POP_GOLD);
    CHECK(g_game.flash_ms[2] > 0 && g_game.flash_ms[2] <= FLASH_MS);
    CHECK_INT(g_game.dirty, 1);

    /* a second tap right away is inside the tap gate: nothing happens */
    tap_floor(2);
    CHECK_INT(g_game.coins, 6);
    CHECK_INT(g_game.sales, 1);
    CHECK_INT(g_game.stock[2], 2);

    /* after the gate opens a tap sells another unit */
    idle(160);
    tap_floor(2);
    CHECK_INT(g_game.coins, 12);
    CHECK_INT(g_game.stock[2], 1);
    CHECK_INT(g_game.sales, 2);

    idle(200);
    tap_floor(2);
    CHECK_INT(g_game.coins, 18);
    CHECK_INT(g_game.stock[2], 0);
    CHECK_INT(g_game.sales, 3);

    /* an empty shop: a tap restocks it, no coins, no sale */
    idle(200);
    tap_floor(2);
    CHECK_INT(g_game.stock[2], STOCK_MAX);
    CHECK_INT(g_game.coins, 18);
    CHECK_INT(g_game.sales, 3);
    CHECK_INT(g_game.restocks, 1);
    CHECK_STR(g_last_wav, DATA_DIR "/stock.wav");
    p = find_popup("STOCKED");
    CHECK(p != NULL && p->floor == 2 && p->col == POP_WHITE);
    CHECK(g_game.flash_ms[2] > 0);

    /* the tap gate is not used up by a restock: selling works next */
    idle(200);
    tap_floor(2);
    CHECK_INT(g_game.coins, 24);
    CHECK_INT(g_game.stock[2], 2);
    CHECK_INT(g_game.sales, 4);

    /* the tap gate is also not used up by a missed tap on the lobby */
    idle(200);
    int plays = g_sfx_plays;
    tap_floor(1);
    p = find_popup("LOBBY");
    CHECK(p != NULL && p->floor == 1 && p->col == POP_WHITE);
    CHECK_INT(g_sfx_plays, plays);
    CHECK_INT(g_game.coins, 24);

    /* taps outside a room do nothing: shaft, HUD, bottom bar */
    for (int i = 0; i < POPUP_N; i++) g_game.popups[i].active = 0;
    tap(10, 380);
    tap(120, 10);
    tap(120, 410);
    CHECK_INT(active_popups(), 0);
    CHECK_INT(g_game.coins, 24);
    CHECK_INT(g_game.flash_ms[2], 0);

    /* an apartment that does not exist yet is just the site */
    /* (floor 3 is the blueprint: a tap with no coins asks for coins) */
    tap_floor(3);
    p = find_popup("NEED 37");
    CHECK(p != NULL);
    CHECK_INT(g_game.floors, 2);
}

static void test_autosell(void)
{
    fresh_play();
    /* the first automatic sale lands on time: one shop, one unit, +6 */
    uint32_t left = g_game.sell_ms;
    CHECK(left > 2900 && left <= AUTOS_MS);
    idle((int)left - 16);
    CHECK_INT(g_game.sales, 0);
    CHECK_INT(g_game.coins, 0);
    idle(16);
    CHECK_INT(g_game.sales, 1);
    CHECK_INT(g_game.coins, 6);
    CHECK_INT(g_game.stock[2], 2);
    CHECK_STR(g_last_wav, DATA_DIR "/sell.wav");
    CHECK(find_popup("+6") != NULL);
    CHECK(g_game.flash_ms[2] > 0);

    /* another full period: one more unit */
    idle(AUTOS_MS);
    CHECK_INT(g_game.sales, 2);
    CHECK_INT(g_game.stock[2], 1);
    CHECK_INT(g_game.coins, 12);

    /* the shelf runs dry and stays dry */
    idle(AUTOS_MS);
    CHECK_INT(g_game.sales, 3);
    CHECK_INT(g_game.stock[2], 0);
    idle(AUTOS_MS * 3);
    CHECK_INT(g_game.sales, 3);
    CHECK_INT(g_game.coins, 18);

    /* every stocked shop sells one unit on each tick, each at its own price */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.floors = 6;
    for (int f = 1; f <= MAX_FLOORS; f++) { g_game.stock[f] = 0; g_game.residents[f] = 0; }
    g_game.stock[2] = 2;
    g_game.stock[4] = 3;
    g_game.stock[6] = 1;
    g_game.coins = 0;
    g_game.sales = 0;
    g_game.sell_ms = AUTOS_MS;
    idle(AUTOS_MS);
    CHECK_INT(g_game.stock[2], 1);
    CHECK_INT(g_game.stock[4], 2);
    CHECK_INT(g_game.stock[6], 0);
    CHECK_INT(g_game.coins, 6 + 10 + 14);
    CHECK_INT(g_game.sales, 3);
    CHECK(find_popup("+6") != NULL && find_popup("+10") != NULL && find_popup("+14") != NULL);
    idle(AUTOS_MS);
    CHECK_INT(g_game.stock[2], 0);
    CHECK_INT(g_game.stock[4], 1);
    CHECK_INT(g_game.coins, 30 + 16);
    CHECK_INT(g_game.sales, 5);
    idle(AUTOS_MS);
    CHECK_INT(g_game.stock[4], 0);
    CHECK_INT(g_game.coins, 30 + 16 + 10);
    CHECK_INT(g_game.sales, 6);
    idle(AUTOS_MS);
    CHECK_INT(g_game.coins, 30 + 16 + 10);
    CHECK_INT(g_game.sales, 6);
}

/* ============================ building and neighbors ============================ */
static void test_building(void)
{
    fresh_play();
    g_game.sell_ms = 1000000;                       /* keep automatic sales out of the exact counts */
    /* not enough coins: red NEED popup, buzz, flash, nothing built, no save */
    tap_floor(3);
    const Popup *p = find_popup("NEED 37");
    CHECK(p != NULL && p->col == POP_RED && p->floor == 3);
    CHECK_STR(g_last_wav, DATA_DIR "/deny.wav");
    CHECK(g_game.flash_ms[3] > 0);
    CHECK_INT(g_game.floors, 2);
    CHECK_INT(g_game.builds, 0);
    CHECK_INT(g_save_writes, 0);

    g_game.coins = 36;
    idle(FLASH_MS);
    tap_floor(3);
    CHECK_INT(g_game.floors, 2);
    CHECK_INT(g_game.coins, 36);
    CHECK_INT(g_game.builds, 0);

    /* exactly the cost: floor 3 (an apartment) is built, coins are spent, saved */
    g_game.coins = 37;
    idle(FLASH_MS);
    tap_floor(3);
    CHECK_INT(g_game.floors, 3);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.builds, 1);
    CHECK_INT(g_game.stock[3], 0);
    CHECK_INT(g_game.residents[3], 0);
    p = find_popup("NEW FLOOR");
    CHECK(p != NULL && p->col == POP_GOLD && p->floor == 3);
    CHECK_STR(g_last_wav, DATA_DIR "/build.wav");
    CHECK(g_game.flash_ms[3] > 0);
    CHECK_INT(g_save_writes, 1);
    CHECK_INT(g_save[0], 'T');
    CHECK_INT(g_save[1], 'T');
    CHECK_INT(g_save[2], 1);
    CHECK_INT(g_save[3], 3);
    CHECK_INT((int)le32(&g_save[4]), 0);
    CHECK_INT(g_save[16], save_check_ref(g_save));
    CHECK_INT(g_game.dirty, 0);
    CHECK_INT(g_game.scroll, 0);                    /* tower still fits on screen */

    /* the next floor is a shop: it opens with a full shelf */
    g_game.coins = 72;
    idle(FLASH_MS);
    tap_floor(4);
    CHECK_INT(g_game.floors, 3);
    CHECK_INT(g_game.builds, 1);
    g_game.coins = 73;
    tap_floor(4);
    CHECK_INT(g_game.floors, 4);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.builds, 2);
    CHECK_INT(g_game.stock[4], STOCK_MAX);
    CHECK_INT(g_save_writes, 2);
    CHECK_INT(g_save[3], 4);
    CHECK_INT(g_save[16], save_check_ref(g_save));

    /* a new neighbor moves into the first apartment with room, every MOVEIN_MS */
    uint32_t left = g_game.movein_ms;
    CHECK(left > 11000 && left <= MOVEIN_MS);
    int plays = g_sfx_plays;
    idle((int)left - 16);
    CHECK_INT(g_game.residents[3], 0);
    idle(16);
    CHECK_INT(g_game.residents[3], 1);
    CHECK_INT(game_pop(&g_game), 1);
    p = find_popup("POP +1");
    CHECK(p != NULL && p->floor == 3 && p->col == POP_GOLD);
    CHECK_STR(g_last_wav, DATA_DIR "/movein.wav");
    CHECK(g_sfx_plays > plays);
    CHECK(g_game.flash_ms[3] > 0);
    CHECK_INT(g_save_writes, 3);                    /* throttled save lands at once: 12 s passed */

    /* the apartment holds two neighbors, then it is full */
    idle(MOVEIN_MS);
    CHECK_INT(g_game.residents[3], 2);
    CHECK_INT(game_pop(&g_game), 2);
    idle(MOVEIN_MS * 3);
    CHECK_INT(g_game.residents[3], 2);
    CHECK_INT(game_pop(&g_game), 2);

    /* a second apartment opens: the next neighbor goes there, not the full one */
    g_game.coins = floor_cost(5);
    tap_floor(5);
    CHECK_INT(g_game.floors, 5);
    CHECK_INT(floor_kind(5), FT_APT);
    CHECK_INT(g_game.residents[5], 0);
    idle(MOVEIN_MS);
    CHECK_INT(g_game.residents[3], 2);
    CHECK_INT(g_game.residents[5], 1);
    CHECK_INT(game_pop(&g_game), 3);
    idle(MOVEIN_MS);
    CHECK_INT(g_game.residents[5], 2);
    CHECK_INT(game_pop(&g_game), 4);
    idle(MOVEIN_MS * 2);
    CHECK_INT(game_pop(&g_game), 4);                /* tower is full: no more neighbors */

    /* tapping an apartment and the lobby only shows a label */
    idle(FLASH_MS);
    tap_floor(5);
    p = find_popup("2/2 HOME");
    CHECK(p != NULL && p->floor == 5 && p->col == POP_WHITE);
    tap_floor(1);
    CHECK(find_popup("LOBBY") != NULL);
}

/* ============================ elevator ============================ */
static int run_until_pause(int max_frames)
{
    for (int i = 0; i < max_frames; i++) {
        frame_ms(16, 0, 0, 0);
        if (g_game.elev_pause > 0) return i + 1;
    }
    return -1;
}

static void test_elevator(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.floors = 5;                              /* 2,4 shops; 3,5 apartments */
    for (int f = 1; f <= MAX_FLOORS; f++) { g_game.stock[f] = 0; g_game.residents[f] = 0; g_game.flash_ms[f] = 0; }
    g_game.stock[2] = 3;
    g_game.stock[4] = 3;
    g_game.residents[3] = 1;
    g_game.coins = 0;
    g_game.sales = 0;
    g_game.rng = 12345;

    /* car at floor 2 heading for the apartment on floor 3: a neighbor boards */
    g_game.elev_y16 = 2 << 16;
    g_game.elev_to = 3;
    g_game.elev_pause = 0;
    frame_ms(16, 0, 0, 0);
    CHECK(g_game.elev_y16 > (2 << 16));             /* moving up */
    int n = run_until_pause(400);
    CHECK(n > 0 && n < 200);
    CHECK_INT(g_game.elev_y16, 3 << 16);
    CHECK_INT(g_game.elev_pause, ELEV_PAUSE_MS);
    CHECK_INT(g_game.elev_pass, 1);                 /* boarded */
    CHECK_STR(g_last_wav, DATA_DIR "/ding.wav");

    /* doors close: a passenger always heads for a shop floor (even) */
    idle(ELEV_PAUSE_MS);
    int target = g_game.elev_to;
    CHECK(target == 2 || target == 4);
    CHECK(g_game.elev_pause == 0);
    /* the car arrives, the passenger steps out, and the shop makes a sale */
    int coins0 = g_game.coins, sales0 = g_game.sales;
    n = run_until_pause(1500);
    CHECK(n > 0);
    CHECK_INT(g_game.elev_y16, target << 16);
    CHECK_INT(g_game.elev_pass, 0);
    CHECK_INT(g_game.stock[target], 2);
    CHECK_INT(g_game.coins - coins0, floor_price(target));
    CHECK_INT(g_game.sales - sales0, 1);
    CHECK_STR(g_last_wav, DATA_DIR "/sell.wav");
    CHECK(g_game.flash_ms[target] == FLASH_MS || g_game.flash_ms[target] > 0);

    /* a passenger who steps out at an empty shop finds nothing to buy */
    for (int f = 1; f <= MAX_FLOORS; f++) { g_game.stock[f] = 0; g_game.flash_ms[f] = 0; }
    for (int i = 0; i < POPUP_N; i++) g_game.popups[i].active = 0;
    g_game.residents[5] = 2;
    coins0 = g_game.coins;
    sales0 = g_game.sales;
    g_game.elev_y16 = 2 << 16;
    g_game.elev_to = 5;
    g_game.elev_pause = 0;
    g_game.elev_pass = 0;
    n = run_until_pause(900);
    CHECK(n > 0);
    CHECK_INT(g_game.elev_pass, 1);                 /* boarded on floor 5 */
    idle(ELEV_PAUSE_MS);
    target = g_game.elev_to;
    CHECK(target == 2 || target == 4);
    n = run_until_pause(1500);
    CHECK(n > 0);
    CHECK_INT(g_game.elev_pass, 0);
    CHECK_INT(g_game.coins, coins0);
    CHECK_INT(g_game.sales, sales0);
    const Popup *p = find_popup("SOLD OUT");
    CHECK(p != NULL && p->floor == target && p->col == POP_RED);

    /* nobody lives on floor 3: the car stops there but no one boards */
    g_game.residents[3] = 0;
    g_game.residents[5] = 0;
    g_game.elev_y16 = 2 << 16;
    g_game.elev_to = 3;
    g_game.elev_pause = 0;
    g_game.elev_pass = 0;
    n = run_until_pause(400);
    CHECK(n > 0);
    CHECK_INT(g_game.elev_pass, 0);

    /* an empty car drifting by can pick the lobby as its next stop */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.floors = 3;                              /* lobby, TACOS 2, apartment 3 */
    for (int f = 1; f <= MAX_FLOORS; f++) { g_game.stock[f] = 0; g_game.residents[f] = 0; }
    g_game.residents[3] = 0;
    g_game.elev_y16 = 2 << 16;                      /* car waits on floor 2, doors open */
    g_game.elev_to = 2;
    g_game.elev_pause = 16;
    g_game.elev_pass = 0;
    g_game.rng = 2;                                 /* first draw is even: floor 2 -> lobby 1 */
    frame_ms(16, 0, 0, 0);
    CHECK_INT(g_game.elev_to, 1);
    n = run_until_pause(400);
    CHECK(n > 0);
    CHECK_INT(g_game.elev_y16, 1 << 16);
    CHECK_INT(g_game.elev_pass, 0);
    CHECK_INT(g_game.elev_pause, ELEV_PAUSE_MS);
    for (int i = 0; i < POPUP_N; i++) g_game.popups[i].active = 0;
    idle(ELEV_PAUSE_MS);
    CHECK(g_game.elev_to >= 2 && g_game.elev_to <= 3);   /* next pick leaves the lobby */

    /* a long tour: the car stays inside the tower, targets change, and the
       coin total always equals the stock that was sold, priced per shop */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.floors = 8;                              /* shops 2,4,6,8; apartments 3,5,7 */
    for (int f = 1; f <= MAX_FLOORS; f++) { g_game.stock[f] = 0; g_game.residents[f] = 0; }
    int start_stock[9];
    for (int f = 0; f <= 8; f++) start_stock[f] = 0;
    for (int f = 2; f <= 8; f += 2) { g_game.stock[f] = 3; start_stock[f] = 3; }
    g_game.residents[3] = 2;
    g_game.residents[5] = 1;
    g_game.coins = 0;
    g_game.sales = 0;
    g_game.sell_ms = 1000000;                       /* keep automatic sales out of this test */
    g_game.rng = 777;
    int bad = 0, pauses = 0, exits = 0, boarded = 0, saw_lobby = 0, saw_shop = 0, saw_apt = 0;
    int last_pass = 0;
    for (int i = 0; i < 3000; i++) {
        frame_ms(16, 0, 0, 0);
        if (g_game.elev_y16 < (1 << 16) || g_game.elev_y16 > (g_game.floors << 16)) bad++;
        if (g_game.elev_to < 1 || g_game.elev_to > g_game.floors) bad++;
        if (g_game.elev_pass < 0 || g_game.elev_pass > 2) bad++;
        if (g_game.elev_pause == ELEV_PAUSE_MS) {
            pauses++;
            if (last_pass > 0) {
                exits++;
                if (floor_kind(g_game.elev_to) != FT_SHOP) bad++;
            }
            if (last_pass == 0 && g_game.elev_pass > 0) {
                boarded++;
                if (floor_kind(g_game.elev_to) != FT_APT) bad++;
            }
            {
                int k = floor_kind(g_game.elev_to);
                if (k == FT_LOBBY) saw_lobby++;
                else if (k == FT_SHOP) saw_shop++;
                else if (k == FT_APT) saw_apt++;
            }
        }
        last_pass = g_game.elev_pass;
    }
    CHECK_INT(bad, 0);
    CHECK(pauses > 20);
    CHECK(exits > 3);
    CHECK(boarded > 3);
    CHECK(saw_shop > 0 && saw_apt > 0);             /* random stops reach both kinds */
    (void)saw_lobby;
    int sold_total = 0;
    long expect_coins = 0;
    for (int f = 2; f <= 8; f += 2) {
        int sold = start_stock[f] - g_game.stock[f];
        CHECK(sold >= 0);
        sold_total += sold;
        expect_coins += (long)sold * floor_price(f);
    }
    CHECK(g_game.sales > 3);
    CHECK_INT(g_game.sales, sold_total);
    CHECK_INT(g_game.coins, expect_coins);
    CHECK_INT(g_game.elev_pass, last_pass);
    for (int f = 3; f <= 8; f += 2) CHECK(g_game.residents[f] <= APT_CAP);
}

/* ============================ scrolling and drags ============================ */
static void test_scrolling(void)
{
    reset_sdk();
    boot();
    tap(120, 100);
    CHECK_INT(tower_max_scroll(&g_game), 0);        /* a small tower cannot scroll */
    drag(120, 300, 180);
    CHECK_INT(g_game.scroll, 0);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.sales, 0);

    /* ten floors: the view scrolls up and down, clamped at both ends */
    g_game.floors = 10;
    for (int f = 1; f <= MAX_FLOORS; f++) { g_game.stock[f] = 0; g_game.residents[f] = 0; g_game.flash_ms[f] = 0; }
    for (int f = 2; f <= 10; f += 2) g_game.stock[f] = 3;
    for (int f = 3; f <= 9; f += 2) g_game.residents[f] = 2;
    g_game.sell_ms = 1000000;
    int ms = tower_max_scroll(&g_game);
    CHECK_INT(ms, 138);
    g_game.scroll = 0;
    drag(120, 300, 220);                            /* finger up: look higher */
    CHECK_INT(g_game.scroll, 80);
    drag(120, 300, 150);                            /* past the top: clamps */
    CHECK_INT(g_game.scroll, ms);
    drag(120, 120, 320);                            /* past the base: clamps to 0 */
    CHECK_INT(g_game.scroll, 0);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.sales, 0);

    /* a drag that starts on a shop does not sell anything */
    int y2 = floor_y(2);
    drag(ROOM_CX, y2, y2 - 30);
    CHECK(g_game.scroll > 0);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.sales, 0);
    CHECK_INT(g_game.stock[2], 3);
    g_game.scroll = 0;

    /* a tiny hand wobble still counts as a tap on the shop */
    frame_ms(16, 1, ROOM_CX, y2);
    frame_ms(16, 1, ROOM_CX, y2 + 4);
    frame_ms(16, 0, ROOM_CX, y2 + 4);
    CHECK_INT(g_game.coins, 6);
    CHECK_INT(g_game.sales, 1);
    CHECK_INT(g_game.stock[2], 2);
    CHECK_INT(g_game.scroll, 0);

    /* with the view scrolled, taps hit the floor under the finger */
    idle(200);                                      /* let the tap gate open */
    g_game.coins = 0;
    g_game.sales = 0;
    g_game.scroll = ms;
    int y10 = floor_screen_top(&g_game, 10) + 20;
    CHECK_INT(y10, 96);                             /* floor 10 = FLOWERS, price 22 */
    tap(ROOM_CX, y10);
    CHECK_INT(g_game.coins, 22);
    CHECK_INT(g_game.sales, 1);
    CHECK_INT(g_game.stock[10], 2);
    idle(200);
    int y9 = floor_screen_top(&g_game, 9) + 20;
    CHECK_INT(y9, 142);
    tap(ROOM_CX, y9);
    CHECK(find_popup("2/2 HOME") != NULL);
    CHECK_INT(g_game.coins, 22);

    /* a long press without moving is still a tap */
    idle(200);
    int y8 = floor_screen_top(&g_game, 8) + 20;     /* PIZZA, price 18 */
    frame_ms(16, 1, ROOM_CX, y8);
    idle(300);                                      /* hold, no movement */
    frame_ms(16, 0, ROOM_CX, y8);
    CHECK_INT(g_game.coins, 22 + 18);
    CHECK_INT(g_game.stock[8], 2);

    /* building scrolls the view so the new top always shows, up to floor 16 */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    g_game.coins = 100000;
    for (int f = 3; f <= 16; f++) {
        int y = floor_screen_top(&g_game, f) + 20;
        CHECK(y >= VIEW_Y0 && y < VIEW_BOTTOM);
        tap(ROOM_CX, y);
        CHECK_INT(g_game.floors, f);
        CHECK_INT(g_game.scroll, tower_max_scroll(&g_game));
    }
    CHECK_INT(g_game.floors, 16);
    CHECK_INT(g_game.scroll, 16 * 46 - (VIEW_BOTTOM - VIEW_Y0));
    CHECK_INT(g_game.scroll, 368);
    CHECK_INT(g_game.builds, 14);
    CHECK_INT(g_game.builds, MAX_FLOORS - START_FLOORS);

    /* the full tower has no blueprint: taps above the top floor do nothing */
    idle(200);
    CHECK_INT(g_game.stock[16], STOCK_MAX);         /* floor 16 is a shop (BOOKS, 34) */
    tap(ROOM_CX, floor_screen_top(&g_game, 16) + 20);
    CHECK_INT(g_game.stock[16], STOCK_MAX - 1);
    int coins_before_top = g_game.coins;
    tap(ROOM_CX, 32);                               /* just below the HUD: no floor there */
    tap(ROOM_CX, 34);
    CHECK_INT(g_game.floors, 16);
    CHECK_INT(g_game.builds, 14);
    CHECK(g_game.coins >= coins_before_top);
}

/* ============================ save and load ============================ */
static void check_default_tower(void)
{
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.floors, START_FLOORS);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_game.stock[2], STOCK_MAX);
    CHECK_INT(g_game.stock[4], 0);
    CHECK_INT(g_game.residents[3], 0);
    CHECK_INT(game_pop(&g_game), 0);
}

static void test_save_load(void)
{
    reset_sdk();
    boot();
    CHECK_INT(g_save_writes, 0);
    idle(6000);                                     /* the title screen never saves */
    CHECK_INT(g_save_writes, 0);

    tap(120, 100);
    g_game.sell_ms = 1000000;                       /* park the timers for exact numbers */
    g_game.movein_ms = 1000000;
    g_game.elev_pause = 100000000;                  /* hold the elevator still too */
    g_game.coins = 100;
    tap_floor(3);                                   /* apartment 3: 100-37 = 63, saved at once */
    CHECK_INT(g_save_writes, 1);
    CHECK_INT(g_game.coins, 63);
    g_game.coins = 500;
    tap_floor(4);                                   /* shop 4: 500-73 = 427, saved at once */
    CHECK_INT(g_save_writes, 2);
    CHECK_INT(g_game.coins, 427);
    idle(200);
    tap_floor(2);                                   /* one manual sale: +6 -> 433, shelf 2 */
    CHECK_INT(g_game.coins, 433);
    CHECK_INT(g_game.stock[2], 2);
    g_game.residents[3] = 1;
    g_game.stock[4] = 1;
    g_game.dirty = 1;
    int w = g_save_writes;
    idle(1000);
    CHECK_INT(g_save_writes, w);                    /* throttled: not yet */
    idle(SAVE_EVERY_MS);
    CHECK_INT(g_save_writes, w + 1);                /* written once the timer allows */
    CHECK_INT(g_game.dirty, 0);

    /* file layout: magic, version, floors, coins, stock bits, resident bits, checksum */
    uint8_t good[SAVE_BYTES];
    memcpy(good, g_save, SAVE_BYTES);
    CHECK_INT(good[0], 'T');
    CHECK_INT(good[1], 'T');
    CHECK_INT(good[2], 1);
    CHECK_INT(good[3], 4);
    CHECK_INT((int)le32(&good[4]), 433);
    CHECK_INT((int)le32(&good[8]), (2 << 2) | (1 << 6));   /* floor 2: 2, floor 4: 1 (2 bits per floor) */
    CHECK_INT((int)le32(&good[12]), 1 << 4);        /* floor 3: 1 resident */
    CHECK_INT(good[16], save_check_ref(good));

    /* reboot: the tower comes back on the title screen */
    boot();
    CHECK_INT(g_game.state, G_TITLE);
    CHECK_INT(g_game.floors, 4);
    CHECK_INT(g_game.coins, 433);
    CHECK_INT(g_game.stock[2], 2);
    CHECK_INT(g_game.stock[4], 1);
    CHECK_INT(g_game.residents[3], 1);
    CHECK_INT(game_pop(&g_game), 1);
    CHECK_INT(g_game.scroll, 0);
    CHECK_INT(g_save_writes, w + 1);                /* loading does not write */
    tap(120, 100);
    CHECK_INT(g_game.state, G_PLAY);
    CHECK_INT(g_game.coins, 433);
    CHECK_INT(g_game.stock[2], 2);

    /* a write failure keeps the tower playable and marks it dirty for a retry */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    g_game.coins = 37;
    g_save_fail = 1;
    tap_floor(3);
    CHECK_INT(g_game.floors, 3);
    CHECK_INT(g_game.coins, 0);
    CHECK_INT(g_save_writes, 0);
    CHECK_INT(g_game.dirty, 1);                     /* still needs a save */
    g_save_fail = 0;
    idle(SAVE_EVERY_MS);
    CHECK_INT(g_save_writes, 1);                    /* retried and written */
    CHECK_INT(g_game.dirty, 0);
    CHECK_INT(g_save[3], 3);

    /* a small change is batched: one save per SAVE_EVERY_MS, not per sale */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    g_game.coins = 37;
    tap_floor(3);                                   /* build: immediate save, w = 1 */
    CHECK_INT(g_save_writes, 1);
    idle(200);
    tap_floor(2);                                   /* sale: dirty */
    CHECK_INT(g_game.dirty, 1);
    idle(2200);
    CHECK_INT(g_save_writes, 1);                    /* not yet: under the period */
    idle(100);
    CHECK_INT(g_save_writes, 2);                    /* written after the period */
    CHECK_INT(g_game.dirty, 0);
    CHECK_INT((int)le32(&g_save[4]), 6);

    /* corrupt saves fall back to a fresh tower */
    reset_sdk();
    boot();
    memcpy(g_save, good, SAVE_BYTES);
    g_save_ok = 1;
    boot();
    CHECK_INT(g_game.floors, 4);
    CHECK_INT(g_game.coins, 433);

    memcpy(g_save, good, SAVE_BYTES);
    g_save[16] ^= 0x55;                             /* bad checksum */
    boot();
    check_default_tower();
    CHECK_INT(g_save_writes, 0);

    memcpy(g_save, good, SAVE_BYTES);
    g_save[0] = 'X';
    g_save[16] = save_check_ref(g_save);            /* bad magic, checksum fixed */
    boot();
    check_default_tower();

    memcpy(g_save, good, SAVE_BYTES);
    g_save[2] = 2;
    g_save[16] = save_check_ref(g_save);            /* unknown version */
    boot();
    check_default_tower();

    {
        static const int bf[3] = { 0, 1, 17 };
        for (int i = 0; i < 3; i++) {
            memcpy(g_save, good, SAVE_BYTES);
            g_save[3] = (uint8_t)bf[i];
            g_save[16] = save_check_ref(g_save);
            boot();
            check_default_tower();
        }
    }

    g_save_size = SAVE_BYTES - 1;                   /* short file */
    boot();
    check_default_tower();
    g_save_size = SAVE_BYTES;

    /* silly but checksum-valid values load safely */
    memcpy(g_save, good, SAVE_BYTES);
    g_save[4] = g_save[5] = g_save[6] = g_save[7] = 0xff;   /* huge coins */
    g_save[8] = (uint8_t)(g_save[8] | (3 << 4));    /* stock bits on apartment 3: ignored */
    g_save[12] = (uint8_t)(g_save[12] | (2 << 6));  /* resident bits on shop 4: ignored */
    g_save[16] = save_check_ref(g_save);
    boot();
    CHECK_INT(g_game.floors, 4);
    CHECK_INT(g_game.coins, COINS_MAX);
    CHECK_INT(g_game.stock[3], 0);
    CHECK_INT(g_game.residents[4], 0);
    CHECK_INT(g_game.residents[3], 1);
    CHECK_INT(game_pop(&g_game), 1);

    memcpy(g_save, good, SAVE_BYTES);
    g_save[12] = (uint8_t)(g_save[12] | (3 << 4));  /* 3 residents on a 2-room apartment */
    g_save[16] = save_check_ref(g_save);
    boot();
    CHECK_INT(g_game.residents[3], APT_CAP);
    CHECK_INT(game_pop(&g_game), APT_CAP);
}

/* ============================ popups and flashes ============================ */
static void test_popups_and_flash(void)
{
    fresh_play();
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    CHECK_INT(active_popups(), 0);
    tap_floor(2);
    const Popup *p = find_popup("+6");
    CHECK(p != NULL);
    CHECK(p->age_ms <= 32);
    CHECK(g_game.flash_ms[2] > 0);
    idle(400);
    CHECK(find_popup("+6") != NULL);
    CHECK_INT(g_game.flash_ms[2], 0);               /* the flash is shorter than the popup */
    idle(400);
    CHECK(find_popup("+6") == NULL);                /* gone after POPUP_MS */
    CHECK_INT(active_popups(), 0);
    CHECK_INT(g_game.sales, 1);

    /* the popup ring wraps and never shows more than POPUP_N at once */
    g_game.popup_next = 0;
    int base_popups = g_game.sales + g_game.restocks;
    for (int i = 0; i < 12; i++) {
        idle(200);
        tap_floor(2);
        if (g_game.stock[2] == 0) { idle(200); tap_floor(2); }
    }
    CHECK_INT(g_game.popup_next, (g_game.sales + g_game.restocks - base_popups) % POPUP_N);
    CHECK(g_game.sales + g_game.restocks - base_popups > POPUP_N);   /* the ring really wrapped */
    CHECK(active_popups() >= 1 && active_popups() <= POPUP_N);
    for (int i = 0; i < POPUP_N; i++) {
        Popup *q = &g_game.popups[i];
        if (q->active) {
            CHECK(q->floor >= 1 && q->floor <= MAX_FLOORS + 1);
            CHECK(q->col <= POP_RED);
            CHECK(q->text[0] != 0);
        }
    }

    /* a denied build shows the price that is missing */
    reset_sdk();
    boot();
    tap(120, 100);
    tap_floor(3);
    p = find_popup("NEED 37");
    CHECK(p != NULL && p->col == POP_RED && p->floor == 3);
    CHECK(g_game.flash_ms[3] > 0);
    idle(FLASH_MS);
    CHECK_INT(g_game.flash_ms[3], 0);
    idle(POPUP_MS);
    CHECK(find_popup("NEED 37") == NULL);
}

/* ============================ drawing ============================ */
static void test_drawing(void)
{
    reset_sdk();
    boot();
    idle(16);
    CHECK(fb_hash() != 0);
    CHECK_INT(px(0, 0), 0x2b62c4);                  /* title sky at the top left */
    CHECK(px(120, 40) != px(120, 90));

    /* the play scene: HUD, coin icon, shop sign, lobby, blueprint, sky */
    tap(120, 100);
    idle(16);
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    CHECK_INT(px(2, 2), 0x141c2e);                  /* HUD panel */
    CHECK_INT(px(2, 405), 0x141c2e);                /* bottom hint bar */
    CHECK_INT(px(14, 15), 0xffdf62);                /* coin icon in the HUD */
    CHECK_INT(px(0, 0), 0x141c2e);
    int yt2 = floor_screen_top(&g_game, 2);
    CHECK_INT(yt2, 306);
    CHECK_INT(px(120, yt2 + 5), 0xa83a1e);          /* TACOS sign plate */
    int yt1 = floor_screen_top(&g_game, 1);
    CHECK_INT(yt1, 352);
    CHECK_INT(px(120, yt1 + 20), 0x8a5a34);         /* lobby door */
    int yt3 = floor_screen_top(&g_game, 3);
    CHECK_INT(yt3, 260);
    CHECK_INT(px(40, yt3 + 10), 0x1c3252);          /* blueprint background */
    CHECK(px(5, yt3 - 10) != 0x1c3252);             /* sky shows above the tower */

    /* the scene moves: the elevator leaves the lobby once its doors close */
    uint32_t copy[240 * 432];
    memcpy(copy, g_fb, sizeof copy);
    idle(600);
    CHECK(fb_differs_from(copy));

    /* a sale flashes the room's border, an idle frame does not */
    tap_floor(2);
    CHECK_INT(px(100, yt2), 0xfff2b0);              /* flash border on the top edge */
    idle(FLASH_MS + 16);
    CHECK(px(100, yt2) != 0xfff2b0);

    /* an empty shop shows a blinking red hint */
    g_game.stock[2] = 0;
    int seen = 0;
    for (int i = 0; i < 40 && !seen; i++) {
        idle(16);
        if (((g_game.now_ms >> 8) & 1u) == 0) continue;
        int red = 0;
        for (int y = yt2 + 16; y < yt2 + 30; y++)
            for (int x = 100; x < 180; x++)
                if (px(x, y) == 0xff6a5a) red++;
        if (red > 0) seen = 1;
    }
    CHECK_INT(seen, 1);
    g_game.stock[2] = STOCK_MAX;
    idle(16);

    /* the blueprint changes when the coins are there for it */
    reset_sdk();
    boot();
    tap(120, 100);
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    g_game.coins = 0;
    idle(16);
    uint32_t hash_poor = fb_hash();
    g_game.coins = 37;
    idle(16);
    CHECK(fb_hash() != hash_poor);                  /* brighter blueprint when affordable */

    /* different floors draw differently (apartment vs shop) */
    tap_floor(3);
    g_game.coins = 500;
    tap_floor(4);
    idle(POPUP_MS);                                 /* let the NEW FLOOR pills fade */
    int yta = floor_screen_top(&g_game, 3);
    int yts = floor_screen_top(&g_game, 4);
    CHECK_INT(px(120, yta + 8), 0x22304a);          /* APT 3 plate */
    CHECK_INT(px(120, yts + 8), 0x2c4a8a);          /* BOOKS sign plate */
}

/* ============================ bot run to the full tower ============================ */
static void test_progression_bot(void)
{
    fresh_play();
    uint32_t t0 = g_game.now_ms;
    int steps = 0;
    while (g_game.floors < MAX_FLOORS && steps < 40000) {
        steps++;
        int nf = g_game.floors + 1;
        if (g_game.coins >= floor_cost(nf)) {
            tap50(ROOM_CX, floor_screen_top(&g_game, nf) + 20);
            CHECK_INT(g_game.floors, nf);
        } else {
            int sf = (g_game.floors % 2 == 0) ? g_game.floors : g_game.floors - 1;
            if (sf < 2) sf = 2;
            tap50(ROOM_CX, floor_screen_top(&g_game, sf) + 20);
            if (g_game.stock[sf] != 0) {
                frame_ms(50, 0, 0, 0);              /* let the tap gate open */
                frame_ms(50, 0, 0, 0);
            }
        }
    }
    uint32_t dt = g_game.now_ms - t0;
    printf("bot: full tower in %u ms (%d steps, coins %d, sales %d)\n", dt, steps, g_game.coins, g_game.sales);
    CHECK_INT(g_game.floors, MAX_FLOORS);
    CHECK_INT(g_game.builds, MAX_FLOORS - START_FLOORS);
    CHECK(dt > 20000u && dt < 900000u);
    CHECK(g_game.sales > 100);
    CHECK_INT(g_game.scroll, 368);
    CHECK(g_game.elev_y16 >= (1 << 16) && g_game.elev_y16 <= (MAX_FLOORS << 16));
    CHECK(g_game.elev_to >= 1 && g_game.elev_to <= MAX_FLOORS);
    for (int f = 2; f <= MAX_FLOORS; f += 2) CHECK(g_game.stock[f] <= STOCK_MAX);
    for (int f = 3; f <= MAX_FLOORS; f += 2) CHECK(g_game.residents[f] <= APT_CAP);
    CHECK(g_game.coins >= 0);

    /* the full tower keeps earning: keep tapping the top shop for a while */
    g_game.sell_ms = 1000000;
    int coins0 = g_game.coins;
    for (int i = 0; i < 10; i++) {
        tap(ROOM_CX, floor_screen_top(&g_game, 16) + 20);
        idle(200);
    }
    CHECK(g_game.coins > coins0);

    /* all 16 floors are really there */
    CHECK_INT(floor_kind(16), FT_SHOP);
    CHECK_INT(floor_kind(15), FT_APT);
    CHECK_INT(g_game.floors, 16);
}

/* ============================ screenshots ============================ */
static void shot(const char *name)
{
    char path[160];
    snprintf(path, sizeof path, "extra_apps/tinytower/build/shots/%s.ppm", name);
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
    g_game.sell_ms = 1000000;
    g_game.movein_ms = 1000000;
    idle(300);
    shot("02_start");

    g_game.coins = 50;
    idle(FLASH_MS + 16);
    tap_floor(3);                                    /* apartment 3 built: NEW FLOOR popup */
    shot("03_built");

    idle(900);
    g_game.coins = 500;
    tap_floor(4);                                    /* GAMES shop */
    idle(200);
    tap_floor(5);                                    /* apartment 5 */
    idle(200);
    g_game.residents[3] = 1;
    g_game.stock[2] = 1;
    g_game.stock[4] = 2;
    g_game.stock[6] = 3;
    idle(950);                                       /* let the build popups fade first */
    tap_floor(2);
    shot("04_sell");                                 /* +6 popup and flash on TACOS */

    idle(1200);
    g_game.floors = 10;
    g_game.coins = 1234;
    for (int f = 1; f <= 10; f++) {
        if (f % 2 == 0) { if (g_game.stock[f] < 2) g_game.stock[f] = 2; }
        else if (f >= 3 && g_game.residents[f] == 0) g_game.residents[f] = (f % 4 == 3) ? 2 : 1;
    }
    g_game.stock[6] = 3;
    g_game.stock[8] = 1;
    g_game.stock[10] = 0;                            /* empty FLOWERS shop: blink hint */
    g_game.scroll = tower_max_scroll(&g_game);
    g_game.elev_y16 = (7 << 16) + 30000;             /* car between floors 7 and 8 */
    g_game.elev_to = 9;
    g_game.elev_pause = 0;
    g_game.elev_pass = 1;
    idle(16);
    shot("05_tall");

    g_game.floors = 16;
    g_game.coins = 99999;
    for (int f = 11; f <= 16; f++) {
        if (f % 2 == 0) g_game.stock[f] = 3;
        else g_game.residents[f] = 2;
    }
    g_game.scroll = tower_max_scroll(&g_game);
    g_game.elev_y16 = 12 << 16;
    g_game.elev_to = 12;
    g_game.elev_pause = 400;                         /* doors open on floor 12 */
    g_game.elev_pass = 0;
    idle(16);
    shot("06_full");
}

int main(void)
{
    test_rules();
    test_boot_and_title();
    test_shop_taps();
    test_autosell();
    test_building();
    test_elevator();
    test_scrolling();
    test_save_load();
    test_popups_and_flash();
    test_drawing();
    test_progression_bot();
    mkdir("extra_apps/tinytower/build", 0777);
    mkdir("extra_apps/tinytower/build/shots", 0777);
    shots();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
