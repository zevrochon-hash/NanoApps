/*
 * Balatro (fan clone for NanoApps, iPod nano 7).
 * Poker roguelike: pick cards, play poker hands, beat blinds, buy jokers.
 * Original code, art and sounds; not a copy of any existing game.
 * RAW_SURFACE app, 240x432.
 */
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "game.h"
#include "layout.h"
#include "draw.h"
#include "music.h"
#include "sfx_data.h"

/* ---------- sound ---------- */
enum { SFX_CLICK = 0, SFX_PLAY, SFX_CHIP, SFX_MULT, SFX_SCORE, SFX_WIN, SFX_LOSE, SFX_BUY, SFX_COUNT };

typedef struct {
    const char *name;
    const uint8_t *wav;
    uint32_t bytes;
    float wait;
    uint32_t vol;
    int rank, queue;
} SfxDef;

static const SfxDef SFX[SFX_COUNT] = {
    { "click.wav", SFX_CLICK_WAV, (uint32_t)sizeof(SFX_CLICK_WAV), 0.03f, 0x2200u, 0, 0 },
    { "play.wav", SFX_PLAY_WAV, (uint32_t)sizeof(SFX_PLAY_WAV), 0.10f, 0x2a00u, 2, 0 },
    { "chip.wav", SFX_CHIP_WAV, (uint32_t)sizeof(SFX_CHIP_WAV), 0.04f, 0x2400u, 1, 1 },
    { "mult.wav", SFX_MULT_WAV, (uint32_t)sizeof(SFX_MULT_WAV), 0.06f, 0x2a00u, 2, 1 },
    { "score.wav", SFX_SCORE_WAV, (uint32_t)sizeof(SFX_SCORE_WAV), 0.12f, 0x2e00u, 3, 1 },
    { "win.wav", SFX_WIN_WAV, (uint32_t)sizeof(SFX_WIN_WAV), 0.34f, 0x3200u, 5, 1 },
    { "lose.wav", SFX_LOSE_WAV, (uint32_t)sizeof(SFX_LOSE_WAV), 0.34f, 0x2e00u, 5, 1 },
    { "buy.wav", SFX_BUY_WAV, (uint32_t)sizeof(SFX_BUY_WAV), 0.12f, 0x2c00u, 3, 1 },
};

static int s_sfx_ok, s_sfx_pending;
static float s_sfx_wait;
#ifdef BAL_TEST
static int g_sfx_plays[SFX_COUNT];
#endif

static void append_str(char *dst, int cap, const char *s)
{
    int n = 0;
    while (dst[n] && n < cap - 1) n++;
    while (*s && n < cap - 1) dst[n++] = *s++;
    dst[n] = 0;
}

static void sfx_path(const char *name, char *out, int cap)
{
    out[0] = 0;
    append_str(out, cap, DATA_DIR "/");
    append_str(out, cap, name);
}

static void sfx_start(int id)
{
    char path[56];
    sfx_path(SFX[id].name, path, (int)sizeof path);
#ifdef BAL_TEST
    g_sfx_plays[id]++;
#endif
    if (hb_audio_play_wav_main(path, SFX[id].vol)) s_sfx_wait = SFX[id].wait;
    else s_sfx_wait = 0.02f;
}

static void sfx_play(int id)
{
    if (!s_sfx_ok) return;
    if (s_sfx_wait > 0.0f) {
        if (SFX[id].queue && (s_sfx_pending < 0 || SFX[id].rank > SFX[s_sfx_pending].rank)) {
            s_sfx_pending = id;
        }
        return;
    }
    sfx_start(id);
    s_sfx_pending = -1;
}

static void sfx_advance(float dt)
{
    if (s_sfx_wait <= 0.0f) return;
    s_sfx_wait -= dt;
    if (s_sfx_wait > 0.0f) return;
    s_sfx_wait = 0.0f;
    if (s_sfx_pending >= 0) {
        int id = s_sfx_pending;
        s_sfx_pending = -1;
        sfx_start(id);
    }
}

/* Bump this when the WAV data in sfx_data.h changes, so on-device
   copies of the old effects get replaced. */
#define SFX_PACK_VERSION 2u

