/*
 * Balatro (fan clone) - screen layout shared by drawing and touch handling.
 */
#ifndef BALATRO_LAYOUT_H
#define BALATRO_LAYOUT_H

/* palette */
#define C_CREAM 0xfff3d6u
#define C_DIM 0x93b3a6u
#define C_DIM2 0x63857au
#define C_GOLD 0xffc24au
#define C_GOLD_D 0xe0912eu
#define C_GOLD_L 0xffe08au
#define C_RED 0xff6f5eu
#define C_RED_D 0xb8443cu
#define C_BLUE 0x8fd0ffu
#define C_BLUE_D 0x2f7fc4u
#define C_GREEN 0x4fbf7au
#define C_GREEN_D 0x2f9a5fu
#define C_PAPER 0xfdf9ecu
#define C_INK 0x23242eu
#define C_DARK 0x06130fu
#define C_PANEL 0x10241fu
#define C_BORDER 0x2b574au

/* title */
#define T_NEW_X 40
#define T_NEW_Y 256
#define T_NEW_W 160
#define T_NEW_H 44
#define T_HELP_X 40
#define T_HELP_Y 310
#define T_HELP_W 160
#define T_HELP_H 40

/* help */
#define H_BACK_X 60
#define H_BACK_Y 384
#define H_BACK_W 120
#define H_BACK_H 36

/* jokers row (blind, play, shop) */
#define JOK_X0 6
#define JOK_Y 22
#define JOK_W 44
#define JOK_H 30
#define JOK_STEP 46

/* blind select */
#define B_PLAY_X 14
#define B_PLAY_Y 286
#define B_PLAY_W 212
#define B_PLAY_H 46
#define B_SKIP_X 14
#define B_SKIP_Y 340
#define B_SKIP_W 212
#define B_SKIP_H 38
#define B_ABANDON_X 60
#define B_ABANDON_Y 396
#define B_ABANDON_W 120
#define B_ABANDON_H 24

/* play screen */
#define S_PANEL_X 6
#define S_PANEL_Y 58
#define S_PANEL_W 228
#define S_PANEL_H 44
#define PZ_CARD_X0 6
#define PZ_CARD_Y 104
#define PZ_CARD_W 44
#define PZ_CARD_H 62
#define PZ_CARD_STEP 46
#define CBOX_X 12
#define CBOX_Y 190
#define CBOX_W 98
#define CBOX_H 46
#define MBOX_X 130
#define MBOX_Y 190
#define MBOX_W 98
#define MBOX_H 46
#define HX 12
#define HY0 248
#define HY1 322
#define HW 50
#define HH 68
#define HSTEP 55
#define HLIFT 6
#define HAND_HIT_Y0 (HY0 - HLIFT)
#define HAND_HIT_Y1 (HY1 + HH)
#define HAND_ROW_SPLIT 316
#define PL_PLAY_X 4
#define PL_PLAY_Y 394
#define PL_PLAY_W 96
#define PL_PLAY_H 32
#define PL_DISC_X 104
#define PL_DISC_Y 394
#define PL_DISC_W 84
#define PL_DISC_H 32
#define PL_SORT_X 192
#define PL_SORT_Y 394
#define PL_SORT_W 44
#define PL_SORT_H 32

/* cashout */
#define CO_BTN_X 40
#define CO_BTN_Y 348
#define CO_BTN_W 160
#define CO_BTN_H 44

/* shop */
#define SH_OFF0_X 8
#define SH_OFF1_X 122
#define SH_OFF_Y 62
#define SH_OFF_W 110
#define SH_OFF_H 118
#define SH_UP_X 8
#define SH_UP_Y 186
#define SH_UP_W 224
#define SH_UP_H 54
#define SH_REROLL_X 4
#define SH_REROLL_Y 388
#define SH_REROLL_W 76
#define SH_REROLL_H 36
#define SH_SELL_X 84
#define SH_SELL_Y 388
#define SH_SELL_W 72
#define SH_SELL_H 36
#define SH_NEXT_X 160
#define SH_NEXT_Y 388
#define SH_NEXT_W 76
#define SH_NEXT_H 36

/* win / over */
#define W_ENDLESS_X 28
#define W_ENDLESS_Y 314
#define W_ENDLESS_W 184
#define W_ENDLESS_H 44
#define W_TITLE_X 60
#define W_TITLE_Y 366
#define W_TITLE_W 120
#define W_TITLE_H 36
#define O_NEW_X 28
#define O_NEW_Y 318
#define O_NEW_W 184
#define O_NEW_H 44
#define O_TITLE_X 60
#define O_TITLE_Y 370
#define O_TITLE_W 120
#define O_TITLE_H 36

#endif
