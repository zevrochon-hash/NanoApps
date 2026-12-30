/*
 * sandboxels — a small falling-sand playground for the iPod nano 7.
 *
 * A compact landscape port of the Sandboxels idea: hold the nano sideways
 * with the Home button on the right.  Touch the wide canvas to place powders,
 * liquids, gases and solids, then watch them fall, flow, burn, melt, dissolve,
 * condense, sprout and explode.  The simulation uses 2x2 pixel cells so it
 * stays quick on the nano, with 23 materials plus an eraser.
 *
 * Controls:
 *   - Tap a coloured tile in the side palette to choose a material.
 *   - Drag on the canvas to draw.  The selected tile and brush size show in
 *     the top bar.  B# cycles the brush, the centre button pauses/plays, and
 *     the X clears the canvas.
 *
 * Starter scene: a stone basin holds a water pool, a sand dune and a planted
 * dirt hill.  Clear it to start from an empty canvas.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"

/* ---------------------------------------------------------------- layout --- */
#define PANEL_W     240                         /* physical portrait panel */
#define PANEL_H     432
#define FB_W        432                         /* logical landscape screen */
#define FB_H        240
#define TOP_H       28
#define SIDE_W      140                         /* material palette on the right */
#define CANVAS_W    (FB_W - SIDE_W)             /* 292 */
#define CANVAS_Y    TOP_H
#define CANVAS_H    (FB_H - TOP_H)              /* 212 */
#define CELL        2
#define GRID_W      (CANVAS_W / CELL)           /* 146 */
#define GRID_H      (CANVAS_H / CELL)           /* 106 */
#define SIDE_X      CANVAS_W                    /* 292 */
#define PAL_X       (SIDE_X + 2)                /* 294 */
#define PAL_Y       6
#define PAL_COLS    2
#define PAL_ROWS    12
#define PAL_TW      68
#define PAL_TH      19
#define GRID_N      (GRID_W * GRID_H)

#define BTN_Y       4
#define BTN_H       20
#define BTN_W       26
#define BTN_CLEAR_X (CANVAS_W - 5 - BTN_W)      /* 261 */
#define BTN_PAUSE_X (BTN_CLEAR_X - 4 - BTN_W)   /* 231 */
#define BTN_SIZE_X  (BTN_PAUSE_X - 4 - BTN_W)   /* 201 */

#define BG_CANVAS   0x0c0f16u
#define BG_BAR      0x111621u
#define BG_TILE     0x0e121au
#define FG_TEXT     0xf4f6fbu
#define FG_DIM      0xdfe5eeu

/* ------------------------------------------------------------- materials --- */
enum {
    E_EMPTY = 0,
    E_SAND, E_WATER, E_DIRT, E_MUD,
    E_SEED, E_PLANT, E_WOOD, E_WALL,
    E_GLASS, E_SALT, E_SNOW, E_ICE,
    E_FIRE, E_LAVA, E_ACID, E_OIL,
    E_GUNPOWDER, E_STEAM, E_SMOKE, E_ASH,
    E_SALTWATER, E_WETSAND, E_STONE,
    E_COUNT
};
#define E_ERASE E_COUNT
#define PAL_N   24

static const uint8_t PALETTE[PAL_N] = {
    E_SAND,  E_WATER, E_DIRT,  E_MUD,
    E_SEED,  E_PLANT, E_WOOD,  E_WALL,
    E_GLASS, E_SALT,  E_SNOW,  E_ICE,
    E_FIRE,  E_LAVA,  E_ACID,  E_OIL,
    E_GUNPOWDER, E_STEAM, E_SMOKE, E_ASH,
    E_SALTWATER, E_WETSAND, E_STONE, E_ERASE,
};

static const char *const ELEM_NAME[E_COUNT + 1] = {
    "EMPTY", "SAND", "WATER", "DIRT", "MUD",
    "SEED", "PLANT", "WOOD", "WALL",
    "GLASS", "SALT", "SNOW", "ICE",
    "FIRE", "LAVA", "ACID", "OIL",
    "GUNPOWDER", "STEAM", "SMOKE", "ASH",
    "SALTWATER", "WET SAND", "STONE", "ERASE",
};

/* Canvas colours sampled from Sandboxels' element palette, with a little
   per-cell shade variation so piles read as pixels rather than flat fills. */
#define NC 4
static const uint32_t COLORS[E_COUNT][NC] = {
    [E_SAND]    = { 0xe6d577u, 0xd9c464u, 0xf0e28cu, 0x000000u },
    [E_WATER]   = { 0x2167ffu, 0x1c59e6u, 0x3b7cffu, 0x000000u },
    [E_DIRT]    = { 0x76552bu, 0x5c4221u, 0x573c1au, 0x6b481eu },
    [E_MUD]     = { 0x4a311cu, 0x3b2615u, 0x000000u, 0x000000u },
    [E_SEED]    = { 0xb9d461u, 0xdede7au, 0x8fbf3fu, 0x000000u },
    [E_PLANT]   = { 0x00bf00u, 0x0e9c24u, 0x36cf3au, 0x000000u },
    [E_WOOD]    = { 0xa0522du, 0x894322u, 0xb26038u, 0x000000u },
    [E_WALL]    = { 0x808080u, 0x6f6f6fu, 0x8f8f8fu, 0x000000u },
    [E_GLASS]   = { 0x5e807du, 0x679e99u, 0x4d6c69u, 0x000000u },
    [E_SALT]    = { 0xf2f2f2u, 0xdededeu, 0x000000u, 0x000000u },
    [E_SNOW]    = { 0xe1f8fcu, 0xc8edf6u, 0x000000u, 0x000000u },
    [E_ICE]     = { 0xb2daebu, 0x96c7ddu, 0x000000u, 0x000000u },
    [E_FIRE]    = { 0xffb700u, 0xff8800u, 0xff6b21u, 0xffa600u },
    [E_LAVA]    = { 0xff6f00u, 0xff8c00u, 0xff4d00u, 0xe85f00u },
    [E_ACID]    = { 0x79da4du, 0x50b43bu, 0xa1ff5eu, 0x000000u },
    [E_OIL]     = { 0x4a1707u, 0x5d210cu, 0x000000u, 0x000000u },
    [E_GUNPOWDER] = { 0x757767u, 0x5c5a54u, 0x929980u, 0x000000u },
    [E_STEAM]   = { 0xabd6ffu, 0xc4e3ffu, 0x000000u, 0x000000u },
    [E_SMOKE]   = { 0x383838u, 0x4a4a4au, 0x5c5c5cu, 0x000000u },
    [E_ASH]     = { 0x8c8c8cu, 0x9c9c9cu, 0x000000u, 0x000000u },
    [E_SALTWATER] = { 0x348bd8u, 0x2a77c2u, 0x000000u, 0x000000u },
    [E_WETSAND] = { 0xbca255u, 0xa68c43u, 0x000000u, 0x000000u },
    [E_STONE]   = { 0x7d828bu, 0x6b7079u, 0x8d929au, 0x000000u },
};

