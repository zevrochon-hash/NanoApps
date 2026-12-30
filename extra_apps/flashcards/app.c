/*
 * app.c - Flash Cards screens, touch handling and drawing.
 *
 * Screens: folder browser, deck page, practice, custom test setup, test and
 * results. Decks are .md files under /Data/FlashCards; see deck.c. Progress
 * lives in /Data/FlashCards/.progress (progress.c).
 */
#include "hb_sdk.h"
#include "hb_raw_surface.h"
#include "font.h"
#include "gfx.h"
#include "tex.h"
#include "deck.h"
#include "fcstr.h"
#include "progress.h"
#include "sfx.h"
#include "app.h"

FcApp g_app;
static int s_touch_down;
static int s_ready;

/* ---------- colors ---------- */
#define C_BG        0xf4efe5u
#define C_HEADER    0x2a3763u
#define C_HEADER2   0x1c2647u
#define C_CARD      0xfffffffdu
#define C_BORDER    0xd6cdbbu
#define C_SHADOW    0xdfd7c7u
#define C_INK       0x1f2633u
#define C_MUTED     0x7a7260u
#define C_ACCENT    0x3f5fc0u
#define C_ACC_DK   0x2d4796u
#define C_ACCENT_LT 0x8b9bd6u
#define C_GOLD      0xf0a63au
#define C_GOLD_DK   0xc8862au
#define C_GREEN     0x2e9e5bu
#define C_GREEN_DK  0x217a46u
#define C_RED       0xd0483fu
#define C_RED_DK    0xa9362fu
#define C_WHITE     0xffffffu

/* menu button kinds */
#define MENU_PRACTICE 1
#define MENU_TEST     2
#define MENU_RESET    3
#define MENU_AGAIN    4
#define MENU_DONE     5
#define MENU_LEN      1000            /* + question count */

/* button styles */
#define BTN_PRIMARY   0
#define BTN_SECONDARY 1
#define BTN_TEXT_RED  2
#define BTN_RED       3

/* ---------- helpers ---------- */

static void zero_mem(void *p, int n)
{
    unsigned char *b = (unsigned char *)p;
    for (int i = 0; i < n; i++) b[i] = 0;
}

static void sappend(char *dst, int cap, const char *src)
{
    int n = fc_strlen(dst);
    int i = 0;
    while (src[i] && n < cap - 1) dst[n++] = src[i++];
    dst[n] = 0;
}

static void sappend_int(char *dst, int cap, int v)
{
    char tmp[12];
    int n = 0;
    if (v < 0) v = 0;
    if (v == 0) tmp[n++] = '0';
    while (v > 0 && n < 11) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
    char out[12];
    int k = 0;
    while (n > 0) out[k++] = tmp[--n];
    out[k] = 0;
    sappend(dst, cap, out);
}

static int ends_with_md(const char *s)
{
    int n = fc_strlen(s);
    return n >= 3 && s[n - 3] == '.' &&
           fc_lower(s[n - 2]) == 'm' && fc_lower(s[n - 1]) == 'd';
}

