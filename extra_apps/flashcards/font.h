/*
 * font.h - 5x7 bitmap glyphs for Flash Cards. 95 ASCII glyphs (0x20..0x7E)
 * followed by a small set of math and UI symbols (see the FC_SYM_* list).
 * Each glyph has 7 rows of 5 bits; bit 4 is the leftmost column.
 */
#ifndef FC_FONT_H
#define FC_FONT_H

#include <stdint.h>

#define FC_GLYPH_W       5
#define FC_GLYPH_H       7
#define FC_ASCII_GLYPHS  95           /* 0x20 .. 0x7E */

enum {
    FC_SYM_TIMES = FC_ASCII_GLYPHS,
    FC_SYM_DIV, FC_SYM_PM, FC_SYM_LE, FC_SYM_GE, FC_SYM_NE, FC_SYM_APPROX,
    FC_SYM_EQUIV, FC_SYM_TO, FC_SYM_LARR, FC_SYM_INF, FC_SYM_PI, FC_SYM_THETA,
    FC_SYM_ALPHA, FC_SYM_BETA, FC_SYM_GAMMA, FC_SYM_DELTA, FC_SYM_EPS,
    FC_SYM_LAMBDA, FC_SYM_MU, FC_SYM_RHO, FC_SYM_SIGMA, FC_SYM_TAU, FC_SYM_PHI,
    FC_SYM_OMEGA, FC_SYM_BIGSIGMA, FC_SYM_SQRT, FC_SYM_DEG, FC_SYM_SUM,
    FC_SYM_INT, FC_SYM_IN, FC_SYM_PARTIAL, FC_SYM_DOT, FC_SYM_CHECK,
    FC_SYM_CROSS, FC_SYM_DOTS, FC_SYM_UP, FC_SYM_DOWN, FC_SYM_PROD,
    FC_SYM_CUP, FC_SYM_CAP, FC_SYM_COUNT
};

/* 7 rows for glyph `gid`; NULL if out of range. */
const uint8_t *font_glyph(int gid);

/* Glyph id for an ASCII byte: 0..94, or '?' for non-printable. */
int font_ascii_gid(unsigned char c);

#endif /* FC_FONT_H */
