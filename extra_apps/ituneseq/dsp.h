#ifndef DSP_H
#define DSP_H

#include <stdint.h>
#include "eq.h"

/* Demo song loop: 44.1 kHz mono, 32 sixteenth steps at 150 BPM = 3200 ms. */
#define EQ_RATE     44100u
#define EQ_FRAMES   141120u
#define EQ_LOOP_MS  3200u

/* Fill buf with one dry pass of demo track `track` (EQ_TRACKS of them). */
void track_synth(int track, int16_t *buf, int frames);

/* Run the 10-band EQ in place over buf. bands[i] is -12..+12 dB for
   band i (32 .. 16K Hz). pre_db is the preamp, -12..+12 dB. When every gain
   and the preamp are 0 dB the buffer is left untouched. */
void eq_render(int16_t *buf, int frames, int pre_db, const int8_t *bands);

/* Number of samples the last eq_render() had to clamp, and its render count. */
uint32_t eq_last_clipped(void);
uint32_t eq_render_count(void);

#endif /* DSP_H */
