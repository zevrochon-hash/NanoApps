/*
 * fcstr.h - tiny string helpers shared by the Flash Cards modules.
 * Static inline so every file gets its own copy and no link is needed.
 */
#ifndef FC_STR_H
#define FC_STR_H

static inline int fc_strlen(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

static inline char fc_lower(char c)
{
    if (c >= 'A' && c <= 'Z') return (char)(c + 32);
    return c;
}

static inline int fc_eq_nocase(const char *a, const char *b)
{
    while (*a && *b) {
        if (fc_lower(*a) != fc_lower(*b)) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}

/* Copy src to dst, cut at cap - 1, always terminated. */
static inline void fc_copy(char *dst, int cap, const char *src)
{
    int i = 0;
    while (src[i] && i < cap - 1) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

#endif /* FC_STR_H */
