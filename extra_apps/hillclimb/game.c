/*
 * game.c - rules of a Hill Climb run.
 *
 * A run starts from the title screen (tap anywhere) or the game over card
 * (tap after a short wait). Hold GAS (right half of the bottom strip) to
 * drive right, hold BRAKE (left half) to reverse; in a real jump GAS and
 * BRAKE spin the car for flips. Fuel burns all the time and faster on GAS;
 * fuel cans and coins float along the course. The run ends when the driver's
 * head touches the ground or the tank runs dry. The best distance and the
 * best coin count of a run are kept in /Data/HillClimb/save.
 */
#include "hb_sdk.h"
#include "game.h"
#include "layout.h"
#include "sfx.h"
#include "music.h"

Game g_game;

/* ---- save file: 'H' 'C' 1, best_m LE16, best_coins LE16, checksum ---- */
static uint8_t save_sum(const uint8_t *b, int n)
{
    uint8_t cs = 0x5au;
    for (int i = 0; i < n; i++) cs = (uint8_t)(((cs + (uint8_t)(b[i] ^ (uint8_t)(i * 29))) * 5u) + 11u);
    return cs;
}

static void save_best(const Game *g)
{
    uint8_t b[SAVE_BYTES];
    uint32_t m = (uint32_t)g->best_m > 0xffffu ? 0xffffu : (uint32_t)g->best_m;
    uint32_t c = (uint32_t)g->best_coins > 0xffffu ? 0xffffu : (uint32_t)g->best_coins;
    b[0] = 'H';
    b[1] = 'C';
    b[2] = 1u;
    b[3] = (uint8_t)(m & 0xffu);
    b[4] = (uint8_t)(m >> 8);
    b[5] = (uint8_t)(c & 0xffu);
    b[6] = (uint8_t)(c >> 8);
    b[7] = save_sum(b, 7);
    hb_fs_mkdir(DATA_DIR);
    (void)hb_fs_write(SAVE_PATH, b, SAVE_BYTES);
}

static void load_best(Game *g)
{
    uint8_t b[SAVE_BYTES];
    g->best_m = 0;
    g->best_coins = 0;
    if (hb_fs_size(SAVE_PATH) != SAVE_BYTES) return;
    if (hb_fs_read(SAVE_PATH, b, SAVE_BYTES) != SAVE_BYTES) return;
    if (b[0] != 'H' || b[1] != 'C' || b[2] != 1u) return;
    if (save_sum(b, 7) != b[7]) return;
    g->best_m = (int32_t)((uint32_t)b[3] | ((uint32_t)b[4] << 8));
    g->best_coins = (int32_t)((uint32_t)b[5] | ((uint32_t)b[6] << 8));
}

/* ---- helpers ---- */
int game_meters(const Game *g)
{
    return (int)(g->odo / 2560u);              /* 256/px, 10 px per meter */
}

static int cell_taken(const Game *g, uint32_t c)
{
    return (g->taken[c >> 3] >> (c & 7u)) & 1;
}

static void take_cell(Game *g, uint32_t c)
{
    g->taken[c >> 3] |= (uint8_t)(1u << (c & 7u));
}

static void popup(Game *g, const char *msg, fx wx, fx wy)
{
    int i = 0;
    while (msg[i] && i < (int)sizeof(g->popup) - 1) { g->popup[i] = msg[i]; i++; }
    g->popup[i] = 0;
    g->popup_x = wx;
    g->popup_y = wy;
    g->popup_until = g->now_ms + 900u;
}

static void toast(Game *g, const char *msg)
{
    int i = 0;
    while (msg[i] && i < (int)sizeof(g->toast) - 1) { g->toast[i] = msg[i]; i++; }
    g->toast[i] = 0;
    g->toast_until = g->now_ms + 1800u;
}

static void place_camera(Game *g, int snap)
{
    g->cam_x = (fx)((uint32_t)g->car.x - FX(CAM_X_PX));   /* wraps with the world */
    fx ty = g->car.y - FX(CAM_Y_PX);
    if (snap) g->cam_y = ty;
    else g->cam_y += (ty - g->cam_y) / 7;
}