static const uint8_t COLOR_N[E_COUNT] = {
    [E_SAND] = 3, [E_WATER] = 3, [E_DIRT] = 4, [E_MUD] = 2,
    [E_SEED] = 3, [E_PLANT] = 3, [E_WOOD] = 3, [E_WALL] = 3,
    [E_GLASS] = 3, [E_SALT] = 2, [E_SNOW] = 2, [E_ICE] = 2,
    [E_FIRE] = 4, [E_LAVA] = 4, [E_ACID] = 3, [E_OIL] = 2,
    [E_GUNPOWDER] = 3, [E_STEAM] = 2, [E_SMOKE] = 3, [E_ASH] = 2,
    [E_SALTWATER] = 2, [E_WETSAND] = 2, [E_STONE] = 3,
};

/* ------------------------------------------------------------- text font --- */
/* Compact 5x7 uppercase font.  Each byte is one row, bits 4..0 from left. */
static const uint8_t FONT5X7[37][7] = {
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
};

/* ------------------------------------------------------------ grid state --- */
static uint8_t g_cell[GRID_N];
static uint8_t g_life[GRID_N];
static uint8_t g_moved[GRID_N];
static uint32_t g_rng;
static uint32_t g_tick;

static const int8_t DX4[4] = { 0, 1, 0, -1 };
static const int8_t DY4[4] = { -1, 0, 1, 0 };

/* ------------------------------------------------------------ touch/UI ----- */
enum { Z_NONE, Z_CANVAS, Z_SIZE, Z_PAUSE, Z_CLEAR, Z_PALETTE };

static uint8_t s_sel = E_SAND;
static int s_brush = 1;                 /* index into brush radii {1..5} */
static int s_paused;
static int s_zone = Z_NONE;
static int s_prev_down;
static int s_press_x, s_press_y, s_pressed_tile, s_tap_moved;
static int s_last_cx = -1, s_last_cy = -1;
static int s_cur_cx, s_cur_cy, s_cursor_show;
static uint32_t s_last_ms, s_acc_ms;

/* --------------------------------------------------------------- utility --- */
static inline int idx(int x, int y) { return y * GRID_W + x; }
static inline int in_grid(int x, int y)
{
    return (unsigned)x < (unsigned)GRID_W && (unsigned)y < (unsigned)GRID_H;
}
static int iabs(int v) { return v < 0 ? -v : v; }

static inline uint32_t rnd(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}
static inline int chance(int pct) { return (int)(rnd() % 100u) < pct; }

static int brush_radius(void)
{
    static const uint8_t radii[5] = { 1, 2, 3, 4, 5 };
    return radii[s_brush];
}

static uint8_t new_life(uint8_t t)
{
    switch (t) {
    case E_FIRE:  return (uint8_t)(20u + rnd() % 18u);
    case E_SMOKE: return (uint8_t)(55u + rnd() % 60u);
    case E_STEAM: return (uint8_t)(90u + rnd() % 90u);
    default:      return 0;
    }
}

static void change_to(int i, uint8_t t)
{
    g_cell[i] = t;
    g_life[i] = new_life(t);
    g_moved[i] = 1;
}

static void clear_at(int i)
{
    g_cell[i] = E_EMPTY;
    g_life[i] = 0;
    g_moved[i] = 1;
}

static void ignite_at(int i)
{
    g_cell[i] = E_FIRE;
    g_life[i] = (uint8_t)(22u + rnd() % 20u);
    g_moved[i] = 1;
}

static int density_of(uint8_t t)
{
    switch (t) {
    case E_STEAM: return 1;
    case E_SMOKE: return 2;
    case E_FIRE:  return 3;
    case E_OIL:   return 10;
    case E_WATER: return 20;
    case E_ACID:  return 21;
    case E_SALTWATER: return 22;
    case E_LAVA:  return 40;
    case E_SAND: case E_DIRT: case E_MUD: case E_SEED: case E_SALT:
    case E_SNOW: case E_GUNPOWDER: case E_ASH: case E_WETSAND:
        return 100;
    default: return 255;
    }
}

static int is_liquid_t(uint8_t t)
{
    return t == E_WATER || t == E_LAVA || t == E_ACID || t == E_OIL ||
           t == E_SALTWATER;
}

static int is_gas_t(uint8_t t)
{
    return t == E_STEAM || t == E_SMOKE || t == E_FIRE;
}

static int powder_can_enter(uint8_t t, uint8_t d)
{
    if (d == E_EMPTY) return 1;
    return (is_liquid_t(d) || is_gas_t(d)) && density_of(d) < density_of(t);
}

static int liquid_can_enter(uint8_t t, uint8_t d)
{
    if (d == E_EMPTY) return 1;
    if (is_gas_t(d)) return 1;
    return is_liquid_t(d) && density_of(d) < density_of(t);
}

static int gas_can_enter(uint8_t t, uint8_t d, int bubble)
{
    if (d == E_EMPTY) return 1;
    if (d == E_STEAM || d == E_SMOKE) return density_of(d) > density_of(t);
    if (bubble && is_liquid_t(d)) return chance(12);
    return 0;
}

