/*
 * draw.c - Subway Surfers (fan clone) drawing: a bright pseudo-3D city
 * track, trains, barriers, overhead signs, coins, power-ups, the runner
 * seen from behind, HUD and the title / help / pause / game-over screens.
 */
#include "hb_sdk.h"
#include "gfx.h"
#include "app.h"
#include "draw.h"

/* ------------------------------------------------------------- geometry -- */
#define HORIZON   122
#define GROUND_Y  384
#define NEAR_Z    3.2f

static float persp(float z)
{
    float p = NEAR_Z / (NEAR_Z + z);
    if (p < 0.035f) p = 0.035f;
    if (p > 1.9f) p = 1.9f;
    return p;
}

static int proj_y(float z)
{
    return HORIZON + (int)((float)(GROUND_Y - HORIZON) * persp(z) + 0.5f);
}

static int lane_x(int lane, float p)
{
    return 120 + (int)((float)lane * SUB_LANE_HALF * p);
}

static float absf(float v)
{
    return v < 0.0f ? -v : v;
}

static float tri_wave(float x)
{
    int k = (int)x;
    if ((float)k > x) k--;
    x -= (float)k;
    return x < 0.5f ? x * 4.0f - 1.0f : 3.0f - x * 4.0f;
}

static uint32_t hash_u32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static void uitoa(int v, char *out)
{
    char tmp[12];
    int n = 0;
    unsigned u = v < 0 ? 0u : (unsigned)v;
    if (u == 0) { out[0] = '0'; out[1] = 0; return; }
    while (u) { tmp[n++] = (char)('0' + u % 10u); u /= 10u; }
    for (int i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    out[n] = 0;
}

static void sappend(char *dst, int cap, const char *src)
{
    int n = 0;
    while (dst[n] && n < cap - 1) n++;
    while (*src && n < cap - 1) dst[n++] = *src++;
    dst[n] = 0;
}

static void sappend_int(char *dst, int cap, int v)
{
    char b[12];
    uitoa(v, b);
    sappend(dst, cap, b);
}

/* ------------------------------------------------------------- backdrop -- */
static void draw_cloud(int cx, int cy, int big, int alpha)
{
    if (big) {
        gfx_blend_ellipse(cx - 11, cy + 2, 11, 6, 0xffffff, alpha);
        gfx_blend_ellipse(cx, cy, 15, 8, 0xffffff, alpha);
        gfx_blend_ellipse(cx + 12, cy + 2, 10, 6, 0xffffff, alpha);
        gfx_blend_ellipse(cx + 3, cy + 5, 17, 5, 0xffffff, alpha);
    } else {
        gfx_blend_ellipse(cx - 7, cy + 1, 7, 4, 0xffffff, alpha);
        gfx_blend_ellipse(cx, cy, 9, 5, 0xffffff, alpha);
        gfx_blend_ellipse(cx + 7, cy + 1, 6, 4, 0xffffff, alpha);
    }
}

static void draw_sky(void)
{
    const int top_r = 26, top_g = 88, top_b = 202;
    const int bot_r = 164, bot_g = 228, bot_b = 255;
    for (int y = 0; y < HORIZON; y++) {
        int t = y * 256 / HORIZON;
        int r = (top_r * (256 - t) + bot_r * t) >> 8;
        int g = (top_g * (256 - t) + bot_g * t) >> 8;
        int b = (top_b * (256 - t) + bot_b * t) >> 8;
        gfx_fill_rect(0, y, SCREEN_W, 1, ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b);
    }
    /* sun with a soft glow */
    gfx_blend_ellipse(194, 58, 30, 30, 0xfff3b0, 70);
    gfx_blend_ellipse(194, 58, 22, 22, 0xffe98a, 110);
    gfx_circle(194, 58, 16, 0xffd84a);
    gfx_circle(190, 54, 6, 0xfff0a0);

    int drift = (int)(g_app.scroll * 1.1f + g_app.time * 2.5f);
    draw_cloud(-24 + (drift % 310), 36, 1, 225);
    draw_cloud(-90 + ((drift / 2 + 130) % 310), 70, 0, 200);
    draw_cloud(-50 + ((drift + 190) % 310), 24, 1, 210);
}

static void draw_skyline(int base_y, float scroll, int cell, int hmin, int hmax,
                         uint32_t body, uint32_t win, uint32_t roof, int seed)
{
    int sp = (int)scroll;
    int idx = sp / cell;
    int off = sp % cell;
    if (off < 0) off += cell;
    int cols = SCREEN_W / cell + 3;
    for (int i = -1; i < cols; i++) {
        int x = i * cell - off;
        uint32_t hsh = hash_u32((uint32_t)(idx + i) * 0x9e3779b1u ^ (uint32_t)seed);
        int bh = hmin + (int)(hsh % (uint32_t)(hmax - hmin + 1));
        gfx_fill_rect(x + 1, base_y - bh, cell - 2, bh, body);
        gfx_fill_rect(x + 1, base_y - bh, cell - 2, 2, roof);
        uint32_t wh = hsh >> 7;
        for (int wy = base_y - bh + 6; wy < base_y - 4; wy += 6) {
            for (int wx = x + 4; wx < x + cell - 4; wx += 6) {
                wh = wh * 1664525u + 1013904223u;
                if ((wh >> 24) & 1u) gfx_fill_rect(wx, wy, 2, 3, win);
            }
        }
    }
}

static void draw_track_quad(float off, float halfw, float pn, float pf,
                            int yn, int yf, uint32_t rgb)
{
    int xs[4] = {
        120 + (int)((off - halfw) * pn), 120 + (int)((off + halfw) * pn),
        120 + (int)((off + halfw) * pf), 120 + (int)((off - halfw) * pf)
    };
    int ys[4] = { yn, yn, yf, yf };
    gfx_poly(4, xs, ys, rgb);
}

static void draw_ground(void)
{
    float pn = persp(-1.3f), pf = persp(30.0f);
    int yn = proj_y(-1.3f), yf = proj_y(30.0f);

    gfx_fill_rect(0, HORIZON, SCREEN_W, SCREEN_H - HORIZON, 0x2b3a54);
    /* outer walkways */
    draw_track_quad(0.0f, 158.0f, pn, pf, yn, yf, 0x36465f);
    /* ballast bed */
    draw_track_quad(0.0f, 104.0f, pn, pf, yn, yf, 0x8b8175);
    draw_track_quad(0.0f, 22.0f, pn, pf, yn, yf, 0x938a7e);
    /* yellow safety edges */
    for (int side = -1; side <= 1; side += 2) {
        int xs[4] = {
            120 + (int)((side * 96.0f) * pn), 120 + (int)((side * 102.0f) * pn),
            120 + (int)((side * 102.0f) * pf), 120 + (int)((side * 96.0f) * pf)
        };
        int ys[4] = { yn, yn, yf, yf };
        gfx_poly(4, xs, ys, 0xf2bf2e);
    }

    /* sleepers: fixed spacing scrolling toward the player */
    float phase = g_app.scroll;
    int qi = (int)(phase / 1.6f);
    phase -= (float)qi * 1.6f;
    for (int k = 20; k >= 0; k--) {
        float z = (float)k * 1.6f - phase;
        if (z < -1.35f) continue;
        float p0 = persp(z), p1 = persp(z + 0.55f);
        int y0 = proj_y(z), y1 = proj_y(z + 0.55f);
        int hw0 = (int)(88.0f * p0), hw1 = (int)(88.0f * p1);
        if (hw0 < 2) continue;
        int xs[4] = { 120 - hw0, 120 + hw0, 120 + hw1, 120 - hw1 };
        int ys[4] = { y0, y0, y1, y1 };
        gfx_poly(4, xs, ys, 0x5c4332);
        /* lighter top edge of the tie */
        int ys2[4] = { y1, y1, y1 - 1, y1 - 1 };
        if (hw1 >= 3) gfx_poly(4, xs, ys2, 0x7b5a44);
    }

    /* rails: two per lane, dark bed then bright steel */
    for (int lane = -1; lane <= 1; lane++) {
        for (int side = -1; side <= 1; side += 2) {
            float off = (float)lane * SUB_LANE_HALF + (float)side * 19.0f;
            draw_track_quad(off, 3.4f, pn, pf, yn, yf, 0x5b6675);
            draw_track_quad(off, 1.7f, pn, pf, yn, yf, 0xdfe6ee);
        }
    }
}

static void draw_pillars(void)
{
    float phase = g_app.scroll;
    int qi = (int)(phase / 7.0f);
    phase -= (float)qi * 7.0f;
    for (int k = 4; k >= 0; k--) {
        float z = (float)k * 7.0f - phase;
        if (z < 0.2f) continue;
        float p = persp(z);
        int y = proj_y(z);
        int xoff = (int)(158.0f * p);
        int w = (int)(12.0f * p);
        if (w < 2) w = 2;
        int h = (int)(118.0f * p);
        if (h < 8) h = 8;
        for (int side = -1; side <= 1; side += 2) {
            int x = 120 + side * xoff;
            if (x + w < 0 || x - w > SCREEN_W) continue;
            int x0 = x - w / 2;
            gfx_fill_rect(x0, y - h, w, h, 0x2d3d58);
            int lw = w / 3;
            if (lw < 1) lw = 1;
            gfx_fill_rect(x0, y - h, lw, h, 0x435a80);
            int fh = (int)(16.0f * p);
            if (fh < 2) fh = 2;
            gfx_fill_rect(x0, y - fh, w, fh, 0xf2bf2e);
            gfx_fill_rect(x0, y - fh, w, 2, 0x1f2735);
            for (int sx = 0; sx < w; sx += 6) {
                gfx_fill_rect(x0 + sx, y - fh + 3, 3, fh - 3 < 1 ? 1 : fh - 3, 0x1f2735);
            }
            int lh = (int)(5.0f * p);
            if (lh < 2) lh = 2;
            gfx_fill_rect(x0 - 1, y - h + lh, w + 2, lh, 0x9fe8ff);
            gfx_fill_rect(x0 - 1, y - h + lh, w + 2, 1, 0xd8f6ff);
        }
    }
}

static void draw_world_background(void)
{
    draw_sky();
    draw_skyline(HORIZON + 10, g_app.scroll * 0.55f, 26, 16, 40,
                 0x7aa6dc, 0x9bc2ef, 0x9cc0ef, 3);
    draw_skyline(HORIZON + 10, g_app.scroll * 1.25f, 34, 20, 54,
                 0x2f4e7d, 0xffdf87, 0x41679d, 7);
    draw_ground();
    draw_pillars();
}

/* ------------------------------------------------------------- entities -- */
static void draw_coin(const SubEnt *e)
{
    float p = persp(e->z);
    if (p < 0.07f) return;
    int x = lane_x(e->lane, p);
    int gy = proj_y(e->z);
    float bob = tri_wave(g_app.time * 1.3f + e->z * 0.23f);
    int cy = gy - (int)((e->h + 9.0f) * p) - (int)(bob * 1.8f * p);
    int ry = (int)(7.5f * p + 0.7f);
    if (ry < 1) ry = 1;
    float spin = 0.38f + 0.62f * absf(tri_wave(g_app.time * 2.3f + e->z * 0.37f));
    int rx = (int)((float)ry * spin);
    if (rx < 1) rx = 1;
    if (p > 0.45f) gfx_blend_ellipse(x, gy, ry, ry / 3 > 0 ? ry / 3 : 1, 0x0c1220, 60);
    int edge = p > 0.35f ? 1 : 0;
    gfx_fill_ellipse(x, cy, rx + edge, ry + edge, 0x9a6a10);
    gfx_fill_ellipse(x, cy, rx, ry, 0xffd23f);
    if (rx >= 2) gfx_fill_ellipse(x - rx / 3, cy - ry / 4, rx / 2 > 0 ? rx / 2 : 1,
                                  ry / 2 > 0 ? ry / 2 : 1, 0xfff2a6);
    if (ry >= 5) gfx_fill_ellipse(x, cy, rx / 2 > 0 ? rx / 2 : 1, ry / 2, 0xe6a51f);
}

static void draw_pickup(const SubEnt *e)
{
    float p = persp(e->z);
    if (p < 0.07f) return;
    int x = lane_x(e->lane, p);
    int gy = proj_y(e->z);
    float pulse = 0.5f + 0.5f * tri_wave(g_app.time * 1.6f + e->z * 0.2f);
    int r = (int)(12.0f * p + 0.8f);
    if (r < 2) r = 2;
    int cy = gy - (int)((20.0f + 4.0f * pulse) * p);
    gfx_blend_ellipse(x, gy, r, r / 3 > 0 ? r / 3 : 1, 0x0c1220, 70);
    int magnet = e->type == ENT_MAGNET;
    gfx_circle(x, cy, r + 2, magnet ? 0x1d5fb0 : 0x1f8a4d);
    gfx_circle(x, cy, r, magnet ? 0x2e8bff : 0x2fbf6b);
    gfx_circle(x - r / 3, cy - r / 3, r / 3 > 0 ? r / 3 : 1, magnet ? 0x7dc0ff : 0x7ce8a6);
    if (magnet) {
        if (r >= 7) {
            int t = r / 2;
            if (t < 2) t = 2;
            int left = x - (r * 9) / 16;
            int right = x + (r * 9) / 16 - t;
            int top = cy - r / 2;
            int bot = cy + r / 2;
            gfx_fill_rect(left, top, t, bot - top, 0xff4757);
            gfx_fill_rect(right, top, t, bot - top, 0xff4757);
            gfx_fill_rect(left, bot - t, right + t - left, t, 0xff4757);
            gfx_fill_rect(left, top, t, t, 0xffffff);
            gfx_fill_rect(right, top, t, t, 0xffffff);
        } else {
            gfx_fill_rect(x - 1, cy - 1, 3, 3, 0xffffff);
        }
    } else {
        if (r >= 9) gfx_text_center(x, cy - 4, "2X", 1, 0xffffff);
        else gfx_fill_rect(x - 1, cy - 2, 3, 4, 0xffffff);
    }
}

static void draw_barrier(const SubEnt *e)
{
    float p0 = persp(e->z), p1 = persp(e->z + 1.0f);
    int x0 = lane_x(e->lane, p0), x1 = lane_x(e->lane, p1);
    int y0 = proj_y(e->z), y1 = proj_y(e->z + 1.0f);
    int w0 = (int)(50.0f * p0), w1 = (int)(50.0f * p1);
    int h0 = (int)(19.0f * p0), h1 = (int)(19.0f * p1);
    if (w0 < 6 || h0 < 2) return;

    gfx_blend_ellipse(x0, y0, w0, w0 / 4 > 0 ? w0 / 4 : 1, 0x0c1220, 80);
    /* top face */
    int tx[4] = { x1 - w1 / 2, x1 + w1 / 2, x0 + w0 / 2, x0 - w0 / 2 };
    int ty[4] = { y1 - h1, y1 - h1, y0 - h0, y0 - h0 };
    gfx_poly(4, tx, ty, 0xe4e7ea);

    int fx = x0 - w0 / 2, fy = y0 - h0;
    gfx_fill_rect(fx, fy, w0, h0, 0xf6c227);
    int sw = w0 / 5;
    if (sw < 2) sw = 2;
    for (int i = 0; i < 5; i += 2) {
        int sx = fx + i * sw;
        int cx[4] = { sx, sx + sw, sx + sw + h0 / 2, sx + h0 / 2 };
        int cy[4] = { fy, fy, y0, y0 };
        for (int k = 0; k < 4; k++) {
            if (cx[k] < fx) cx[k] = fx;
            if (cx[k] > fx + w0) cx[k] = fx + w0;
        }
        gfx_poly(4, cx, cy, 0x22262f);
    }
    gfx_fill_rect(fx, fy, w0, 2, 0x22262f);
    gfx_fill_rect(fx, y0 - 2, w0, 2, 0x22262f);
    gfx_fill_rect(fx, fy, 2, h0, 0x22262f);
    gfx_fill_rect(fx + w0 - 2, fy, 2, h0, 0x22262f);
    int lr = w0 / 7;
    if (lr < 1) lr = 1;
    gfx_circle(x0, fy - lr, lr, 0xff7a3d);
    gfx_circle(x0 - lr / 3, fy - lr - lr / 3, lr / 3 > 0 ? lr / 3 : 1, 0xffd0a8);
}

static void draw_sign(const SubEnt *e)
{
    float p0 = persp(e->z), p1 = persp(e->z + 0.9f);
    int x0 = lane_x(e->lane, p0), x1 = lane_x(e->lane, p1);
    int y0 = proj_y(e->z);
    int w0 = (int)(56.0f * p0);
    int gap0 = (int)(30.0f * p0);
    int bh0 = (int)(17.0f * p0);
    if (w0 < 6 || bh0 < 2) return;

    int pw0 = (int)(4.0f * p0);
    if (pw0 < 1) pw0 = 1;
    int top0 = y0 - gap0 - bh0;
    /* posts */
    gfx_fill_rect(x0 - w0 / 2, top0, pw0, y0 - top0, 0xb9c3d0);
    gfx_fill_rect(x0 + w0 / 2 - pw0, top0, pw0, y0 - top0, 0xb9c3d0);
    int ex = w0 / 2;
    gfx_fill_rect(x0 - ex + pw0 - 1 > x0 - ex + 2 ? x0 - ex + pw0 - 1 : x0 - ex + 2,
                  top0, 1, y0 - top0, 0x6f7b8c);
    gfx_fill_rect(x0 - ex - 1, y0 - 3, pw0 + 2, 3, 0x2b3342);
    gfx_fill_rect(x0 + ex - pw0 - 1, y0 - 3, pw0 + 2, 3, 0x2b3342);
    /* board top face */
    int tx[4] = { x1 - 1, x1 + 1, x0 + w0 / 2, x0 - w0 / 2 };
    int ty[4] = { top0 - 3, top0 - 3, top0, top0 };
    gfx_poly(4, tx, ty, e->variant ? 0x63d8ca : 0xffb07e);
    /* board front */
    int bx = x0 - w0 / 2, by = top0;
    uint32_t board = e->variant ? 0x2fb7a8 : 0xff7a3d;
    uint32_t hi = e->variant ? 0x8ce8dd : 0xffd0b0;
    gfx_fill_rect(bx, by, w0, bh0, board);
    gfx_fill_rect(bx, by, w0, 2, hi);
    gfx_fill_rect(bx, by, 2, bh0, hi);
    gfx_fill_rect(bx, by + bh0 - 2, w0, 2, 0x22262f);
    gfx_fill_rect(bx, by, w0, 2, 0x22262f);
    /* downward chevrons: roll under */
    int ch = bh0 / 2;
    if (ch < 2) ch = 2;
    for (int k = -1; k <= 1; k++) {
        int px = x0 + k * (w0 / 4);
        int tyy = by + bh0 / 2 - ch / 2;
        int tri_x[3] = { px - ch, px, px + ch };
        int tri_y[3] = { tyy, tyy + ch, tyy };
        gfx_poly(3, tri_x, tri_y, 0xffffff);
    }
}

static void draw_train(const SubEnt *e)
{
    float p0 = persp(e->z), p1 = persp(e->z + e->len);
    int x0 = lane_x(e->lane, p0), x1 = lane_x(e->lane, p1);
    int y0 = proj_y(e->z), y1 = proj_y(e->z + e->len);
    int w0 = (int)(48.0f * p0), w1 = (int)(48.0f * p1);
    int h0 = (int)(62.0f * p0) + 4, h1 = (int)(62.0f * p1) + 4;
    if (w0 < 3) return;

    uint32_t body, dark, roof, stripe;
    switch (e->variant % 3) {
    case 0: body = 0xf2c43d; dark = 0xb8861d; roof = 0xffe07a; stripe = 0x2c3446; break;
    case 1: body = 0x22a99a; dark = 0x14766d; roof = 0x66d6c9; stripe = 0xf2c43d; break;
    default: body = 0xe2523f; dark = 0xa8362a; roof = 0xff8b73; stripe = 0xf2c43d; break;
    }
    gfx_blend_ellipse(x0, y0, w0 * 3 / 4 > 1 ? w0 * 3 / 4 : 1,
                      w0 / 5 > 0 ? w0 / 5 : 1, 0x0c1220, 90);

    /* side wall for the outer lanes */
    if (e->lane != 0) {
        int sd = e->lane > 0 ? -1 : 1;
        int sx0 = x0 + sd * w0 / 2;
        int sx1 = x1 + sd * w1 / 2;
        int px[4] = { sx1, sx0, sx0, sx1 };
        int py[4] = { y1 - h1, y0 - h0, y0, y1 };
        gfx_poly(4, px, py, dark);
        if (w0 >= 12) {
            int wy0t = y0 - h0 * 78 / 100, wy0b = y0 - h0 * 46 / 100;
            int wy1t = y1 - h1 * 78 / 100, wy1b = y1 - h1 * 46 / 100;
            int wx[4] = { sx1, sx0, sx0, sx1 };
            int wy[4] = { wy1t, wy0t, wy0b, wy1b };
            gfx_poly(4, wx, wy, 0x203a5e);
            int sy0 = y0 - h0 * 24 / 100, sy1 = y1 - h1 * 24 / 100;
            int s_x[4] = { sx1, sx0, sx0, sx1 };
            int s_y[4] = { sy1 - (h1 * 8 / 100 > 0 ? h1 * 8 / 100 : 1),
                           sy0 - (h0 * 8 / 100 > 0 ? h0 * 8 / 100 : 1), sy0, sy1 };
            gfx_poly(4, s_x, s_y, stripe);
        }
    }
    /* roof */
    int roof_x[4] = { x1 - w1 / 2, x1 + w1 / 2, x0 + w0 / 2, x0 - w0 / 2 };
    int roof_y[4] = { y1 - h1, y1 - h1, y0 - h0, y0 - h0 };
    gfx_poly(4, roof_x, roof_y, roof);
    if (w0 >= 14) {
        int cw0 = w0 / 6, cw1 = w1 / 6;
        int rs_x[4] = { x1 - cw1, x1 + cw1, x0 + cw0, x0 - cw0 };
        int rs_y[4] = { y1 - h1 + 1, y1 - h1 + 1, y0 - h0 + 2, y0 - h0 + 2 };
        gfx_poly(4, rs_x, rs_y, body);
    }
    /* front face */
    int fx = x0 - w0 / 2, fy = y0 - h0;
    int rad = w0 / 8;
    if (rad < 1) rad = 1;
    gfx_fill_round_rect(fx, fy, w0, h0, rad, body);
    if (w0 < 10) {
        gfx_fill_rect(x0 - w0 / 4, fy + h0 / 4, w0 / 2, h0 / 4, 0x1e3a5f);
        gfx_fill_rect(x0 - w0 / 3, fy + h0 * 7 / 10, 2, 2, 0xfff6c0);
        gfx_fill_rect(x0 + w0 / 3 - 2, fy + h0 * 7 / 10, 2, 2, 0xfff6c0);
        return;
    }
    int wx = fx + w0 / 7, wy = fy + h0 * 22 / 100;
    int ww = w0 - 2 * (w0 / 7), wh = h0 * 30 / 100;
    gfx_fill_round_rect(wx, wy, ww, wh, 3, 0x1e3a5f);
    gfx_fill_round_rect(wx + 2, wy + 2, ww - 4, wh / 3 > 2 ? wh / 3 : 2, 2, 0x4a86c2);
    gfx_fill_rect(x0 - 1, wy, 2, wh, body);
    int lr = w0 / 8;
    if (lr < 2) lr = 2;
    int hy = fy + h0 * 72 / 100;
    int lx = fx + w0 / 6, rx = fx + w0 - w0 / 6;
    gfx_circle(lx, hy, lr, 0xfff6c0);
    gfx_circle(rx, hy, lr, 0xfff6c0);
    gfx_circle(lx, hy, lr / 2 > 0 ? lr / 2 : 1, 0xffffff);
    gfx_circle(rx, hy, lr / 2 > 0 ? lr / 2 : 1, 0xffffff);
    gfx_fill_rect(fx, fy + h0 - 3, w0, 3, 0x28303f);
    gfx_fill_rect(fx, fy + h0 - 9, w0, 3, stripe);
    gfx_fill_rect(fx + 2, fy + 1, w0 - 4, 2, roof);
}

static void draw_entity(const SubEnt *e)
{
    switch (e->type) {
    case ENT_COIN: draw_coin(e); break;
    case ENT_MAGNET: case ENT_DOUBLE: draw_pickup(e); break;
    case ENT_BARRIER: draw_barrier(e); break;
    case ENT_SIGN: draw_sign(e); break;
    case ENT_TRAIN: draw_train(e); break;
    default: break;
    }
}

static void draw_entities(void)
{
    int order[SUB_ENT_MAX];
    int n = 0;
    for (int i = 0; i < SUB_ENT_MAX; i++)
        if (g_app.ent[i].type != ENT_NONE) order[n++] = i;
    /* insertion sort: far objects (larger z) first */
    for (int i = 1; i < n; i++) {
        int key = order[i];
        float kz = g_app.ent[key].z;
        int j = i - 1;
        while (j >= 0 && g_app.ent[order[j]].z < kz) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }
    for (int i = 0; i < n; i++) draw_entity(&g_app.ent[order[i]]);
}

static void draw_particles(void)
{
    for (int i = 0; i < SUB_PART_MAX; i++) {
        SubParticle *p = &g_app.part[i];
        if (!p->active) continue;
        int a = (int)(255.0f * p->life / p->max_life);
        if (a < 24) continue;
        if (a > 255) a = 255;
        gfx_blend_rect((int)p->x, (int)p->y, p->size, p->size, p->rgb, a);
    }
}

/* --------------------------------------------------------------- player -- */
#define P_SKIN    0xf2b98a
#define P_SKIN_D  0xd99b6c
#define P_HAIR    0x6b4226
#define P_CAP     0xf8fafc
#define P_CAP_SH  0xd6dee8
#define P_RED     0xe63946
#define P_RED_D   0xb3222e
#define P_JACKET  0xef5b3f
#define P_JACKET_L 0xff8a68
#define P_JEANS   0x2f4f8f
#define P_SHOE    0xf8fafc
#define P_SOLE    0xd5dce5
#define P_PACK    0x1fa7b8
#define P_PACK_L  0x3cc6d6
#define P_PACK_D  0x168794
#define P_GOLD    0xffd23f

static void pr(int cx, int base, int dx, int dy, int w, int h, int sc, uint32_t c)
{
    gfx_fill_rect(cx + dx * sc, base + dy * sc, w * sc, h * sc, c);
}

static void prr(int cx, int base, int dx, int dy, int w, int h, int r, int sc, uint32_t c)
{
    gfx_fill_round_rect(cx + dx * sc, base + dy * sc, w * sc, h * sc, r * sc, c);
}

static void pe(int cx, int base, int dx, int dy, int rx, int ry, int sc, uint32_t c)
{
    gfx_fill_ellipse(cx + dx * sc, base + dy * sc, rx * sc, ry * sc, c);
}

static void draw_torso(int cx, int base, int sc)
{
    prr(cx, base, -13, -45, 26, 21, 6, sc, P_JACKET);
    pr(cx, base, -11, -45, 22, 4, sc, P_JACKET_L);
    /* backpack with yellow zip */
    prr(cx, base, -9, -43, 18, 18, 5, sc, P_PACK);
    pr(cx, base, -8, -43, 16, 5, sc, P_PACK_L);
    prr(cx, base, -6, -34, 12, 7, 3, sc, P_PACK_D);
    pr(cx, base, -1, -39, 2, 12, sc, P_GOLD);
    pr(cx, base, -7, -39, 2, 3, sc, P_GOLD);
    pr(cx, base, 5, -39, 2, 3, sc, P_GOLD);
}

static void draw_head(int cx, int base, int sc)
{
    pr(cx, base, -4, -49, 8, 4, sc, P_SKIN_D);
    pr(cx, base, -10, -59, 20, 11, sc, P_HAIR);
    pe(cx, base, -12, -54, 3, 4, sc, P_SKIN);
    pe(cx, base, 12, -54, 3, 4, sc, P_SKIN);
    prr(cx, base, -12, -66, 24, 11, 5, sc, P_CAP);
    pr(cx, base, -13, -57, 26, 4, sc, P_RED);
    pr(cx, base, -5, -56, 10, 2, sc, P_RED_D);
    pr(cx, base, -11, -67, 10, 2, sc, P_CAP_SH);
}

/* mode: 0 run, 1 jump, 2 roll. stride > 0 lifts the left foot. */
static void draw_character(int cx, int base, int sc, int mode, int stride)
{
    if (mode == 2) {
        /* rolled into a low ball: clears overhead signs */
        pe(cx, base, 0, -10, 14, 8, sc, P_JEANS);
        pr(cx, base, -17, -10, 8, 6, sc, P_SHOE);
        pr(cx, base, -17, -5, 8, 2, sc, P_SOLE);
        pr(cx, base, -15, -10, 5, 2, sc, P_RED);
        pr(cx, base, 9, -10, 8, 6, sc, P_SHOE);
        pr(cx, base, 9, -5, 8, 2, sc, P_SOLE);
        pr(cx, base, 11, -10, 5, 2, sc, P_RED);
        prr(cx, base, -12, -21, 24, 14, 6, sc, P_JACKET);
        pr(cx, base, -9, -21, 18, 4, sc, P_JACKET_L);
        pr(cx, base, -16, -18, 4, 8, sc, P_SHOE);
        pr(cx, base, 12, -18, 4, 8, sc, P_SHOE);
        prr(cx, base, -8, -27, 16, 13, 5, sc, P_PACK);
        pr(cx, base, -7, -27, 14, 4, sc, P_PACK_L);
        pr(cx, base, -1, -25, 2, 9, sc, P_GOLD);
        prr(cx, base, -9, -31, 18, 9, 4, sc, P_CAP);
        pr(cx, base, -10, -25, 20, 3, sc, P_RED);
        pr(cx, base, -4, -28, 8, 2, sc, P_RED_D);
        return;
    }

    if (mode == 1) {
        /* jump: arms up, legs tucked */
        pr(cx, base, -20, -55, 7, 14, sc, P_SHOE);
        pr(cx, base, -20, -60, 6, 6, sc, P_SKIN);
        pr(cx, base, 13, -55, 7, 14, sc, P_SHOE);
        pr(cx, base, 14, -60, 6, 6, sc, P_SKIN);
        pr(cx, base, -11, -23, 8, 12, sc, P_JEANS);
        pr(cx, base, -13, -13, 11, 6, sc, P_SHOE);
        pr(cx, base, -13, -8, 11, 2, sc, P_SOLE);
        pr(cx, base, -11, -13, 6, 2, sc, P_RED);
        pr(cx, base, 4, -25, 8, 14, sc, P_JEANS);
        pr(cx, base, 3, -12, 11, 6, sc, P_SHOE);
        pr(cx, base, 3, -7, 11, 2, sc, P_SOLE);
        pr(cx, base, 5, -12, 6, 2, sc, P_RED);
        draw_torso(cx, base, sc);
        draw_head(cx, base, sc);
        return;
    }

    /* run */
    int l_lift = stride > 0 ? stride : 0;
    int r_lift = stride < 0 ? -stride : 0;
    pr(cx, base, -11, -27, 8, 19 - l_lift, sc, P_JEANS);
    pr(cx, base, -12, -8 - l_lift, 10, 6, sc, P_SHOE);
    pr(cx, base, -12, -2 - l_lift, 10, 2, sc, P_SOLE);
    pr(cx, base, -10, -8 - l_lift, 6, 2, sc, P_RED);
    pr(cx, base, 3, -27, 8, 19 - r_lift, sc, P_JEANS);
    pr(cx, base, 2, -8 - r_lift, 10, 6, sc, P_SHOE);
    pr(cx, base, 2, -2 - r_lift, 10, 2, sc, P_SOLE);
    pr(cx, base, 4, -8 - r_lift, 6, 2, sc, P_RED);

    int al = stride / 2;
    pr(cx, base, -19, -42 + al, 7, 14, sc, P_SHOE);
    pr(cx, base, -19, -30 + al, 6, 5, sc, P_SKIN);
    pr(cx, base, 12, -42 - al, 7, 14, sc, P_SHOE);
    pr(cx, base, 13, -30 - al, 6, 5, sc, P_SKIN);
    draw_torso(cx, base, sc);
    draw_head(cx, base, sc);
}

static void draw_player(void)
{
    SubApp *g = &g_app;
    int px = 120 + (int)(g->lane_x * SUB_LANE_HALF);
    int gy = GROUND_Y;
    int flying = g->jet_t > 0.0f;
    int riding = !flying && g->board_t > 0.0f;
    float t = g->jump_t;
    int jh = (int)(t > 0.0f ? 4.0f * t * (1.0f - t) * 54.0f : 0.0f);
    int jlift = 0;
    if (flying) {
        float ramp = 1.0f;
        if (g->jet_t > SUB_JET_TIME - 0.35f) ramp = (SUB_JET_TIME - g->jet_t) / 0.35f;
        if (g->jet_t < 0.35f) ramp = g->jet_t / 0.35f;
        if (ramp < 0.0f) ramp = 0.0f;
        if (ramp > 1.0f) ramp = 1.0f;
        jlift = (int)(SUB_JET_LIFT * ramp + tri_wave(g->time * 2.4f) * 4.0f * ramp);
    }
    int bob = riding ? (int)(tri_wave(g->time * 3.0f) * 2.0f) : 0;
    int lift = flying ? jlift : (riding ? 15 + bob : jh);
    int mode = 0;
    if (flying) mode = 1;
    else if (riding) mode = 0;
    else if (g->roll_t > 0.0f && jh < 10) mode = 2;
    else if (g->jump_t > 0.0f) mode = 1;
    int stride = (flying || riding) ? 0 : (int)(tri_wave(g->scroll * 0.42f) * 4.5f);

    int shw = 22 - lift / 6;
    if (shw < 8) shw = 8;
    int sha = 115 - lift;
    if (sha < 35) sha = 35;
    gfx_blend_ellipse(px, gy + 4, shw, shw / 3 > 0 ? shw / 3 : 1, 0x08101c, sha);

    int base = gy - lift;

    if (riding) {
        /* hoverboard under the feet */
        gfx_blend_ellipse(px - 20, base + 10, 5, 3, 0x9fe8ff, 150);
        gfx_blend_ellipse(px + 20, base + 10, 5, 3, 0x9fe8ff, 150);
        gfx_fill_round_rect(px - 23, base, 46, 7, 3, 0x18b6c9);
        gfx_fill_round_rect(px - 23, base, 46, 3, 1, 0x7ff0ff);
        gfx_fill_rect(px - 8, base + 3, 16, 2, 0xffd23f);
        gfx_fill_round_rect(px - 26, base + 1, 4, 5, 1, 0xf0443a);
        gfx_fill_round_rect(px + 22, base + 1, 4, 5, 1, 0xf0443a);
    }

    if (mode == 2 && !flying && !riding) {
        float wob = tri_wave(g->time * 6.0f);
        gfx_blend_ellipse(px - 17 - (int)(wob * 4.0f), gy - 2, 7, 3, 0xe8dfca, 110);
        gfx_blend_ellipse(px + 15 + (int)(wob * 4.0f), gy - 1, 6, 2, 0xe8dfca, 95);
    }

    if (flying) {
        /* jet flame below the feet */
        int fh = 10 + (int)(tri_wave(g->time * 15.5f) * 6.0f);
        gfx_fill_ellipse(px, base + 2, 7, fh / 2 + 2, 0xff8c2b);
        gfx_fill_ellipse(px, base + 2, 3, fh / 2 - 1, 0xffe36a);
    }

    draw_character(px, base, 1, mode, stride);

    if (flying) {
        /* jetpack tank on the back */
        gfx_fill_round_rect(px - 9, base - 46, 18, 21, 6, 0xf1f5f9);
        gfx_fill_round_rect(px - 9, base - 49, 18, 6, 3, 0xe63946);
        gfx_fill_rect(px - 9, base - 35, 18, 3, 0x2e8bff);
        gfx_fill_round_rect(px - 5, base - 26, 10, 5, 2, 0x2b3342);
    }
}

/* ------------------------------------------------------------------ HUD -- */
static void draw_power_pill(int x, int y, int kind, float t, float max_t)
{
    gfx_blend_round_rect(x, y, 104, 15, 7, 0x0a1428, 195);
    uint32_t c = 0x49a8ff;
    const char *label = "MAGNET";
    if (kind == 1) { c = 0x53d27d; label = "2X SCORE"; }
    else if (kind == 2) { c = 0xff8c2b; label = "JETPACK"; }
    else if (kind == 3) { c = 0x2fb7a8; label = "HOVERBOARD"; }
    gfx_circle(x + 9, y + 8, 5, c);
    gfx_circle(x + 7, y + 6, 2, 0xffffff);
    gfx_text(x + 18, y + 4, label, 1, 0xe8f2ff);
    gfx_fill_round_rect(x + 78, y + 5, 22, 5, 2, 0x26344f);
    int fw = 0;
    if (max_t > 0.0f) fw = (int)(22.0f * t / max_t);
    if (fw < 0) fw = 0;
    if (fw > 22) fw = 22;
    if (fw > 0) gfx_fill_round_rect(x + 78, y + 5, fw, 5, fw >= 5 ? 2 : 1, c);
}

static void draw_jet_button(void)
{
    int ready = g_app.jets > 0 && g_app.jet_t <= 0.0f && g_app.board_t <= 0.0f;
    gfx_fill_round_rect(J_BTN_X, J_BTN_Y, J_BTN_W, J_BTN_H, 8, 0x1c2c4c);
    gfx_fill_round_rect(J_BTN_X + 1, J_BTN_Y + 1, J_BTN_W - 2, J_BTN_H - 2, 7,
                        ready ? 0x314a7c : 0x24344e);
    int x = J_BTN_X, y = J_BTN_Y;
    uint32_t tank = ready ? 0xf1f5f9 : 0x9fb0c8;
    gfx_fill_round_rect(x + 4, y + 7, 5, 10, 2, tank);
    gfx_fill_round_rect(x + 10, y + 7, 5, 10, 2, tank);
    gfx_fill_rect(x + 4, y + 6, 5, 2, 0xe63946);
    gfx_fill_rect(x + 10, y + 6, 5, 2, 0xe63946);
    gfx_fill_rect(x + 5, y + 2, 9, 3, 0x9fb0c8);
    gfx_fill_round_rect(x + 6, y + 17, 7, 4, 2, ready ? 0xffb347 : 0x4a5a73);
    char nb[4];
    uitoa(g_app.jets, nb);
    gfx_text(x + 17, y + 17, nb, 1, ready ? 0xffffff : 0x9fb6d6);
}

static void draw_hud(void)
{
    SubApp *g = &g_app;
    gfx_blend_rect(0, 0, SCREEN_W, 36, 0x0a1630, 190);
    gfx_fill_rect(0, 36, SCREEN_W, 1, 0x24385e);

    gfx_text(8, 4, "SCORE", 1, 0x9fb6d6);
    char buf[20];
    uitoa(g->score, buf);
    gfx_text_shadow(8, 15, buf, 2, 0xffffff, 0x071020);

    int cxp = 120, cyp = 18;
    gfx_circle(cxp, cyp, 8, 0x9a6a10);
    gfx_circle(cxp, cyp, 7, 0xffd23f);
    gfx_circle(cxp - 2, cyp - 2, 2, 0xfff2a6);
    uitoa(g->coins, buf);
    gfx_text_shadow(131, 11, buf, 2, 0xffe07a, 0x071020);

    draw_jet_button();

    gfx_fill_round_rect(P_PAUSE_X, P_PAUSE_Y, P_PAUSE_W, P_PAUSE_H, 8, 0x1c2c4c);
    gfx_fill_round_rect(P_PAUSE_X + 1, P_PAUSE_Y + 1, P_PAUSE_W - 2, P_PAUSE_H - 2, 7, 0x314a7c);
    gfx_fill_rect(P_PAUSE_X + 10, P_PAUSE_Y + 8, 4, 12, 0xffffff);
    gfx_fill_rect(P_PAUSE_X + 16, P_PAUSE_Y + 8, 4, 12, 0xffffff);

    int by = 42;
    if (g->jet_t > 0.0f) { draw_power_pill(8, by, 2, g->jet_t, SUB_JET_TIME); by += 18; }
    if (g->board_t > 0.0f) { draw_power_pill(8, by, 3, g->board_t, SUB_BOARD_TIME); by += 18; }
    if (g->magnet_t > 0.0f) { draw_power_pill(8, by, 0, g->magnet_t, SUB_POWER_TIME); by += 18; }
    if (g->double_t > 0.0f) draw_power_pill(8, by, 1, g->double_t, SUB_POWER_TIME);
}

static void draw_hint(void)
{
    int a = 215;
    if (g_app.hint_t < 0.5f) a = (int)(g_app.hint_t * 430.0f);
    if (a <= 10) return;
    int y = 44 + 18 * ((g_app.jet_t > 0.0f) + (g_app.board_t > 0.0f) +
                       (g_app.magnet_t > 0.0f) + (g_app.double_t > 0.0f));
    gfx_blend_round_rect(22, y, 196, 38, 10, 0x0a1630, a);
    gfx_text_center(120, y + 7, "SWIPE TO DODGE AND STEER", 1, 0xe8f2ff);
    gfx_text_center(120, y + 21, "UP JUMP   DOWN ROLL", 1, 0xffe07a);
}

/* ------------------------------------------------------------ overlays --- */
static void draw_card(int x, int y, int w, int h)
{
    gfx_blend_round_rect(x + 4, y + 6, w, h, 14, 0x040810, 120);
    gfx_fill_round_rect(x - 2, y - 2, w + 4, h + 4, 16, 0xffd35a);
    gfx_fill_round_rect(x, y, w, h, 14, 0x16263d);
    gfx_fill_round_rect(x + 2, y + 2, w - 4, h - 4, 12, 0x1a2d47);
    gfx_fill_rect(x + 16, y + 3, w - 32, 1, 0x2a4369);
}

static void draw_button(int x, int y, int w, int h, const char *label, int style)
{
    int r = h >= 38 ? 12 : 10;
    uint32_t base, dark, hi, fg, shadow;
    if (style == 0) {
        base = 0xff8c2b; dark = 0xb85a0e; hi = 0xffb769; fg = 0xffffff; shadow = 0x7a3606;
    } else if (style == 2) {
        base = 0x2fb7a8; dark = 0x17786d; hi = 0x66d6c9; fg = 0xffffff; shadow = 0x0d4a44;
    } else if (style == 3) {
        base = 0x46566f; dark = 0x2a374c; hi = 0x5d708d; fg = 0xb8c6d9; shadow = 0x18212f;
    } else {
        base = 0x32527f; dark = 0x1e3557; hi = 0x4a6fa3; fg = 0xffffff; shadow = 0x101d33;
    }
    gfx_blend_round_rect(x + 2, y + 4, w, h, r, 0x040810, 110);
    gfx_fill_round_rect(x, y + 3, w, h, r, dark);
    gfx_fill_round_rect(x, y, w, h, r, base);
    gfx_fill_round_rect(x + 3, y + 2, w - 6, 3, 1, hi);
    gfx_text_center_shadow(x + w / 2, y + (h - 14) / 2, label, 2, fg, shadow);
}

static void draw_footer(void)
{
    gfx_text_center(120, 414, "TAP HOME TO EXIT", 1, 0x9fb2cc);
}

static void draw_title(void)
{
    SubApp *g = &g_app;
    gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, 0x08101c, 70);
    draw_card(14, 24, 212, 382);

    gfx_text_center(120, 34, "FAN CLONE", 1, 0x9fb6d6);
    gfx_text_center_shadow(120, 44, "SUBWAY", 4, 0xffd23f, 0x071020);
    gfx_text_center_shadow(120, 76, "SURFERS", 4, 0xffffff, 0x071020);
    gfx_fill_round_rect(72, 106, 96, 3, 1, 0x2fb7a8);

    char line[28];
    line[0] = 0;
    sappend(line, (int)sizeof line, "BEST ");
    sappend_int(line, (int)sizeof line, g->best);
    gfx_text_center(120, 112, line, 2, 0xcfe6ff);
    line[0] = 0;
    sappend(line, (int)sizeof line, "BANK ");
    sappend_int(line, (int)sizeof line, g->bank);
    gfx_text_center(120, 128, line, 2, 0xffe07a);

    /* runner in place on the track */
    gfx_blend_ellipse(120, 278, 34, 8, 0x060c16, 120);
    int stride = (int)(tri_wave(g->scroll * 0.42f) * 4.5f);
    draw_character(120, 276, 2, 0, stride);

    draw_button(T_START_X, T_START_Y, T_START_W, T_START_H, "START", 0);
    draw_button(T_SHOP_X, T_SHOP_Y, T_SHOP_W, T_SHOP_H, "SHOP", 2);
    draw_button(T_HELP_X, T_HELP_Y, T_HELP_W, T_HELP_H, "HOW TO PLAY", 1);
    draw_footer();
}

