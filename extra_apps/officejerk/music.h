#ifndef OFFICEJERK_MUSIC_H
#define OFFICEJERK_MUSIC_H

#include <stdint.h>

/* Looping background tune for Office Jerk. Call music_init() once at launch
   and music_tick() once per frame, after drawing. */
void music_init(void);
void music_tick(void);

#ifdef OJ_TEST
enum { OJ_MUSIC_OFF = 0, OJ_MUSIC_RUNNING, OJ_MUSIC_STOPPING, OJ_MUSIC_DONE };
int oj_test_music_state(void);
const uint8_t *oj_test_music_desc(void);
const int16_t *oj_test_music_pcm(void);
int oj_test_music_frames(void);
uint32_t oj_test_music_clipped(void);
#endif

#endif /* OFFICEJERK_MUSIC_H */
