/*
 * tex.c - word-wrapped text with inline LaTeX math for Flash Cards.
 *
 * Text is split into chunks (space separated). Each chunk is a mix of plain
 * text and $...$ math spans. A small recursive math layout emits draw
 * commands (glyphs, rules, lines) relative to the baseline, so fractions,
 * roots and scripts can grow the line box. Nothing here allocates.
 */
#include <stddef.h>
#include "fcstr.h"
#include "gfx.h"
#include "font.h"
#include "tex.h"

#define MMAX 96
#define TOK_MAX 48

typedef struct {
    int16_t x, y, x2, y2;
    uint8_t kind;           /* 0 glyph, 1 rule (x2,y2 = w,h), 2 line */
    uint8_t gid;
    uint8_t scale;
    uint8_t bold;
    uint8_t t;              /* line thickness */
} MCmd;

typedef struct {
    int n;
    MCmd c[MMAX];
} MList;

typedef struct {
    int w, asc, desc;
} MBox;

static MList s_mlist;       /* scratch math command list, one use at a time */

/* ---------- small string helpers ---------- */

static int str_eq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static int ch_is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

/* ---------- math command list ---------- */

static void m_emit(MList *L, int kind, int gid, int scale, int bold, int t,
                   int x, int y, int x2, int y2)
{
    if (!L || L->n >= MMAX) return;
    MCmd *c = &L->c[L->n++];
    c->kind = (uint8_t)kind;
    c->gid = (uint8_t)gid;
    c->scale = (uint8_t)scale;
    c->bold = (uint8_t)bold;
    c->t = (uint8_t)t;
    c->x = (int16_t)x;
    c->y = (int16_t)y;
    c->x2 = (int16_t)x2;
    c->y2 = (int16_t)y2;
}

static void m_shift(MList *L, int from, int dx, int dy)
{
    if (!L) return;
    for (int i = from; i < L->n; i++) {
        L->c[i].x = (int16_t)(L->c[i].x + dx);
        L->c[i].y = (int16_t)(L->c[i].y + dy);
        if (L->c[i].kind == 2) {            /* line: both ends move; rules keep w,h */
            L->c[i].x2 = (int16_t)(L->c[i].x2 + dx);
            L->c[i].y2 = (int16_t)(L->c[i].y2 + dy);
        }
    }
}

/* Draw one math glyph with top-left at (x, -7*scale + dy) (baseline at dy). */
static void m_put_glyph(MList *L, int x, int scale, int gid, int dy, int bold)
{
    m_emit(L, 0, gid, scale, bold, 0, x, dy - FC_GLYPH_H * scale, 0, 0);
}

