/*
 * app.h - Flash Cards screen state and public entry points. The host test
 * drives the app through hb_raw_init/app_init and hb_raw_frame/app_touch,
 * and reads rects and session state from g_app.
 */
#ifndef FC_APP_H
#define FC_APP_H

#include <stdint.h>
#include "deck.h"

#define FC_SCR_BROWSE   0
#define FC_SCR_DECK     1
#define FC_SCR_PRACTICE 2
#define FC_SCR_SETUP    3
#define FC_SCR_TEST     4
#define FC_SCR_RESULT   5

#define FC_MODE_PRACTICE 0
#define FC_MODE_TEST     1

#define FC_MAX_ENTRIES    48
#define FC_ROWS_PER_PAGE  6
#define FC_MAX_MENU       4

typedef struct { int16_t x, y, w, h; } FcRect;

typedef struct {
    char name[FC_NAME_LEN];
    uint8_t is_dir;
} FcEntry;

typedef struct {
    int screen;

    /* folder browser */
    char rel[96];                     /* open folder, relative to FC_DATA_DIR */
    FcEntry entries[FC_MAX_ENTRIES];
    int n_entries;
    int page;

    /* open deck */
    char deck_rel[FC_PATH_LEN];
    uint32_t deck_hash;
    FcDeck deck;

    /* practice / test session */
    int mode;
    int order[FC_MAX_CARDS];          /* question order -> card index */
    int q_n;                          /* questions in the session */
    int q_pos;                        /* current question */
    int chosen;                       /* picked option, -1 = not answered */
    int score;
    int test_len;
    int result_mode;
    int result_score, result_total, result_new, result_len;
    int reset_armed;

    /* question layout */
    int q_scale, q_panel_h, q_text_h, o_scale;
    FcRect opt_rect[FC_MAX_OPTS];
    int n_opt_rects;
    FcRect next_rect;
    int next_active;

    /* hit rects for the current screen */
    FcRect back_rect;
    int back_active;
    FcRect menu_rect[FC_MAX_MENU];
    int menu_kind[FC_MAX_MENU];
    int n_menu;
    FcRect row_rect[FC_ROWS_PER_PAGE];
    int row_idx[FC_ROWS_PER_PAGE];
    int n_rows;
    FcRect page_rect[2];              /* 0 = prev, 1 = next */
    int show_pager;

    uint32_t rng;
} FcApp;

extern FcApp g_app;

void app_init(void);
void app_touch(int down, int x, int y);
void draw_app(void);
void app_seed_rng(uint32_t seed);

#endif /* FC_APP_H */
