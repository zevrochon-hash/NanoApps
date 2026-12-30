/* Flash Cards - short generated sound effects (WAVs kept in /Data/FlashCards). */
#ifndef FC_SFX_H
#define FC_SFX_H

#include <stdint.h>

enum { SFX_TAP, SFX_CORRECT, SFX_WRONG, SFX_DONE, SFX_BEST, SFX_COUNT };

void sfx_init(void);
void sfx_play(int id);
void sfx_tick(uint32_t now_ms);

#endif /* FC_SFX_H */
