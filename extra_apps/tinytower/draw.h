#ifndef TT_DRAW_H
#define TT_DRAW_H

#include <stdint.h>
#include "game.h"

void draw_init(void);
void draw_frame(const Game *g, uint32_t now_ms);

#endif /* TT_DRAW_H */