static void swap_cells(int i, int j)
{
    uint8_t t = g_cell[i]; g_cell[i] = g_cell[j]; g_cell[j] = t;
    uint8_t l = g_life[i]; g_life[i] = g_life[j]; g_life[j] = l;
    g_moved[i] = 1;
    g_moved[j] = 1;
}

/* ------------------------------------------------------------- movement ---- */
static void move_powder(int x, int y, uint8_t t)
{
    if (y + 1 >= GRID_H) return;
    int i = idx(x, y);
    int j = idx(x, y + 1);
    if (powder_can_enter(t, g_cell[j])) {
        swap_cells(i, j);
        return;
    }
    int dir = (rnd() & 1u) ? 1 : -1;
    for (int k = 0; k < 2; k++) {
        int nx = x + (k == 0 ? dir : -dir);
        if ((unsigned)nx >= (unsigned)GRID_W) continue;
        j = idx(nx, y + 1);
        if (powder_can_enter(t, g_cell[j])) {
            swap_cells(i, j);
            return;
        }
    }
}

static int flow_side(int x, int y, uint8_t t, int dir, int steps)
{
    int cur = x, moved = 0;
    for (int s = 0; s < steps; s++) {
        int nx = cur + dir;
        if ((unsigned)nx >= (unsigned)GRID_W) break;
        int ci = idx(cur, y);
        int j = idx(nx, y);
        uint8_t d = g_cell[j];
        if (!(d == E_EMPTY || is_gas_t(d) ||
              (is_liquid_t(d) && density_of(d) < density_of(t))))
            break;
        swap_cells(ci, j);
        cur = nx;
        moved = 1;
    }
    return moved;
}

static void move_liquid(int x, int y, uint8_t t)
{
    int i = idx(x, y);
    if (y + 1 < GRID_H) {
        int j = idx(x, y + 1);
        if (liquid_can_enter(t, g_cell[j])) {
            swap_cells(i, j);
            return;
        }
        int dir = (rnd() & 1u) ? 1 : -1;
        for (int k = 0; k < 2; k++) {
            int nx = x + (k == 0 ? dir : -dir);
            if ((unsigned)nx >= (unsigned)GRID_W) continue;
            j = idx(nx, y + 1);
            if (liquid_can_enter(t, g_cell[j])) {
                swap_cells(i, j);
                return;
            }
        }
    }
    int steps = (t == E_LAVA) ? 1 : (t == E_OIL) ? 2 : (t == E_ACID) ? 3 : 4;
    int dir = (rnd() & 1u) ? 1 : -1;
    if (flow_side(x, y, t, dir, steps)) return;
    flow_side(x, y, t, -dir, steps);
}

static void move_gas(int x, int y, uint8_t t, int bubble)
{
    int i = idx(x, y);
    if (y > 0) {
        int j = idx(x, y - 1);
        if (gas_can_enter(t, g_cell[j], bubble)) {
            swap_cells(i, j);
            return;
        }
        int dir = (rnd() & 1u) ? 1 : -1;
        for (int k = 0; k < 2; k++) {
            int nx = x + (k == 0 ? dir : -dir);
            if ((unsigned)nx >= (unsigned)GRID_W) continue;
            j = idx(nx, y - 1);
            if (gas_can_enter(t, g_cell[j], bubble)) {
                swap_cells(i, j);
                return;
            }
        }
    }
    int dir = (rnd() & 1u) ? 1 : -1;
    for (int k = 0; k < 2; k++) {
        int nx = x + (k == 0 ? dir : -dir);
        if ((unsigned)nx >= (unsigned)GRID_W) continue;
        int j = idx(nx, y);
        if (gas_can_enter(t, g_cell[j], bubble)) {
            swap_cells(i, j);
            return;
        }
    }
}

/* ------------------------------------------------------------ reactions ---- */
static int touch_heat(int x, int y)
{
    for (int d = 0; d < 4; d++) {
        int nx = x + DX4[d], ny = y + DY4[d];
        if (!in_grid(nx, ny)) continue;
        uint8_t t = g_cell[idx(nx, ny)];
        if (t == E_FIRE || t == E_LAVA) return 1;
    }
    return 0;
}

static int moisture_nearby(int x, int y, int r)
{
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (!dx && !dy) continue;
            int nx = x + dx, ny = y + dy;
            if (!in_grid(nx, ny)) continue;
            uint8_t t = g_cell[idx(nx, ny)];
            if (t == E_WATER || t == E_SALTWATER || t == E_MUD ||
                t == E_WETSAND)
                return 1;
        }
    }
    return 0;
}

static void explode(int cx, int cy, int r)
{
    int r2 = r * r + r / 2;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 > r2) continue;
            int x = cx + dx, y = cy + dy;
            if (!in_grid(x, y)) continue;
            int j = idx(x, y);
            uint8_t t = g_cell[j];
            if (t == E_EMPTY || t == E_WALL) continue;

            if (t == E_GUNPOWDER) {
                /* Turn the unburned powder into short-lived fire.  The fire
                   then sets off the next ring, making a rolling chain blast. */
                g_cell[j] = E_FIRE;
                g_life[j] = (uint8_t)(8u + rnd() % 8u);
                g_moved[j] = 1;
                continue;
            }
            if (t == E_STONE || t == E_GLASS) {
                if (d2 <= (r * r) / 4 && chance(35)) {
                    g_cell[j] = E_FIRE;
                    g_life[j] = (uint8_t)(10u + rnd() % 12u);
                    g_moved[j] = 1;
                }
                continue;
            }
            if (t == E_WATER || t == E_SALTWATER) {
                if (d2 <= (r * r * 4) / 9) change_to(j, E_STEAM);
                continue;
            }
            int p = (int)(rnd() % 100u);
            if (p < 62) {
                g_cell[j] = E_FIRE;
                g_life[j] = (uint8_t)(8u + rnd() % 14u);
            } else if (p < 88) {
                g_cell[j] = E_EMPTY;
                g_life[j] = 0;
            } else {
                g_cell[j] = E_SMOKE;
                g_life[j] = new_life(E_SMOKE);
            }
            g_moved[j] = 1;
        }
    }
    int i = idx(cx, cy);
    g_cell[i] = E_FIRE;
    g_life[i] = 24;
    g_moved[i] = 1;
}