/* name -> glyph id for commands without arguments */
typedef struct { const char *name; int gid; } NSym;
static const NSym SYMS[] = {
    { "times", FC_SYM_TIMES }, { "cdot", FC_SYM_DOT }, { "div", FC_SYM_DIV },
    { "pm", FC_SYM_PM }, { "mp", FC_SYM_PM }, { "le", FC_SYM_LE },
    { "leq", FC_SYM_LE }, { "ge", FC_SYM_GE }, { "geq", FC_SYM_GE },
    { "ne", FC_SYM_NE }, { "neq", FC_SYM_NE }, { "approx", FC_SYM_APPROX },
    { "equiv", FC_SYM_EQUIV }, { "to", FC_SYM_TO },
    { "rightarrow", FC_SYM_TO }, { "leftarrow", FC_SYM_LARR },
    { "infty", FC_SYM_INF }, { "pi", FC_SYM_PI }, { "theta", FC_SYM_THETA },
    { "alpha", FC_SYM_ALPHA }, { "beta", FC_SYM_BETA },
    { "gamma", FC_SYM_GAMMA }, { "delta", FC_SYM_DELTA },
    { "epsilon", FC_SYM_EPS }, { "varepsilon", FC_SYM_EPS },
    { "lambda", FC_SYM_LAMBDA }, { "mu", FC_SYM_MU }, { "rho", FC_SYM_RHO },
    { "sigma", FC_SYM_SIGMA }, { "tau", FC_SYM_TAU }, { "phi", FC_SYM_PHI },
    { "varphi", FC_SYM_PHI }, { "omega", FC_SYM_OMEGA },
    { "Delta", FC_SYM_DELTA }, { "Sigma", FC_SYM_BIGSIGMA },
    { "Omega", FC_SYM_OMEGA }, { "sum", FC_SYM_SUM }, { "int", FC_SYM_INT },
    { "in", FC_SYM_IN }, { "partial", FC_SYM_PARTIAL },
    { "circ", FC_SYM_DEG }, { "degree", FC_SYM_DEG },
    { "ldots", FC_SYM_DOTS }, { "dots", FC_SYM_DOTS }, { "prod", FC_SYM_PROD },
    { "cup", FC_SYM_CUP }, { "cap", FC_SYM_CAP }, { "uparrow", FC_SYM_UP },
    { "downarrow", FC_SYM_DOWN },
    { "lt", '<' - 0x20 }, { "gt", '>' - 0x20 }, { "sim", '~' - 0x20 },
    { NULL, 0 }
};

static MBox m_parse(const char **pp, const char *end, int scale, MList *L);
static MBox m_one(const char **pp, const char *end, int scale, MList *L);

/* Emit a run of plain letters at the current baseline. */
static MBox m_letters(const char *s, int n, int scale, int bold, MList *L)
{
    MBox b;
    b.w = 0; b.asc = 0; b.desc = 0;
    for (int i = 0; i < n; i++) {
        m_put_glyph(L, b.w, scale, font_ascii_gid((unsigned char)s[i]), 0, bold);
        b.w += 6 * scale;
    }
    if (n > 0) b.asc = FC_GLYPH_H * scale;
    return b;
}

static MBox m_arg(const char **pp, const char *end, int scale, MList *L)
{
    const char *p = *pp;
    while (p < end && ch_is_space(*p)) p++;
    if (p < end && *p == '{') {
        p++;
        MBox b = m_parse(&p, end, scale, L);
        if (p < end && *p == '}') p++;
        *pp = p;
        return b;
    }
    return m_one(pp, end, scale, L);
}

/* \text{...} and friends: raw glyphs, spaces kept, no math parsing. */
static MBox m_raw_text(const char **pp, const char *end, int scale, int bold, MList *L)
{
    const char *p = *pp;
    MBox b;
    b.w = 0; b.asc = 0; b.desc = 0;
    while (p < end && *p == ' ') p++;
    if (p < end && *p == '{') {
        p++;
        while (p < end && *p != '}') {
            if (*p == '\\' && p + 1 < end) p++;
            int gid;
            int used = gfx_utf8_gid(p, &gid);
            if (gid >= 0) {
                m_put_glyph(L, b.w, scale, gid, 0, bold);
                b.w += 6 * scale;
                b.asc = FC_GLYPH_H * scale;
            }
            p += used;
        }
        if (p < end && *p == '}') p++;
    }
    *pp = p;
    return b;
}

/* Delimiter after \left or \right. Returns width in b.w. */
static MBox m_delim(const char **pp, const char *end, int scale, MList *L)
{
    const char *p = *pp;
    MBox b;
    b.w = 0; b.asc = 0; b.desc = 0;
    while (p < end && ch_is_space(*p)) p++;
    if (p >= end) { *pp = p; return b; }
    int gid = -1;
    if (*p == '\\' && p + 1 < end) {
        char c = p[1];
        if (c == '{' || c == '}' || c == '|') { gid = c - 0x20; p += 2; }
    } else if (*p == '.') {
        p++;                                 /* invisible delimiter */
    } else {
        gid = font_ascii_gid((unsigned char)*p);
        p++;
    }
    if (gid >= 0) {
        m_put_glyph(L, 0, scale, gid, 0, 0);
        b.w = 6 * scale;
        b.asc = FC_GLYPH_H * scale;
    }
    *pp = p;
    return b;
}

