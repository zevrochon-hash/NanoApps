#ifndef MB_DRAW_H
#define MB_DRAW_H

#include <stdint.h>
#include "game.h"

void draw_init(void);
void draw_frame(const MbGame *g, uint32_t now_ms);

/* Draw the monkey ball (used by the title and done screens too). */
void draw_monkey_ball(int cx, int cy, int r, float lean_x, float lean_y);

#endif /* MB_DRAW_H */