static int in_rect(const FcRect *r, int x, int y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static uint32_t rng_next(void)
{
    uint32_t x = g_app.rng;
    if (!x) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_app.rng = x;
    return x;
}

void app_seed_rng(uint32_t seed)
{
    g_app.rng = seed ? seed : 0x9e3779b9u;
}

/* ---------- folder scan ---------- */

static int entry_cmp(const FcEntry *a, const FcEntry *b)
{
    if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1;
    const char *p = a->name, *q = b->name;
    while (*p && *q) {
        char cp = fc_lower(*p), cq = fc_lower(*q);
        if (cp != cq) return (int)(unsigned char)cp - (int)(unsigned char)cq;
        p++; q++;
    }
    return (int)(unsigned char)*p - (int)(unsigned char)*q;
}

static void layout_screen(void);

static void scan_entries(void)
{
    g_app.n_entries = 0;
    char path[FC_PATH_LEN];
    if (!deck_path(path, FC_PATH_LEN, g_app.rel)) return;
    hb_dir_t d;
    if (!hb_fs_dir_open(&d, path, false)) return;
    char name[FC_NAME_LEN];
    bool is_dir = false;
    while (g_app.n_entries < FC_MAX_ENTRIES && hb_fs_dir_next(&d, name, sizeof name, &is_dir)) {
        int n = fc_strlen(name);
        while (n > 0 && name[n - 1] == '/') name[--n] = 0;
        if (n == 0 || name[0] == '.') continue;
        if (!is_dir && !ends_with_md(name)) continue;
        FcEntry *e = &g_app.entries[g_app.n_entries++];
        fc_copy(e->name, FC_NAME_LEN, name);
        e->is_dir = is_dir ? 1 : 0;
    }
    hb_fs_dir_close(&d);
    /* insertion sort: folders first, then name */
    for (int i = 1; i < g_app.n_entries; i++) {
        FcEntry key = g_app.entries[i];
        int j = i - 1;
        while (j >= 0 && entry_cmp(&g_app.entries[j], &key) > 0) {
            g_app.entries[j + 1] = g_app.entries[j];
            j--;
        }
        g_app.entries[j + 1] = key;
    }
}

static void layout_browse(void)
{
    int pages = (g_app.n_entries + FC_ROWS_PER_PAGE - 1) / FC_ROWS_PER_PAGE;
    if (pages < 1) pages = 1;
    if (g_app.page >= pages) g_app.page = pages - 1;
    if (g_app.page < 0) g_app.page = 0;
    g_app.screen = FC_SCR_BROWSE;
    layout_screen();
}

static void browse_reload(void)
{
    scan_entries();
    g_app.page = 0;
    layout_browse();
}

/* ---------- screen transitions ---------- */

static void layout_deck(void);
static void layout_setup(void);
static void layout_question(void);
static void layout_result(void);

static void layout_screen(void)
{
    g_app.back_active = (g_app.screen != FC_SCR_BROWSE) || g_app.rel[0] != 0;
    g_app.back_rect.x = 0;
    g_app.back_rect.y = 0;
    g_app.back_rect.w = 52;
    g_app.back_rect.h = 44;
    g_app.show_pager = 0;
    g_app.n_rows = 0;
    for (int i = 0; i < FC_ROWS_PER_PAGE; i++) g_app.row_idx[i] = -1;
    if (g_app.screen != FC_SCR_BROWSE) return;
    if (g_app.n_entries > FC_ROWS_PER_PAGE) {
        g_app.show_pager = 1;
        g_app.page_rect[0].x = 6;   g_app.page_rect[0].y = 394;
        g_app.page_rect[0].w = 56;  g_app.page_rect[0].h = 36;
        g_app.page_rect[1].x = 178; g_app.page_rect[1].y = 394;
        g_app.page_rect[1].w = 56;  g_app.page_rect[1].h = 36;
    }
    int first = g_app.page * FC_ROWS_PER_PAGE;
    for (int i = 0; i < FC_ROWS_PER_PAGE; i++) {
        int idx = first + i;
        if (idx >= g_app.n_entries) break;
        g_app.row_rect[i].x = 8;
        g_app.row_rect[i].y = (int16_t)(50 + i * 53);
        g_app.row_rect[i].w = 224;
        g_app.row_rect[i].h = 48;
        g_app.row_idx[i] = idx;
        g_app.n_rows = i + 1;
    }
}

static void menu_add(int x, int y, int w, int h, int kind)
{
    if (g_app.n_menu >= FC_MAX_MENU) return;
    FcRect *r = &g_app.menu_rect[g_app.n_menu];
    r->x = (int16_t)x; r->y = (int16_t)y; r->w = (int16_t)w; r->h = (int16_t)h;
    g_app.menu_kind[g_app.n_menu] = kind;
    g_app.n_menu++;
}

static void layout_deck(void)
{
    g_app.n_menu = 0;
    if (g_app.deck.error != FC_ERR_NONE) {
        menu_add(14, 316, 212, 46, MENU_DONE);
        return;
    }
    menu_add(14, 250, 212, 46, MENU_PRACTICE);
    menu_add(14, 306, 212, 46, MENU_TEST);
    if (progress_has(g_app.deck_hash))                /* also stale-size records */
        menu_add(14, 362, 212, 36, MENU_RESET);
}

static void layout_setup(void)
{
    g_app.n_menu = 0;
    int n = g_app.deck.n_cards;
    int lens[3];
    int nl = 0;
    if (n >= 5) lens[nl++] = 5;
    if (n >= 10) lens[nl++] = 10;
    if (nl == 0 || lens[nl - 1] != n) lens[nl++] = n;
    int y = 150;
    for (int i = 0; i < nl; i++) {
        menu_add(14, y, 212, 50, MENU_LEN + lens[i]);
        y += 62;
    }
}

static void layout_result(void)
{
    g_app.n_menu = 0;
    menu_add(14, 250, 212, 46, MENU_AGAIN);
    menu_add(14, 308, 212, 46, MENU_DONE);
}

static void to_deck(void)
{
    g_app.screen = FC_SCR_DECK;
    g_app.reset_armed = 0;
    layout_deck();
    layout_screen();
}

static void open_deck(const FcEntry *e)
{
    sfx_play(SFX_TAP);
    char path[FC_PATH_LEN];
    path[0] = 0;
    if (g_app.rel[0]) {
        fc_copy(path, sizeof path, g_app.rel);
        sappend(path, sizeof path, "/");
    }
    sappend(path, sizeof path, e->name);
    fc_copy(g_app.deck_rel, sizeof g_app.deck_rel, path);
    g_app.deck_hash = progress_hash(g_app.deck_rel);
    deck_load(&g_app.deck, g_app.deck_rel);
    to_deck();
}

static int question_panel_h(const FcCard *c, int qs)
{
    int h = tex_height(c->q, 208, qs) + 20;
    return h < 56 ? 56 : h;
}

static int option_h(const FcCard *c, int i, int os)
{
    int h = tex_height(c->opt[i], 178, os) + 16;
    return h < 36 ? 36 : h;
}

/* Height of the whole question area at a scale pair: panel + gaps + options. */
static int question_need(const FcCard *c, int qs, int os)
{
    int need = question_panel_h(c, qs);
    if (c->is_tf) return need + 16 + 84;
    need += 8;
    for (int i = 0; i < c->n_opts; i++)
        need += option_h(c, i, os) + (i ? 6 : 0);
    return need;
}

static void layout_question(void)
{
    g_app.next_active = 0;
    g_app.n_opt_rects = 0;
    if (g_app.screen != FC_SCR_PRACTICE && g_app.screen != FC_SCR_TEST) return;
    if (g_app.q_pos < 0 || g_app.q_pos >= g_app.q_n) return;
    FcCard *c = &g_app.deck.cards[g_app.order[g_app.q_pos]];
    /* Try big text first, then smaller options, then everything small. */
    static const int qsc[3] = { 2, 2, 1 };
    static const int osc[3] = { 2, 1, 1 };
    int qs = 1, os = 1;
    for (int a = 0; a < 3; a++) {
        if (tex_height(c->q, 208, qsc[a]) <= 128 &&
            question_need(c, qsc[a], osc[a]) <= 338) {
            qs = qsc[a];
            os = osc[a];
            break;
        }
    }
    int ph = question_panel_h(c, qs);
    g_app.q_scale = qs;
    g_app.o_scale = os;
    g_app.q_panel_h = ph;
    g_app.q_text_h = tex_height(c->q, 208, qs);

    if (c->is_tf) {
        int ty = 50 + ph + 16;
        g_app.opt_rect[0].x = 8;   g_app.opt_rect[0].y = (int16_t)ty;
        g_app.opt_rect[0].w = 108; g_app.opt_rect[0].h = 84;
        g_app.opt_rect[1].x = 124; g_app.opt_rect[1].y = (int16_t)ty;
        g_app.opt_rect[1].w = 108; g_app.opt_rect[1].h = 84;
        g_app.n_opt_rects = 2;
    } else {
        int y = 50 + ph + 8;
        for (int i = 0; i < c->n_opts; i++) {
            int oh = option_h(c, i, os);
            FcRect *r = &g_app.opt_rect[i];
            r->x = 8; r->y = (int16_t)y; r->w = 224; r->h = (int16_t)oh;
            y += oh + 6;
        }
        g_app.n_opt_rects = c->n_opts;
    }
    g_app.next_rect.x = 50; g_app.next_rect.y = 392;
    g_app.next_rect.w = 140; g_app.next_rect.h = 36;
    if (g_app.screen == FC_SCR_PRACTICE && g_app.chosen >= 0) g_app.next_active = 1;
}

static void start_practice(void)
{
    g_app.mode = FC_MODE_PRACTICE;
    g_app.q_n = g_app.deck.n_cards;
    for (int i = 0; i < g_app.q_n; i++) g_app.order[i] = i;
    g_app.q_pos = 0;
    g_app.chosen = -1;
    g_app.score = 0;
    g_app.screen = FC_SCR_PRACTICE;
    layout_question();
    layout_screen();
}

static void start_test(int len)
{
    int n = g_app.deck.n_cards;
    if (len > n) len = n;
    if (len < 1) return;
    for (int i = 0; i < n; i++) g_app.order[i] = i;
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(rng_next() % (uint32_t)(i + 1));
        int t = g_app.order[i];
        g_app.order[i] = g_app.order[j];
        g_app.order[j] = t;
    }
    g_app.mode = FC_MODE_TEST;
    g_app.test_len = len;
    g_app.q_n = len;
    g_app.q_pos = 0;
    g_app.chosen = -1;
    g_app.score = 0;
    g_app.screen = FC_SCR_TEST;
    layout_question();
    layout_screen();
}

