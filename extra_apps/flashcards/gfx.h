/*
 * gfx.h - framebuffer drawing helpers for Flash Cards: clipped rectangles,
 * circles, lines, rounded rectangles and 5x7 text. The framebuffer is the
 * raw surface XRGB8888 240x432 buffer.
 */
#ifndef FC_GFX_H
#define FC_GFX_H

#include <stdint.h>

#define SCREEN_W 240
#define SCREEN_H 432

void gfx_init(void);
void gfx_clear(uint32_t rgb);

void gfx_clip_set(int x, int y, int w, int h);
void gfx_clip_reset(void);

void gfx_fill_rect(int x, int y, int w, int h, uint32_t rgb);
void gfx_fill_round_rect(int x, int y, int w, int h, int radius, uint32_t rgb);
void gfx_circle(int cx, int cy, int r, uint32_t rgb);
void gfx_line(int x0, int y0, int x1, int y1, int t, uint32_t rgb);

/* one glyph at (x, y) top-left; bold draws a second copy shifted right */
void gfx_glyph(int x, int y, int gid, int scale, uint32_t rgb, int bold);
/* plain ASCII string (no wrapping); advance = 6 * scale */
void gfx_text(int x, int y, const char *s, int scale, uint32_t rgb);
int  gfx_text_w(const char *s, int scale);
void gfx_text_center(int cx, int y, const char *s, int scale, uint32_t rgb);

/* decode one glyph from a UTF-8 string: sets *gid and returns bytes used */
int gfx_utf8_gid(const char *s, int *gid);

#endif /* FC_GFX_H */