/* One atom: a group, a command, or one character. */
static MBox m_one(const char **pp, const char *end, int scale, MList *L)
{
    const char *p = *pp;
    MBox b;
    b.w = 0; b.asc = 0; b.desc = 0;
    if (p >= end) { *pp = p; return b; }
    if (*p == '{') {
        p++;
        b = m_parse(&p, end, scale, L);
        if (p < end && *p == '}') p++;
        *pp = p;
        return b;
    }
    if (*p != '\\') {
        int gid;
        int used = gfx_utf8_gid(p, &gid);
        if (gid >= 0) {
            m_put_glyph(L, 0, scale, gid, 0, 0);
            b.w = 6 * scale;
            b.asc = FC_GLYPH_H * scale;
        }
        *pp = p + used;
        return b;
    }

    /* backslash command */
    p++;
    if (p >= end) { *pp = p; return b; }
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) {
        char name[20];
        int nl = 0;
        while (p < end && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) && nl < 19)
            name[nl++] = *p++;
        name[nl] = 0;

        if (str_eq(name, "frac")) {
            int fs = scale;                         /* full-size numerator and denominator */
            int from_n = L ? L->n : 0;
            MBox n = m_arg(&p, end, fs, L);
            int from_d = L ? L->n : 0;
            MBox d = m_arg(&p, end, fs, L);
            int wmax = n.w > d.w ? n.w : d.w;
            int pad = scale >= 2 ? 2 : 1;
            int rt = scale >= 2 ? 2 : 1;
            int gap = scale >= 2 ? 2 : 1;
            int axis = 3 * scale;
            int bar_top = -axis;
            int num_dy = bar_top - gap - n.desc;
            int den_dy = bar_top + rt + gap + d.asc;
            m_shift(L, from_n, pad + (wmax - n.w) / 2, num_dy);
            m_shift(L, from_d, pad + (wmax - d.w) / 2, den_dy);
            int fw = wmax + 2 * pad;
            m_emit(L, 1, 0, 0, 0, 0, 0, bar_top, fw, rt);
            b.w = fw;
            b.asc = n.asc - num_dy;
            b.desc = den_dy + d.desc;
            *pp = p;
            return b;
        }
        if (str_eq(name, "sqrt")) {
            int from = L ? L->n : 0;
            MBox g = m_arg(&p, end, scale, L);
            int rw = 2 * scale + 2;
            int t = scale >= 2 ? 2 : 1;
            int gap = scale >= 2 ? 2 : 1;
            int top = -(g.asc + gap + t);
            int low = g.desc + 1;
            m_shift(L, from, rw, 0);
            int mid = -(g.asc - g.desc) / 2;
            m_emit(L, 2, 0, 0, 0, t, 0, mid, rw / 3, low);
            m_emit(L, 2, 0, 0, 0, t, rw / 3, low, rw - 1, top + t);
            m_emit(L, 2, 0, 0, 0, t, rw - 1, top + t, rw - 1, top);
            m_emit(L, 1, 0, 0, 0, 0, rw - t, top, g.w + t + 3, t);
            b.w = rw + g.w + 2;
            b.asc = -top;
            b.desc = low;
            *pp = p;
            return b;
        }
        if (str_eq(name, "text") || str_eq(name, "textbf") ||
            str_eq(name, "textit") || str_eq(name, "mbox") ||
            str_eq(name, "operatorname")) {
            b = m_raw_text(&p, end, scale, str_eq(name, "textbf"), L);
            *pp = p;
            return b;
        }
        if (str_eq(name, "mathrm") || str_eq(name, "mathit") ||
            str_eq(name, "mathbf") || str_eq(name, "mathcal") ||
            str_eq(name, "mathbb") || str_eq(name, "overline") ||
            str_eq(name, "vec") || str_eq(name, "hat") ||
            str_eq(name, "bar")) {
            b = m_arg(&p, end, scale, L);
            *pp = p;
            return b;
        }
        if (str_eq(name, "left") || str_eq(name, "right")) {
            b = m_delim(&p, end, scale, L);
            *pp = p;
            return b;
        }
        if (str_eq(name, "quad")) { b.w = 6 * scale; *pp = p; return b; }
        if (str_eq(name, "qquad")) { b.w = 12 * scale; *pp = p; return b; }
        if (str_eq(name, "displaystyle") || str_eq(name, "textstyle") ||
            str_eq(name, "limits")) { *pp = p; return b; }

        for (int i = 0; SYMS[i].name; i++) {
            if (str_eq(name, SYMS[i].name)) {
                int gid = SYMS[i].gid;
                int adv = 6 * scale;
                if (str_eq(name, "times")) adv = 7 * scale;   /* a little air around x */
                m_put_glyph(L, 0, scale, gid, 0, 0);
                b.w = adv;
                b.asc = FC_GLYPH_H * scale;
                *pp = p;
                return b;
            }
        }
        /* Function names (\sin, \log, ...) and unknown commands alike:
           print the name as letters so nothing is lost. */
        b = m_letters(name, nl, scale, 0, L);
        *pp = p;
        return b;
    }

    /* single-character command: spacing, escapes, line break */
    char c = *p++;
    if (c == ',' || c == ':' || c == ';') {
        b.w = (c == ';') ? 3 * scale : 2 * scale;
    } else if (c == '!' || c == ' ') {
        b.w = (c == ' ') ? 3 * scale : 0;
    } else if (c == '\\') {
        b.w = 2 * scale;
    } else if (c == '{' || c == '}' || c == '%' || c == '$' || c == '_' ||
               c == '&' || c == '#' || c == '|') {
        m_put_glyph(L, 0, scale, font_ascii_gid((unsigned char)c), 0, 0);
        b.w = 6 * scale;
        b.asc = FC_GLYPH_H * scale;
    }
    *pp = p;
    return b;
}

