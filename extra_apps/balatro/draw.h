#ifndef BALATRO_DRAW_H
#define BALATRO_DRAW_H

#include <stdint.h>
#include "game.h"

void draw_init(void);
void draw_frame(const Game *g, uint32_t now_ms);
void draw_toast(const char *msg);

#endif
