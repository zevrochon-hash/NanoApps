#ifndef FG_GAME_H
#define FG_GAME_H

#include <stdint.h>

#define SCREEN_W       240
#define SCREEN_H       432
#define DATA_DIR       "/Data/FlyingGorilla"
#define SAVE_PATH      DATA_DIR "/save"
#define SAVE_BYTES     8

/* play field: sky from the top to GROUND_Y, ground strip below */
#define GROUND_Y       384

/* the gorilla: x is fixed, gy is the center height. The sprite is drawn
   around radius 13; hit tests use the slightly smaller GORILLA_HIT_R. */
#define GORILLA_X      70
#define GORILLA_HIT_R  9.0f
#define REST_GY        (GROUND_Y - 10)   /* center height when resting on the ground */
#define CEIL_Y         14.0f

/* flight physics (pixels and seconds) */
#define START_GY       210.0f            /* gorilla center height at run start */
#define GRAVITY        980.0f
#define FLAP_V         (-265.0f)         /* upward speed set by one flap */
#define MAX_FALL       430.0f

/* obstacle pairs (jungle pillars) */
#define PILLAR_W       34
#define MAX_OBST       4
#define OBST_SPACING   150.0f
#define GAP_START      112.0f
#define GAP_MIN        88.0f
#define SPEED_START    78.0f
#define SPEED_MAX      122.0f
#define SPEED_ACC      1.9f              /* speed gain per point */
#define GAP_SHRINK     1.5f              /* gap loss per point */
#define GAP_MARGIN     46.0f             /* free sky above and below every gap */
#define FIRST_X        (SCREEN_W + 10)   /* where the first obstacle appears */

/* timers (ms) */
#define FLAP_ANIM_MS   220u              /* arm stroke time after a flap */
#define HIT_FLASH_MS   110u
#define DEAD_PANEL_MS  450u              /* delay before GAME OVER accepts a tap */

#define G_TITLE 0
#define G_PLAY  1
#define G_DEAD  2

typedef struct {
    float x;                 /* left edge */
    float gap_y;             /* gap center */
    float gap;               /* gap height */
    uint8_t scored;
    uint8_t active;
} FgObstacle;

typedef struct {
    int state;               /* G_TITLE / G_PLAY / G_DEAD */
    float gy, vy;            /* gorilla center height and speed (+ = down) */
    uint32_t flap_ms;        /* ms since the last flap */
    float speed;             /* scroll speed, px/s */
    float gap;               /* gap height for new obstacles */
    float scroll;            /* world scroll, px (clouds, hills, ground) */
    float spawn_x;           /* where the next obstacle appears */
    uint32_t rng;
    FgObstacle ob[MAX_OBST];
    int score, best, new_best;
    uint32_t last_ms;
    uint32_t dead_ms;        /* ms since the crash */
    uint32_t flash_ms;       /* ms left of the white hit flash */
} FgGame;

extern FgGame g_game;

void game_init(void);
void game_start_run(void);
void game_touch(int down, int x, int y);
void game_update(uint32_t now_ms);

#endif /* FG_GAME_H */
