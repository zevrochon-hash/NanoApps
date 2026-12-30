#ifndef EQ_MUSIC_H
#define EQ_MUSIC_H

#include <stdint.h>

/* Looping demo song through the equalizer. music_init() once at launch,
   music_tick() once per frame after drawing. The module follows g_eq:
   it rebuilds the buffer (synth + EQ render) and restarts the loop when the
   curve, the on/off switch or the track changes, and stops on pause or Home. */
void music_init(void);
void music_tick(void);

#ifdef EQ_TEST
enum { EQ_MUSIC_OFF = 0, EQ_MUSIC_RUNNING, EQ_MUSIC_STOPPING };
int eq_test_music_state(void);
const uint8_t *eq_test_music_desc(void);
const int16_t *eq_test_music_pcm(void);
int eq_test_music_frames(void);
int eq_test_music_rebuilds(void);
uint32_t eq_test_music_loop_ms(void);
#endif

#endif /* EQ_MUSIC_H */
