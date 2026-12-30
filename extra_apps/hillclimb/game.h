/*
 * game.h - Hill Climb game state: title / play / over, fuel, coins, distance,
 * air flips, the save file and touch handling. All fixed-point Q16.
 */
#ifndef HC_GAME_H
#define HC_GAME_H

#include "fix.h"
#include "physics.h"
#include "terrain.h"

#define DATA_DIR        "/Data/HillClimb"
#define SAVE_PATH       DATA_DIR "/save"
#define SAVE_BYTES      8u

#define FUEL_FULL       100000        /* thousandths of a full tank */
#define FUEL_CAN        30000         /* one can adds 30 % */
#define FUEL_IDLE_MS    4500          /* thousandths burned per second, coasting */
#define FUEL_GAS_MS     2500          /* extra per second while GAS is held */
#define FUEL_WARN       18000         /* below 18 % the bar blinks red */

#define FLIP_WORTH      10
#define AIR_WORTH       5
#define AIR_BONUS_T     FX(1.0)       /* air time that earns the air bonus */

enum { G_TITLE = 0, G_PLAY, G_OVER };
enum { OVER_CRASH = 0, OVER_FUEL };

typedef struct {
    uint8_t state;
    Car car;
    fx cam_x, cam_y;              /* world position of the view's top-left */
    /* touch */
    int down, prev_down;
    int tx, ty;
    int gas, brake;               /* pedals held (drawn pressed) */
    /* run */
    int32_t fuel;                 /* 0..FUEL_FULL */
    int32_t coins;
    uint32_t odo;                 /* forward distance, 1/256 px */
    uint8_t taken[ITEM_CELLS / 8];
    int32_t last_cell;
    /* air / flips */
    uint8_t airborne;
    uint8_t air_flips;
    fx air_t, spin, last_ux, last_uy;
    /* best (save file) */
    int32_t best_m, best_coins;
    uint8_t new_best;
    /* end of run */
    uint8_t over_reason;
    uint32_t over_ms;
    /* clock */
    uint32_t last_ms, now_ms;
    uint32_t phys_acc;
    fx last_x;
    /* popup over the car and toast under the HUD */
    fx popup_x, popup_y;
    char popup[20];
    uint32_t popup_until;
    char toast[20];
    uint32_t toast_until;
} Game;

extern Game g_game;

void game_init(void);
void game_update(uint32_t now_ms);
void game_touch(int down, int x, int y);      /* feed each frame's touch state */
int  game_meters(const Game *g);              /* forward distance in meters */

#endif /* HC_GAME_H */
