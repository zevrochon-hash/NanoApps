/* Hill Climb (fan clone) - endless rolling hills and item layout. Pure
 * functions of world x, so any position can be evaluated on demand. The
 * course repeats every WORLD_WRAP px (3276.8 m): the 32-bit Q16 position
 * wraps there on its own, and the terrain and the items wrap with it. */
#ifndef HC_TERRAIN_H
#define HC_TERRAIN_H

#include "fix.h"

#define TERRAIN_FLAT_X    FX(130)    /* flat run-in after the start line */
#define TERRAIN_RAMP_X    FX(280)    /* hills reach full height over this */
#define ITEM_CELLS        1024       /* cells per world wrap (32768 px, 32 px each) */
#define FUEL_EVERY        32         /* fuel can every 32 cells (1024 px = 102.4 m) */
#define FUEL_CELL         8          /* ... starting at cell 8 (25.6 m) */

enum { ITEM_NONE = 0, ITEM_COIN = 1, ITEM_FUEL = 2 };

fx terrain_height(fx x);                  /* ground y at world x (px, Q16; down is +) */
fx terrain_slope(fx x);                   /* dy/dx at world x */
int32_t terrain_cell(fx x);               /* item cell (0..ITEM_CELLS-1) at world x */
int terrain_item_type(int32_t cell);      /* ITEM_* for a cell */
fx terrain_item_y(int32_t cell);          /* item center y (px, Q16) */

#endif /* HC_TERRAIN_H */