static void sfx_init(void)
{
    hb_fs_mkdir(DATA_DIR);
    uint32_t ver = 0;
    if (hb_fs_read(DATA_DIR "/sfx.ver", &ver, (uint32_t)sizeof ver) == (uint32_t)sizeof ver &&
        ver == SFX_PACK_VERSION) {
        s_sfx_ok = 1;
        return;
    }
    s_sfx_ok = 1;
    for (int i = 0; i < SFX_COUNT; i++) {
        char path[56];
        sfx_path(SFX[i].name, path, (int)sizeof path);
        if (!hb_fs_write(path, SFX[i].wav, SFX[i].bytes)) s_sfx_ok = 0;
    }
    if (s_sfx_ok) {
        uint32_t v = SFX_PACK_VERSION;
        (void)hb_fs_write(DATA_DIR "/sfx.ver", &v, (uint32_t)sizeof v);
    }
}

/* ---------- app state ---------- */
static Game g_game;
static uint32_t s_last_ms;
static uint32_t s_now_ms;

/* touch latches */
static int s_prev_down;
static int s_press_x, s_press_y;
static uint8_t s_press_stage;
static int s_press_anim, s_press_popup;
static uint32_t s_abandon_until;

static void toast(const char *msg)
{
    draw_toast(msg);
}

/* press point and release point must both be inside the rect */
static int tap_rect(int x, int y, int rx, int ry, int rw, int rh)
{
    int p1 = s_press_x >= rx && s_press_x < rx + rw && s_press_y >= ry && s_press_y < ry + rh;
    int p2 = x >= rx && x < rx + rw && y >= ry && y < ry + rh;
    return p1 && p2;
}

static int joker_slot_at(int x, int y)
{
    if (y < JOK_Y || y >= JOK_Y + JOK_H) return -1;
    for (int i = 0; i < JOKER_SLOTS; i++) {
        int jx = JOK_X0 + i * JOK_STEP;
        if (x >= jx && x < jx + JOK_W) return i;
    }
    return -1;
}

static int hand_card_at(const Game *g, int x, int y)
{
    if (y < HAND_HIT_Y0 || y >= HAND_HIT_Y1) return -1;
    if (x < HX) return -1;
    int col = (x - HX) / HSTEP;
    if (col < 0 || col >= 4) return -1;
    int cx0 = HX + col * HSTEP;
    if (x >= cx0 + HW) return -1;
    int row = (y >= HAND_ROW_SPLIT) ? 1 : 0;
    int idx = row * 4 + col;
    if (idx >= g->hand_n) return -1;
    return idx;
}

static void open_joker_info(int slot)
{
    if (slot < 0 || g_game.joker[slot] < 0) return;
    g_game.info_joker = g_game.joker[slot];
}

static void shop_result(const char *why, int ok_sfx)
{
    if (why) { toast(why); sfx_play(SFX_CLICK); }
    else sfx_play(ok_sfx);
}

