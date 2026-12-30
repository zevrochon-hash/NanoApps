/*
 * Tiny Tower (fan clone for NanoApps, iPod nano 7) - game state and rules.
 *
 * A tower of floors grows up the screen: even floors are shops, odd floors
 * above the lobby are apartments. Shops sell stock for coins; a blueprint
 * floor above the tower takes coins and becomes the next floor. An elevator
 * carries neighbors from their apartments to the shops. The tower is saved
 * to /Data/TinyTower/save and restored on the next launch.
 */
#ifndef TT_GAME_H
#define TT_GAME_H

#include <stdint.h>

#define DATA_DIR   "/Data/TinyTower"
#define SAVE_PATH  DATA_DIR "/save"
#define SAVE_BYTES 17

#define SCREEN_W    240
#define SCREEN_H    432
#define VIEW_Y0     30                     /* HUD rows are 0..29 */
#define VIEW_BOTTOM 398                    /* tower base row at scroll 0 */
#define ROOM_X0     34                     /* elevator shaft is x 0..33 */
#define ROOM_CX     137                    /* center of the room area */
#define FLOOR_H     46

#define MAX_FLOORS      16
#define START_FLOORS    2                  /* lobby + first shop */
#define STOCK_MAX       3
#define APT_CAP         2
#define SHOP_KINDS      6
#define SHOP_PRICE0     6
#define SHOP_PRICE_STEP 4
#define BUILD_COST0     25
#define BUILD_COST_K    12
#define COINS_MAX       9999999

#define AUTOS_MS      3000                 /* each stocked shop sells one unit this often */
#define MOVEIN_MS     12000                /* a new neighbor arrives this often when there is room */
#define TAP_GATE_MS   180                  /* minimum gap between manual sales */
#define DRAG_PX       8
#define TAP_MAX_MS    600
#define POPUP_MS      800
#define POPUP_N       10
#define FLASH_MS      160
#define SAVE_EVERY_MS 2500
#define ELEV_PAUSE_MS 450
#define ELEV_STEP_Q   19661                /* elevator speed, Q16 floor units per ms (~2.6 floors/s) */

enum { FT_NONE = 0, FT_LOBBY, FT_SHOP, FT_APT };
enum { G_TITLE = 0, G_PLAY = 1 };
enum { POP_GOLD = 0, POP_WHITE, POP_RED };

typedef struct {
    uint8_t active;
    uint8_t floor;
    uint8_t col;
    uint16_t age_ms;
    char text[12];
} Popup;

typedef struct {
    /* saved tower */
    int coins;
    int floors;
    uint8_t stock[MAX_FLOORS + 1];
    uint8_t residents[MAX_FLOORS + 1];
    /* mode and time */
    int state;
    uint32_t now_ms;
    /* scrolling (px scrolled up from the base) */
    int scroll;
    /* elevator: position in Q16 floor units (floor 1 = 1<<16) */
    int elev_y16;
    int elev_to;
    int elev_pass;
    int elev_pause;
    uint32_t rng;
    /* timers */
    uint32_t sell_ms;
    uint32_t movein_ms;
    uint32_t last_sale_tap;
    uint8_t dirty;
    uint32_t last_save_ms;
    /* effects */
    Popup popups[POPUP_N];
    int popup_next;
    uint16_t flash_ms[MAX_FLOORS + 2];
    /* touch */
    uint8_t touch_active;
    uint8_t drag;
    uint8_t tap_used;
    int down_x, down_y, last_x, last_y;
    uint32_t down_ms;
    /* counters */
    int builds, sales, restocks;
} Game;

extern Game g_game;

void game_init(void);
void game_touch(int down, int x, int y);
void game_update(uint32_t now_ms);

/* rules and layout helpers (shared with the drawing code and tests) */
int floor_kind(int floor);         /* FT_* for a floor number 1..MAX_FLOORS */
int shop_index(int floor);         /* 0..SHOP_KINDS-1 shop type of a shop floor */
const char *shop_name(int floor);  /* "TACOS", "BOOKS", ... */
int floor_price(int floor);        /* coins for one sale on that shop floor */
int floor_cost(int floor);         /* coins to build that floor */
int apt_count(int floors);         /* apartments in a tower of that height */
int game_pop(const Game *g);       /* neighbors living in the tower */
int tower_max_scroll(const Game *g);
int floor_screen_top(const Game *g, int floor);  /* y of the top row of that floor */

#endif /* TT_GAME_H */
