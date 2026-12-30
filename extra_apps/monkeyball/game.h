#ifndef MB_GAME_H
#define MB_GAME_H

#include <stdint.h>

#define SCREEN_W     240
#define SCREEN_H     432
#define DATA_DIR     "/Data/MonkeyBall"
#define SAVE_PATH    DATA_DIR "/save"
#define SAVE_BYTES   8

/* ball and world sizes (world units: one floor tile is 1 x 1) */
#define BALL_R       0.45f
#define PILLAR_R     0.34f
#define MAX_BANANAS  12
#define MAX_PILLARS  10
#define JOY_R        40
#define GOAL_R2      (0.42f * 0.42f)
#define BANANA_R2    (0.62f * 0.62f)
#define CLEAR_MS     1150u

/* physics */
#define BALL_ACC     10.5f     /* tilt acceleration, units / s^2 */
#define BALL_DRAG    2.1f      /* velocity drag, 1 / s */
#define BALL_MAXV2   (5.0f * 5.0f)
#define GRAVITY      26.0f     /* falling */
#define FALL_Z       (-4.5f)   /* respawn below this height */

#define G_TITLE 0
#define G_PLAY  1
#define G_DONE  2

typedef struct {
    float x, y;
    uint8_t taken;
} MbBanana;

typedef struct {
    float x, y;
} MbPillar;

typedef struct {
    int state;                  /* G_TITLE / G_PLAY / G_DONE */
    int stage;                  /* 0..STAGE_COUNT-1 */
    float px, py, vx, vy;       /* ball position and velocity */
    float z, vz;                /* height above the floor (negative = falling) */
    int falling;                /* 1 while dropping off the stage */
    int cleared;                /* 1 during the goal drop animation */
    uint32_t cleared_ms;
    int bananas_taken, banana_total;
    int attempt_score;          /* banana points of the current attempt */
    int score, best, new_best;
    uint32_t run_ms, now_ms, last_ms;
    char toast[16];
    uint32_t toast_until;
    char popup[24];
    uint32_t popup_until;
    /* virtual joystick */
    int joy_active;
    int joy_x0, joy_y0, joy_dx, joy_dy;
    /* stage runtime */
    float start_x, start_y, goal_x, goal_y;
    int has_goal;
    MbBanana banana[MAX_BANANAS];
    int nb;
    MbPillar pillar[MAX_PILLARS];
    int np;
} MbGame;

extern MbGame g_game;

void game_init(void);
void game_start_run(void);
void game_setup_stage(int idx);
void game_touch(int down, int x, int y);
void game_update(uint32_t now_ms);
void game_save_best(void);

#endif /* MB_GAME_H */