static void handle_touch(const hb_spoint_t *t)
{
    int down = t ? t->down : 0;
    int x = t ? (int)t->x : 0;
    int y = t ? (int)t->y : 0;
    if (x < 0) x = 0;
    if (x > FB_W - 1) x = FB_W - 1;
    if (y < 0) y = 0;
    if (y > FB_H - 1) y = FB_H - 1;
    Game *g = &g_game;

    if (down && !s_prev_down) {
        s_press_x = x;
        s_press_y = y;
        s_press_stage = g->stage;
        s_press_anim = (g->stage == ST_PLAY && g->anim) ? 1 : 0;
        s_press_popup = (g->info_joker >= 0) ? 1 : 0;
    } else if (!down && s_prev_down) {
        if (s_press_popup) {
            if (g->info_joker >= 0) {
                g->info_joker = -1;
                sfx_play(SFX_CLICK);
            }
        } else if (s_press_anim) {
            if (g->stage == ST_PLAY && g->anim) game_skip_anim(g);
        } else if (g->stage == s_press_stage) {
            if (g->stage == ST_TITLE) {
                if (tap_rect(x, y, T_NEW_X, T_NEW_Y, T_NEW_W, T_NEW_H)) {
                    game_new_run(g);
                    s_abandon_until = 0;
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, T_HELP_X, T_HELP_Y, T_HELP_W, T_HELP_H)) {
                    game_open_help(g);
                    sfx_play(SFX_CLICK);
                }
            } else if (g->stage == ST_HELP) {
                if (tap_rect(x, y, H_BACK_X, H_BACK_Y, H_BACK_W, H_BACK_H)) {
                    game_close_help(g);
                    sfx_play(SFX_CLICK);
                }
            } else if (g->stage == ST_BLIND) {
                int js = joker_slot_at(s_press_x, s_press_y);
                if (js >= 0 && js == joker_slot_at(x, y) && g->joker[js] >= 0) {
                    open_joker_info(js);
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, B_PLAY_X, B_PLAY_Y, B_PLAY_W, B_PLAY_H)) {
                    game_play_blind(g);
                    s_abandon_until = 0;
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, B_SKIP_X, B_SKIP_Y, B_SKIP_W, B_SKIP_H)) {
                    if (g->blind_idx == BL_BOSS) {
                        toast("BOSS BLINDS CANNOT BE SKIPPED");
                        sfx_play(SFX_CLICK);
                    } else {
                        game_skip_blind(g);
                        s_abandon_until = 0;
                        sfx_play(SFX_BUY);
                    }
                } else if (tap_rect(x, y, B_ABANDON_X, B_ABANDON_Y, B_ABANDON_W, B_ABANDON_H)) {
                    if ((int32_t)(s_abandon_until - s_now_ms) > 0) {
                        s_abandon_until = 0;
                        game_abandon(g);
                        toast("RUN ABANDONED");
                        sfx_play(SFX_CLICK);
                    } else {
                        s_abandon_until = s_now_ms + 2500u;
                        toast("TAP AGAIN TO ABANDON");
                        sfx_play(SFX_CLICK);
                    }
                }
            } else if (g->stage == ST_PLAY) {
                int js = joker_slot_at(s_press_x, s_press_y);
                if (js >= 0 && js == joker_slot_at(x, y) && g->joker[js] >= 0) {
                    open_joker_info(js);
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, PL_PLAY_X, PL_PLAY_Y, PL_PLAY_W, PL_PLAY_H)) {
                    if (game_sel_count(g) == 0) {
                        toast("PICK AT LEAST 1 CARD");
                        sfx_play(SFX_CLICK);
                    } else {
                        int before = g->anim;
                        game_play_hand(g);
                        if (g->anim && !before) sfx_play(SFX_PLAY);
                    }
                } else if (tap_rect(x, y, PL_DISC_X, PL_DISC_Y, PL_DISC_W, PL_DISC_H)) {
                    if (game_sel_count(g) == 0) {
                        toast("PICK CARDS TO DISCARD");
                        sfx_play(SFX_CLICK);
                    } else if (g->discards_left == 0) {
                        toast("NO DISCARDS LEFT");
                        sfx_play(SFX_CLICK);
                    } else {
                        game_discard(g);
                        sfx_play(SFX_PLAY);
                    }
                } else if (tap_rect(x, y, PL_SORT_X, PL_SORT_Y, PL_SORT_W, PL_SORT_H)) {
                    game_sort(g);
                    sfx_play(SFX_CLICK);
                } else {
                    int ci = hand_card_at(g, s_press_x, s_press_y);
                    if (ci >= 0 && ci == hand_card_at(g, x, y)) {
                        if (!g->sel[ci] && game_sel_count(g) >= PLAY_MAX) {
                            toast("MAX 5 CARDS");
                            sfx_play(SFX_CLICK);
                        } else {
                            game_card_tap(g, ci);
                            sfx_play(SFX_CLICK);
                        }
                    }
                }
            } else if (g->stage == ST_CASHOUT) {
                if (tap_rect(x, y, CO_BTN_X, CO_BTN_Y, CO_BTN_W, CO_BTN_H)) {
                    game_collect(g);
                    sfx_play(SFX_BUY);
                }
            } else if (g->stage == ST_SHOP) {
                int js = joker_slot_at(s_press_x, s_press_y);
                if (js >= 0 && js == joker_slot_at(x, y) && g->joker[js] >= 0) {
                    game_shop_select_joker(g, js);
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, SH_OFF0_X, SH_OFF_Y, SH_OFF_W, SH_OFF_H)) {
                    shop_result(game_shop_buy_joker(g, 0), SFX_BUY);
                } else if (tap_rect(x, y, SH_OFF1_X, SH_OFF_Y, SH_OFF_W, SH_OFF_H)) {
                    shop_result(game_shop_buy_joker(g, 1), SFX_BUY);
                } else if (tap_rect(x, y, SH_UP_X, SH_UP_Y, SH_UP_W, SH_UP_H)) {
                    shop_result(game_shop_buy_upgrade(g), SFX_BUY);
                } else if (tap_rect(x, y, SH_REROLL_X, SH_REROLL_Y, SH_REROLL_W, SH_REROLL_H)) {
                    shop_result(game_shop_reroll(g), SFX_CLICK);
                } else if (tap_rect(x, y, SH_SELL_X, SH_SELL_Y, SH_SELL_W, SH_SELL_H)) {
                    shop_result(game_shop_sell_selected(g), SFX_BUY);
                } else if (tap_rect(x, y, SH_NEXT_X, SH_NEXT_Y, SH_NEXT_W, SH_NEXT_H)) {
                    game_shop_next(g);
                    sfx_play(SFX_CLICK);
                }
            } else if (g->stage == ST_WIN) {
                if (tap_rect(x, y, W_ENDLESS_X, W_ENDLESS_Y, W_ENDLESS_W, W_ENDLESS_H)) {
                    game_endless(g);
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, W_TITLE_X, W_TITLE_Y, W_TITLE_W, W_TITLE_H)) {
                    game_title(g);
                    sfx_play(SFX_CLICK);
                }
            } else if (g->stage == ST_OVER) {
                if (tap_rect(x, y, O_NEW_X, O_NEW_Y, O_NEW_W, O_NEW_H)) {
                    game_new_run(g);
                    sfx_play(SFX_CLICK);
                } else if (tap_rect(x, y, O_TITLE_X, O_TITLE_Y, O_TITLE_W, O_TITLE_H)) {
                    game_title(g);
                    sfx_play(SFX_CLICK);
                }
            }
        }
    }
    s_prev_down = down;
}

