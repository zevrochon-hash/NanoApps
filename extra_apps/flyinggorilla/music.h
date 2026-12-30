#ifndef FG_MUSIC_H
#define FG_MUSIC_H

#include <stdint.h>

/* Looping background tune for Flying Gorilla. It plays during a run:
   music_play() at run start, music_stop() on a crash,
   music_tick() once per frame after drawing, music_init() once at launch. */
void music_init(void);
void music_play(void);
void music_stop(void);
void music_tick(void);

#ifdef FG_TEST
enum { FG_MUSIC_OFF = 0, FG_MUSIC_RUNNING, FG_MUSIC_STOPPING, FG_MUSIC_DONE };
int fg_test_music_state(void);
const uint8_t *fg_test_music_desc(void);
const int16_t *fg_test_music_pcm(void);
int fg_test_music_frames(void);
uint32_t fg_test_music_clipped(void);
uint32_t fg_test_music_loop_ms(void);
int fg_test_music_rebuilds(void);
#endif

#endif /* FG_MUSIC_H */
