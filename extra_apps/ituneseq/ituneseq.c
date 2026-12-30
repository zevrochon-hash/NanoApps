/*
 * iTunes EQ (fan clone for NanoApps, iPod nano 7).
 * A 10-band graphic equalizer modeled on the iTunes Equalizer window:
 * preamp plus 32 Hz .. 16 kHz sliders (-12 .. +12 dB), an ON box, presets,
 * a MY EQ curve you edit by dragging the knobs, an optional eq.txt import,
 * and two original demo tunes that play through the real filter curve.
 * Original code, art and sounds; not a copy of any existing app.
 * RAW_SURFACE app, 240x432.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "eq.h"
#include "draw.h"
#include "music.h"

static uint32_t s_last_ms;

void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    eq_init();
    draw_init();
    music_init();
    s_last_ms = hb_time_uptime_ms();
    draw_frame(&g_eq, s_last_ms);
}

void hb_raw_frame(const hb_spoint_t *touch)
{
    uint32_t now = hb_time_uptime_ms();
    s_last_ms = now;
    if (touch) eq_touch(touch->down ? 1 : 0, touch->x, touch->y);
    else eq_touch(0, 0, 0);
    draw_frame(&g_eq, now);
    music_tick();
}