static void finish_test(void)
{
    int total = g_app.q_n;
    int newbest = 0;
    FcProgressDeck *rec = progress_get(g_app.deck_hash, g_app.deck.n_cards);
    if (rec) {
        rec->tests++;
        int lhs = g_app.score * (int)rec->best_total;
        int rhs = (int)rec->best_score * total;
        if (rec->best_total == 0 || lhs > rhs || (lhs == rhs && total > (int)rec->best_total)) {
            rec->best_score = (uint16_t)g_app.score;
            rec->best_total = (uint16_t)total;
            newbest = 1;
        }
        progress_save();
    }
    g_app.result_mode = FC_MODE_TEST;
    g_app.result_score = g_app.score;
    g_app.result_total = total;
    g_app.result_new = newbest;
    g_app.result_len = g_app.test_len;
    g_app.screen = FC_SCR_RESULT;
    layout_result();
    layout_screen();
    sfx_play(newbest ? SFX_BEST : SFX_DONE);
}

static void finish_practice(void)
{
    g_app.result_mode = FC_MODE_PRACTICE;
    g_app.result_score = g_app.score;
    g_app.result_total = g_app.q_n;
    g_app.result_new = 0;
    g_app.result_len = 0;
    g_app.screen = FC_SCR_RESULT;
    layout_result();
    layout_screen();
    sfx_play(g_app.result_score == g_app.result_total ? SFX_BEST : SFX_DONE);
}

static void answer(int opt)
{
    if (g_app.q_pos < 0 || g_app.q_pos >= g_app.q_n) return;
    FcCard *c = &g_app.deck.cards[g_app.order[g_app.q_pos]];
    if (opt < 0 || opt >= c->n_opts) return;
    int right = opt == c->correct;
    if (g_app.mode == FC_MODE_PRACTICE) {
        if (g_app.chosen >= 0) return;
        g_app.chosen = opt;
        if (right) g_app.score++;
        FcProgressDeck *rec = progress_get(g_app.deck_hash, g_app.deck.n_cards);
        progress_note_answer(rec, g_app.order[g_app.q_pos], right);
        sfx_play(right ? SFX_CORRECT : SFX_WRONG);
        layout_question();
    } else {
        if (right) g_app.score++;
        FcProgressDeck *rec = progress_get(g_app.deck_hash, g_app.deck.n_cards);
        progress_note_answer(rec, g_app.order[g_app.q_pos], right);
        sfx_play(SFX_TAP);                       /* test: no right/wrong hint */
        g_app.chosen = -1;
        g_app.q_pos++;
        if (g_app.q_pos >= g_app.q_n) finish_test();
        else layout_question();
    }
}

