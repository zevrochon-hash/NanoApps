/*
 * tex.h - wrapped text with inline LaTeX for Flash Cards.
 *
 * Text supports **bold** (drawn heavier), *italic* markers (removed), UTF-8
 * math symbols and inline $...$ math. Math supports ^ and _ scripts,
 * \frac{a}{b}, \sqrt{x}, \left( \right), \text{...}, Greek letters and
 * common operators. Widths are in pixels; scale 1 is a 5x7 glyph, scale 2
 * a 10x14 glyph.
 */
#ifndef FC_TEX_H
#define FC_TEX_H

#include <stdint.h>

/* Height in pixels of `s` wrapped to width `w` at glyph scale `scale`. */
int tex_height(const char *s, int w, int scale);

/* Draw `s` wrapped to width `w` at (x, y), inside the current gfx clip rect.
   Returns the height used. */
int tex_draw(int x, int y, int w, const char *s, int scale, uint32_t rgb);

/* Width of `s` on one unwrapped line. */
int tex_width(const char *s, int scale);

#endif /* FC_TEX_H */
