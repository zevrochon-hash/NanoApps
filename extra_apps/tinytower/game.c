/*
 * game.c - Tiny Tower (fan clone): rules, timers, elevator, touch and save.
 * Pure integer math; no dynamic memory.
 */
#include "hb_sdk.h"
#include "game.h"
#include "sfx.h"

Game g_game;

static const char *const SHOP_NAMES[SHOP_KINDS] = {
    "TACOS", "BOOKS", "GAMES", "PIZZA", "FLOWERS", "MUSIC"
};

/* ---------- small helpers ---------- */
static int abs_i(int v) { return v < 0 ? -v : v; }

static uint32_t rng_next(Game *g)
{
    uint32_t x = g->rng;
    if (x == 0) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

static char *fmt_u(char *p, int v)
{
    char t[12];
    int n = 0;
    if (v < 0) v = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

/* ---------- rules ---------- */
int floor_kind(int floor)
{
    if (floor == 1) return FT_LOBBY;
    if (floor >= 2 && floor <= MAX_FLOORS) return (floor & 1) ? FT_APT : FT_SHOP;
    return FT_NONE;
}

int shop_index(int floor)
{
    int i = floor / 2 - 1;
    if (i < 0) i = 0;
    return i % SHOP_KINDS;
}

const char *shop_name(int floor) { return SHOP_NAMES[shop_index(floor)]; }

int floor_price(int floor)
{
    int k = floor / 2 - 1;
    if (k < 0) k = 0;
    return SHOP_PRICE0 + SHOP_PRICE_STEP * k;
}

int floor_cost(int floor)
{
    int k = floor - 2;
    if (k < 0) k = 0;
    return BUILD_COST0 + BUILD_COST_K * k * k;
}

int apt_count(int floors) { return floors >= 3 ? (floors - 1) / 2 : 0; }

int game_pop(const Game *g)
{
    int p = 0;
    for (int f = 3; f <= g->floors; f += 2) p += g->residents[f];
    return p;
}

int tower_max_scroll(const Game *g)
{
    int cells = g->floors + (g->floors < MAX_FLOORS ? 1 : 0);
    int m = cells * FLOOR_H - (VIEW_BOTTOM - VIEW_Y0);
    return m > 0 ? m : 0;
}

int floor_screen_top(const Game *g, int floor)
{
    return VIEW_BOTTOM - floor * FLOOR_H + g->scroll;
}

/* ---------- save file ----------
 * byte 0 'T', 1 'T', 2 version 1, 3 floors
 * bytes 4..7  coins LE32
 * bytes 8..11 stock, 2 bits per floor (floor 1 in bits 0..1)
 * bytes 12..15 residents, 2 bits per floor
 * byte 16 checksum over bytes 0..15
 */
static uint32_t get_le32(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static void put_le32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    b[2] = (uint8_t)(v >> 16);
    b[3] = (uint8_t)(v >> 24);
}

static uint8_t save_check(const uint8_t *b)
{
    uint32_t s = 0x3cu;
    for (int i = 0; i < SAVE_BYTES - 1; i++) s += b[i];
    s ^= s >> 7;
    return (uint8_t)((s ^ 0xa5u) & 0xffu);
}

static void save_write(Game *g)
{
    uint8_t b[SAVE_BYTES];
    for (int i = 0; i < SAVE_BYTES; i++) b[i] = 0;
    b[0] = 'T';
    b[1] = 'T';
    b[2] = 1;
    b[3] = (uint8_t)g->floors;
    put_le32(&b[4], (uint32_t)g->coins);
    uint32_t sb = 0, rb = 0;
    for (int f = 1; f <= MAX_FLOORS; f++) {
        sb |= (uint32_t)(g->stock[f] & 3u) << (2 * (f - 1));
        rb |= (uint32_t)(g->residents[f] & 3u) << (2 * (f - 1));
    }
    put_le32(&b[8], sb);
    put_le32(&b[12], rb);
    b[16] = save_check(b);
    hb_fs_mkdir(DATA_DIR);
    if (hb_fs_write(SAVE_PATH, b, SAVE_BYTES)) g->dirty = 0;
    g->last_save_ms = g->now_ms;
}

static void tower_default(Game *g)
{
    g->coins = 0;
    g->floors = START_FLOORS;
    for (int f = 0; f <= MAX_FLOORS; f++) {
        g->stock[f] = 0;
        g->residents[f] = 0;
    }
    g->stock[2] = STOCK_MAX;               /* the first shop opens with a full shelf */
}

static void save_load(Game *g)
{
    uint8_t b[SAVE_BYTES];
    int ok = 0;
    if (hb_fs_read(SAVE_PATH, b, SAVE_BYTES) == SAVE_BYTES &&
        b[0] == 'T' && b[1] == 'T' && b[2] == 1 && b[16] == save_check(b) &&
        b[3] >= START_FLOORS && b[3] <= MAX_FLOORS)
        ok = 1;
    tower_default(g);
    if (!ok) return;
    uint32_t coins = get_le32(&b[4]);
    if (coins > (uint32_t)COINS_MAX) coins = COINS_MAX;
    g->coins = (int)coins;
    g->floors = b[3];
    uint32_t sb = get_le32(&b[8]);
    uint32_t rb = get_le32(&b[12]);
    for (int f = 1; f <= g->floors; f++) {
        int k = floor_kind(f);
        if (k == FT_SHOP) {
            int st = (int)((sb >> (2 * (f - 1))) & 3u);
            if (st > STOCK_MAX) st = STOCK_MAX;
            g->stock[f] = (uint8_t)st;
        } else if (k == FT_APT) {
            int r = (int)((rb >> (2 * (f - 1))) & 3u);
            if (r > APT_CAP) r = APT_CAP;
            g->residents[f] = (uint8_t)r;
        }
    }
}

/* ---------- setup ---------- */
void game_init(void)
{
    Game *g = &g_game;
    uint8_t *p = (uint8_t *)g;
    for (unsigned i = 0; i < sizeof *g; i++) p[i] = 0;
    g->now_ms = hb_time_uptime_ms();
    g->last_save_ms = g->now_ms;
    g->rng = 0x51f15e5du;
    g->sell_ms = AUTOS_MS;
    g->movein_ms = MOVEIN_MS;
    g->last_sale_tap = g->now_ms - TAP_GATE_MS;
    save_load(g);
    g->state = G_TITLE;
    g->elev_y16 = 1 << 16;
    g->elev_to = 1;
    g->elev_pause = 0;
    g->elev_pass = 0;
    g->scroll = 0;
}

/* ---------- effects ---------- */
static void add_popup(Game *g, const char *text, int floor, int col)
{
    Popup *p = &g->popups[g->popup_next];
    g->popup_next = (g->popup_next + 1) % POPUP_N;
    int i = 0;
    for (; text[i] && i < 11; i++) p->text[i] = text[i];
    p->text[i] = 0;
    p->floor = (uint8_t)floor;
    p->col = (uint8_t)col;
    p->age_ms = 0;
    p->active = 1;
}

static int do_sale(Game *g, int f)
{
    if (f < 2 || f > g->floors || floor_kind(f) != FT_SHOP || g->stock[f] == 0) return 0;
    g->stock[f]--;
    int p = floor_price(f);
    g->coins += p;
    if (g->coins > COINS_MAX) g->coins = COINS_MAX;
    char t[8];
    t[0] = '+';
    fmt_u(&t[1], p);
    add_popup(g, t, f, POP_GOLD);
    g->flash_ms[f] = FLASH_MS;
    sfx_play(SFX_SELL);
    g->sales++;
    g->dirty = 1;
    return 1;
}

static void autosell(Game *g)
{
    for (int f = 2; f <= g->floors; f += 2) do_sale(g, f);
}

static void try_movein(Game *g)
{
    if (game_pop(g) >= apt_count(g->floors) * APT_CAP) return;
    for (int f = 3; f <= g->floors; f += 2) {
        if (g->residents[f] < APT_CAP) {
            g->residents[f]++;
            add_popup(g, "POP +1", f, POP_GOLD);
            g->flash_ms[f] = FLASH_MS;
            sfx_play(SFX_MOVEIN);
            g->dirty = 1;
            return;
        }
    }
}

/* ---------- elevator ---------- */
static void elev_pick(Game *g)
{
    int cur = g->elev_to;
    int target;
    if (g->elev_pass > 0) {
        /* a passenger wants a shop: even floors 2, 4, ... */
        int shops = g->floors / 2;
        if (shops < 1) shops = 1;
        target = 2 * ((int)(rng_next(g) % (uint32_t)shops) + 1);
    } else if (g->floors <= 1) {
        target = 1;
    } else {
        int t = (int)(rng_next(g) % (uint32_t)(g->floors - 1));   /* 0..floors-2 */
        target = 1 + t;
        if (target >= cur) target++;
    }
    if (target < 1) target = 1;
    if (target > g->floors) target = g->floors;
    g->elev_to = target;
}

static void elev_arrive(Game *g)
{
    int f = g->elev_to;
    g->elev_pause = ELEV_PAUSE_MS;
    int k = floor_kind(f);
    if (k == FT_SHOP && g->elev_pass > 0) {
        int someone = g->elev_pass;
        g->elev_pass = 0;
        int sold = 0;
        for (int i = 0; i < someone; i++) sold += do_sale(g, f);
        if (!sold) add_popup(g, "SOLD OUT", f, POP_RED);
    } else if (k == FT_APT && g->elev_pass == 0 && g->residents[f] > 0) {
        g->elev_pass = 1;
        sfx_play(SFX_DING);
    }
}

static void elev_update(Game *g, uint32_t dt)
{
    if (g->elev_pause > 0) {
        g->elev_pause -= (int)(dt >= (uint32_t)g->elev_pause ? (uint32_t)g->elev_pause : dt);
        if (g->elev_pause == 0) elev_pick(g);
        return;
    }
    int target = g->elev_to << 16;
    int step = (int)((dt * ELEV_STEP_Q) / 100u);
    if (step < 1) step = 1;
    if (g->elev_y16 < target) {
        g->elev_y16 += step;
        if (g->elev_y16 >= target) {
            g->elev_y16 = target;
            elev_arrive(g);
        }
    } else if (g->elev_y16 > target) {
        g->elev_y16 -= step;
        if (g->elev_y16 <= target) {
            g->elev_y16 = target;
            elev_arrive(g);
        }
    } else {
        elev_arrive(g);
    }
}

/* ---------- taps ---------- */
static void tap_shop(Game *g, int f)
{
    if (g->stock[f] == 0) {
        g->stock[f] = STOCK_MAX;
        add_popup(g, "STOCKED", f, POP_WHITE);
        g->flash_ms[f] = FLASH_MS;
        sfx_play(SFX_STOCK);
        g->restocks++;
        g->dirty = 1;
        return;
    }
    if ((int32_t)(g->now_ms - g->last_sale_tap) < TAP_GATE_MS) return;
    g->last_sale_tap = g->now_ms;
    do_sale(g, f);
}

static void try_build(Game *g)
{
    int nf = g->floors + 1;
    if (nf > MAX_FLOORS) return;
    int cost = floor_cost(nf);
    if (g->coins < cost) {
        char t[14];
        t[0] = 'N'; t[1] = 'E'; t[2] = 'E'; t[3] = 'D'; t[4] = ' ';
        fmt_u(&t[5], cost);
        add_popup(g, t, nf, POP_RED);
        g->flash_ms[nf] = FLASH_MS;
        sfx_play(SFX_DENY);
        return;
    }
    g->coins -= cost;
    g->floors = nf;
    if (floor_kind(nf) == FT_SHOP) g->stock[nf] = STOCK_MAX;
    else g->residents[nf] = 0;
    add_popup(g, "NEW FLOOR", nf, POP_GOLD);
    g->flash_ms[nf] = FLASH_MS;
    sfx_play(SFX_BUILD);
    g->builds++;
    g->dirty = 1;
    g->scroll = tower_max_scroll(g);       /* keep the new top in view */
    save_write(g);
}

static void tap_floor(Game *g, int f)
{
    if (f > g->floors) {
        if (f == g->floors + 1 && g->floors < MAX_FLOORS) try_build(g);
        return;
    }
    int k = floor_kind(f);
    if (k == FT_SHOP) {
        tap_shop(g, f);
        return;
    }
    g->flash_ms[f] = FLASH_MS;
    if (k == FT_APT) {
        char t[10];
        t[0] = (char)('0' + g->residents[f]);
        t[1] = '/'; t[2] = '2'; t[3] = ' '; t[4] = 'H'; t[5] = 'O'; t[6] = 'M'; t[7] = 'E'; t[8] = 0;
        add_popup(g, t, f, POP_WHITE);
    } else {
        add_popup(g, "LOBBY", f, POP_WHITE);
    }
}

static void tap_at(Game *g, int x, int y)
{
    if (x < ROOM_X0 || x >= SCREEN_W) return;
    if (y < VIEW_Y0 || y >= VIEW_BOTTOM) return;
    int wy = VIEW_BOTTOM + g->scroll - y;   /* px above the lobby floor line */
    if (wy <= 0) return;
    int f = (wy - 1) / FLOOR_H + 1;
    tap_floor(g, f);
}

/* ---------- touch ---------- */
void game_touch(int down, int x, int y)
{
    Game *g = &g_game;
    int d = down ? 1 : 0;
    if (d) {
        if (!g->touch_active) {
            g->touch_active = 1;
            g->down_x = g->last_x = x;
            g->down_y = g->last_y = y;
            g->down_ms = g->now_ms;
            g->drag = 0;
            g->tap_used = 0;
            if (g->state == G_TITLE) {
                g->state = G_PLAY;          /* a tap anywhere leaves the title screen */
                g->tap_used = 1;
            }
        } else {
            if (g->state == G_PLAY && !g->tap_used) {
                if (!g->drag && abs_i(y - g->down_y) > DRAG_PX) g->drag = 1;
                if (g->drag) {
                    int dy = y - g->last_y;
                    int ns = g->scroll - dy;
                    int ms = tower_max_scroll(g);
                    if (ns < 0) ns = 0;
                    if (ns > ms) ns = ms;
                    g->scroll = ns;
                }
            }
            g->last_x = x;
            g->last_y = y;
        }
    } else if (g->touch_active) {
        if (g->state == G_PLAY && !g->tap_used && !g->drag &&
            (uint32_t)(g->now_ms - g->down_ms) <= TAP_MAX_MS)
            tap_at(g, g->down_x, g->down_y);
        g->touch_active = 0;
        g->drag = 0;
        g->tap_used = 0;
    }
}

/* ---------- update ---------- */
void game_update(uint32_t now_ms)
{
    Game *g = &g_game;
    if ((int32_t)(now_ms - g->now_ms) < 0) now_ms = g->now_ms;
    uint32_t dt = now_ms - g->now_ms;
    if (dt > 100) dt = 100;
    g->now_ms = now_ms;

    for (int i = 0; i < POPUP_N; i++) {
        Popup *p = &g->popups[i];
        if (!p->active) continue;
        uint32_t a = (uint32_t)p->age_ms + dt;
        p->age_ms = (uint16_t)(a >= POPUP_MS ? POPUP_MS : a);
        if (a >= POPUP_MS) p->active = 0;
    }
    for (int f = 0; f <= MAX_FLOORS + 1; f++) {
        if (g->flash_ms[f] > 0) {
            uint32_t fl = g->flash_ms[f];
            g->flash_ms[f] = (uint16_t)(dt >= fl ? 0 : fl - dt);
        }
    }
    if (g->state != G_PLAY) return;

    if (dt >= g->sell_ms) {
        g->sell_ms = AUTOS_MS;
        autosell(g);
    } else {
        g->sell_ms -= dt;
    }
    if (dt >= g->movein_ms) {
        g->movein_ms = MOVEIN_MS;
        try_movein(g);
    } else {
        g->movein_ms -= dt;
    }
    elev_update(g, dt);
    if (g->dirty && (uint32_t)(now_ms - g->last_save_ms) >= SAVE_EVERY_MS) save_write(g);
}