static void next_practice(void)
{
    if (g_app.screen != FC_SCR_PRACTICE || g_app.chosen < 0) return;
    g_app.q_pos++;
    if (g_app.q_pos >= g_app.q_n) {
        finish_practice();
        return;
    }
    sfx_play(SFX_TAP);
    g_app.chosen = -1;
    layout_question();
}

static void browse_up(void)
{
    int n = fc_strlen(g_app.rel);
    while (n > 0 && g_app.rel[n - 1] != '/') n--;
    if (n > 0) g_app.rel[n - 1] = 0;
    else g_app.rel[0] = 0;
    browse_reload();
}

static void open_folder(const FcEntry *e)
{
    int n = fc_strlen(g_app.rel);
    if (n + 1 + fc_strlen(e->name) >= (int)sizeof g_app.rel) return;
    sfx_play(SFX_TAP);
    if (n > 0) { g_app.rel[n++] = '/'; g_app.rel[n] = 0; }
    sappend(g_app.rel, (int)sizeof g_app.rel, e->name);
    browse_reload();
}

static void go_back(void)
{
    sfx_play(SFX_TAP);
    switch (g_app.screen) {
    case FC_SCR_BROWSE:
        browse_up();
        break;
    case FC_SCR_DECK:
        g_app.screen = FC_SCR_BROWSE;
        browse_reload();
        break;
    default:
        to_deck();
        break;
    }
}

static void do_menu(int kind)
{
    sfx_play(SFX_TAP);
    if (kind == MENU_PRACTICE) {
        start_practice();
    } else if (kind == MENU_TEST) {
        g_app.screen = FC_SCR_SETUP;
        g_app.reset_armed = 0;
        layout_setup();
        layout_screen();
    } else if (kind == MENU_RESET) {
        if (g_app.reset_armed) {
            progress_reset(g_app.deck_hash);
            g_app.reset_armed = 0;
            layout_deck();
            layout_screen();
        } else {
            g_app.reset_armed = 1;
            layout_deck();
            layout_screen();
        }
    } else if (kind >= MENU_LEN) {
        start_test(kind - MENU_LEN);
    } else if (kind == MENU_AGAIN) {
        if (g_app.result_mode == FC_MODE_TEST) {
            start_test(g_app.result_len);
        } else {
            start_practice();
        }
    } else if (kind == MENU_DONE) {
        if (g_app.screen == FC_SCR_DECK) {
            g_app.screen = FC_SCR_BROWSE;
            browse_reload();
        } else {
            to_deck();
        }
    }
}

void app_touch(int down, int x, int y)
{
    int pressed = down && !s_touch_down;
    s_touch_down = down ? 1 : 0;
    if (!pressed) return;

    if (g_app.back_active && in_rect(&g_app.back_rect, x, y)) {
        go_back();
        return;
    }
    switch (g_app.screen) {
    case FC_SCR_BROWSE:
        for (int i = 0; i < g_app.n_rows; i++) {
            if (!in_rect(&g_app.row_rect[i], x, y)) continue;
            int idx = g_app.row_idx[i];
            if (idx < 0 || idx >= g_app.n_entries) return;
            if (g_app.entries[idx].is_dir) open_folder(&g_app.entries[idx]);
            else open_deck(&g_app.entries[idx]);
            return;
        }
        if (g_app.show_pager) {
            if (in_rect(&g_app.page_rect[0], x, y) && g_app.page > 0) {
                g_app.page--;
                sfx_play(SFX_TAP);
                layout_browse();
            } else if (in_rect(&g_app.page_rect[1], x, y)) {
                int pages = (g_app.n_entries + FC_ROWS_PER_PAGE - 1) / FC_ROWS_PER_PAGE;
                if (g_app.page + 1 < pages) {
                    g_app.page++;
                    sfx_play(SFX_TAP);
                    layout_browse();
                }
            }
        }
        break;
    case FC_SCR_DECK:
    case FC_SCR_SETUP:
    case FC_SCR_RESULT:
        for (int i = 0; i < g_app.n_menu; i++)
            if (in_rect(&g_app.menu_rect[i], x, y)) { do_menu(g_app.menu_kind[i]); return; }
        break;
    case FC_SCR_PRACTICE:
    case FC_SCR_TEST:
        if (g_app.screen == FC_SCR_PRACTICE && g_app.chosen >= 0) {
            if (g_app.next_active && in_rect(&g_app.next_rect, x, y)) next_practice();
            return;
        }
        for (int i = 0; i < g_app.n_opt_rects; i++)
            if (in_rect(&g_app.opt_rect[i], x, y)) { answer(i); return; }
        break;
    default:
        break;
    }
}

/* ---------- init ---------- */

