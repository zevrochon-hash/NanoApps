/* Hill Climb (fan clone) - short sound effects (WAVs kept in /Data/HillClimb). */
#ifndef HC_SFX_H
#define HC_SFX_H

#include <stdint.h>

enum { SFX_START, SFX_COIN, SFX_FUEL, SFX_FLIP, SFX_CRASH, SFX_EMPTY, SFX_COUNT };

void sfx_init(void);
void sfx_play(int id);
void sfx_tick(uint32_t dt_ms);

#endif
