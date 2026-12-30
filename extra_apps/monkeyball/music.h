#ifndef MB_MUSIC_H
#define MB_MUSIC_H

#include <stdint.h>

/* Looping background tune for Monkey Ball. It plays during a run:
   music_play() at run start, music_stop() when the run ends,
   music_tick() once per frame after drawing, music_init() once at launch. */
void music_init(void);
void music_play(void);
void music_stop(void);
void music_tick(void);

#ifdef MB_TEST
enum { MB_MUSIC_OFF = 0, MB_MUSIC_RUNNING, MB_MUSIC_STOPPING, MB_MUSIC_DONE };
int mb_test_music_state(void);
const uint8_t *mb_test_music_desc(void);
const int16_t *mb_test_music_pcm(void);
int mb_test_music_frames(void);
uint32_t mb_test_music_clipped(void);
uint32_t mb_test_music_loop_ms(void);
int mb_test_music_rebuilds(void);
#endif

#endif /* MB_MUSIC_H */