/* A sequence of atoms until the end or a closing brace. */
static MBox m_parse(const char **pp, const char *end, int scale, MList *L)
{
    const char *p = *pp;
    MBox out;
    out.w = 0; out.asc = 0; out.desc = 0;
    int x = 0;
    while (p < end && *p != '}') {
        if (ch_is_space(*p)) { p++; continue; }
        if (*p == '^' || *p == '_') {
            int sub = *p == '^';
            p++;
            int sscale = scale > 1 ? scale - 1 : 1;
            int from = L ? L->n : 0;
            MBox g;
            if (p < end && *p == '{') {
                p++;
                g = m_parse(&p, end, sscale, L);
                if (p < end && *p == '}') p++;
            } else {
                g = m_one(&p, end, sscale, L);
            }
            int dy = sub ? -(4 * sscale + 2 * (scale - sscale)) : (3 * sscale);
            m_shift(L, from, x, dy);
            x += g.w;
            int a = g.asc - dy;
            int d = dy + g.desc;
            if (a > out.asc) out.asc = a;
            if (d > out.desc) out.desc = d;
            continue;
        }
        int from = L ? L->n : 0;
        MBox g = m_one(&p, end, scale, L);
        m_shift(L, from, x, 0);
        x += g.w;
        if (g.asc > out.asc) out.asc = g.asc;
        if (g.desc > out.desc) out.desc = g.desc;
    }
    *pp = p;
    out.w = x;
    if (out.w == 0) out.asc = 0;
    return out;
}

static MBox math_layout(const char *s, int len, int scale, MList *L)
{
    if (L) L->n = 0;
    const char *p = s;
    const char *end = s + len;
    MBox b = m_parse(&p, end, scale, L);
    if (b.w == 0) b.asc = FC_GLYPH_H * scale;
    return b;
}