static void sim_fire(int x, int y)
{
    int i = idx(x, y);
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            if (!ox && !oy) continue;
            int nx = x + ox, ny = y + oy;
            if (!in_grid(nx, ny)) continue;
            int j = idx(nx, ny);
            uint8_t nt = g_cell[j];
            switch (nt) {
            case E_WATER:
                if (chance(25)) change_to(j, E_STEAM);
                change_to(i, E_STEAM);
                return;
            case E_SALTWATER:
                change_to(i, E_STEAM);
                return;
            case E_ICE:
            case E_SNOW:
                if (chance(45)) change_to(j, E_WATER);
                break;
            case E_WOOD:
                if (chance(5)) ignite_at(j);
                break;
            case E_PLANT:
                if (chance(14)) ignite_at(j);
                break;
            case E_SEED:
                if (chance(18)) ignite_at(j);
                break;
            case E_OIL:
                if (chance(38)) ignite_at(j);
                break;
            case E_MUD:
                if (chance(12)) change_to(j, E_DIRT);
                break;
            case E_WETSAND:
                if (chance(12)) change_to(j, E_SAND);
                break;
            case E_GUNPOWDER:
                explode(nx, ny, 7);
                return;
            default:
                break;
            }
        }
    }
    int life = g_life[i];
    if (life > 0) {
        life--;
        g_life[i] = (uint8_t)life;
    }
    if (life == 0) {
        int p = (int)(rnd() % 100u);
        if (p < 22) {
            g_cell[i] = E_SMOKE;
            g_life[i] = (uint8_t)(45u + rnd() % 45u);
            g_moved[i] = 1;
        } else if (p < 30) {
            g_cell[i] = E_ASH;
            g_life[i] = 0;
            g_moved[i] = 1;
        } else {
            clear_at(i);
        }
        return;
    }
    move_gas(x, y, E_FIRE, 0);
}

static void sim_lava(int x, int y)
{
    int i = idx(x, y);
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            if (!ox && !oy) continue;
            int nx = x + ox, ny = y + oy;
            if (!in_grid(nx, ny)) continue;
            int j = idx(nx, ny);
            uint8_t nt = g_cell[j];
            switch (nt) {
            case E_WATER:
            case E_SALTWATER:
            case E_ACID:
            case E_ICE:
            case E_SNOW:
                change_to(j, E_STEAM);
                change_to(i, E_STONE);
                return;
            case E_OIL:
                if (chance(55)) ignite_at(j);
                break;
            case E_WOOD:
                if (chance(18)) ignite_at(j);
                break;
            case E_PLANT:
            case E_SEED:
                if (chance(28)) ignite_at(j);
                break;
            case E_GUNPOWDER:
                explode(nx, ny, 7);
                return;
            case E_SAND:
                if (chance(3)) change_to(j, E_GLASS);
                break;
            case E_DIRT:
            case E_MUD:
                if (chance(2)) change_to(j, E_STONE);
                break;
            default:
                break;
            }
        }
    }
    if (chance(60)) move_liquid(x, y, E_LAVA);
}

static void sim_water(int x, int y)
{
    int i = idx(x, y);
    for (int d = 0; d < 4; d++) {
        int nx = x + DX4[d], ny = y + DY4[d];
        if (!in_grid(nx, ny)) continue;
        int j = idx(nx, ny);
        uint8_t nt = g_cell[j];
        if (nt == E_SALT) {
            change_to(j, E_SALTWATER);
            clear_at(i);
            return;
        }
        if (nt == E_DIRT) {
            if (chance(25)) { change_to(j, E_MUD); clear_at(i); return; }
        } else if (nt == E_SAND) {
            if (chance(25)) { change_to(j, E_WETSAND); clear_at(i); return; }
        } else if (nt == E_LAVA) {
            change_to(j, E_STONE);
            change_to(i, E_STEAM);
            return;
        } else if (nt == E_FIRE) {
            change_to(j, E_STEAM);
        } else if (nt == E_ICE) {
            if (chance(1)) change_to(j, E_WATER);
        }
    }
    move_liquid(x, y, E_WATER);
}

static void sim_saltwater(int x, int y)
{
    int i = idx(x, y);
    for (int d = 0; d < 4; d++) {
        int nx = x + DX4[d], ny = y + DY4[d];
        if (!in_grid(nx, ny)) continue;
        int j = idx(nx, ny);
        uint8_t nt = g_cell[j];
        if (nt == E_LAVA) {
            change_to(j, E_STONE);
            change_to(i, E_STEAM);
            return;
        }
        if (nt == E_FIRE) {
            change_to(j, E_STEAM);
        } else if (nt == E_DIRT) {
            if (chance(25)) { change_to(j, E_MUD); clear_at(i); return; }
        } else if (nt == E_SAND) {
            if (chance(25)) { change_to(j, E_WETSAND); clear_at(i); return; }
        } else if (nt == E_ICE) {
            if (chance(2)) change_to(j, E_WATER);
        }
    }
    move_liquid(x, y, E_SALTWATER);
}

static void sim_salt(int x, int y)
{
    int i = idx(x, y);
    for (int d = 0; d < 4; d++) {
        int nx = x + DX4[d], ny = y + DY4[d];
        if (!in_grid(nx, ny)) continue;
        int j = idx(nx, ny);
        uint8_t nt = g_cell[j];
        if (nt == E_WATER) {
            change_to(i, E_SALTWATER);
            clear_at(j);
            return;
        }
        if ((nt == E_ICE || nt == E_SNOW) && chance(35)) {
            change_to(i, E_SALTWATER);
            change_to(j, E_WATER);
            return;
        }
    }
    move_powder(x, y, E_SALT);
}