void app_init(void)
{
    zero_mem(&g_app, (int)sizeof g_app);
    s_touch_down = 0;
    s_ready = 1;
    gfx_init();

    hb_fs_mkdir(FC_DATA_DIR);
    if (!hb_fs_exists(FC_HOWTO_PATH)) {
        const char *h = deck_howto_text();
        hb_fs_write(FC_HOWTO_PATH, h, (uint32_t)fc_strlen(h));
        const char *s = deck_sample_text();
        hb_fs_write(FC_SAMPLE_PATH, s, (uint32_t)fc_strlen(s));
    }
    sfx_init();
    progress_init();
    app_seed_rng(hb_time_uptime_ms() ^ 0x51ed270bu);
    g_app.rel[0] = 0;
    browse_reload();
}

/* ---------- drawing ---------- */

static void draw_panel(int x, int y, int w, int h)
{
    gfx_fill_round_rect(x, y + 2, w, h, 12, C_SHADOW);
    gfx_fill_round_rect(x, y, w, h, 12, C_CARD);
}

static void draw_arrow_left(int cx, int cy, int s, uint32_t c)
{
    gfx_line(cx + s / 2, cy - s, cx - s / 2, cy, 3, c);
    gfx_line(cx - s / 2, cy, cx + s / 2, cy + s, 3, c);
}

static void draw_arrow_right(int cx, int cy, int s, uint32_t c)
{
    gfx_line(cx - s / 2, cy - s, cx + s / 2, cy, 3, c);
    gfx_line(cx + s / 2, cy, cx - s / 2, cy + s, 3, c);
}

static void draw_header(const char *title, int left_align)
{
    gfx_fill_rect(0, 0, SCREEN_W, 44, C_HEADER);
    gfx_fill_rect(0, 44, SCREEN_W, 2, C_HEADER2);
    if (g_app.back_active) draw_arrow_left(24, 22, 8, C_WHITE);
    if (left_align) {
        gfx_clip_set(52, 0, 184, 44);
        gfx_text(52, 15, title, 2, C_WHITE);
        gfx_clip_reset();
    } else {
        gfx_text_center(120, 15, title, 2, C_WHITE);
    }
}

static void draw_button(const FcRect *r, const char *label, int style)
{
    uint32_t fg = C_WHITE;
    if (style == BTN_PRIMARY) {
        gfx_fill_round_rect(r->x, r->y + 2, r->w, r->h, 12, C_ACC_DK);
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 12, C_ACCENT);
    } else if (style == BTN_SECONDARY) {
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 12, C_ACCENT);
        gfx_fill_round_rect(r->x + 2, r->y + 2, r->w - 4, r->h - 4, 10, C_CARD);
        fg = C_ACCENT;
    } else if (style == BTN_TEXT_RED) {
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 10, 0xefe4d8u);
        fg = C_RED_DK;
    } else {
        gfx_fill_round_rect(r->x, r->y + 2, r->w, r->h, 12, C_RED_DK);
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 12, C_RED);
    }
    gfx_text_center(r->x + r->w / 2, r->y + (r->h - 14) / 2, label, 2, fg);
}

static void draw_folder_icon(int x, int y)
{
    gfx_fill_round_rect(x + 1, y - 1, 10, 6, 2, C_GOLD_DK);
    gfx_fill_rect(x + 1, y + 2, 10, 4, C_GOLD_DK);
    gfx_fill_round_rect(x, y + 4, 22, 16, 3, C_GOLD);
    gfx_fill_rect(x + 2, y + 6, 18, 2, 0xf6c777u);
}

static void draw_deck_icon(int x, int y)
{
    gfx_fill_round_rect(x + 6, y, 16, 20, 3, C_ACCENT_LT);
    gfx_fill_rect(x + 8, y + 3, 12, 2, 0xb9c5eeu);
    gfx_fill_round_rect(x, y + 4, 16, 20, 3, C_ACCENT);
    gfx_fill_rect(x + 3, y + 9, 10, 2, 0xc9d5f7u);
    gfx_fill_rect(x + 3, y + 13, 7, 2, 0xc9d5f7u);
    gfx_fill_rect(x + 3, y + 17, 9, 2, 0xc9d5f7u);
}

static void deck_display_name(const char *name, char *out, int cap)
{
    int n = fc_strlen(name);
    if (n >= 3 && name[n - 3] == '.') n -= 3;
    int i = 0;
    while (i < n && i < cap - 1) { out[i] = name[i]; i++; }
    out[i] = 0;
}

