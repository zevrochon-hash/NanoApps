/*
 * app.h - Subway Surfers (fan clone) state, layout and entry points.
 *
 * An endless three-lane runner: swipe left/right to change lane, up to jump
 * over low barriers, down to roll under high signs. Trains block a lane
 * completely. Collect coins and grab magnet and 2x power-ups. A hoverboard
 * saves the run from one crash, and a jetpack flies over every obstacle for a
 * short time. The shop sells more gear for coins. The best score, coin bank
 * and owned gear live in /Data/SubwaySurfers/save.
 */
#ifndef SUB_APP_H
#define SUB_APP_H

#include <stdint.h>

#define SUB_DATA_DIR      "/Data/SubwaySurfers"
#define SUB_SAVE_PATH     SUB_DATA_DIR "/save"
#define SUB_SFX_VER_PATH  SUB_DATA_DIR "/sfx.ver"

enum { ST_TITLE = 0, ST_HELP, ST_PLAY, ST_PAUSED, ST_OVER, ST_SHOP };

enum {
    ENT_NONE = 0,
    ENT_COIN,
    ENT_BARRIER,
    ENT_SIGN,
    ENT_TRAIN,
    ENT_MAGNET,
    ENT_DOUBLE
};

enum { SFX_CLICK = 0, SFX_JUMP, SFX_ROLL, SFX_LANE, SFX_COIN, SFX_POWER, SFX_CRASH, SFX_COUNT };

#define SUB_ENT_MAX   96
#define SUB_PART_MAX  36

#define SUB_LANE_HALF 64.0f
#define SUB_JUMP_TIME 0.62f
#define SUB_ROLL_TIME 0.46f
#define SUB_POWER_TIME 8.0f
#define SUB_BOARD_TIME 1.6f   /* hoverboard ride after it blocks a crash */
#define SUB_JET_TIME   6.0f   /* jetpack flight time */
#define SUB_LAND_GRACE 0.7f   /* brief safety after the jetpack lands */
#define SUB_JET_LIFT   104.0f /* drawn height of the runner in flight */

#define HOVER_PRICE 100
#define JET_PRICE   150
#define ITEM_MAX    9

/* Shared layout: title, help, pause and game-over buttons. */
#define T_START_X 44
#define T_START_Y 286
#define T_START_W 152
#define T_START_H 38
#define T_SHOP_X  44
#define T_SHOP_Y  332
#define T_SHOP_W  152
#define T_SHOP_H  30
#define T_HELP_X  44
#define T_HELP_Y  368
#define T_HELP_W  152
#define T_HELP_H  30

#define S_BACK_X  54
#define S_BACK_Y  340
#define S_BACK_W  132
#define S_BACK_H  38
#define S_BOARD_X 104
#define S_BOARD_Y 154
#define S_BOARD_W 104
#define S_BOARD_H 32
#define S_JET_X   104
#define S_JET_Y   268
#define S_JET_W   104
#define S_JET_H   32

#define H_BACK_X  54
#define H_BACK_Y  336
#define H_BACK_W  132
#define H_BACK_H  38

#define P_PAUSE_X 204
#define P_PAUSE_Y 4
#define P_PAUSE_W 30
#define P_PAUSE_H 28

#define J_BTN_X   172
#define J_BTN_Y   4
#define J_BTN_W   28
#define J_BTN_H   28

#define P_RES_X   48
#define P_RES_Y   196
#define P_RES_W   144
#define P_RES_H   42
#define P_QUIT_X  48
#define P_QUIT_Y  250
#define P_QUIT_W  144
#define P_QUIT_H  34

#define O_RETRY_X 44
#define O_RETRY_Y 230
#define O_RETRY_W 152
#define O_RETRY_H 42
#define O_MENU_X  44
#define O_MENU_Y  282
#define O_MENU_W  152
#define O_MENU_H  34

typedef struct {
    float z;           /* near face distance ahead of the player */
    float len;         /* length along the track */
    float h;           /* coin height above the rails */
    uint8_t type;
    int8_t lane;
    uint8_t variant;
    uint8_t passed;    /* already cleared by a jump, roll or pickup */
} SubEnt;

typedef struct {
    float x, y, vx, vy;
    float life, max_life;
    uint32_t rgb;
    uint8_t size;
    uint8_t active;
} SubParticle;

typedef struct {
    int screen;
    float dist;        /* distance run in this run (score base) */
    float scroll;      /* background travel (also moves on the title) */
    float speed;
    float score_f;
    int score;
    int coins;
    int best;
    int bank;
    uint32_t runs;
    int lane;          /* target lane: -1, 0, 1 */
    float lane_x;      /* smoothed lane for drawing */
    float jump_t;      /* 0 = grounded, else 0..1 through the jump */
    float roll_t;      /* seconds of roll left */
    float magnet_t;
    float double_t;
    float board_t;     /* hoverboard ride time left after it saves a run */
    float jet_t;       /* jetpack flight time left */
    float land_t;      /* short safety time after landing from a jetpack */
    int boards;        /* hoverboards owned */
    int jets;          /* jetpacks owned */
    float spawn_at;    /* distance to the next spawned pattern */
    float hint_t;      /* tutorial hint time left */
    float crash_flash; /* red flash after a crash */
    float time;        /* total animation time */
    int new_best;
    int last_coin_pts;
    SubEnt ent[SUB_ENT_MAX];
    SubParticle part[SUB_PART_MAX];
    uint32_t rng;
    int run_count;
} SubApp;

extern SubApp g_app;

void app_init(void);
void app_touch(int down, int x, int y);
void app_tick(uint32_t now_ms);
void draw_app(void);
void app_seed_rng(uint32_t seed);

#ifdef SUB_TEST
SubApp *sub_test_app(void);
int  sub_test_sfx_count(int id);
void sub_test_sfx_reset(void);
void sub_test_clear_ents(void);
void sub_test_spawn(int type, int lane, float z, float len, float h, int variant);
void sub_test_autospawn(int on);
void sub_test_set_stats(int score, int coins);
#endif

#endif /* SUB_APP_H */
