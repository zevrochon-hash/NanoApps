/* Garage Band (fan clone) - screen layout, 240x432. */
#ifndef GB_LAYOUT_H
#define GB_LAYOUT_H

#include "song.h"

#ifndef FB_W
#define FB_W GB_FB_W
#endif
#ifndef FB_H
#define FB_H GB_FB_H
#endif

/* header */
#define HD_H 26

/* transport row */
#define PL_X 8
#define PL_Y 28
#define PL_W 104
#define PL_H 38
#define BPM_X 118
#define BPM_Y 28
#define BPM_W 114
#define BPM_H 38

/* bar tabs */
#define TB_Y 70
#define TB_W 108
#define TB_H 26
#define TB0_X 8
#define TB1_X 124

/* step grid: 4 track rows, 8 step cells (one bar page). Cells are drawn
 * CELL_W wide; the touch area spans the whole pitch so there are no dead
 * gaps between steps and rows. */
#define GRID_LABEL_X 6
#define GRID_LABEL_W 42
#define GRID_LABEL_HIT_W (GRID_X - GRID_LABEL_X)
#define GRID_X 52
#define GRID_Y 100
#define CELL_W 22
#define CELL_H 44
#define CELL_PITCH 23
#define ROW_PITCH 48

/* hints, buttons, toast */
#define HINT1_Y 298
#define HINT2_Y 310
#define BTN_Y 332
#define BTN_W 88
#define BTN_H 40
#define SAVE_X 24
#define DEMO_X 128
#define TOAST_Y 388
#define FOOT_Y 416

#endif /* GB_LAYOUT_H */
