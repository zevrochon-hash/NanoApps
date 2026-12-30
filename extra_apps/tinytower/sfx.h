/* Tiny Tower (fan clone) - short sound effects (WAVs kept in /Data/TinyTower). */
#ifndef TT_SFX_H
#define TT_SFX_H

#include <stdint.h>

enum { SFX_SELL, SFX_STOCK, SFX_BUILD, SFX_DING, SFX_MOVEIN, SFX_DENY, SFX_COUNT };

void sfx_init(void);
void sfx_play(int id);
void sfx_tick(uint32_t dt_ms);

#endif