static void draw_help(void)
{
    gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, 0x08101c, 150);
    draw_card(14, 28, 212, 372);
    gfx_text_center_shadow(120, 40, "HOW TO PLAY", 2, 0xffd23f, 0x071020);
    gfx_fill_round_rect(70, 60, 100, 2, 1, 0x2fb7a8);

    static const char *const LINES[][2] = {
        { "SWIPE LEFT OR RIGHT", "TO CHANGE LANE" },
        { "SWIPE UP TO JUMP", "OVER LOW BARRIERS" },
        { "SWIPE DOWN TO ROLL", "UNDER HIGH SIGNS" },
        { "TAP TO JUMP TOO", "ONE ACTION PER SWIPE" },
    };
    int y = 70;
    for (int i = 0; i < 4; i++) {
        gfx_text_center(120, y, LINES[i][0], 1, 0xffffff);
        gfx_text_center(120, y + 13, LINES[i][1], 1, 0x9fb6d6);
        y += 28;
    }
    gfx_text_center(120, 184, "DODGE TRAINS!", 2, 0xff8c2b);
    gfx_text_center(120, 208, "COINS GIVE POINTS", 1, 0xffe07a);
    gfx_text_center(120, 220, "MAGNET PULLS IN COINS", 1, 0x8fd0ff);
    gfx_text_center(120, 232, "2X DOUBLES YOUR SCORE", 1, 0x8ce8b0);
    gfx_text_center(120, 244, "HOVERBOARD SAVES ONE CRASH", 1, 0x7ff0ff);
    gfx_text_center(120, 256, "TAP JET ICON TO FLY HIGH", 1, 0xffb347);
    gfx_text_center(120, 268, "BUY GEAR IN THE SHOP", 1, 0xcfd9ea);

    /* mini colour key */
    gfx_fill_round_rect(50, 284, 16, 8, 2, 0xf6c227);
    gfx_fill_rect(54, 286, 3, 4, 0x22262f);
    gfx_fill_rect(60, 286, 3, 4, 0x22262f);
    gfx_text(70, 285, "JUMP", 1, 0x9fb6d6);
    gfx_fill_round_rect(106, 284, 16, 8, 2, 0xff7a3d);
    gfx_text(126, 285, "ROLL", 1, 0x9fb6d6);
    gfx_fill_round_rect(158, 284, 22, 8, 2, 0xf2c43d);
    gfx_text(184, 285, "TRAIN", 1, 0x9fb6d6);
    gfx_text_center(120, 298, "TRAINS BLOCK THE WHOLE LANE", 1, 0x9fb6d6);

    draw_button(H_BACK_X, H_BACK_Y, H_BACK_W, H_BACK_H, "GOT IT", 0);
}

