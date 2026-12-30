/*
 * Garage Band (fan clone for NanoApps, iPod nano 7).
 * Pocket 4-track loop studio: pick riffs, switch steps on and off, change the
 * tempo, play. Original code, riffs and synth sounds; not a copy of any
 * existing app. RAW_SURFACE app, 240x432.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "song.h"
#include "layout.h"
#include "draw.h"
#include "audio.h"

static Song g_song;
static uint32_t s_last_ms, s_now_ms;
static int s_prev_down, s_press_x, s_press_y;
static uint8_t s_page;
static char s_toast[32];
static uint32_t s_toast_until;

static void toast(const char *msg)
{
    int i = 0;
    while (msg[i] && i < (int)sizeof(s_toast) - 1) { s_toast[i] = msg[i]; i++; }
    s_toast[i] = 0;
    s_toast_until = s_now_ms + 1400u;
}

/* press point and release point must both be inside the rect */
static int tap_rect(int x, int y, int rx, int ry, int rw, int rh)
{
    int p1 = s_press_x >= rx && s_press_x < rx + rw && s_press_y >= ry && s_press_y < ry + rh;
    int p2 = x >= rx && x < rx + rw && y >= ry && y < ry + rh;
    return p1 && p2;
}

static void handle_touch(const hb_spoint_t *t)
{
    int down = t ? t->down : 0;
    int x = t ? (int)t->x : 0;
    int y = t ? (int)t->y : 0;
    if (x < 0) x = 0;
    if (x > GB_FB_W - 1) x = GB_FB_W - 1;
    if (y < 0) y = 0;
    if (y > GB_FB_H - 1) y = GB_FB_H - 1;

    if (down && !s_prev_down) {
        s_press_x = x;
        s_press_y = y;
    } else if (!down && s_prev_down) {
        if (tap_rect(x, y, PL_X, PL_Y, PL_W, PL_H)) {
            if (audio_active()) audio_stop();
            else audio_play();
        } else if (tap_rect(x, y, BPM_X, BPM_Y, BPM_W, BPM_H)) {
            song_cycle_tempo(&g_song);
            audio_song_changed();
        } else if (tap_rect(x, y, TB0_X, TB_Y, TB_W, TB_H)) {
            s_page = 0;
        } else if (tap_rect(x, y, TB1_X, TB_Y, TB_W, TB_H)) {
            s_page = 1;
        } else if (tap_rect(x, y, SAVE_X, BTN_Y, BTN_W, BTN_H)) {
            if (song_save(&g_song)) toast("SAVED");
            else toast("SAVE FAILED");
        } else if (tap_rect(x, y, DEMO_X, BTN_Y, BTN_W, BTN_H)) {
            song_default(&g_song);
            audio_song_changed();
            toast("DEMO SONG LOADED");
        } else {
            for (int tr = 0; tr < NUM_TRACKS; tr++) {
                int ry = GRID_Y + tr * ROW_PITCH;
                if (tap_rect(x, y, GRID_LABEL_X, ry, GRID_LABEL_HIT_W, ROW_PITCH)) {
                    song_cycle_phrase(&g_song, tr);
                    audio_song_changed();
                    break;
                }
                int hit = 0;
                for (int c = 0; c < PAGE_STEPS; c++) {
                    int cx = GRID_X + c * CELL_PITCH;
                    if (tap_rect(x, y, cx, ry, CELL_PITCH, ROW_PITCH)) {
                        song_toggle(&g_song, tr, (int)s_page * PAGE_STEPS + c);
                        audio_song_changed();
                        hit = 1;
                        break;
                    }
                }
                if (hit) break;
            }
        }
    }
    s_prev_down = down;
}

static void build_ui(Ui *ui)
{
    ui->song = g_song;
    ui->page = s_page;
    ui->playing = (uint8_t)(audio_active() ? 1 : 0);
    ui->step = (int8_t)audio_step();
    int i = 0;
    while (s_toast[i] && i < (int)sizeof(ui->toast) - 1) { ui->toast[i] = s_toast[i]; i++; }
    ui->toast[i] = 0;
    ui->toast_until = s_toast_until;
}

void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    s_last_ms = hb_time_uptime_ms();
    s_now_ms = 0;
    s_prev_down = 0;
    s_press_x = s_press_y = 0;
    s_page = 0;
    s_toast[0] = 0;
    s_toast_until = 0;
    song_default(&g_song);
    (void)song_load(&g_song);
    audio_init();
    draw_init();
    Ui ui;
    build_ui(&ui);
    draw_frame(&ui, 0);
}

void hb_raw_frame(const hb_spoint_t *touch)
{
    handle_touch(touch);
    uint32_t now = hb_time_uptime_ms();
    uint32_t dt = now - s_last_ms;
    s_last_ms = now;
    if (dt > 100u) dt = 100u;
    s_now_ms += dt;
    Ui ui;
    build_ui(&ui);
    draw_frame(&ui, s_now_ms);
    audio_tick(&g_song);
}

/* ---------- host test hooks ---------- */
#ifdef GB_TEST
Song *gb_test_song(void) { return &g_song; }
int gb_test_page(void) { return (int)s_page; }
#endif
