#ifndef GB_SYNTH_H
#define GB_SYNTH_H

#include <stdint.h>
#include "song.h"

/* Render one loop of the song into stereo 16-bit PCM at 22050 Hz.
 * pcm must hold GB_LOOP_FRAMES[song->tempo] * 2 samples.
 * Returns the frame count. *clipped (may be NULL) gets the number of samples
 * that hit the clamp before the final normalise step. */
uint32_t synth_render(const Song *s, int16_t *pcm, uint32_t *clipped);

#endif /* GB_SYNTH_H */
