/*
 * terrain.c - rolling hills from smooth value noise, and the item layout.
 *
 * terrain_height is a pure function of world x: three layers of hashed value
 * noise (512, 128 and 64 px wavelengths) with smoothstep interpolation. The
 * cell indices are masked so the whole course repeats every 32768 px, which
 * is exactly where the 32-bit Q16 world x wraps. There is a flat run-in at
 * both ends of that loop (they meet), which also gives the car a flat start.
 * Everything is integer Q16 math, so host and device agree exactly.
 */
#include "terrain.h"

#define PERIOD_U 0x80000000u             /* 32768 px in Q16 */

static uint32_t hash_u32(uint32_t n, uint32_t salt)
{
    uint32_t h = n * 0x9e3779b1u ^ (salt * 0x85ebca6bu);
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

/* signed Q16 in [-1, 1) from a cell index and a salt */
static fx cell_value(uint32_t n, uint32_t salt)
{
    return (fx)(int32_t)(hash_u32(n, salt) >> 15) - FX_ONE;
}

/* value noise on the wrapped coordinate xr (0 .. 32767 px, Q16):
 * wavelength 2^(16+logw) px, amplitude amp (px, Q16). The cell index mask
 * makes one layer repeat after (mask + 1) cells: 64*512 = 256*128 = 512*64
 * = 32768 px for the three layers. */
static fx noise_layer(uint32_t xr, int logw, uint32_t mask, fx amp, uint32_t salt)
{
    uint32_t n = xr >> (16 + logw);
    fx f = (fx)((xr & ((1u << (16 + logw)) - 1u)) >> logw);   /* 0..65535 */
    fx f2 = fmul(f, f);
    fx sm = 3 * f2 - 2 * fmul(f2, f);                          /* smoothstep */
    fx v0 = cell_value(n & mask, salt);
    fx v1 = cell_value((n + 1u) & mask, salt);
    fx v = v0 + fmul(v1 - v0, sm);
    return fmul(v, amp);
}

fx terrain_height(fx x)
{
    uint32_t xr = (uint32_t)x & (PERIOD_U - 1u);
    fx raw = noise_layer(xr, 9, 63u, FX(100), 1u)
           + noise_layer(xr, 7, 255u, FX(22), 2u)
           + noise_layer(xr, 6, 511u, FX(6), 3u);
    /* distance to the nearest end of the loop: flat there, hills inside */
    uint32_t other = PERIOD_U - xr;
    uint32_t d = xr < other ? xr : other;
    uint32_t flat = (uint32_t)TERRAIN_FLAT_X, ramp = (uint32_t)TERRAIN_RAMP_X;
    if (d <= flat) return 0;
    uint32_t rq = (uint32_t)(((uint64_t)(d - flat) << 16) / ramp);
    if (rq >= 65536u) return raw;
    fx r = (fx)rq;
    fx r2 = fmul(r, r);
    fx k = 3 * r2 - 2 * fmul(r2, r);               /* smoothstep run-in */
    if (k < 0) k = 0;
    if (k > FX_ONE) k = FX_ONE;
    return fmul(raw, k);
}

fx terrain_slope(fx x)
{
    /* central difference over 8 px */
    return (terrain_height(x + FX(4)) - terrain_height(x - FX(4))) >> 3;
}

int32_t terrain_cell(fx x)
{
    return (int32_t)(((uint32_t)x & (PERIOD_U - 1u)) >> 21);   /* 32 px per cell */
}

int terrain_item_type(int32_t cell)
{
    uint32_t c = (uint32_t)cell & (ITEM_CELLS - 1);
    if (c % FUEL_EVERY == FUEL_CELL) return ITEM_FUEL;
    if (hash_u32(c, 0x51u) % 5u < 3u) return ITEM_COIN;
    return ITEM_NONE;
}

fx terrain_item_y(int32_t cell)
{
    fx x = (fx)(((uint32_t)cell & (ITEM_CELLS - 1)) << 21);   /* cell * 32 px */
    int type = terrain_item_type(cell);
    if (type == ITEM_FUEL) return terrain_height(x) - FX(16);
    return terrain_height(x) - FX(24);
}