static void sim_snow(int x, int y)
{
    int i = idx(x, y);
    if (touch_heat(x, y) && chance(50)) {
        change_to(i, E_WATER);
        return;
    }
    move_powder(x, y, E_SNOW);
}

static void sim_ice(int x, int y)
{
    int i = idx(x, y);
    if (touch_heat(x, y) && chance(30)) {
        change_to(i, E_WATER);
        return;
    }
}

static void sim_mud(int x, int y)
{
    int i = idx(x, y);
    if (touch_heat(x, y) && chance(12)) {
        change_to(i, E_DIRT);
        return;
    }
    if (chance(30)) move_powder(x, y, E_MUD);
}

static void sim_wetsand(int x, int y)
{
    int i = idx(x, y);
    if (touch_heat(x, y) && chance(15)) {
        change_to(i, E_SAND);
        return;
    }
    move_powder(x, y, E_WETSAND);
}

static void sim_seed(int x, int y)
{
    int i = idx(x, y);
    if (y + 1 < GRID_H) {
        uint8_t below = g_cell[idx(x, y + 1)];
        int soil = below == E_DIRT || below == E_MUD || below == E_SAND ||
                   below == E_WETSAND;
        if (soil && moisture_nearby(x, y, 2)) {
            int l = (int)g_life[i] + 1;
            if (l >= 8) {
                change_to(i, E_PLANT);
                g_life[i] = 0;
                return;
            }
            g_life[i] = (uint8_t)l;
        } else if (g_life[i] > 0 && chance(1)) {
            g_life[i]--;
        }
    }
    move_powder(x, y, E_SEED);
}

static void sim_plant(int x, int y)
{
    int i = idx(x, y);
    if (g_life[i] >= 2 || y == 0 || y + 1 >= GRID_H) return;
    if (g_cell[idx(x, y - 1)] != E_EMPTY || !chance(2)) return;
    uint8_t below = g_cell[idx(x, y + 1)];
    if (below != E_DIRT && below != E_MUD && below != E_SAND &&
        below != E_WETSAND && below != E_PLANT)
        return;
    if (!moisture_nearby(x, y, 4)) return;
    int up = idx(x, y - 1);
    g_cell[up] = E_PLANT;
    g_life[up] = (uint8_t)(g_life[i] + 1);
    g_moved[up] = 1;
}

static void sim_oil(int x, int y)
{
    int i = idx(x, y);
    if (touch_heat(x, y) && chance(50)) {
        g_cell[i] = E_FIRE;
        g_life[i] = (uint8_t)(20u + rnd() % 20u);
        g_moved[i] = 1;
        return;
    }
    move_liquid(x, y, E_OIL);
}

static void sim_acid(int x, int y)
{
    int i = idx(x, y);
    for (int d = 0; d < 4; d++) {
        int nx = x + DX4[d], ny = y + DY4[d];
        if (!in_grid(nx, ny)) continue;
        int j = idx(nx, ny);
        uint8_t nt = g_cell[j];
        if (nt == E_LAVA) {
            change_to(j, E_STONE);
            change_to(i, E_STEAM);
            return;
        }
        if (nt == E_WATER || nt == E_SALTWATER) {
            if (chance(1)) { clear_at(i); return; }  /* slowly diluted */
            continue;
        }
        if (nt == E_EMPTY || nt == E_WALL || nt == E_GLASS || nt == E_ACID ||
            nt == E_FIRE || nt == E_SMOKE || nt == E_STEAM || nt == E_OIL)
            continue;
        if (chance(10)) {
            if (nt == E_ICE || nt == E_SNOW) {
                change_to(j, E_WATER);
            } else if (nt == E_PLANT || nt == E_WOOD || nt == E_SEED) {
                if (chance(45)) change_to(j, E_SMOKE);
                else clear_at(j);
            } else {
                clear_at(j);
            }
            if (chance(32)) { clear_at(i); return; }
        }
    }
    move_liquid(x, y, E_ACID);
}

static void sim_gunpowder(int x, int y)
{
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            if (!ox && !oy) continue;
            int nx = x + ox, ny = y + oy;
            if (!in_grid(nx, ny)) continue;
            uint8_t nt = g_cell[idx(nx, ny)];
            if (nt == E_FIRE || nt == E_LAVA) {
                explode(x, y, 7);
                return;
            }
        }
    }
    move_powder(x, y, E_GUNPOWDER);
}

static void sim_steam(int x, int y)
{
    int i = idx(x, y);
    if (g_life[i] > 0) g_life[i]--;
    if (g_life[i] == 0) {
        change_to(i, E_WATER);
        return;
    }
    if (y == 0 && chance(4)) {
        change_to(i, E_WATER);
        return;
    }
    move_gas(x, y, E_STEAM, 1);
}

static void sim_smoke(int x, int y)
{
    int i = idx(x, y);
    if (g_life[i] > 0) g_life[i]--;
    if (g_life[i] == 0) {
        clear_at(i);
        return;
    }
    move_gas(x, y, E_SMOKE, 1);
}

static void sim_step(void)
{
    for (int i = 0; i < GRID_N; i++) g_moved[i] = 0;
    g_tick++;

    int reverse = (g_tick & 1u) != 0;
    for (int y = GRID_H - 1; y >= 0; y--) {
        for (int k = 0; k < GRID_W; k++) {
            int x = reverse ? (GRID_W - 1 - k) : k;
            int i = idx(x, y);
            uint8_t t = g_cell[i];
            if (t == E_EMPTY || t == E_WALL || g_moved[i]) continue;
            g_moved[i] = 1;

            switch (t) {
            case E_SAND:      move_powder(x, y, t); break;
            case E_WATER:     sim_water(x, y); break;
            case E_DIRT:      move_powder(x, y, t); break;
            case E_MUD:       sim_mud(x, y); break;
            case E_SEED:      sim_seed(x, y); break;
            case E_PLANT:     sim_plant(x, y); break;
            case E_GLASS:     break;
            case E_SALT:      sim_salt(x, y); break;
            case E_SNOW:      sim_snow(x, y); break;
            case E_ICE:       sim_ice(x, y); break;
            case E_FIRE:      sim_fire(x, y); break;
            case E_LAVA:      sim_lava(x, y); break;
            case E_ACID:      sim_acid(x, y); break;
            case E_OIL:       sim_oil(x, y); break;
            case E_GUNPOWDER: sim_gunpowder(x, y); break;
            case E_STEAM:     sim_steam(x, y); break;
            case E_SMOKE:     sim_smoke(x, y); break;
            case E_ASH:       move_powder(x, y, t); break;
            case E_SALTWATER: sim_saltwater(x, y); break;
            case E_WETSAND:   sim_wetsand(x, y); break;
            case E_WOOD:
            case E_STONE:
            default:          break;
            }
        }
    }
}