static void m_draw(const MList *L, int ox, int baseline, uint32_t rgb)
{
    for (int i = 0; i < L->n; i++) {
        const MCmd *c = &L->c[i];
        if (c->kind == 0) {
            gfx_glyph(ox + c->x, baseline + c->y, c->gid, c->scale, rgb, c->bold);
        } else if (c->kind == 1) {
            gfx_fill_rect(ox + c->x, baseline + c->y, c->x2, c->y2, rgb);
        } else {
            gfx_line(ox + c->x, baseline + c->y, ox + c->x2, baseline + c->y2, c->t, rgb);
        }
    }
}

/* ---------- inline math spans ---------- */

/* s[i] is '$'. On a closed span, sets the body range and the index just
   past the closing delimiter; returns 1. Otherwise returns 0. */
static int math_span(const char *s, int len, int i, int *bs, int *bl, int *after)
{
    int dl = 1;
    if (i + 1 < len && s[i + 1] == '$') dl = 2;
    int j = i + dl;
    while (j < len) {
        if (s[j] == '\\' && j + 1 < len) { j += 2; continue; }
        if (s[j] == '$') {
            if (dl == 2) {
                if (j + 1 < len && s[j + 1] == '$') {
                    *bs = i + 2;
                    *bl = j - (i + 2);
                    *after = j + 2;
                    return 1;
                }
            } else {
                *bs = i + 1;
                *bl = j - (i + 1);
                *after = j + 1;
                return 1;
            }
        }
        j++;
    }
    return 0;
}

/* Length of the chunk starting at s[i] (not a space): runs to the next
   space outside math. */
static int chunk_len(const char *s, int len, int i)
{
    int p = i;
    while (p < len) {
        char c = s[p];
        if (ch_is_space(c)) break;
        if (c == '\\' && p + 1 < len) { p += 2; continue; }   /* escaped char, e.g. \$ */
        if (c == '$') {
            int bs, bl, after;
            if (math_span(s, len, p, &bs, &bl, &after)) { p = after; continue; }
        }
        p++;
    }
    return p - i;
}

/* Walk a chunk: returns width/ascent/descent and the bold state at the end. */
static int chunk_measure(const char *s, int len, int scale, int bold_in,
                         int *out_w, int *out_asc, int *out_desc)
{
    int w = 0, asc = 0, desc = 0;
    int bold = bold_in;
    int p = 0;
    while (p < len) {
        if (s[p] == '$') {
            int bs, bl, after;
            if (math_span(s, len, p, &bs, &bl, &after)) {
                MBox mb = math_layout(s + bs, bl, scale, 0);
                w += mb.w;
                if (mb.asc > asc) asc = mb.asc;
                if (mb.desc > desc) desc = mb.desc;
                p = after;
                continue;
            }
        }
        int esc = 0;
        if (s[p] == '\\' && p + 1 < len) { esc = 1; p++; }
        if (!esc && s[p] == '*') {
            if (p + 1 < len && s[p + 1] == '*') { bold = !bold; p += 2; }
            else p++;
            continue;
        }
        int gid;
        int used = gfx_utf8_gid(s + p, &gid);
        if (gid >= 0) { w += 6 * scale; asc = FC_GLYPH_H * scale; }
        p += used;
    }
    *out_w = w;
    *out_asc = asc;
    *out_desc = desc;
    return bold;
}