static void draw_browse(void)
{
    gfx_clear(C_BG);
    if (g_app.rel[0]) {
        const char *base = g_app.rel;
        for (const char *p = g_app.rel; *p; p++) if (*p == '/') base = p + 1;
        char title[64];
        fc_copy(title, sizeof title, base);
        draw_header(title, 0);
    } else {
        draw_header("FLASH CARDS", 0);
    }

    if (g_app.n_entries == 0) {
        gfx_text_center(120, 150, "NO DECKS HERE", 2, C_INK);
        gfx_text_center(120, 190, "PUT .MD FILES IN", 2, C_MUTED);
        gfx_text_center(120, 212, "/Data/FlashCards", 2, C_ACCENT);
        gfx_text_center(120, 250, "SEE HOWTO.TXT", 1, C_MUTED);
        return;
    }

    for (int i = 0; i < g_app.n_rows; i++) {
        int idx = g_app.row_idx[i];
        if (idx < 0) continue;
        FcEntry *e = &g_app.entries[idx];
        const FcRect *r = &g_app.row_rect[i];
        gfx_fill_round_rect(r->x, r->y + 2, r->w, r->h, 10, C_SHADOW);
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 10, C_CARD);
        if (e->is_dir) draw_folder_icon(r->x + 12, r->y + 14);
        else draw_deck_icon(r->x + 14, r->y + 14);
        char name[FC_NAME_LEN];
        if (e->is_dir) fc_copy(name, sizeof name, e->name);
        else deck_display_name(e->name, name, sizeof name);
        gfx_clip_set(r->x + 44, r->y + 2, 160, r->h - 4);
        tex_draw(r->x + 44, r->y + 7, 160, name, 2, C_INK);
        gfx_clip_reset();
        draw_arrow_right(r->x + r->w - 18, r->y + r->h / 2, 5, C_BORDER);
    }

    if (g_app.show_pager) {
        int pages = (g_app.n_entries + FC_ROWS_PER_PAGE - 1) / FC_ROWS_PER_PAGE;
        uint32_t pc = g_app.page > 0 ? C_ACCENT : 0xc9c1b1u;
        uint32_t nc = g_app.page + 1 < pages ? C_ACCENT : 0xc9c1b1u;
        gfx_fill_round_rect(g_app.page_rect[0].x, g_app.page_rect[0].y,
                            g_app.page_rect[0].w, g_app.page_rect[0].h, 10, pc);
        gfx_fill_round_rect(g_app.page_rect[1].x, g_app.page_rect[1].y,
                            g_app.page_rect[1].w, g_app.page_rect[1].h, 10, nc);
        draw_arrow_left(g_app.page_rect[0].x + 28, g_app.page_rect[0].y + 18, 6, C_WHITE);
        draw_arrow_right(g_app.page_rect[1].x + 28, g_app.page_rect[1].y + 18, 6, C_WHITE);
        char pg[16];
        pg[0] = 0;
        sappend_int(pg, sizeof pg, g_app.page + 1);
        sappend(pg, sizeof pg, "/");
        sappend_int(pg, sizeof pg, pages);
        gfx_text_center(120, 404, pg, 2, C_INK);
    } else {
        char path[80];
        path[0] = 0;
        sappend(path, sizeof path, "DATA/FLASHCARDS");
        if (g_app.rel[0]) {
            sappend(path, sizeof path, "/");
            gfx_clip_set(4, 408, 232, 12);
            gfx_text(4, 408, path, 1, C_MUTED);
            /* show the folder path uppercase-insensitive: draw rel as is */
            int w = gfx_text_w(path, 1);
            gfx_text(4 + w, 408, g_app.rel, 1, C_MUTED);
            gfx_clip_reset();
        } else {
            gfx_text_center(120, 408, path, 1, C_MUTED);
        }
    }
}

static void type_summary(const FcDeck *d, char *out, int cap)
{
    int tf = 0;
    for (int i = 0; i < d->n_cards; i++) tf += d->cards[i].is_tf;
    int mc = d->n_cards - tf;
    out[0] = 0;
    if (tf && mc) {
        sappend_int(out, cap, mc);
        sappend(out, cap, " CHOICE, ");
        sappend_int(out, cap, tf);
        sappend(out, cap, " TRUE/FALSE");
    } else if (tf) {
        sappend_int(out, cap, tf);
        sappend(out, cap, " TRUE/FALSE");
    } else {
        sappend_int(out, cap, mc);
        sappend(out, cap, " MULTIPLE CHOICE");
    }
}

static void draw_deck(void)
{
    gfx_clear(C_BG);
    draw_header(g_app.deck.title, 1);

    if (g_app.deck.error != FC_ERR_NONE) {
        draw_panel(12, 60, 216, 224);
        const char *head = "NO CARDS FOUND";
        const char *body = "This file has no cards in the right format. Read HOWTO.txt in /Data/FlashCards.";
        if (g_app.deck.error == FC_ERR_TOO_BIG) {
            head = "FILE TOO LARGE";
            body = "A deck file must be 16 KB or less. Shorten this file or split it into two decks.";
        } else if (g_app.deck.error == FC_ERR_UNREADABLE) {
            head = "CANNOT READ FILE";
            body = "The app could not read this file. Check that it is a normal .md text file.";
        }
        gfx_text_center(120, 76, head, 2, C_RED_DK);
        gfx_clip_set(26, 104, 188, 160);
        tex_draw(26, 104, 188, body, 2, C_MUTED);
        gfx_clip_reset();
        for (int i = 0; i < g_app.n_menu; i++)
            draw_button(&g_app.menu_rect[i], "Back to folder", BTN_PRIMARY);
        gfx_text_center(120, 414, "TAP HOME TO EXIT", 1, C_MUTED);
        return;
    }

    char line[48];
    line[0] = 0;
    sappend_int(line, sizeof line, g_app.deck.n_cards);
    sappend(line, sizeof line, g_app.deck.n_cards == 1 ? " card" : " cards");
    gfx_text(14, 58, line, 2, C_INK);
    char types[48];
    type_summary(&g_app.deck, types, sizeof types);
    gfx_text(14, 82, types, 1, C_MUTED);

    draw_panel(10, 100, 220, 138);
    gfx_text(22, 112, "PROGRESS", 2, C_ACCENT);
    FcProgressDeck *rec = progress_find(g_app.deck_hash, g_app.deck.n_cards);
    int seen = progress_seen(rec);
    line[0] = 0;
    sappend(line, sizeof line, "Seen ");
    sappend_int(line, sizeof line, seen);
    sappend(line, sizeof line, " / ");
    sappend_int(line, sizeof line, g_app.deck.n_cards);
    gfx_text(22, 136, line, 2, C_INK);

    gfx_fill_round_rect(22, 164, 196, 10, 5, 0xe6dfd0u);
    if (seen > 0) {
        int bw = 196 * seen / g_app.deck.n_cards;
        if (bw < 6) bw = 6;
        gfx_fill_round_rect(22, 164, bw, 10, bw >= 10 ? 5 : 3, C_ACCENT);
    }
    if (rec && rec->best_total > 0) {
        line[0] = 0;
        sappend(line, sizeof line, "Best test ");
        sappend_int(line, sizeof line, rec->best_score);
        sappend(line, sizeof line, " / ");
        sappend_int(line, sizeof line, rec->best_total);
        gfx_text(22, 190, line, 2, C_INK);
    } else {
        gfx_text(22, 190, "No test yet", 2, C_MUTED);
    }

    for (int i = 0; i < g_app.n_menu; i++) {
        int kind = g_app.menu_kind[i];
        const FcRect *r = &g_app.menu_rect[i];
        if (kind == MENU_PRACTICE) draw_button(r, "Practice", BTN_PRIMARY);
        else if (kind == MENU_TEST) draw_button(r, "Custom Test", BTN_SECONDARY);
        else if (kind == MENU_RESET) {
            if (g_app.reset_armed) draw_button(r, "Confirm reset", BTN_RED);
            else draw_button(r, "Reset progress", BTN_TEXT_RED);
        }
    }
    gfx_text_center(120, 414, "TAP HOME TO EXIT", 1, C_MUTED);
}