/* ----------------------------------------------------------- grid edits ---- */
static void raw_cell(int x, int y, uint8_t t, int life)
{
    int i = idx(x, y);
    g_cell[i] = t;
    g_life[i] = (uint8_t)life;
}

static void clear_grid(void)
{
    for (int i = 0; i < GRID_N; i++) {
        g_cell[i] = E_EMPTY;
        g_life[i] = 0;
        g_moved[i] = 0;
    }
}

static void paint_brush(int cx, int cy, uint8_t e, int r)
{
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy > r * r) continue;
            int x = cx + dx, y = cy + dy;
            if (!in_grid(x, y)) continue;
            int i = idx(x, y);
            if (e == E_ERASE) {
                g_cell[i] = E_EMPTY;
                g_life[i] = 0;
            } else {
                g_cell[i] = e;
                g_life[i] = new_life(e);
            }
        }
    }
}

static void paint_line(int x0, int y0, int x1, int y1)
{
    int r = brush_radius();
    int dx = iabs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -iabs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        paint_brush(x0, y0, s_sel, r);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void sprig(int x)
{
    int top = -1;
    for (int y = 0; y < GRID_H; y++) {
        if (g_cell[idx(x, y)] != E_EMPTY) { top = y; break; }
    }
    if (top < 3) return;
    uint8_t soil = g_cell[idx(x, top)];
    if (soil != E_DIRT && soil != E_MUD && soil != E_SAND) return;
    for (int k = 1; k <= 3; k++) {
        int yy = top - k;
        if (yy >= 0 && g_cell[idx(x, yy)] == E_EMPTY)
            raw_cell(x, yy, E_PLANT, k - 1);
    }
}

static void scene_starter(void)
{
    clear_grid();

    /* stone floor */
    for (int x = 0; x < GRID_W; x++) {
        raw_cell(x, GRID_H - 2, E_STONE, 0);
        raw_cell(x, GRID_H - 1, E_STONE, 0);
    }
    /* planted dirt hill on the left */
    for (int x = 4; x <= 48; x++) {
        int d = x < 26 ? 26 - x : x - 26;
        int h = 2 + (22 - d) * 15 / 22;
        for (int k = 0; k < h; k++)
            raw_cell(x, GRID_H - 3 - k, E_DIRT, 0);
    }
    /* sand dune in the middle */
    for (int x = 49; x <= 65; x++) {
        int d = x < 57 ? 57 - x : x - 57;
        if (d <= 8) {
            int h = 9 - d;
            for (int k = 0; k < h; k++)
                raw_cell(x, GRID_H - 3 - k, E_SAND, 0);
        }
    }
    /* low stone dam separates the water basin */
    for (int y = GRID_H - 19; y <= GRID_H - 3; y++)
        raw_cell(66, y, E_STONE, 0);
    /* wide water pool on the right */
    for (int x = 67; x < GRID_W; x++)
        for (int y = GRID_H - 14; y <= GRID_H - 3; y++)
            raw_cell(x, y, E_WATER, 0);
    sprig(12);
    sprig(22);
    sprig(32);
    sprig(42);
}

/* ------------------------------------------------------------- drawing ----- */
static uint32_t elem_accent(uint8_t e)
{
    if (e == E_ERASE) return 0xd9534fu;
    if (e == E_FIRE)  return 0xff8a1fu;
    if (e == E_LAVA)  return 0xff7300u;
    return COLORS[e][0];
}

static uint32_t shade(uint32_t c, int pct)
{
    uint32_t r = ((c >> 16) & 0xffu) * (uint32_t)pct / 100u;
    uint32_t g = ((c >> 8) & 0xffu) * (uint32_t)pct / 100u;
    uint32_t b = (c & 0xffu) * (uint32_t)pct / 100u;
    return (r << 16) | (g << 8) | b;
}

static uint32_t cell_color(uint8_t t, int x, int y, uint8_t life)
{
    if (t == E_FIRE) {
        uint32_t h = (g_tick >> 1) + (uint32_t)(x * 5 + y * 3);
        if (life <= 8) return (h & 1u) ? 0xb53a12u : 0xdb4b19u;
        return COLORS[E_FIRE][h & 3u];
    }
    if (t == E_LAVA) {
        uint32_t h = (g_tick >> 2) + (uint32_t)(x * 3 + y * 5);
        return COLORS[E_LAVA][h & 3u];
    }
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u;
    uint32_t n = COLOR_N[t];
    return COLORS[t][n ? (h % n) : 0];
}

/* ----------------------------------------------- logical framebuffer ----- */
/* The raw surface is a 240x432 portrait panel.  Draw in a 432x240 logical
   landscape space and turn every write 90 degrees, so the app is used with
   the device held sideways and the Home button on the right. */
/* Physical panel column for a logical y (the view is turned 90 degrees). */
static inline int fb_col(int y) { return PANEL_W - 1 - y; }

static void fb_fill_rect(int x, int y, int w, int h, uint32_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0) return;
    hb_raw_fill_rect(fb_col(y + h - 1), x, h, w, c);
}

static void fb_outline(int x, int y, int w, int h, int t, uint32_t c)
{
    if (t <= 0 || x < 0 || y < 0 || x + w > FB_W || y + h > FB_H) return;
    hb_raw_rect_outline(fb_col(y + h - 1), x, h, w, t, c);
}