static void chunk_draw(const char *s, int len, int scale, int bold, int x, int baseline, uint32_t rgb)
{
    int cx = 0;
    int p = 0;
    while (p < len) {
        if (s[p] == '$') {
            int bs, bl, after;
            if (math_span(s, len, p, &bs, &bl, &after)) {
                MBox mb = math_layout(s + bs, bl, scale, &s_mlist);
                m_draw(&s_mlist, x + cx, baseline, rgb);
                cx += mb.w;
                p = after;
                continue;
            }
        }
        int esc = 0;
        if (s[p] == '\\' && p + 1 < len) { esc = 1; p++; }
        if (!esc && s[p] == '*') {
            if (p + 1 < len && s[p + 1] == '*') { bold = !bold; p += 2; }
            else p++;
            continue;
        }
        int gid;
        int used = gfx_utf8_gid(s + p, &gid);
        if (gid >= 0) {
            gfx_glyph(x + cx, baseline - FC_GLYPH_H * scale, gid, scale, rgb, bold);
            cx += 6 * scale;
        }
        p += used;
    }
}

/* ---------- wrapped layout ---------- */

static int tex_layout(const char *s, int x, int y, int w, int scale, uint32_t rgb, int draw)
{
    if (!s) return 0;
    int len = fc_strlen(s);
    if (!len) return 0;
    int lead = scale * 2;
    int pos = 0;
    int cur_y = y;
    int lines = 0;

    while (pos < len) {
        while (pos < len && ch_is_space(s[pos])) pos++;
        if (pos >= len) break;

        int t_start[TOK_MAX], t_len[TOK_MAX], t_w[TOK_MAX], t_bold[TOK_MAX];
        int ntok = 0;
        int total_w = 0;
        int max_asc = 0, max_desc = 0;
        int scan = pos;
        int line_end = pos;
        int bold = 0;
        int space_w = 6 * scale;

        while (scan < len) {
            while (scan < len && ch_is_space(s[scan])) scan++;
            if (scan >= len) break;
            int clen = chunk_len(s, len, scan);
            if (clen <= 0) break;
            int cw, ca, cd;
            int next_bold = chunk_measure(s + scan, clen, scale, bold, &cw, &ca, &cd);
            int add = ntok > 0 ? space_w : 0;
            if (ntok > 0 && total_w + add + cw > w) break;       /* wrap here */
            if (ntok >= TOK_MAX) break;
            t_start[ntok] = scan;
            t_len[ntok] = clen;
            t_w[ntok] = cw;
            t_bold[ntok] = bold;
            ntok++;
            bold = next_bold;
            total_w += add + cw;
            if (ca > max_asc) max_asc = ca;
            if (cd > max_desc) max_desc = cd;
            line_end = scan + clen;
            scan = line_end;
        }
        if (ntok == 0 || line_end <= pos) break;

        if (max_asc == 0) max_asc = FC_GLYPH_H * scale;
        int baseline = cur_y + max_asc;
        if (draw) {
            int cx = x;
            for (int i = 0; i < ntok; i++) {
                if (i) cx += space_w;
                chunk_draw(s + t_start[i], t_len[i], scale, t_bold[i], cx, baseline, rgb);
                cx += t_w[i];
            }
        }
        cur_y += max_asc + max_desc + lead;
        lines++;
        pos = line_end;
    }
    if (!lines) return 0;
    return cur_y - lead - y;
}

int tex_height(const char *s, int w, int scale)
{
    return tex_layout(s, 0, 0, w, scale, 0, 0);
}

int tex_draw(int x, int y, int w, const char *s, int scale, uint32_t rgb)
{
    return tex_layout(s, x, y, w, scale, rgb, 1);
}

int tex_width(const char *s, int scale)
{
    if (!s) return 0;
    int len = fc_strlen(s);
    int p = 0, w = 0, first = 1, bold = 0;
    while (p < len) {
        while (p < len && ch_is_space(s[p])) p++;
        if (p >= len) break;
        int clen = chunk_len(s, len, p);
        if (clen <= 0) break;
        int cw, ca, cd;
        bold = chunk_measure(s + p, clen, scale, bold, &cw, &ca, &cd);
        if (!first) w += 6 * scale;
        w += cw;
        first = 0;
        p += clen;
    }
    return w;
}