/* ---------------------------------------------------------------- shop -- */
static void draw_item_card(int x, int y, int w, int h)
{
    gfx_fill_round_rect(x - 1, y - 1, w + 2, h + 2, 12, 0x2c466e);
    gfx_fill_round_rect(x, y, w, h, 11, 0x13233a);
}

static void draw_board_icon(int cx, int cy)
{
    gfx_blend_ellipse(cx, cy + 9, 29, 6, 0x081220, 120);
    gfx_fill_round_rect(cx - 27, cy - 4, 54, 9, 4, 0x18b6c9);
    gfx_fill_round_rect(cx - 27, cy - 4, 54, 4, 2, 0x7ff0ff);
    gfx_fill_rect(cx - 9, cy - 1, 18, 3, 0xffd23f);
    gfx_fill_round_rect(cx - 30, cy - 2, 5, 6, 2, 0xf0443a);
    gfx_fill_round_rect(cx + 25, cy - 2, 5, 6, 2, 0xf0443a);
    gfx_blend_ellipse(cx - 22, cy + 8, 4, 3, 0x9fe8ff, 180);
    gfx_blend_ellipse(cx + 22, cy + 8, 4, 3, 0x9fe8ff, 180);
}

static void draw_jet_icon(int cx, int cy)
{
    int fh = 8 + (int)(tri_wave(g_app.time * 8.0f) * 4.0f);
    for (int side = -1; side <= 1; side += 2) {
        int fx = cx + side * 10;
        gfx_fill_ellipse(fx, cy + 14 + fh / 2, 5, fh / 2 + 2, 0xff8c2b);
        gfx_fill_ellipse(fx, cy + 14 + fh / 3, 2, fh / 3 + 1, 0xffe36a);
        gfx_fill_round_rect(fx - 7, cy - 16, 15, 30, 7, 0xf1f5f9);
        gfx_fill_rect(fx - 7, cy - 2, 15, 4, 0x2e8bff);
        gfx_fill_round_rect(fx - 7, cy - 21, 15, 8, 3, 0xe63946);
        gfx_fill_rect(fx - 4, cy + 13, 8, 4, 0x2b3342);
    }
    gfx_fill_rect(cx - 4, cy - 12, 8, 20, 0x2b3342);
    gfx_fill_rect(cx - 3, cy - 10, 6, 3, 0x5b6675);
}