static void draw_setup(void)
{
    gfx_clear(C_BG);
    draw_header("CUSTOM TEST", 0);
    gfx_clip_set(14, 54, 212, 56);
    tex_draw(14, 54, 212, g_app.deck.title, 2, C_MUTED);
    gfx_clip_reset();
    gfx_text_center(120, 114, "TEST LENGTH", 2, C_INK);
    for (int i = 0; i < g_app.n_menu; i++) {
        int len = g_app.menu_kind[i] - MENU_LEN;
        char lab[24];
        lab[0] = 0;
        if (len == g_app.deck.n_cards) {
            sappend(lab, sizeof lab, "All ");
            sappend_int(lab, sizeof lab, len);
        } else {
            sappend_int(lab, sizeof lab, len);
            sappend(lab, sizeof lab, " questions");
        }
        draw_button(&g_app.menu_rect[i], lab, BTN_SECONDARY);
    }
    gfx_text_center(120, 414, "RANDOM ORDER. ANSWERS AT THE END.", 1, C_MUTED);
}

static int option_is_true(const char *s)
{
    return fc_eq_nocase(s, "true");
}

static void draw_tf_buttons(const FcCard *c)
{
    int answered = (g_app.screen == FC_SCR_PRACTICE && g_app.chosen >= 0);
    for (int i = 0; i < 2; i++) {
        const FcRect *r = &g_app.opt_rect[i];
        int is_true = option_is_true(c->opt[i]);
        uint32_t accent = is_true ? C_GREEN : C_RED;
        uint32_t dark = is_true ? C_GREEN_DK : C_RED_DK;
        uint32_t fill = C_CARD, border = accent, fg = accent;
        if (answered && i == c->correct) { fill = C_GREEN; border = C_GREEN_DK; fg = C_WHITE; }
        else if (answered && i == g_app.chosen) { fill = C_RED; border = C_RED_DK; fg = C_WHITE; }
        gfx_fill_round_rect(r->x, r->y + 2, r->w, r->h, 14, C_SHADOW);
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 14, border);
        gfx_fill_round_rect(r->x + 3, r->y + 3, r->w - 6, r->h - 6, 11, fill);
        int gid = is_true ? FC_SYM_CHECK : FC_SYM_CROSS;
        gfx_glyph(r->x + r->w / 2 - 7, r->y + 14, gid, 3, answered ? fg : accent, 0);
        gfx_text_center(r->x + r->w / 2, r->y + 54, c->opt[i], 2, answered ? fg : dark);
    }
}

static void draw_q_options(const FcCard *c)
{
    if (c->is_tf) { draw_tf_buttons(c); return; }
    int answered = (g_app.screen == FC_SCR_PRACTICE && g_app.chosen >= 0);
    static const char LETTERS[4] = { 'A', 'B', 'C', 'D' };
    for (int i = 0; i < c->n_opts; i++) {
        const FcRect *r = &g_app.opt_rect[i];
        uint32_t fill = C_CARD, border = C_BORDER, fg = C_INK, badge = C_ACCENT;
        if (answered && i == c->correct) {
            fill = C_GREEN; border = C_GREEN_DK; fg = C_WHITE; badge = C_GREEN_DK;
        } else if (answered && i == g_app.chosen) {
            fill = C_RED; border = C_RED_DK; fg = C_WHITE; badge = C_RED_DK;
        }
        gfx_fill_round_rect(r->x, r->y + 2, r->w, r->h, 10, C_SHADOW);
        gfx_fill_round_rect(r->x, r->y, r->w, r->h, 10, border);
        gfx_fill_round_rect(r->x + 1, r->y + 1, r->w - 2, r->h - 2, 9, fill);
        int cy = r->y + r->h / 2;
        gfx_circle(r->x + 22, cy, 11, badge);
        gfx_glyph(r->x + 22 - 5, cy - 7, font_ascii_gid((unsigned char)LETTERS[i]), 2, C_WHITE, 0);
        int th = tex_height(c->opt[i], 178, g_app.o_scale);
        tex_draw(r->x + 40, r->y + (r->h - th) / 2, 178, c->opt[i], g_app.o_scale, fg);
    }
}

