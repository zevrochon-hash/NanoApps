#ifndef HC_MUSIC_H
#define HC_MUSIC_H

#include <stdint.h>

/* Looping background tune for Hill Climb. It plays only during a run:
   music_play() at run start, music_stop() at run end, music_tick() once per
   frame after drawing, music_init() once at launch. */
void music_init(void);
void music_play(void);
void music_stop(void);
void music_tick(void);

#ifdef HC_TEST
enum { HC_MUSIC_OFF = 0, HC_MUSIC_RUNNING, HC_MUSIC_STOPPING, HC_MUSIC_DONE };
int hc_test_music_state(void);
const uint8_t *hc_test_music_desc(void);
const int16_t *hc_test_music_pcm(void);
int hc_test_music_frames(void);
uint32_t hc_test_music_clipped(void);
uint32_t hc_test_music_loop_ms(void);
int hc_test_music_rebuilds(void);
#endif

#endif /* HC_MUSIC_H */
