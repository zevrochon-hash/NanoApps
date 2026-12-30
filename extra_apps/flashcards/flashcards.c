/*
 * Flash Cards for NanoApps (iPod nano 7).
 * Reads specially formatted markdown decks (.md) from /Data/FlashCards and
 * its subfolders: multiple-choice and true/false cards, inline LaTeX math,
 * practice mode, custom tests and saved progress. Original code and art.
 * RAW_SURFACE app, 240x432.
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
    draw_app();
}