static void fb_put_px(int x, int y, uint32_t c)
{
    if ((unsigned)x >= (unsigned)FB_W || (unsigned)y >= (unsigned)FB_H) return;
    hb_raw_fb()[x * PANEL_W + fb_col(y)] = c | 0xff000000u;
}

static int glyph_index(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c >= '0' && c <= '9') return 26 + (c - '0');
    if (c == '-') return 36;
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
                        fb_put_px(x + c * scale + sx, y + r * scale + sy, col);
            }
        }
    }
}

static void draw_button(int x, int w, int active)
{
    fb_fill_rect(x, BTN_Y, w, BTN_H, active ? 0x2a4470u : 0x1d2534u);
    fb_outline(x, BTN_Y, w, BTN_H, 1, active ? 0x86b1ffu : 0x3a475du);
}

static void draw_x_icon(int cx, int cy, int r, uint32_t col)
{
    for (int i = -r; i <= r; i++) {
        fb_fill_rect(cx + i - 1, cy + i - 1, 2, 2, col);
        fb_fill_rect(cx + i - 1, cy - i - 1, 2, 2, col);
    }
}

static void draw_topbar(void)
{
    fb_fill_rect(0, 0, CANVAS_W, TOP_H, BG_BAR);
    fb_fill_rect(0, TOP_H - 1, CANVAS_W, 1, 0x2a3345u);

    /* selected-material swatch */
    fb_fill_rect(5, 5, 18, 18, 0x4b586eu);
    fb_fill_rect(6, 6, 16, 16, 0x0a0d14u);
    fb_fill_rect(7, 7, 14, 14, elem_accent(s_sel));

    /* selected-material name */
    const char *name = ELEM_NAME[s_sel];
    draw_text(29, 8, name, 2, 0x000000u);
    draw_text(28, 7, name, 2, FG_TEXT);

    /* brush-size button: B1 .. B5 */
    draw_button(BTN_SIZE_X, BTN_W, 0);
    char sz[3];
    sz[0] = 'B';
    sz[1] = (char)('0' + brush_radius());
    sz[2] = 0;
    draw_text(BTN_SIZE_X + (BTN_W - text_w(sz, 2)) / 2, 7, sz, 2, FG_TEXT);

    /* pause/play button */
    draw_button(BTN_PAUSE_X, BTN_W, s_paused);
    int pcx = BTN_PAUSE_X + BTN_W / 2;
    int pcy = BTN_Y + BTN_H / 2;
    uint32_t ic = s_paused ? 0xffffffu : 0xf4f6fbu;
    if (s_paused) {
        for (int c = 0; c < 9; c++) {
            int half = 4 - c / 2;
            fb_fill_rect(pcx - 4 + c, pcy - half, 1, half * 2 + 1, ic);
        }
    } else {
        fb_fill_rect(pcx - 5, pcy - 5, 4, 10, ic);
        fb_fill_rect(pcx + 1, pcy - 5, 4, 10, ic);
    }

    /* clear button */
    draw_button(BTN_CLEAR_X, BTN_W, 0);
    draw_x_icon(BTN_CLEAR_X + BTN_W / 2, pcy, 4, 0xff6b6bu);
}

static void draw_palette(void)
{
    fb_fill_rect(SIDE_X, 0, SIDE_W, FB_H, BG_TILE);
    fb_fill_rect(SIDE_X, 0, 1, FB_H, 0x2a3345u);
    for (int i = 0; i < PAL_N; i++) {
        uint8_t e = PALETTE[i];
        int col = i % PAL_COLS, row = i / PAL_COLS;
        int x = PAL_X + col * PAL_TW, y = PAL_Y + row * PAL_TH;
        int sel = (e == s_sel);
        uint32_t base = elem_accent(e);
        uint32_t bg = shade(base, sel ? 62 : 42);
        const char *nm = ELEM_NAME[e];
        const int sw = 8, gap = 2;
        int tw = text_w(nm, 1);
        int gx = x + (PAL_TW - (sw + gap + tw)) / 2;
        int ty = y + (PAL_TH - 7) / 2;

        fb_fill_rect(x + 1, y + 1, PAL_TW - 2, PAL_TH - 2, bg);
        if (sel)
            fb_outline(x + 1, y + 1, PAL_TW - 2, PAL_TH - 2, 1, 0xffffffu);
        fb_fill_rect(gx, y + (PAL_TH - sw) / 2, sw, sw, base);
        draw_text(gx + sw + gap + 1, ty + 1, nm, 1, 0x000000u);
        draw_text(gx + sw + gap, ty, nm, 1, sel ? 0xffffffu : FG_DIM);
    }
}

static void ring_px(int x, int y, uint32_t col)
{
    if (x < 0 || x >= CANVAS_W || y < CANVAS_Y || y >= CANVAS_Y + CANVAS_H) return;
    fb_put_px(x, y, col);
}

