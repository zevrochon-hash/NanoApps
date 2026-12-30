/*
 * Flying Gorilla (fan clone for NanoApps, iPod nano 7).
 * Tap to flap the gorilla through gaps in scrolling jungle pillars. Each
 * pillar pair passed scores a point. The best score is saved. Original code,
 * art and sounds; not a copy of any existing app. RAW_SURFACE app, 240x432.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "game.h"
#include "sfx.h"
#include "draw.h"
#include "music.h"

static uint32_t s_last_ms;

void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    sfx_init();
    game_init();
    draw_init();
    music_init();
    s_last_ms = hb_time_uptime_ms();
    draw_frame(&g_game, s_last_ms);
}

void hb_raw_frame(const hb_spoint_t *touch)
{
    uint32_t now = hb_time_uptime_ms();
    uint32_t dt = now - s_last_ms;
    s_last_ms = now;
    if (dt > 100u) dt = 100u;
    if (touch) game_touch(touch->down ? 1 : 0, touch->x, touch->y);
    else game_touch(0, 0, 0);
    game_update(now);
    draw_frame(&g_game, now);
    sfx_tick(dt);
    music_tick();
}
