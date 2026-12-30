/* Flying Gorilla (fan clone) - short sound effects (WAVs kept in /Data/FlyingGorilla). */
#ifndef FG_SFX_H
#define FG_SFX_H

#include <stdint.h>

enum { SFX_FLAP, SFX_POINT, SFX_CRASH, SFX_COUNT };

void sfx_init(void);
void sfx_play(int id);
void sfx_tick(uint32_t dt_ms);

#endif /* FG_SFX_H */
