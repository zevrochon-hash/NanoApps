/*
 * gfx.h - framebuffer drawing helpers for Subway Surfers (fan clone).
 * Pixels are XRGB8888 in the 240x432 raw surface framebuffer.
 */
#ifndef SUB_GFX_H
#define SUB_GFX_H

#include <stdint.h>

#define SCREEN_W 240
#define SCREEN_H 432

void gfx_init(void);
void gfx_clear(uint32_t rgb);

void gfx_fill_rect(int x, int y, int w, int h, uint32_t rgb);
void gfx_blend_rect(int x, int y, int w, int h, uint32_t rgb, int a);
void gfx_fill_round_rect(int x, int y, int w, int h, int r, uint32_t rgb);
void gfx_blend_round_rect(int x, int y, int w, int h, int r, uint32_t rgb, int a);
void gfx_fill_ellipse(int cx, int cy, int rx, int ry, uint32_t rgb);
void gfx_blend_ellipse(int cx, int cy, int rx, int ry, uint32_t rgb, int a);
void gfx_circle(int cx, int cy, int r, uint32_t rgb);
void gfx_line(int x0, int y0, int x1, int y1, int t, uint32_t rgb);
void gfx_poly(int n, const int *px, const int *py, uint32_t rgb);

/* 5x7 uppercase bitmap font (A-Z, 0-9 and !?.,:-+/). */
int  gfx_text_w(const char *s, int scale);
void gfx_text(int x, int y, const char *s, int scale, uint32_t rgb);
void gfx_text_center(int cx, int y, const char *s, int scale, uint32_t rgb);
void gfx_text_shadow(int x, int y, const char *s, int scale, uint32_t rgb, uint32_t shadow);
void gfx_text_center_shadow(int cx, int y, const char *s, int scale, uint32_t rgb, uint32_t shadow);

#endif