/* ---- state changes ---- */
static void start_run(Game *g)
{
    g->state = G_PLAY;
    car_reset(&g->car, FX(START_X_PX), -FX(9));
    place_camera(g, 1);
    g->fuel = FUEL_FULL;
    g->coins = 0;
    g->odo = 0;
    g->new_best = 0;
    g->over_reason = 0;
    for (unsigned i = 0; i < sizeof g->taken; i++) g->taken[i] = 0;
    g->last_cell = terrain_cell(g->car.x);
    g->airborne = 0;
    g->air_flips = 0;
    g->air_t = 0;
    g->spin = 0;
    g->last_ux = FX_ONE;
    g->last_uy = 0;
    g->last_x = g->car.x;
    g->phys_acc = 0;
    g->gas = g->brake = 0;
    g->popup[0] = 0;
    g->toast[0] = 0;
    g->popup_until = g->toast_until = 0;
    sfx_play(SFX_START);
    music_play();                          /* the tune runs from start to the end of the run */
}

static void end_run(Game *g, int reason)
{
    g->state = G_OVER;
    g->over_reason = (uint8_t)reason;
    g->over_ms = g->now_ms;
    g->gas = g->brake = 0;
    g->airborne = 0;
    g->popup[0] = 0;
    int m = game_meters(g);
    int changed = g->new_best;
    if (m > g->best_m) { g->best_m = m; g->new_best = 1; changed = 1; }
    if (g->coins > g->best_coins) { g->best_coins = g->coins; changed = 1; }
    if (changed) save_best(g);
    music_stop();
    sfx_play(reason == OVER_CRASH ? SFX_CRASH : SFX_EMPTY);
}

/* ---- items ---- */
static void collect_items(Game *g, int cell)
{
    for (int k = -1; k <= 1; k++) {
        uint32_t cj = (uint32_t)(cell + k) & (ITEM_CELLS - 1);
        if (cell_taken(g, cj)) continue;
        int type = terrain_item_type((int32_t)cj);
        if (type == ITEM_NONE) continue;
        fx ix = (fx)(cj << 21);                /* cell * 32 px */
        fx iy = terrain_item_y((int32_t)cj);
        fx dx = fx_diff(g->car.x, ix);
        fx dy = g->car.y - iy;
        fx lim = type == ITEM_FUEL ? FX(19) : FX(17);   /* pickup radius */
        if (dx < -lim || dx > lim || dy < -lim || dy > lim) continue;
        if (fmul(dx, dx) + fmul(dy, dy) >= fmul(lim, lim)) continue;
        take_cell(g, cj);
        if (type == ITEM_FUEL) {
            g->fuel += FUEL_CAN;
            if (g->fuel > FUEL_FULL) g->fuel = FUEL_FULL;
            popup(g, "FUEL +30", ix, iy - FX(14));
            sfx_play(SFX_FUEL);
        } else {
            g->coins += 1;
            sfx_play(SFX_COIN);
        }
    }
}

/* ---- air time and flips ---- */
static void track_air(Game *g, fx dt_s)
{
    fx ux = g->car.ux, uy = g->car.uy;
    if (!g->car.touch) {
        if (!g->airborne) {
            g->airborne = 1;
            g->air_flips = 0;
            g->air_t = 0;
            g->spin = 0;
        }
        g->air_t += dt_s;
        g->spin -= fmul(g->last_ux, uy) - fmul(g->last_uy, ux);
        const fx FULL = 411775;                /* 2*pi in Q16 */
        if (g->spin >= FULL) {
            g->spin -= FULL;
            g->coins += FLIP_WORTH;
            g->air_flips++;
            popup(g, "BACKFLIP! +10", g->car.x, g->car.y - FX(44));
            sfx_play(SFX_FLIP);
        } else if (g->spin <= -FULL) {
            g->spin += FULL;
            g->coins += FLIP_WORTH;
            g->air_flips++;
            popup(g, "FRONTFLIP! +10", g->car.x, g->car.y - FX(44));
            sfx_play(SFX_FLIP);
        }
    } else {
        if (g->airborne) {
            if (!g->air_flips && g->air_t >= AIR_BONUS_T) {
                g->coins += AIR_WORTH;
                popup(g, "AIR +5", g->car.x, g->car.y - FX(44));
                sfx_play(SFX_FLIP);
            }
            g->airborne = 0;
        }
        g->spin = 0;
        g->air_t = 0;
    }
    g->last_ux = ux;
    g->last_uy = uy;
}

