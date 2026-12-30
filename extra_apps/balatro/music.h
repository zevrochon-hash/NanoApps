#ifndef BALATRO_MUSIC_H
#define BALATRO_MUSIC_H

#include <stdint.h>

/* Looping background tune for Balatro. Call music_init() once at launch
   and music_tick() once per frame, after drawing. */
void music_init(void);
void music_tick(void);

#ifdef BAL_TEST
enum { BAL_MUSIC_OFF = 0, BAL_MUSIC_RUNNING, BAL_MUSIC_STOPPING, BAL_MUSIC_DONE };
int bal_test_music_state(void);
const uint8_t *bal_test_music_desc(void);
const int16_t *bal_test_music_pcm(void);
int bal_test_music_frames(void);
uint32_t bal_test_music_clipped(void);
uint32_t bal_test_music_loop_ms(void);
#endif

#endif /* BALATRO_MUSIC_H */
