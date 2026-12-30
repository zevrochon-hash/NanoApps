/* Monkey Ball (fan clone) - short sound effects (WAVs kept in /Data/MonkeyBall). */
#ifndef MB_SFX_H
#define MB_SFX_H

#include <stdint.h>

enum { SFX_BANANA, SFX_GOAL, SFX_FALL, SFX_BUMP, SFX_COUNT };

void sfx_init(void);
void sfx_play(int id);
void sfx_tick(uint32_t dt_ms);

#endif /* MB_SFX_H */