/* ---------- runtime entry points ---------- */
void hb_raw_init(int w, int h)
{
    (void)w;
    (void)h;
    s_last_ms = hb_time_uptime_ms();
    s_now_ms = 0;
    s_prev_down = 0;
    s_press_x = s_press_y = 0;
    s_press_stage = ST_TITLE;
    s_press_anim = 0;
    s_press_popup = 0;
    s_abandon_until = 0;
    s_sfx_ok = 0;
    s_sfx_wait = 0.0f;
    s_sfx_pending = -1;
    game_init(&g_game);
    draw_init();
    sfx_init();
    music_init();
    draw_frame(&g_game, 0);
}

void hb_raw_frame(const hb_spoint_t *touch)
{
    Game *g = &g_game;
    uint8_t pre_anim = g->anim;
    uint8_t pre_show = g->anim_show;
    handle_touch(touch);
    uint32_t now = hb_time_uptime_ms();
    uint32_t dt = now - s_last_ms;
    s_last_ms = now;
    if (dt > 100u) dt = 100u;
    s_now_ms += dt;
    sfx_advance((float)dt * 0.001f);
    if (g->anim) game_tick(g, dt);
    if (g->anim && !g->anim_void && (!pre_anim || g->anim_show != pre_show) &&
        g->anim_show < g->anim_nsteps) {
        uint8_t k = g->anim_steps[g->anim_show].kind;
        if (k == STEP_CARD) sfx_play(SFX_CHIP);
        else if (k == STEP_JOKER) sfx_play(SFX_MULT);
        else if (k == STEP_TOTAL) sfx_play(SFX_SCORE);
    }
    if (pre_anim && !g->anim) {
        if (g->stage == ST_CASHOUT) sfx_play(SFX_WIN);
        else if (g->stage == ST_OVER) sfx_play(SFX_LOSE);
    }
    draw_frame(g, s_now_ms);
    music_tick();
}

/* ---------- host test hooks ---------- */
#ifdef BAL_TEST
Game *bal_test_game(void) { return &g_game; }
void bal_test_sfx(int out[SFX_COUNT])
{
    for (int i = 0; i < SFX_COUNT; i++) out[i] = g_sfx_plays[i];
}
void bal_test_sfx_reset(void)
{
    for (int i = 0; i < SFX_COUNT; i++) g_sfx_plays[i] = 0;
}
#endif