static void draw_ring(int cx, int cy, int r, uint32_t col)
{
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        ring_px(cx + x, cy + y, col);
        ring_px(cx + y, cy + x, col);
        ring_px(cx - y, cy + x, col);
        ring_px(cx - x, cy + y, col);
        ring_px(cx - x, cy - y, col);
        ring_px(cx - y, cy - x, col);
        ring_px(cx + y, cy - x, col);
        ring_px(cx + x, cy - y, col);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

static void draw_canvas(void)
{
    fb_fill_rect(0, CANVAS_Y, CANVAS_W, CANVAS_H, BG_CANVAS);
    uint32_t *fb = hb_raw_fb();
    for (int y = 0; y < GRID_H; y++) {
        int px0 = fb_col(CANVAS_Y + y * CELL + CELL - 1);
        for (int x = 0; x < GRID_W; x++) {
            int i = y * GRID_W + x;
            uint8_t t = g_cell[i];
            if (t == E_EMPTY) continue;
            uint32_t c = cell_color(t, x, y, g_life[i]);
            uint32_t *row0 = fb + (x * CELL) * PANEL_W + px0;
            uint32_t *row1 = row0 + PANEL_W;
            row0[0] = c; row0[1] = c;
            row1[0] = c; row1[1] = c;
        }
    }
    if (s_cursor_show) {
        int cx = s_cur_cx * CELL + CELL / 2;
        int cy = CANVAS_Y + s_cur_cy * CELL + CELL / 2;
        uint32_t col = (s_sel == E_ERASE) ? 0xff7b72u : 0xf8fafcu;
        draw_ring(cx, cy, brush_radius() * CELL + 1, col);
    }
}

static void draw_frame(void)
{
    draw_canvas();
    draw_topbar();
    draw_palette();
}

/* --------------------------------------------------------------- touch ----- */
static int in_rect(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static void canvas_press(int px, int py)
{
    int cx = px / CELL;
    int cy = (py - CANVAS_Y) / CELL;
    if (cx < 0) cx = 0;
    if (cx >= GRID_W) cx = GRID_W - 1;
    if (cy < 0) cy = 0;
    if (cy >= GRID_H) cy = GRID_H - 1;
    s_last_cx = cx;
    s_last_cy = cy;
    s_cur_cx = cx;
    s_cur_cy = cy;
    paint_brush(cx, cy, s_sel, brush_radius());
}

static void canvas_drag(int px, int py)
{
    int cx = px / CELL;
    int cy = (py - CANVAS_Y) / CELL;
    if (cx < 0) cx = 0;
    if (cx >= GRID_W) cx = GRID_W - 1;
    if (cy < 0) cy = 0;
    if (cy >= GRID_H) cy = GRID_H - 1;
    s_cur_cx = cx;
    s_cur_cy = cy;
    if (cx == s_last_cx && cy == s_last_cy) return;
    if (s_last_cx >= 0) paint_line(s_last_cx, s_last_cy, cx, cy);
    else paint_brush(cx, cy, s_sel, brush_radius());
    s_last_cx = cx;
    s_last_cy = cy;
}

static int pal_tile_at(int x, int y)
{
    if (x < PAL_X || y < PAL_Y) return -1;
    int col = (x - PAL_X) / PAL_TW;
    int row = (y - PAL_Y) / PAL_TH;
    if (col >= PAL_COLS || row >= PAL_ROWS) return -1;
    int tile = row * PAL_COLS + col;
    return tile < PAL_N ? tile : -1;
}

static void handle_touch(const hb_spoint_t *t)
{
    /* Panel coordinates are portrait; rotate them into the landscape view. */
    int px = t->x, py = t->y, down = t->down;
    if (px < 0) px = 0; else if (px >= PANEL_W) px = PANEL_W - 1;
    if (py < 0) py = 0; else if (py >= PANEL_H) py = PANEL_H - 1;
    int x = py, y = fb_col(px);

    if (down) {
        if (!s_prev_down) {
            s_press_x = x;
            s_press_y = y;
            s_tap_moved = 0;
            s_pressed_tile = -1;
            if (x < CANVAS_W && y >= CANVAS_Y) {
                s_zone = Z_CANVAS;
                s_cursor_show = 1;
                s_last_cx = -1;
                canvas_press(x, y);
            } else if (x < CANVAS_W && y < TOP_H) {
                if (in_rect(x, y, BTN_SIZE_X, BTN_Y, BTN_W, BTN_H))
                    s_zone = Z_SIZE;
                else if (in_rect(x, y, BTN_PAUSE_X, BTN_Y, BTN_W, BTN_H))
                    s_zone = Z_PAUSE;
                else if (in_rect(x, y, BTN_CLEAR_X, BTN_Y, BTN_W, BTN_H))
                    s_zone = Z_CLEAR;
                else
                    s_zone = Z_NONE;
            } else if (x >= SIDE_X) {
                int tile = pal_tile_at(x, y);
                s_zone = Z_PALETTE;
                if (tile >= 0) s_pressed_tile = tile;
            } else {
                s_zone = Z_NONE;
            }
        } else {
            if (s_zone == Z_CANVAS) {
                if (x < CANVAS_W && y >= CANVAS_Y) {
                    s_cursor_show = 1;
                    canvas_drag(x, y);
                } else {
                    s_cursor_show = 0;
                    s_last_cx = -1;
                }
            } else {
                if (iabs(x - s_press_x) + iabs(y - s_press_y) > 10)
                    s_tap_moved = 1;
            }
        }
    } else {
        if (s_prev_down) {
            if (s_zone == Z_CANVAS) {
                /* Drawing already happened while the finger was down. */
            } else if (!s_tap_moved) {
                if (s_zone == Z_SIZE) {
                    s_brush = (s_brush + 1) % 5;
                } else if (s_zone == Z_PAUSE) {
                    s_paused = !s_paused;
                    s_acc_ms = 0;
                } else if (s_zone == Z_CLEAR) {
                    clear_grid();
                    s_acc_ms = 0;
                } else if (s_zone == Z_PALETTE && s_pressed_tile >= 0) {
                    s_sel = PALETTE[s_pressed_tile];
                }
            }
        }
        s_zone = Z_NONE;
        s_cursor_show = 0;
        s_last_cx = -1;
    }
    s_prev_down = down;
}

/* --------------------------------------------------------- raw surface ----- */
void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    g_rng = 0x5a17c0deu;
    g_tick = 0;
    s_sel = E_SAND;
    s_brush = 1;
    s_paused = 0;
    s_zone = Z_NONE;
    s_prev_down = 0;
    s_cursor_show = 0;
    s_last_cx = -1;
    s_last_ms = hb_time_uptime_ms();
    s_acc_ms = 0;
    scene_starter();
}

void hb_raw_frame(const hb_spoint_t *t)
{
    handle_touch(t);

    uint32_t now = hb_time_uptime_ms();
    uint32_t dt = now - s_last_ms;
    s_last_ms = now;
    if (dt > 120u) dt = 120u;
    if (!s_paused) {
        s_acc_ms += dt;
        if (s_acc_ms > 66u) s_acc_ms = 66u;
        while (s_acc_ms >= 33u) {
            s_acc_ms -= 33u;
            sim_step();
        }
    }

    draw_frame();
}
