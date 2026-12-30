#ifndef GB_AUDIO_H
#define GB_AUDIO_H

#include <stdint.h>
#include "song.h"

/* Looped playback of the song through the OS sound pool (one voice, two
 * PCM buffers). All timing uses hb_time_uptime_ms(). See audio.c for how
 * edits are folded in without a gap. */
void audio_init(void);
void audio_play(void);                      /* ask to start (or restart after a stop) */
void audio_stop(void);
int  audio_active(void);                    /* 1 = playing or about to play */
int  audio_step(void);                      /* sounding step 0..15, or -1 */
void audio_song_changed(void);              /* call after any edit of the song */
void audio_tick(const Song *song);

#ifdef GB_TEST
enum { GB_AUDIO_OFF = 0, GB_AUDIO_PLAY, GB_AUDIO_STOPPING };
int gb_test_audio_state(void);
int gb_test_audio_cur(void);
int gb_test_audio_switch(void);
uint32_t gb_test_audio_frames(int i);
uint32_t gb_test_audio_loop_ms(void);
const uint8_t *gb_test_audio_desc(int i);
const int16_t *gb_test_audio_pcm(int i);
#endif

#endif /* GB_AUDIO_H */
