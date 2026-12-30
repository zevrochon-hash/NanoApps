#ifndef HB_RAW_SURFACE_H
#define HB_RAW_SURFACE_H
#include <stdint.h>
#include <stdbool.h>
#include "hb_sdk.h"

typedef struct { int16_t x, y; int down; } hb_spoint_t;

void hb_raw_init(int w, int h);
void hb_raw_frame(const hb_spoint_t *touch);
uint32_t *hb_raw_fb(void);
#endif
