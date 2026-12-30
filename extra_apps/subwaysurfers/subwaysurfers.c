/*
 * Subway Surfers (fan clone for NanoApps, iPod nano 7).
 * Three-lane endless runner: swipe to change lane, jump low barriers, roll
 * under high signs, dodge trains, grab coins and power-ups. Hoverboards save
 * the run from one crash, jetpacks fly over the track, and a small shop sells
 * more of both for coins. Original code, art and sounds; not a copy of any
 * existing game. RAW_SURFACE, 240x432.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "app.h"

void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    app_init();
    draw_app();
}

void hb_raw_frame(const hb_spoint_t *touch)
{
    if (touch) app_touch(touch->down ? 1 : 0, touch->x, touch->y);
    else app_touch(0, 0, 0);
    app_tick(hb_time_uptime_ms());
    draw_app();
}