static void draw_buy_button(int x, int y, int w, int h, int owned, int price)
{
    if (owned >= ITEM_MAX) {
        draw_button(x, y, w, h, "MAX", 3);
        return;
    }
    char line[28];
    line[0] = 0;
    sappend(line, (int)sizeof line, "BUY ");
    sappend_int(line, (int)sizeof line, price);
    draw_button(x, y, w, h, line, g_app.bank >= price ? 0 : 3);
}

static void draw_shop(void)
{
    SubApp *g = &g_app;
    gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, 0x08101c, 140);
    draw_card(10, 20, 220, 388);
    gfx_text_center_shadow(120, 32, "SHOP", 3, 0xffd23f, 0x071020);
    gfx_fill_round_rect(78, 56, 84, 2, 1, 0x2fb7a8);
    char line[28];
    line[0] = 0;
    sappend(line, (int)sizeof line, "BANK ");
    sappend_int(line, (int)sizeof line, g->bank);
    gfx_text_center(120, 64, line, 2, 0xffe07a);

    /* hoverboard card */
    draw_item_card(18, 90, 204, 110);
    gfx_text(28, 98, "HOVERBOARD", 2, 0xffffff);
    line[0] = 0;
    sappend(line, (int)sizeof line, "OWNED ");
    sappend_int(line, (int)sizeof line, g->boards);
    gfx_text(169, 101, line, 1, 0x7ff0ff);
    gfx_text(28, 118, "SAVES YOU FROM ONE CRASH", 1, 0x9fb6d6);
    draw_board_icon(56, 162);
    draw_buy_button(S_BOARD_X, S_BOARD_Y, S_BOARD_W, S_BOARD_H, g->boards, HOVER_PRICE);

    /* jetpack card */
    draw_item_card(18, 206, 204, 110);
    gfx_text(28, 214, "JETPACK", 2, 0xffffff);
    line[0] = 0;
    sappend(line, (int)sizeof line, "OWNED ");
    sappend_int(line, (int)sizeof line, g->jets);
    gfx_text(169, 217, line, 1, 0xffb347);
    gfx_text(28, 234, "FLY OVER ALL OBSTACLES", 1, 0x9fb6d6);
    gfx_text(28, 246, "AND GRAB COINS", 1, 0x9fb6d6);
    draw_jet_icon(56, 278);
    draw_buy_button(S_JET_X, S_JET_Y, S_JET_W, S_JET_H, g->jets, JET_PRICE);

    draw_button(S_BACK_X, S_BACK_Y, S_BACK_W, S_BACK_H, "BACK", 1);
    draw_footer();
}

