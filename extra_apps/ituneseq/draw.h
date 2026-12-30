#ifndef EQ_DRAW_H
#define EQ_DRAW_H

#include <stdint.h>
#include "eq.h"

void draw_init(void);
void draw_frame(const EqState *g, uint32_t now_ms);

#endif /* EQ_DRAW_H */
