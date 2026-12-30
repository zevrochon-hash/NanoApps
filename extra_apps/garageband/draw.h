#ifndef GB_DRAW_H
#define GB_DRAW_H

#include <stdint.h>
#include "song.h"

/* everything the picture depends on: a frame with the same Ui and the same
 * toast visibility is skipped, because the framebuffer keeps its pixels */
typedef struct {
    Song song;
    uint8_t page;        /* bar shown: 0 or 1 */
    uint8_t playing;     /* transport shows STOP */
    int8_t step;         /* sounding step 0..15, or -1 */
    char toast[32];
    uint32_t toast_until;
} Ui;

void draw_init(void);
void draw_frame(const Ui *ui, uint32_t now_ms);

#endif /* GB_DRAW_H */