static void draw_paused(void)
{
    SubApp *g = &g_app;
    gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, 0x08101c, 140);
    draw_card(36, 122, 168, 190);
    gfx_text_center_shadow(120, 138, "PAUSED", 3, 0xffd23f, 0x071020);
    char line[24];
    line[0] = 0;
    sappend(line, (int)sizeof line, "SCORE ");
    sappend_int(line, (int)sizeof line, g->score);
    gfx_text_center(120, 168, line, 2, 0xcfe6ff);
    draw_button(P_RES_X, P_RES_Y, P_RES_W, P_RES_H, "RESUME", 0);
    draw_button(P_QUIT_X, P_QUIT_Y, P_QUIT_W, P_QUIT_H, "END RUN", 1);
    gfx_text_center(120, 414, "TAP HOME TO EXIT", 1, 0x9fb2cc);
}

static void draw_over(void)
{
    SubApp *g = &g_app;
    if (g->crash_flash > 0.0f) {
        int a = (int)(g->crash_flash * 150.0f);
        gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, 0xff3a2e, a);
    }
    gfx_blend_rect(0, 0, SCREEN_W, SCREEN_H, 0x08101c, 120);
    draw_card(20, 86, 200, 260);
    gfx_text_center_shadow(120, 98, "GAME OVER", 3, 0xffd23f, 0x071020);
    gfx_text_center(120, 126, "SCORE", 1, 0x9fb6d6);
    char buf[20];
    uitoa(g->score, buf);
    gfx_text_center_shadow(120, 136, buf, 4, 0xffffff, 0x071020);

    char line[28];
    line[0] = 0;
    sappend(line, (int)sizeof line, "BEST ");
    sappend_int(line, (int)sizeof line, g->best);
    gfx_text_center(120, 170, line, 2, g->new_best ? 0xffd23f : 0xcfe6ff);
    if (g->new_best) gfx_text_center(120, 188, "NEW BEST!", 1, 0xff8c2b);

    line[0] = 0;
    sappend(line, (int)sizeof line, "COINS +");
    sappend_int(line, (int)sizeof line, g->coins);
    sappend(line, (int)sizeof line, "   BANK ");
    sappend_int(line, (int)sizeof line, g->bank);
    gfx_text_center(120, 202, line, 1, 0x9fb6d6);

    draw_button(O_RETRY_X, O_RETRY_Y, O_RETRY_W, O_RETRY_H, "RETRY", 0);
    draw_button(O_MENU_X, O_MENU_Y, O_MENU_W, O_MENU_H, "MENU", 1);
    draw_footer();
}

void draw_app(void)
{
    SubApp *g = &g_app;
    draw_world_background();
    if (g->screen == ST_PLAY || g->screen == ST_PAUSED || g->screen == ST_OVER) {
        draw_entities();
        draw_player();
        draw_particles();
    }
    switch (g->screen) {
    case ST_TITLE: draw_title(); break;
    case ST_HELP: draw_help(); break;
    case ST_SHOP: draw_shop(); break;
    case ST_PLAY:
        draw_hud();
        if (g->hint_t > 0.0f) draw_hint();
        break;
    case ST_PAUSED: draw_paused(); break;
    case ST_OVER: draw_over(); break;
    default: break;
    }
}