static void draw_question(void)
{
    gfx_clear(C_BG);
    int practice = g_app.screen == FC_SCR_PRACTICE;
    draw_header(practice ? "PRACTICE" : "TEST", 0);
    /* question counter at the right of the header */
    char cnt[16];
    cnt[0] = 0;
    sappend_int(cnt, sizeof cnt, g_app.q_pos + 1);
    sappend(cnt, sizeof cnt, "/");
    sappend_int(cnt, sizeof cnt, g_app.q_n);
    gfx_text(232 - gfx_text_w(cnt, 2), 15, cnt, 2, 0xffe9a8u);

    /* progress bar */
    gfx_fill_rect(0, 44, SCREEN_W, 4, C_HEADER2);
    int done = g_app.q_pos + ((practice && g_app.chosen >= 0) ? 1 : 0);
    if (g_app.q_n > 0 && done > 0) {
        int fw = SCREEN_W * done / g_app.q_n;
        if (fw > SCREEN_W) fw = SCREEN_W;
        gfx_fill_rect(0, 44, fw, 4, C_GOLD);
    }

    if (g_app.q_pos < 0 || g_app.q_pos >= g_app.q_n) return;
    FcCard *c = &g_app.deck.cards[g_app.order[g_app.q_pos]];

    /* question panel */
    gfx_fill_round_rect(8, 52, 224, g_app.q_panel_h, 12, C_SHADOW);
    gfx_fill_round_rect(8, 50, 224, g_app.q_panel_h, 12, C_CARD);
    tex_draw(16, 50 + (g_app.q_panel_h - g_app.q_text_h) / 2, 208, c->q, g_app.q_scale, C_INK);

    draw_q_options(c);

    if (practice && g_app.chosen >= 0) {
        gfx_fill_round_rect(g_app.next_rect.x, g_app.next_rect.y + 2, g_app.next_rect.w,
                            g_app.next_rect.h, 12, C_ACC_DK);
        gfx_fill_round_rect(g_app.next_rect.x, g_app.next_rect.y, g_app.next_rect.w,
                            g_app.next_rect.h, 12, C_ACCENT);
        const char *lab = g_app.q_pos + 1 >= g_app.q_n ? "Finish" : "Next";
        gfx_text_center(g_app.next_rect.x + g_app.next_rect.w / 2,
                        g_app.next_rect.y + (g_app.next_rect.h - 14) / 2, lab, 2, C_WHITE);
    } else {
        gfx_text_center(120, 404, "TAP AN ANSWER", 1, C_MUTED);
    }
}

static void draw_result(void)
{
    gfx_clear(C_BG);
    draw_header("RESULTS", 0);
    draw_panel(12, 56, 216, 170);
    int is_test = g_app.result_mode == FC_MODE_TEST;
    gfx_text_center(120, 70, is_test ? "TEST DONE" : "PRACTICE DONE", 2, C_ACCENT);

    char txt[32];
    txt[0] = 0;
    sappend_int(txt, sizeof txt, g_app.result_score);
    sappend(txt, sizeof txt, " / ");
    sappend_int(txt, sizeof txt, g_app.result_total);
    gfx_text_center(120, 96, txt, 4, C_INK);

    int pct = g_app.result_total > 0 ? g_app.result_score * 100 / g_app.result_total : 0;
    txt[0] = 0;
    sappend_int(txt, sizeof txt, pct);
    sappend(txt, sizeof txt, "%");
    gfx_text_center(120, 134, txt, 2, C_MUTED);

    if (is_test && g_app.result_new) {
        gfx_text_center(120, 172, "NEW BEST!", 2, C_GOLD_DK);
    } else if (!is_test && g_app.result_score == g_app.result_total) {
        gfx_text_center(120, 172, "PERFECT!", 2, C_GREEN_DK);
    } else if (is_test) {
        gfx_text_center(120, 172, "KEEP IT UP", 2, C_MUTED);
    }

    for (int i = 0; i < g_app.n_menu; i++) {
        int kind = g_app.menu_kind[i];
        if (kind == MENU_AGAIN) draw_button(&g_app.menu_rect[i], "Try Again", BTN_PRIMARY);
        else if (kind == MENU_DONE) draw_button(&g_app.menu_rect[i], "Done", BTN_SECONDARY);
    }
    gfx_text_center(120, 414, "TAP HOME TO EXIT", 1, C_MUTED);
}

void draw_app(void)
{
    if (!s_ready) return;                    /* gfx not up yet */
    sfx_tick(hb_time_uptime_ms());           /* start a queued jingle when free */
    switch (g_app.screen) {
    case FC_SCR_BROWSE:   draw_browse(); break;
    case FC_SCR_DECK:     draw_deck(); break;
    case FC_SCR_PRACTICE: draw_question(); break;
    case FC_SCR_SETUP:    draw_setup(); break;
    case FC_SCR_TEST:     draw_question(); break;
    case FC_SCR_RESULT:   draw_result(); break;
    default: gfx_clear(C_BG); break;
    }
}
