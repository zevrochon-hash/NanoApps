/* Fixed-point helpers for Hill Climb (fan clone): Q16.16 signed integers. */
#ifndef HC_FIX_H
#define HC_FIX_H

#include <stdint.h>

typedef int32_t fx;
#define FX_ONE 65536
#define FX(v)  ((fx)((v) * 65536))

static inline fx fmul(fx a, fx b) { return (fx)(((int64_t)a * b) >> 16); }
static inline fx fdiv(fx a, fx b) { return (fx)(((int64_t)a * 65536) / b); }
static inline fx fx_abs(fx a) { return a < 0 ? -a : a; }

/* signed difference of two world x values, good across the 32-bit wrap */
static inline int32_t fx_diff(fx a, fx b) { return (int32_t)((uint32_t)a - (uint32_t)b); }

/* Integer square root (floor), digit by digit. */
static inline uint64_t isqrt64(uint64_t n)
{
    uint64_t res = 0, bit = 1ull << 62;
    while (bit > n) bit >>= 2;
    while (bit) {
        if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; }
        else res >>= 1;
        bit >>= 2;
    }
    return res;
}

/* Square root of a non-negative Q16 value, result Q16. */
static inline fx fx_sqrt(fx v)
{
    if (v <= 0) return 0;
    return (fx)(uint32_t)isqrt64((uint64_t)(uint32_t)v << 16);
}

#endif /* HC_FIX_H */