/* ---- per-frame update ---- */
void game_update(uint32_t now_ms)
{
    Game *g = &g_game;
    uint32_t dt = now_ms - g->last_ms;
    g->last_ms = now_ms;
    g->now_ms = now_ms;
    if (dt > 100u) dt = 100u;
    int pressed = g->down && !g->prev_down;
    g->prev_down = g->down;

    if (g->state == G_TITLE) {
        if (pressed) start_run(g);
        return;
    }
    if (g->state == G_OVER) {
        if (pressed && now_ms - g->over_ms >= RETRY_WAIT_MS) start_run(g);
        return;
    }

    /* pedals: the bottom strip is split in two; no pedal above it */
    g->gas = g->down && g->ty >= PED_ZONE_Y && g->tx >= PED_SPLIT;
    g->brake = g->down && g->ty >= PED_ZONE_Y && g->tx < PED_SPLIT;

    int gas = g->gas && g->fuel > 0;
    int brake = g->brake && g->fuel > 0 && g->car.x > FX(22);   /* no reversing off the start */

    /* physics in fixed 4 ms steps */
    g->phys_acc += dt;
    int steps = 0;
    while (g->phys_acc >= CAR_TICK_MS && steps < 26) {
        car_step(&g->car, gas, brake);
        int32_t dx = fx_diff(g->car.x, g->last_x);
        g->last_x = g->car.x;
        if (dx > 0) g->odo += (uint32_t)(dx >> 8);
        g->phys_acc -= CAR_TICK_MS;
        steps++;
    }
    if (g->car.x < FX(20) && g->car.vx < 0) { g->car.x = FX(20); g->car.vx = 0; }
    if (g->car.y > FX(2000) || g->car.y < -FX(2000)) { end_run(g, OVER_CRASH); return; } /* safety net */

    /* fuel */
    int32_t burn = ((int32_t)dt * (FUEL_IDLE_MS + (gas ? FUEL_GAS_MS : 0)) + 500) / 1000;
    g->fuel -= burn;
    if (g->fuel <= 0) { g->fuel = 0; end_run(g, OVER_FUEL); return; }

    /* items, reset the taken flags after a full lap of the course */
    int cell = terrain_cell(g->car.x);
    if (g->last_cell - cell > ITEM_CELLS / 2) {
        for (unsigned i = 0; i < sizeof g->taken; i++) g->taken[i] = 0;
    }
    g->last_cell = cell;
    collect_items(g, cell);

    /* air time, flips */
    fx dt_s = (fx)(((uint32_t)dt << 16) / 1000u);
    track_air(g, dt_s);

    /* the driver's head touches the ground: crash */
    if (car_head_y(&g->car) > terrain_height(car_head_x(&g->car))) {
        end_run(g, OVER_CRASH);
        return;
    }

    /* live best: toast once, keep best_m current for the HUD-less title card */
    int m = game_meters(g);
    if (m > g->best_m) {
        if (!g->new_best) {
            g->new_best = 1;
            toast(g, "NEW BEST!");
        }
        g->best_m = m;
    }

    place_camera(g, 0);
}

void game_touch(int down, int x, int y)
{
    Game *g = &g_game;
    if (x < 0) x = 0;
    if (x > 239) x = 239;
    if (y < 0) y = 0;
    if (y > 431) y = 431;
    g->down = down ? 1 : 0;
    g->tx = x;
    g->ty = y;
}

void game_init(void)
{
    Game *g = &g_game;
    for (unsigned i = 0; i < sizeof *g; i++) ((uint8_t *)g)[i] = 0;
    load_best(g);
    g->state = G_TITLE;
    car_reset(&g->car, FX(60), -FX(9));
    g->cam_x = g->car.x - FX(TITLE_CAM_X);
    g->cam_y = g->car.y - FX(TITLE_CAM_Y);
    g->last_cell = terrain_cell(g->car.x);
    g->last_ux = FX_ONE;
    g->last_ms = hb_time_uptime_ms();
    g->now_ms = g->last_ms;
}
