#ifndef FG_DRAW_H
#define FG_DRAW_H

#include <stdint.h>
#include "game.h"

void draw_init(void);
void draw_frame(const FgGame *g, uint32_t now_ms);

#endif /* FG_DRAW_H */
