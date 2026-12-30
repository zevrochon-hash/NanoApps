/* Host test harness for Flash Cards. Builds the app for the desktop with
 * stubbed SDK calls: in-memory filesystem with folders, touch/tap frames,
 * PPM screenshots, and checks for the deck parser, folder browser, practice
 * and test flows, LaTeX text layout and the progress save file.
 * Prints one line: checks N, fails F. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_raw_surface.h"
#include "hb_sdk.h"
#include "app.h"
#include "deck.h"
#include "progress.h"
#include "tex.h"
#include "gfx.h"

/* ---------- SDK stubs ---------- */
static uint32_t g_fb[240 * 432];
uint32_t *hb_raw_fb(void) { return g_fb; }

static uint32_t g_now = 700000;
uint32_t hb_time_uptime_ms(void) { return g_now; }

/* audio stub: records the WAV path each accepted play call uses */
static char g_wav_played[16][64];
static int g_wav_count;
static int g_wav_fail;
bool hb_audio_play_wav_main(const char *path, uint32_t volume)
{
    (void)volume;
    if (g_wav_fail) return false;
    if (g_wav_count < 16) snprintf(g_wav_played[g_wav_count], 64, "%s", path);
    g_wav_count++;
    return true;
}
static void wav_clear(void)
{
    g_wav_count = 0;
    g_wav_fail = 0;
}
static const char *wav_last(void)
{
    if (g_wav_count <= 0) return "";
    int i = g_wav_count - 1;
    if (i > 15) i = 15;
    return g_wav_played[i];
}

/* ---------- in-memory filesystem ---------- */
#define HMAX_ENT  96
#define HMAX_PATH 160
#define HMAX_DATA 20480

typedef struct {
    int used;
    int is_dir;
    char path[HMAX_PATH];
    uint32_t size;
    uint8_t data[HMAX_DATA];
} HEnt;
static HEnt g_fs[HMAX_ENT];
static int g_fs_fail_writes;

typedef struct {
    int used;
    int n;
    int pos;
    char names[24][64];
    uint8_t dirs[24];
} HDir;
static HDir g_dirs[8];

static void h_reset(void)
{
    memset(g_fs, 0, sizeof g_fs);
    memset(g_dirs, 0, sizeof g_dirs);
    g_fs_fail_writes = 0;
}

static HEnt *h_find(const char *path)
{
    for (int i = 0; i < HMAX_ENT; i++)
        if (g_fs[i].used && strcmp(g_fs[i].path, path) == 0) return &g_fs[i];
    return NULL;
}

static HEnt *h_slot(const char *path)
{
    HEnt *e = h_find(path);
    if (e) return e;
    for (int i = 0; i < HMAX_ENT; i++)
        if (!g_fs[i].used) {
            g_fs[i].used = 1;
            snprintf(g_fs[i].path, sizeof g_fs[i].path, "%s", path);
            return &g_fs[i];
        }
    return NULL;
}

static void h_add_dir(const char *path)
{
    HEnt *e = h_slot(path);
    if (!e) return;
    e->is_dir = 1;
    e->size = 0;
}

static void h_add_file(const char *path, const char *data, uint32_t size)
{
    HEnt *e = h_slot(path);
    if (!e) return;
    e->is_dir = 0;
    if (size > HMAX_DATA) size = HMAX_DATA;
    memcpy(e->data, data, size);
    e->size = size;
}

static void h_add_str(const char *path, const char *text)
{
    h_add_file(path, text, (uint32_t)strlen(text));
}

static void h_del(const char *path)
{
    HEnt *e = h_find(path);
    if (e) e->used = 0;
}

static int h_child_name(const char *base, const char *path, char *out, int cap)
{
    int bl = (int)strlen(base);
    if (strncmp(path, base, (size_t)bl) != 0) return 0;
    const char *rest = path + bl;
    if (*rest == '/') rest++;
    if (!*rest) return 0;
    for (const char *p = rest; *p; p++) if (*p == '/') return 0;
    int i = 0;
    while (rest[i] && i < cap - 1) { out[i] = rest[i]; i++; }
    out[i] = 0;
    return 1;
}

bool hb_fs_exists(const char *path)
{
    return h_find(path) != NULL;
}

bool hb_fs_is_dir(const char *path)
{
    HEnt *e = h_find(path);
    return e && e->is_dir;
}

bool hb_fs_mkdir(const char *path)
{
    HEnt *e = h_find(path);
    if (e) return e->is_dir ? true : false;
    h_add_dir(path);
    return true;
}

bool hb_fs_write(const char *path, const void *data, uint32_t size)
{
    if (g_fs_fail_writes) return false;
    if (size > HMAX_DATA) return false;
    HEnt *e = h_slot(path);
    if (!e) return false;
    e->is_dir = 0;
    memcpy(e->data, data, size);
    e->size = size;
    return true;
}

uint32_t hb_fs_size(const char *path)
{
    HEnt *e = h_find(path);
    if (!e || e->is_dir) return 0;
    return e->size;
}

uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size)
{
    HEnt *e = h_find(path);
    if (!e || e->is_dir) return 0;
    uint32_t n = e->size < max_size ? e->size : max_size;
    memcpy(buf, e->data, n);
    return n;
}

static int dir_iset(hb_dir_t *iter)
{
    int id;
    memcpy(&id, iter->opaque, sizeof id);
    if (id <= 0 || id > 8) return -1;
    return id - 1;
}

static void dir_set(hb_dir_t *iter, int id)
{
    memset(iter->opaque, 0, sizeof iter->opaque);
    memcpy(iter->opaque, &id, sizeof id);
}

bool hb_fs_dir_open(hb_dir_t *iter, const char *path, bool recursive)
{
    (void)recursive;
    HEnt *d = h_find(path);
    if (!d || !d->is_dir) return false;
    for (int i = 0; i < 8; i++) {
        if (g_dirs[i].used) continue;
        HDir *h = &g_dirs[i];
        memset(h, 0, sizeof *h);
        h->used = 1;
        for (int k = 0; k < HMAX_ENT; k++) {
            if (!g_fs[k].used) continue;
            char name[64];
            if (!h_child_name(path, g_fs[k].path, name, sizeof name)) continue;
            if (h->n >= 24) break;
            snprintf(h->names[h->n], sizeof h->names[h->n], "%s", name);
            h->dirs[h->n] = (uint8_t)g_fs[k].is_dir;
            h->n++;
        }
        dir_set(iter, i + 1);
        return true;
    }
    return false;
}

bool hb_fs_dir_next(hb_dir_t *iter, char *out_name, int out_size, bool *out_is_dir)
{
    int id = dir_iset(iter);
    if (id < 0 || !g_dirs[id].used) return false;
    HDir *h = &g_dirs[id];
    if (h->pos >= h->n) return false;
    snprintf(out_name, (size_t)out_size, "%s", h->names[h->pos]);
    if (out_is_dir) *out_is_dir = h->dirs[h->pos] != 0;
    h->pos++;
    return true;
}

void hb_fs_dir_close(hb_dir_t *iter)
{
    int id = dir_iset(iter);
    if (id >= 0) g_dirs[id].used = 0;
    dir_set(iter, 0);
}

/* ---------- test framework ---------- */
static int g_checks, g_fails;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_INT(a, b) do { long _a = (long)(a), _b = (long)(b); g_checks++; if (_a != _b) { g_fails++; printf("FAIL %s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); g_checks++; if (strcmp(_a, _b) != 0) { g_fails++; printf("FAIL %s:%d: %s = '%s', want '%s'\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static void frame_ms(int ms, int down, int x, int y)
{
    hb_spoint_t t;
    t.x = (int16_t)x;
    t.y = (int16_t)y;
    t.down = down;
    g_now += (uint32_t)ms;
    hb_raw_frame(&t);
}

static void tap_at(int x, int y)
{
    frame_ms(16, 1, x, y);
    frame_ms(16, 0, x, y);
}

static void tap_rect(const FcRect *r)
{
    tap_at(r->x + r->w / 2, r->y + r->h / 2);
}

static void reset_sdk(void)
{
    memset(g_fb, 0, sizeof g_fb);
    g_now = 700000;
    memset(g_dirs, 0, sizeof g_dirs);
    wav_clear();
}

static void boot(void)
{
    hb_raw_init(240, 432);
}

/* Empty filesystem, clean boot: app writes HOWTO.txt and Sample Deck.md. */
static void fresh(void)
{
    h_reset();
    reset_sdk();
    boot();
}

/* Filesystem with HOWTO.txt already present (so no sample deck is written),
   then caller adds files/dirs and calls boot(). */
static void fs_start(void)
{
    h_reset();
    h_add_file(FC_HOWTO_PATH, "x", 1);
    reset_sdk();
}

/* ---------- frame helpers ---------- */
static int count_color(uint32_t rgb)
{
    rgb &= 0xffffffu;
    int n = 0;
    for (int i = 0; i < 240 * 432; i++)
        if ((g_fb[i] & 0xffffffu) == rgb) n++;
    return n;
}

static void shot(const char *name)
{
    mkdir("extra_apps/flashcards/build", 0755);
    mkdir("extra_apps/flashcards/build/shots", 0755);
    char path[128];
    snprintf(path, sizeof path, "extra_apps/flashcards/build/shots/%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); return; }
    fprintf(f, "P6\n240 432\n255\n");
    for (int i = 0; i < 240 * 432; i++) {
        uint32_t c = g_fb[i];
        uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* ---------- fs helpers for tests ---------- */
static uint32_t get16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint8_t rs_checksum(const uint8_t *b, int n)
{
    uint8_t s = 0x5au;
    for (int i = 0; i < n; i++) s = (uint8_t)((s + b[i]) * 5u + 11u);
    return s;
}

/* parse deck text into out (copies text to a scratch buffer) */
static FcDeck g_pdeck;
static void parse_str(FcDeck *d, const char *text, const char *fallback)
{
    static char buf[FC_MAX_FILE + 1];
    int n = (int)strlen(text);
    if (n > FC_MAX_FILE) n = FC_MAX_FILE;
    memcpy(buf, text, (size_t)n);
    buf[n] = 0;
    deck_parse(d, buf, n, fallback);
}

static void open_first_deck(void)
{
    /* tap the first deck row in the current folder */
    for (int i = 0; i < g_app.n_rows; i++) {
        int idx = g_app.row_idx[i];
        if (idx >= 0 && !g_app.entries[idx].is_dir) { tap_rect(&g_app.row_rect[i]); return; }
    }
}

static int find_entry(const char *name)
{
    for (int i = 0; i < g_app.n_entries; i++)
        if (strcmp(g_app.entries[i].name, name) == 0) return i;
    return -1;
}

static void tap_entry(const char *name)
{
    int idx = find_entry(name);
    if (idx < 0) { printf("entry %s not found\n", name); return; }
    int page = idx / FC_ROWS_PER_PAGE;
    if (page != g_app.page) {
        while (g_app.page < page) tap_rect(&g_app.page_rect[1]);
        while (g_app.page > page) tap_rect(&g_app.page_rect[0]);
    }
    int row = idx % FC_ROWS_PER_PAGE;
    tap_rect(&g_app.row_rect[row]);
}

static FcCard *cur_card(void)
{
    return &g_app.deck.cards[g_app.order[g_app.q_pos]];
}

static void tap_opt(int i)
{
    tap_rect(&g_app.opt_rect[i]);
}

/* ============================ deck parser ============================ */
static void test_parse(void)
{
    /* basic multiple choice + title */
    parse_str(&g_pdeck, "# Spanish Basics\n\nQ: What is apple?\n- [ ] la mesa\n- [x] la manzana\n- [ ] el perro\n", "fallback");
    CHECK_INT(g_pdeck.error, FC_ERR_NONE);
    CHECK_STR(g_pdeck.title, "Spanish Basics");
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_INT(g_pdeck.skipped, 0);
    CHECK_STR(g_pdeck.cards[0].q, "What is apple?");
    CHECK_INT(g_pdeck.cards[0].n_opts, 3);
    CHECK_INT(g_pdeck.cards[0].correct, 1);
    CHECK_INT(g_pdeck.cards[0].is_tf, 0);
    CHECK_STR(g_pdeck.cards[0].opt[1], "la manzana");

    /* true/false: two options True and False, any order, any case */
    parse_str(&g_pdeck,
        "Q: The Sun is a star.\n- [x] True\n- [ ] False\n\n"
        "Q: Water boils at 50 C.\n- [ ] true\n- [x] FALSE\n\n"
        "Q: Pick a color.\n- [x] Red\n- [ ] Blue\n", "Practice");
    CHECK_STR(g_pdeck.title, "Practice");            /* no # title: fallback */
    CHECK_INT(g_pdeck.n_cards, 3);
    CHECK_INT(g_pdeck.cards[0].is_tf, 1);
    CHECK_INT(g_pdeck.cards[0].correct, 0);
    CHECK_INT(g_pdeck.cards[1].is_tf, 1);
    CHECK_INT(g_pdeck.cards[1].correct, 1);
    CHECK_INT(g_pdeck.cards[2].is_tf, 0);            /* two options but not True/False */
    CHECK_INT(g_pdeck.cards[2].correct, 0);

    /* 3 options with True/False is not a true/false card */
    parse_str(&g_pdeck, "Q: Three?\n- [ ] True\n- [x] Maybe\n- [ ] False\n", "x");
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_INT(g_pdeck.cards[0].is_tf, 0);
    CHECK_INT(g_pdeck.cards[0].correct, 1);
    CHECK_INT(g_pdeck.cards[0].n_opts, 3);

    /* bad cards are skipped, good cards kept */
    parse_str(&g_pdeck,
        "Q: No correct\n- [ ] a\n- [ ] b\n\n"
        "Q: Two correct\n- [x] a\n- [x] b\n\n"
        "Q: One option\n- [x] only\n\n"
        "Q: Five options\n- [ ] a\n- [ ] b\n- [ ] c\n- [ ] d\n- [x] e\n\n"
        "Q: No options\n\n"
        "Q:\n- [x] a\n- [ ] b\n\n"
        "Q: Empty option\n- [x] a\n- [ ] \n\n"
        "Q: Good one\n- [ ] no\n- [x] yes\n", "mix");
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_INT(g_pdeck.skipped, 7);
    CHECK_STR(g_pdeck.cards[0].q, "Good one");
    CHECK_INT(g_pdeck.cards[0].correct, 1);

    /* continuation lines join with a space; markdown * bullets and [X] work */
    parse_str(&g_pdeck,
        "Q: A long question\nthat goes on.\n- [ ] first answer\n  more words\n* [X] right answer\n", "c");
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_STR(g_pdeck.cards[0].q, "A long question that goes on.");
    CHECK_STR(g_pdeck.cards[0].opt[0], "first answer more words");
    CHECK_STR(g_pdeck.cards[0].opt[1], "right answer");
    CHECK_INT(g_pdeck.cards[0].correct, 1);

    /* CRLF line endings, lowercase q, heading ends a card */
    parse_str(&g_pdeck,
        "# CRLF Deck\r\n\r\nq: Capital?\r\n- [ ] A\r\n- [x] B\r\n# Next\r\nQ: Two?\r\n- [x] True\r\n- [ ] False\r\n", "f");
    CHECK_STR(g_pdeck.title, "CRLF Deck");
    CHECK_INT(g_pdeck.n_cards, 2);
    CHECK_STR(g_pdeck.cards[0].q, "Capital?");
    CHECK_STR(g_pdeck.cards[1].q, "Two?");
    CHECK_INT(g_pdeck.cards[1].is_tf, 1);

    /* text before the first Q is ignored */
    parse_str(&g_pdeck, "intro text\n- [x] stray\n\nQ: Real\n- [x] a\n- [ ] b\n", "f");
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_INT(g_pdeck.skipped, 0);
    CHECK_STR(g_pdeck.cards[0].q, "Real");

    /* long question and option are cut at the limits */
    {
        char text[512];
        char q[220], o[140];
        memset(q, 'a', sizeof q); q[sizeof q - 1] = 0;
        memset(o, 'b', sizeof o); o[sizeof o - 1] = 0;
        snprintf(text, sizeof text, "Q: %s\n- [x] %s\n- [ ] short\n", q, o);
        parse_str(&g_pdeck, text, "f");
        CHECK_INT(g_pdeck.n_cards, 1);
        CHECK_INT((int)strlen(g_pdeck.cards[0].q), FC_MAX_Q);
        CHECK_INT((int)strlen(g_pdeck.cards[0].opt[0]), FC_MAX_OPT);
        CHECK_STR(g_pdeck.cards[0].opt[1], "short");
    }

    /* card limit: 80 cards kept, extra valid cards counted as skipped */
    {
        static char text[6000];
        text[0] = 0;
        for (int i = 0; i < 90; i++) {
            char one[64];
            snprintf(one, sizeof one, "Q: Question %d\n- [x] Yes\n- [ ] No\n\n", i + 1);
            strcat(text, one);
        }
        parse_str(&g_pdeck, text, "f");
        CHECK_INT(g_pdeck.n_cards, FC_MAX_CARDS);
        CHECK_INT(g_pdeck.skipped, 10);
        CHECK_STR(g_pdeck.cards[79].q, "Question 80");
    }

    /* a UTF-8 BOM before "# Title" is skipped */
    parse_str(&g_pdeck, "\xef\xbb\xbf# BOM Deck\n\nQ: One?\n- [x] True\n- [ ] False\n", "file");
    CHECK_STR(g_pdeck.title, "BOM Deck");
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_INT(g_pdeck.skipped, 0);

    /* deck_load errors */
    fs_start();
    h_add_file("/Data/FlashCards/Empty.md", "", 0);
    {
        char big[FC_MAX_FILE + 100];
        memset(big, 'x', sizeof big);
        h_add_file("/Data/FlashCards/Big.md", big, sizeof big);
    }
    h_add_str("/Data/FlashCards/Plain.md", "# Nothing\n\nJust some text.\n");
    h_add_str("/Data/FlashCards/Ok.md", "Q: Works?\n- [x] True\n- [ ] False\n");
    CHECK_INT(hb_fs_mkdir(FC_DATA_DIR), 1);
    deck_load(&g_pdeck, "Empty.md");
    CHECK_INT(g_pdeck.error, FC_ERR_UNREADABLE);
    deck_load(&g_pdeck, "Big.md");
    CHECK_INT(g_pdeck.error, FC_ERR_TOO_BIG);
    deck_load(&g_pdeck, "Plain.md");
    CHECK_INT(g_pdeck.error, FC_ERR_NO_CARDS);
    deck_load(&g_pdeck, "Missing.md");
    CHECK_INT(g_pdeck.error, FC_ERR_UNREADABLE);
    deck_load(&g_pdeck, "Ok.md");
    CHECK_INT(g_pdeck.error, FC_ERR_NONE);
    CHECK_INT(g_pdeck.n_cards, 1);
    CHECK_STR(g_pdeck.title, "Ok");
}

/* ============================ boot + sample ============================ */
static void test_boot(void)
{
    fresh();
    CHECK(hb_fs_is_dir(FC_DATA_DIR));
    CHECK(hb_fs_size(FC_HOWTO_PATH) > 800);
    CHECK(hb_fs_size(FC_SAMPLE_PATH) > 400);
    HEnt *howto = h_find(FC_HOWTO_PATH);
    CHECK(howto && strstr((const char *)howto->data, "DECK FILE") != NULL);
    HEnt *sample = h_find(FC_SAMPLE_PATH);
    CHECK(sample && strstr((const char *)sample->data, "\\frac") != NULL);
    CHECK(!hb_fs_exists(FC_PROGRESS_PATH));

    CHECK_INT(g_app.screen, FC_SCR_BROWSE);
    CHECK_STR(g_app.rel, "");
    CHECK_INT(g_app.back_active, 0);
    CHECK_INT(g_app.n_entries, 1);
    CHECK_STR(g_app.entries[0].name, "Sample Deck.md");
    CHECK_INT(g_app.entries[0].is_dir, 0);
    CHECK_INT(g_app.n_rows, 1);
    CHECK_INT(g_app.show_pager, 0);
    CHECK(count_color(0x2a3763) > 5000);              /* header navy */
    CHECK(count_color(0xf4efe5) > 20000);             /* paper background */
    CHECK(count_color(0xfffffd) > 1000);              /* card row */
    shot("browse_sample");

    /* open the sample deck */
    tap_rect(&g_app.row_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_STR(g_app.deck_rel, "Sample Deck.md");
    CHECK_INT(g_app.deck.error, FC_ERR_NONE);
    CHECK_STR(g_app.deck.title, "Sample Deck");
    CHECK_INT(g_app.deck.n_cards, 8);
    CHECK_STR(g_app.deck.cards[0].q, "What is the capital of France?");
    CHECK_INT(g_app.deck.cards[0].correct, 1);
    CHECK_INT(g_app.deck.cards[1].is_tf, 1);
    CHECK_INT(g_app.deck.cards[1].correct, 0);
    CHECK_STR(g_app.deck.cards[2].q, "Which formula gives the area of a circle?");
    CHECK_INT(g_app.deck.cards[2].correct, 1);
    CHECK_INT(g_app.deck.cards[4].is_tf, 1);
    CHECK_INT(g_app.deck.cards[4].correct, 1);
    CHECK_INT(g_app.deck.cards[7].correct, 2);
    CHECK_INT(g_app.n_menu, 2);                       /* Practice, Custom Test */
    CHECK_INT(g_app.menu_kind[0], 1);
    CHECK_INT(g_app.menu_kind[1], 2);
    CHECK(g_app.back_active);
    CHECK(count_color(0x3f5fc0) > 500);               /* accent practice button */
    CHECK(count_color(0xffffff) > 500);
    shot("deck_sample");

    /* back returns to the folder */
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);
    CHECK_INT(g_app.n_entries, 1);

    /* reboot: HOWTO exists, so the sample is not written again */
    h_del(FC_SAMPLE_PATH);
    reset_sdk();
    boot();
    CHECK(!hb_fs_exists(FC_SAMPLE_PATH));
    CHECK_INT(g_app.n_entries, 0);
    CHECK(count_color(0x2a3763) > 5000);
    shot("browse_empty");
    tap_at(120, 200);                                  /* nothing to open */
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);
}

/* ============================ folders + paging ============================ */
static void test_folders(void)
{
    fs_start();
    h_add_dir("/Data/FlashCards/Spanish");
    h_add_str("/Data/FlashCards/Spanish/Basics.md", "# Basics\nQ: Uno?\n- [x] one\n- [ ] two\n");
    h_add_dir("/Data/FlashCards/Spanish/Verbs");
    h_add_str("/Data/FlashCards/Spanish/Verbs/Verbos.md", "# Verbos\nQ: Hablar?\n- [ ] to eat\n- [x] to speak\n");
    h_add_dir("/Data/FlashCards/Empty");
    h_add_str("/Data/FlashCards/Zeta.md", "Q: Z?\n- [x] True\n- [ ] False\n");
    h_add_str("/Data/FlashCards/alpha.md", "# Alpha\nQ: A?\n- [x] True\n- [ ] False\n");
    h_add_str("/Data/FlashCards/notes.txt", "ignore me");
    h_add_str("/Data/FlashCards/.hidden.md", "Q: Hidden?\n- [x] True\n- [ ] False\n");
    boot();

    /* folders first, then files by name; non-.md and dot entries skipped */
    CHECK_INT(g_app.n_entries, 4);
    CHECK_STR(g_app.entries[0].name, "Empty");
    CHECK_INT(g_app.entries[0].is_dir, 1);
    CHECK_STR(g_app.entries[1].name, "Spanish");
    CHECK_INT(g_app.entries[1].is_dir, 1);
    CHECK_STR(g_app.entries[2].name, "alpha.md");
    CHECK_STR(g_app.entries[3].name, "Zeta.md");
    CHECK_INT(g_app.show_pager, 0);
    shot("browse_folders");

    /* enter Empty */
    tap_entry("Empty");
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);
    CHECK_STR(g_app.rel, "Empty");
    CHECK_INT(g_app.back_active, 1);
    CHECK_INT(g_app.n_entries, 0);
    shot("browse_empty_folder");
    tap_at(20, 20);
    CHECK_STR(g_app.rel, "");

    /* enter Spanish, then Verbs, open a nested deck */
    tap_entry("Spanish");
    CHECK_STR(g_app.rel, "Spanish");
    CHECK_INT(g_app.n_entries, 2);
    CHECK_STR(g_app.entries[0].name, "Verbs");
    CHECK_INT(g_app.entries[0].is_dir, 1);
    CHECK_STR(g_app.entries[1].name, "Basics.md");
    CHECK(count_color(0xf0a63a) > 100);               /* folder icon gold */
    shot("browse_spanish");
    tap_entry("Verbs");
    CHECK_STR(g_app.rel, "Spanish/Verbs");
    CHECK_INT(g_app.n_entries, 1);
    tap_rect(&g_app.row_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_STR(g_app.deck.title, "Verbos");
    CHECK_STR(g_app.deck_rel, "Spanish/Verbs/Verbos.md");
    CHECK_INT(g_app.deck.n_cards, 1);
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);
    CHECK_STR(g_app.rel, "Spanish/Verbs");
    tap_at(20, 20);
    CHECK_STR(g_app.rel, "Spanish");
    tap_at(20, 20);
    CHECK_STR(g_app.rel, "");
    CHECK_INT(g_app.back_active, 0);
    tap_at(20, 20);                                    /* no back at root */
    CHECK_STR(g_app.rel, "");
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);

    /* paging with more than 6 entries */
    for (int i = 1; i <= 8; i++) {
        char p[96], t[96];
        snprintf(p, sizeof p, "/Data/FlashCards/Deck%02d.md", i);
        snprintf(t, sizeof t, "Q: Deck %d?\n- [x] Yes\n- [ ] No\n", i);
        h_add_str(p, t);
    }
    /* add one back at the root level so the app rescans on return */
    h_add_dir("/Data/FlashCards/Latin");
    h_add_str("/Data/FlashCards/Long Deck Name Example.md", "Q: Long?\n- [x] True\n- [ ] False\n");
    reset_sdk();
    boot();
    CHECK_INT(g_app.n_entries, 14);                   /* 3 dirs + 11 decks */
    CHECK_INT(g_app.show_pager, 1);
    CHECK_INT(g_app.page, 0);
    CHECK_INT(g_app.n_rows, 6);
    CHECK_STR(g_app.entries[0].name, "Empty");
    shot("browse_pager");
    tap_rect(&g_app.page_rect[1]);
    CHECK_INT(g_app.page, 1);
    CHECK_INT(g_app.n_rows, 6);
    tap_rect(&g_app.page_rect[1]);
    CHECK_INT(g_app.page, 2);
    CHECK_INT(g_app.n_rows, 2);
    tap_rect(&g_app.page_rect[1]);                    /* already last page */
    CHECK_INT(g_app.page, 2);
    tap_rect(&g_app.page_rect[0]);
    CHECK_INT(g_app.page, 1);
    tap_rect(&g_app.page_rect[0]);
    CHECK_INT(g_app.page, 0);
    tap_rect(&g_app.page_rect[0]);                    /* already first page */
    CHECK_INT(g_app.page, 0);

    /* open an entry from the last page */
    while (g_app.page < 2) tap_rect(&g_app.page_rect[1]);
    int last = g_app.row_idx[0];
    CHECK(last >= 0);
    if (last >= 0) {
        CHECK_INT(g_app.entries[last].is_dir, 0);
        tap_rect(&g_app.row_rect[0]);
        CHECK_INT(g_app.screen, FC_SCR_DECK);
        tap_at(20, 20);
        CHECK_INT(g_app.screen, FC_SCR_BROWSE);
        CHECK_INT(g_app.page, 0);                     /* back to first page */
    }
}

/* ============================ practice ============================ */
static const char PRACTICE_MD[] =
    "# Practice Deck\n\n"
    "Q: One plus one?\n- [ ] One\n- [x] Two\n- [ ] Three\n- [ ] Four\n\n"
    "Q: Snow is white.\n- [ ] False\n- [x] True\n\n"
    "Q: Pick C.\n- [ ] A\n- [ ] B\n- [x] C\n";

static void test_practice(void)
{
    fs_start();
    h_add_str("/Data/FlashCards/Practice.md", PRACTICE_MD);
    boot();
    open_first_deck();
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_STR(g_app.deck.title, "Practice Deck");
    CHECK_INT(g_app.deck.n_cards, 3);
    CHECK_INT(g_app.n_menu, 2);
    CHECK(!hb_fs_exists(FC_PROGRESS_PATH));
    CHECK(count_color(0x3f5fc0) > 500);
    shot("deck_new");

    /* tap Practice: first card, scale 2 layout */
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    CHECK_INT(g_app.mode, FC_MODE_PRACTICE);
    CHECK_INT(g_app.q_n, 3);
    CHECK_INT(g_app.q_pos, 0);
    CHECK_INT(g_app.chosen, -1);
    CHECK_INT(g_app.score, 0);
    CHECK_INT(g_app.q_scale, 2);
    CHECK_INT(g_app.o_scale, 2);
    CHECK_INT(g_app.n_opt_rects, 4);
    CHECK_INT(g_app.next_active, 0);
    CHECK(g_app.opt_rect[0].y >= g_app.q_panel_h + 50 + 8);
    CHECK(g_app.opt_rect[3].y + g_app.opt_rect[3].h <= 388);
    CHECK_INT(g_app.deck.cards[0].correct, 1);
    shot("practice_mc");

    /* tap the wrong answer: red + green shown, next appears, progress saved */
    tap_opt(0);
    CHECK_INT(g_app.chosen, 0);
    CHECK_INT(g_app.score, 0);
    CHECK_INT(g_app.next_active, 1);
    CHECK(hb_fs_exists(FC_PROGRESS_PATH));
    FcProgressDeck *rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec != NULL);
    if (rec) {
        CHECK_INT(rec->wrong[0], 1);
        CHECK_INT(rec->correct[0], 0);
        CHECK_INT(progress_seen(rec), 1);
        CHECK_INT(rec->tests, 0);
    }
    CHECK(count_color(0x2e9e5b) > 100);               /* correct option green */
    CHECK(count_color(0xd0483f) > 100);               /* picked wrong red */
    shot("practice_wrong");
    tap_opt(2);                                       /* ignored after answering */
    CHECK_INT(g_app.chosen, 0);
    CHECK_INT(g_app.score, 0);

    /* next card: true/false, flipped order False/True, big buttons */
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 1);
    CHECK_INT(g_app.chosen, -1);
    CHECK_INT(g_app.next_active, 0);
    CHECK(cur_card()->is_tf);
    CHECK_INT(g_app.n_opt_rects, 2);
    CHECK_INT(g_app.opt_rect[0].w, 108);
    CHECK_INT(g_app.opt_rect[1].w, 108);
    CHECK_INT(g_app.opt_rect[0].h, 84);
    CHECK_INT(g_app.opt_rect[1].x, 124);
    CHECK(g_app.opt_rect[0].y >= g_app.q_panel_h + 50 + 10);
    shot("practice_tf");

    /* tapping outside options does nothing */
    tap_at(120, 60);
    CHECK_INT(g_app.chosen, -1);
    CHECK_INT(g_app.score, 0);

    /* tap the right answer (index 1 = True) */
    tap_opt(1);
    CHECK_INT(g_app.chosen, 1);
    CHECK_INT(g_app.score, 1);
    CHECK_INT(g_app.next_active, 1);
    CHECK(count_color(0x2e9e5b) > 2000);              /* True button filled green */
    CHECK(count_color(0xd0483f) < 3000);              /* red only as the False border */
    shot("practice_tf_ok");
    rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec && rec->correct[1] == 1);

    /* hold finger: one press only (no repeated action while held) */
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 2);
    frame_ms(16, 1, g_app.opt_rect[2].x + 10, g_app.opt_rect[2].y + 10);
    CHECK_INT(g_app.chosen, 2);
    CHECK_INT(g_app.score, 2);
    /* still held, now over the next button: must not advance */
    frame_ms(16, 1, g_app.next_rect.x + 10, g_app.next_rect.y + 10);
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    CHECK_INT(g_app.q_pos, 2);
    frame_ms(16, 0, 0, 0);
    tap_rect(&g_app.next_rect);                       /* release + new press */
    CHECK_INT(g_app.screen, FC_SCR_RESULT);

    /* practice result 2/3 */
    CHECK_INT(g_app.result_mode, FC_MODE_PRACTICE);
    CHECK_INT(g_app.result_score, 2);
    CHECK_INT(g_app.result_total, 3);
    CHECK_INT(g_app.result_new, 0);
    CHECK(g_app.screen == FC_SCR_RESULT);
    CHECK_INT(g_app.n_menu, 2);
    shot("practice_result");

    /* progress: all 3 cards seen, no test recorded yet */
    rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec != NULL);
    if (rec) {
        CHECK_INT(rec->wrong[0], 1);
        CHECK_INT(rec->correct[1], 1);
        CHECK_INT(rec->correct[2], 1);
        CHECK_INT(progress_seen(rec), 3);
        CHECK_INT(rec->tests, 0);
        CHECK_INT(rec->best_total, 0);
    }

    /* Done -> deck page now shows the reset button */
    tap_rect(&g_app.menu_rect[1]);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_INT(g_app.n_menu, 3);
    CHECK_INT(g_app.menu_kind[2], 3);
    CHECK(count_color(0x3f5fc0) > 200);               /* progress bar fill */
    shot("deck_progress");

    /* reboot keeps progress */
    reset_sdk();
    boot();
    open_first_deck();
    rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec != NULL && progress_seen(rec) == 3);
    CHECK_INT(g_app.n_menu, 3);

    /* practice again, all right -> PERFECT, Done -> deck */
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    tap_opt(1);
    tap_rect(&g_app.next_rect);
    tap_opt(1);
    tap_rect(&g_app.next_rect);
    tap_opt(2);
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 3);
    CHECK_INT(g_app.result_total, 3);
    CHECK(count_color(0x217a46) > 50);                /* PERFECT! green text */
    shot("practice_perfect");
    tap_rect(&g_app.menu_rect[1]);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec && rec->wrong[0] == 1 && rec->correct[0] == 1 && rec->correct[1] == 2);

    /* abandon mid-practice with back: saved answer stays, no result */
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    tap_opt(1);
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec && rec->correct[0] == 2);
    CHECK_INT(g_app.reset_armed, 0);

    /* a failed progress write does not break practice */
    g_fs_fail_writes = 1;
    tap_rect(&g_app.menu_rect[0]);
    tap_opt(1);
    CHECK_INT(g_app.chosen, 1);
    CHECK_INT(g_app.score, 1);
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    g_fs_fail_writes = 0;
    rec = progress_find(g_app.deck_hash, 3);
    CHECK(rec && rec->correct[0] == 3);

    /* reset progress needs two taps */
    tap_rect(&g_app.menu_rect[2]);
    CHECK_INT(g_app.reset_armed, 1);
    CHECK(progress_find(g_app.deck_hash, 3) != NULL);
    shot("deck_reset_armed");
    tap_rect(&g_app.menu_rect[2]);
    CHECK_INT(g_app.reset_armed, 0);
    CHECK_INT(g_app.n_menu, 2);
    CHECK(progress_find(g_app.deck_hash, 3) == NULL);
    HEnt *pf = h_find(FC_PROGRESS_PATH);
    CHECK(pf != NULL && pf->size == 5 && pf->data[3] == 0);
    CHECK_INT(pf ? pf->data[4] : -1, pf ? rs_checksum(pf->data, 4) : -2);
    shot("deck_new");
}

/* ============================ custom tests ============================ */
static void add_deck_n(const char *path, int n)
{
    static char text[8192];
    text[0] = 0;
    char line[256];
    snprintf(line, sizeof line, "# Deck %d\n\n", n);
    strcat(text, line);
    for (int i = 0; i < n; i++) {
        snprintf(line, sizeof line, "Q: Question %d?\n- [ ] w0\n- [ ] w1\n- [ ] w2\n- [x] right%d\n- [ ] w4\n", i + 1, i + 1);
        /* five options would be skipped: use four instead */
        snprintf(line, sizeof line, "Q: Question %d?\n- [ ] w0\n- [x] right%d\n- [ ] w2\n- [ ] w3\n", i + 1, i + 1);
        strcat(text, line);
        strcat(text, "\n");
    }
    h_add_str(path, text);
}

static void test_custom(void)
{
    fs_start();
    add_deck_n("/Data/FlashCards/Twelve.md", 12);
    add_deck_n("/Data/FlashCards/Three.md", 3);
    add_deck_n("/Data/FlashCards/Seven.md", 7);
    boot();

    tap_entry("Twelve.md");
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_INT(g_app.deck.n_cards, 12);
    tap_rect(&g_app.menu_rect[1]);                    /* Custom Test */
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    CHECK_INT(g_app.n_menu, 3);
    CHECK_INT(g_app.menu_kind[0] - 1000, 5);
    CHECK_INT(g_app.menu_kind[1] - 1000, 10);
    CHECK_INT(g_app.menu_kind[2] - 1000, 12);
    shot("setup");

    /* 5-question test with a fixed seed: 5 unique cards */
    app_seed_rng(12345u);
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_INT(g_app.mode, FC_MODE_TEST);
    CHECK_INT(g_app.q_n, 5);
    CHECK_INT(g_app.test_len, 5);
    CHECK_INT(g_app.q_pos, 0);
    CHECK_INT(g_app.chosen, -1);
    CHECK_INT(g_app.score, 0);
    CHECK_INT(g_app.next_active, 0);
    CHECK(cur_card()->n_opts == 4);
    int first_order[5];
    int seen_mask = 0;
    for (int i = 0; i < 5; i++) {
        first_order[i] = g_app.order[i];
        CHECK(first_order[i] >= 0 && first_order[i] < 12);
        seen_mask |= 1 << first_order[i];
    }
    CHECK_INT(__builtin_popcount((unsigned)seen_mask), 5);
    shot("test_mc");

    /* answer 3 right and 2 wrong */
    for (int i = 0; i < 5; i++) {
        FcCard *c = cur_card();
        int right = c->correct;
        int pick = i < 3 ? right : (right + 1) % c->n_opts;
        tap_opt(pick);
        if (i < 4) {
            CHECK_INT(g_app.screen, FC_SCR_TEST);
            CHECK_INT(g_app.q_pos, i + 1);
            CHECK_INT(g_app.chosen, -1);
            CHECK_INT(g_app.score, i < 3 ? i + 1 : 3);
            CHECK_INT(g_app.n_opt_rects, 4);
        }
    }
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_mode, FC_MODE_TEST);
    CHECK_INT(g_app.result_score, 3);
    CHECK_INT(g_app.result_total, 5);
    CHECK_INT(g_app.result_new, 1);
    CHECK_INT(g_app.result_len, 5);
    FcProgressDeck *rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec != NULL);
    if (rec) {
        CHECK_INT(rec->tests, 1);
        CHECK_INT(rec->best_score, 3);
        CHECK_INT(rec->best_total, 5);
        CHECK_INT(progress_seen(rec), 5);
        int rights = 0, wrongs = 0;
        for (int i = 0; i < 12; i++) { rights += rec->correct[i] != 0; wrongs += rec->wrong[i] != 0; }
        CHECK_INT(rights, 3);
        CHECK_INT(wrongs, 2);
    }
    shot("test_result_new");
    tap_rect(&g_app.menu_rect[1]);                    /* Done */
    CHECK_INT(g_app.screen, FC_SCR_DECK);

    /* same seed again gives the same order */
    tap_rect(&g_app.menu_rect[1]);
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    app_seed_rng(12345u);
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    for (int i = 0; i < 5; i++) CHECK_INT(g_app.order[i], first_order[i]);
    /* a different seed gives a different order */
    tap_at(20, 20);                                   /* abort -> deck */
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec && rec->tests == 1);                    /* aborted test not counted */
    tap_rect(&g_app.menu_rect[1]);
    app_seed_rng(999u);
    tap_rect(&g_app.menu_rect[0]);
    int diff = 0;
    for (int i = 0; i < 5; i++) if (g_app.order[i] != first_order[i]) diff = 1;
    CHECK(diff == 1);
    CHECK_INT(g_app.screen, FC_SCR_TEST);

    /* answer all 5 right -> 5/5 new best */
    for (int i = 0; i < 5; i++) tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 5);
    CHECK_INT(g_app.result_total, 5);
    CHECK_INT(g_app.result_new, 1);
    rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec && rec->tests == 2 && rec->best_score == 5 && rec->best_total == 5);
    shot("test_result_perfect");

    /* Try Again restarts the same length; 1/5 is not a new best */
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_INT(g_app.q_n, 5);
    CHECK_INT(g_app.q_pos, 0);
    CHECK_INT(g_app.score, 0);
    for (int i = 0; i < 5; i++) {
        FcCard *c = cur_card();
        int pick = i == 0 ? c->correct : (c->correct + 1) % c->n_opts;
        tap_opt(pick);
    }
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 1);
    CHECK_INT(g_app.result_new, 0);
    shot("test_result");
    rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec && rec->tests == 3 && rec->best_score == 5 && rec->best_total == 5);

    /* All 12: all right -> 12/12 best */
    tap_rect(&g_app.menu_rect[1]);                    /* Done */
    tap_rect(&g_app.menu_rect[1]);                    /* Custom Test */
    tap_rect(&g_app.menu_rect[2]);                    /* All 12 */
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_INT(g_app.q_n, 12);
    for (int i = 0; i < 12; i++) tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 12);
    CHECK_INT(g_app.result_total, 12);
    CHECK_INT(g_app.result_new, 1);
    rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec && rec->tests == 4 && rec->best_score == 12 && rec->best_total == 12);

    /* equal percentage does not count as a new best: 5/5 vs best 12/12 */
    tap_rect(&g_app.menu_rect[0]);                    /* Try Again (12) */
    tap_at(20, 20);                                   /* back -> deck */
    tap_rect(&g_app.menu_rect[1]);                    /* Custom Test */
    tap_rect(&g_app.menu_rect[0]);                    /* 5 questions */
    for (int i = 0; i < 5; i++) tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 5);
    CHECK_INT(g_app.result_new, 0);
    tap_rect(&g_app.menu_rect[1]);                    /* Done */

    /* abort mid-test keeps answered card stats but not a test count */
    tap_rect(&g_app.menu_rect[1]);
    tap_rect(&g_app.menu_rect[0]);                    /* 5 questions */
    int card0 = g_app.order[0];
    tap_opt((int)cur_card()->correct);
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec && rec->tests == 5);
    CHECK(rec && rec->correct[card0] >= 1);

    /* deck title + progress survive a reboot */
    reset_sdk();
    boot();
    tap_entry("Twelve.md");
    rec = progress_find(g_app.deck_hash, 12);
    CHECK(rec && rec->best_score == 12 && rec->best_total == 12 && rec->tests == 5);

    /* 3-card and 7-card decks offer only valid lengths */
    tap_at(20, 20);
    tap_entry("Three.md");
    tap_rect(&g_app.menu_rect[1]);
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    CHECK_INT(g_app.n_menu, 1);
    CHECK_INT(g_app.menu_kind[0] - 1000, 3);
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_INT(g_app.q_n, 3);
    for (int i = 0; i < 3; i++) tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 3);
    tap_rect(&g_app.menu_rect[1]);
    tap_at(20, 20);

    tap_entry("Seven.md");
    tap_rect(&g_app.menu_rect[1]);
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    CHECK_INT(g_app.n_menu, 2);
    CHECK_INT(g_app.menu_kind[0] - 1000, 5);
    CHECK_INT(g_app.menu_kind[1] - 1000, 7);
    tap_rect(&g_app.menu_rect[1]);                    /* All 7 */
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_INT(g_app.q_n, 7);
    shot("test_mc_seven");
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_DECK);
}

/* ============================ progress file ============================ */
static void test_progress_file(void)
{
    fs_start();
    h_add_str("/Data/FlashCards/A.md", PRACTICE_MD);
    add_deck_n("/Data/FlashCards/B.md", 2);
    boot();

    /* deck A: answer card 0 right, card 1 wrong */
    tap_entry("A.md");
    tap_rect(&g_app.menu_rect[0]);
    tap_opt(1);
    tap_rect(&g_app.next_rect);
    tap_opt(0);                                       /* wrong: True is index 1 */
    CHECK_INT(g_app.chosen, 0);
    CHECK_INT(g_app.score, 1);
    tap_at(20, 20);
    tap_at(20, 20);

    /* deck B: one answer */
    tap_entry("B.md");
    tap_rect(&g_app.menu_rect[0]);
    tap_opt(1);
    tap_at(20, 20);
    tap_at(20, 20);

    /* validate file bytes */
    HEnt *pf = h_find(FC_PROGRESS_PATH);
    CHECK(pf != NULL);
    if (pf) {
        const uint8_t *b = pf->data;
        int n = (int)pf->size;
        CHECK_INT(b[0], 'F');
        CHECK_INT(b[1], 'C');
        CHECK_INT(b[2], 1);
        CHECK_INT(b[3], 2);
        CHECK_INT(b[n - 1], rs_checksum(b, n - 1));
        CHECK_INT(n, 4 + (12 + 2 * 3) + (12 + 2 * 2) + 1);
        uint32_t hA = progress_hash("A.md");
        CHECK_INT(get32(b + 4), hA);
        CHECK_INT(get16(b + 8), 3);
        CHECK_INT(get16(b + 10), 0);
        CHECK_INT(get16(b + 12), 0);
        CHECK_INT(get16(b + 14), 0);
        CHECK_INT(b[16 + 0], 1);
        CHECK_INT(b[16 + 1], 0);
        CHECK_INT(b[16 + 3 + 0], 0);
        CHECK_INT(b[16 + 3 + 1], 1);
        uint32_t hB = progress_hash("B.md");
        CHECK_INT(get32(b + 4 + 18), hB);
        CHECK_INT(get16(b + 8 + 18), 2);
    }

    /* corrupt copies are ignored on boot */
    {
        static uint8_t good[256];
        int n = (int)pf->size;
        memcpy(good, pf->data, (size_t)n);
        /* bad checksum */
        pf->data[n - 1] ^= 0x55;
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* bad magic */
        memcpy(pf->data, good, (size_t)n); pf->data[0] = 'X';
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* bad version */
        memcpy(pf->data, good, (size_t)n); pf->data[2] = 2;
        pf->data[n - 1] = rs_checksum(pf->data, n - 1);
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* truncated */
        memcpy(pf->data, good, (size_t)n); pf->size = (uint32_t)(n - 3);
        pf->data[pf->size - 1] = rs_checksum(pf->data, (int)pf->size - 1);
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* trailing byte */
        memcpy(pf->data, good, (size_t)n); pf->data[n] = 0; pf->size = (uint32_t)(n + 1);
        pf->data[n] = rs_checksum(pf->data, n);
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* count too high */
        memcpy(pf->data, good, (size_t)n); pf->data[3] = 33;
        pf->data[n - 1] = rs_checksum(pf->data, n - 1);
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* bad record: best_total > n_cards */
        memcpy(pf->data, good, (size_t)n);
        pf->data[4 + 14] = 9;
        pf->data[n - 1] = rs_checksum(pf->data, n - 1);
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
        /* restore good */
        memcpy(pf->data, good, (size_t)n); pf->size = (uint32_t)n;
        reset_sdk(); boot();
        CHECK(progress_find(progress_hash("A.md"), 3) != NULL);
        CHECK(progress_find(progress_hash("B.md"), 2) != NULL);
    }

    /* two decks stay separate; resetting A keeps B */
    tap_entry("A.md");
    CHECK_INT(g_app.n_menu, 3);
    tap_rect(&g_app.menu_rect[2]);
    tap_rect(&g_app.menu_rect[2]);
    CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
    CHECK(progress_find(progress_hash("B.md"), 2) != NULL);
    reset_sdk();
    boot();
    CHECK(progress_find(progress_hash("A.md"), 3) == NULL);
    CHECK(progress_find(progress_hash("B.md"), 2) != NULL);

    /* deck size change resets that deck's record on the next answer */
    tap_entry("B.md");
    CHECK_INT(g_app.deck.n_cards, 2);
    tap_rect(&g_app.menu_rect[0]);
    tap_opt(1);
    tap_at(20, 20);
    tap_at(20, 20);
    FcProgressDeck *rb = progress_find(progress_hash("B.md"), 2);
    CHECK(rb && progress_seen(rb) == 1);
    h_add_str("/Data/FlashCards/B.md", "Q: One?\n- [x] True\n- [ ] False\n\nQ: Two?\n- [x] True\n- [ ] False\n\nQ: Three?\n- [x] True\n- [ ] False\n");
    reset_sdk();
    boot();
    tap_entry("B.md");
    CHECK_INT(g_app.deck.n_cards, 3);
    CHECK(progress_find(progress_hash("B.md"), 3) == NULL);   /* stale size ignored */
    CHECK(progress_has(progress_hash("B.md")));
    CHECK_INT(g_app.n_menu, 3);                      /* Practice, Custom Test, Reset */
    tap_rect(&g_app.menu_rect[1]);                   /* Custom Test */
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    tap_rect(&g_app.menu_rect[0]);                   /* All 3 */
    tap_opt(0);
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    tap_opt(0);
    tap_opt(0);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 3);
    FcProgressDeck *rn = progress_find(progress_hash("B.md"), 3);
    CHECK(rn != NULL);
    if (rn) {
        CHECK_INT(rn->tests, 1);
        CHECK_INT(rn->best_score, 3);
        CHECK_INT(rn->best_total, 3);
        CHECK_INT(progress_seen(rn), 3);
    }
    CHECK(progress_find(progress_hash("B.md"), 2) == NULL);

    /* a stale record can be cleared with Reset progress on the deck page */
    h_add_str("/Data/FlashCards/B.md", "Q: One?\n- [x] True\n- [ ] False\n\nQ: Two?\n- [x] True\n- [ ] False\n");
    reset_sdk();
    boot();
    tap_entry("B.md");
    CHECK_INT(g_app.deck.n_cards, 2);
    CHECK(progress_find(progress_hash("B.md"), 2) == NULL);   /* saved for 3 cards */
    CHECK_INT(g_app.n_menu, 3);
    tap_rect(&g_app.menu_rect[2]);
    tap_rect(&g_app.menu_rect[2]);
    CHECK(!progress_has(progress_hash("B.md")));
    CHECK_INT(g_app.n_menu, 2);
    reset_sdk();
    boot();
    CHECK(!progress_has(progress_hash("B.md")));

    /* direct API edge cases */
    progress_init();                                  /* reload */
    FcProgressDeck *tmp = progress_get(0x11111111u, 1);
    CHECK(tmp != NULL);
    if (tmp) {
        for (int i = 0; i < 300; i++) progress_note_answer(tmp, 0, 1);
        CHECK_INT(tmp->correct[0], 255);
        progress_note_answer(tmp, 0, 0);
        progress_note_answer(tmp, 0, 0);
        CHECK_INT(tmp->wrong[0], 2);
        progress_note_answer(tmp, 5, 1);              /* out of range: ignored */
        progress_note_answer(NULL, 0, 1);
        CHECK_INT(tmp->correct[5], 0);
    }
    /* fill the table: the 33rd deck has no record but does not crash */
    int got_null = 0;
    for (int i = 0; i < 40; i++) {
        FcProgressDeck *r = progress_get(0x20000000u + (uint32_t)i, 1);
        if (!r) got_null = 1;
    }
    CHECK(got_null == 1);
    CHECK(progress_find(0x11111111u, 1) != NULL);
    /* writes fail: save is a no-op, memory stays valid */
    g_fs_fail_writes = 1;
    progress_save();
    if (tmp) progress_note_answer(tmp, 0, 1);
    g_fs_fail_writes = 0;
    CHECK(tmp && tmp->correct[0] == 255);

    /* biggest legal file: 32 decks x 80 cards saves and reloads intact */
    h_del(FC_PROGRESS_PATH);
    progress_init();
    for (int i = 0; i < FC_MAX_PDECKS; i++) {
        FcProgressDeck *r = progress_get(0x30000000u + (uint32_t)i, FC_MAX_CARDS);
        CHECK(r != NULL);
        if (!r) continue;
        r->tests = (uint16_t)(i + 1);
        r->best_score = (uint16_t)(i % 81);
        r->best_total = FC_MAX_CARDS;
        for (int k = 0; k < FC_MAX_CARDS; k++) {
            if ((k + i) % 3 == 0) r->correct[k] = (uint8_t)(k % 250 + 1);
            if ((k + i) % 5 == 0) r->wrong[k] = 7;
        }
    }
    progress_save();
    int big_sz = 4 + FC_MAX_PDECKS * (12 + 2 * FC_MAX_CARDS) + 1;
    HEnt *bigf = h_find(FC_PROGRESS_PATH);
    CHECK(bigf && (int)bigf->size == big_sz);
    progress_init();                                  /* reload from disk */
    int all_ok = 1;
    for (int i = 0; i < FC_MAX_PDECKS; i++) {
        FcProgressDeck *r = progress_find(0x30000000u + (uint32_t)i, FC_MAX_CARDS);
        int exp_c3 = (3 + i) % 3 == 0 ? 4 : 0;
        int exp_c1 = (1 + i) % 3 == 0 ? 2 : 0;
        int exp_w0 = i % 5 == 0 ? 7 : 0;
        if (!r || r->tests != i + 1 || r->best_score != i % 81 ||
            r->best_total != FC_MAX_CARDS || r->correct[3] != exp_c3 ||
            r->correct[1] != exp_c1 || r->wrong[0] != exp_w0) { all_ok = 0; break; }
    }
    CHECK(all_ok == 1);
}

/* ============================ LaTeX and text layout ============================ */
static void test_latex(void)
{
    /* plain text metrics */
    CHECK_INT(tex_width("AB", 2), 24);                /* advance widths: 2 * 6 * scale */
    CHECK_INT(tex_width("ABC", 1), 18);
    /* escaped dollar signs are plain text and do not break a later math span */
    CHECK_INT(tex_width("\\$5", 2), 24);
    CHECK_INT(tex_width("$x = 1$", 2), 36);
    CHECK_INT(tex_width("\\$5 and $x = 1$", 2), 120);
    CHECK_INT(tex_width("A \\$5 and \\$6 B", 2), 156);
    CHECK_INT(tex_height("\\$5 and $x = 1$", 200, 2), 14);
    CHECK_INT(tex_height("Hello", 200, 2), 14);
    CHECK_INT(tex_height("Hello", 200, 1), 7);
    CHECK_INT(tex_height("", 200, 2), 0);
    CHECK_INT(tex_width("**bold**", 2), tex_width("bold", 2));
    CHECK_INT(tex_width("a *b* c", 2), tex_width("a b c", 2));
    /* wrapping grows the height */
    CHECK(tex_height("one two three four five six seven eight", 100, 2) >= 3 * 14);
    CHECK(tex_height("one two three", 240, 2) == 14);
    /* scripts */
    CHECK_INT(tex_width("$x^2$", 2), 18);
    CHECK_INT(tex_width("$x_1$", 2), 18);
    CHECK_INT(tex_width("$x^{10}$", 2), 12 + 2 * 6);
    /* fraction: full-size parts, width = max(12,12) + 4, height = 34 */
    CHECK_INT(tex_width("$\\frac{1}{2}$", 2), 16);
    CHECK_INT(tex_height("$\\frac{1}{2}$", 200, 2), 34);
    CHECK_INT(tex_width("$\\frac{12}{3}$", 2), 24 + 4);
    /* sqrt adds the radical and a taller box */
    CHECK(tex_width("$\\sqrt{16}$", 2) > tex_width("16", 2));
    CHECK(tex_height("$\\sqrt{16}$", 200, 2) > 14);
    /* known symbols and Greek letters have glyphs; unknown commands degrade */
    CHECK(tex_width("$\\alpha+\\beta=\\pi$", 2) > 0);
    CHECK_INT(tex_width("$\\alpha$", 2), 12);          /* symbol advances one cell */
    CHECK_INT(tex_width("$\\sin x$", 2), tex_width("sinx", 2));  /* spaces ignored in math */
    CHECK_INT(tex_width("$\\foo$", 2), 3 * 12);       /* unknown prints the name */
    CHECK_INT(tex_width("$\\text{ab}$", 2), 2 * 12);
    /* unmatched $ is literal text */
    CHECK_INT(tex_width("a $b", 2), tex_width("a $b", 2) > 0 ? tex_width("a $b", 2) : 0);
    CHECK_INT(tex_width("$b", 2), 2 * 12);
    CHECK_INT(tex_width("$$x$$", 2), 12);
    /* UTF-8 math symbols and smart punctuation map to glyphs */
    CHECK_INT(tex_width("\xc2\xb0", 2), 12);          /* degree */
    CHECK_INT(tex_width("\xe2\x89\xa4", 2), 12);      /* <= */
    CHECK_INT(tex_width("\xe2\x80\x9c" "hi\xe2\x80\x9d", 2), tex_width("\"hi\"", 2));
    /* escapes */
    CHECK_INT(tex_width("\\*x\\*", 2), 3 * 12);
    CHECK(tex_height("$\\frac{1}{2}$ and $\\sqrt{x}$", 100, 2) > 19);
    CHECK(tex_height("\\left( x \\right)", 200, 2) == 14);

    /* drawing produces pixels; a fraction draws its bar */
    gfx_init();
    gfx_clear(0xffffffu);
    gfx_fill_rect(0, 0, 240, 432, 0xffffffu);
    int h = tex_draw(10, 10, 220, "$\\frac{a}{b} = \\sqrt{x^2+y^2}$", 2, 0x000000u);
    CHECK(h >= 34);
    CHECK(count_color(0x000000) > 100);
    CHECK(count_color(0xffffff) > 100000);

    /* math deck in the app: layout fits and renders */
    fs_start();
    h_add_str("/Data/FlashCards/Math.md",
        "# Math\n\n"
        "Q: Compute $\\frac{1}{2} + \\frac{1}{3}$.\n"
        "- [ ] $\\frac{2}{5}$\n- [x] $\\frac{5}{6}$\n- [ ] $\\frac{1}{6}$\n- [ ] $2$\n\n"
        "Q: Expand $(a+b)^2$.\n"
        "- [x] $a^2 + 2ab + b^2$\n- [ ] $a^2 + b^2$\n- [ ] $a^2 - 2ab + b^2$\n\n"
        "Q: Which is $\\sqrt{a^2+b^2}$?\n"
        "- [ ] Always $a+b$\n- [ ] $ab$\n- [ ] $a^2b^2$\n- [x] The hypotenuse for legs $a, b$\n\n"
        "Q: $\\alpha + \\beta = \\pi$\n- [ ] True\n- [x] False\n\n"
        "Q: The Greek letter for the circle constant is $\\pi$.\n- [x] True\n- [ ] False\n");
    boot();
    tap_entry("Math.md");
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    CHECK_INT(g_app.deck.n_cards, 5);
    CHECK_INT(g_app.q_scale, 2);
    CHECK_INT(g_app.n_opt_rects, 4);
    shot("practice_math1");
    tap_opt(1);
    CHECK_INT(g_app.chosen, 1);
    CHECK_INT(g_app.score, 1);
    shot("practice_math_answered");
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 1);
    shot("practice_math2");
    tap_opt(0);
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 2);
    shot("practice_math3");
    tap_opt(3);
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 3);
    CHECK(cur_card()->is_tf);
    shot("practice_math_tf");
    tap_opt(1);
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 4);
    shot("practice_math5");
    tap_at(20, 20);

    /* bold markdown in a question renders (markers removed) */
    fs_start();
    h_add_str("/Data/FlashCards/Bold.md",
        "# Bold\n\nQ: **Important** question with *italics*.\n- [x] **Yes** it is\n- [ ] no\n");
    boot();
    tap_entry("Bold.md");
    tap_rect(&g_app.menu_rect[0]);
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    shot("practice_bold");
}

/* ============================ T/F test screen + error + long names ============================ */
static void test_screens(void)
{
    fs_start();
    h_add_str("/Data/FlashCards/TrueFalse.md",
        "# True or False\n\nQ: The Earth orbits the Sun.\n- [x] True\n- [ ] False\n\n"
        "Q: $2 + 2 = 5$.\n- [ ] True\n- [x] False\n\n"
        "Q: Ice is hotter than fire.\n- [ ] True\n- [x] False\n");
    boot();
    tap_entry("TrueFalse.md");
    CHECK_INT(g_app.deck.n_cards, 3);
    tap_rect(&g_app.menu_rect[1]);                    /* Custom Test */
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    shot("setup_tf");
    tap_rect(&g_app.menu_rect[0]);                    /* All 3 */
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK(cur_card()->is_tf);
    CHECK_INT(g_app.n_opt_rects, 2);
    CHECK_INT(g_app.opt_rect[0].h, 84);
    shot("test_tf");
    tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.q_pos, 1);
    CHECK_INT(g_app.score, 1);
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    shot("test_tf2");
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_DECK);

    /* error decks show a message and a back button */
    h_add_str("/Data/FlashCards/Broken.md", "# Broken\n\nNo cards here at all.\n");
    {
        char big[FC_MAX_FILE + 64];
        memset(big, 'a', sizeof big);
        h_add_file("/Data/FlashCards/Huge.md", big, sizeof big);
    }
    reset_sdk();
    boot();
    tap_entry("Broken.md");
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_INT(g_app.deck.error, FC_ERR_NO_CARDS);
    CHECK_INT(g_app.n_menu, 1);
    CHECK_INT(g_app.menu_kind[0], 5);
    shot("deck_error");
    tap_at(20, 20);
    tap_entry("Huge.md");
    CHECK_INT(g_app.deck.error, FC_ERR_TOO_BIG);
    shot("deck_too_big");
    tap_rect(&g_app.menu_rect[0]);                    /* Back to folder */
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);

    /* long titles and long question text: the layout scales down to fit */
    h_add_str("/Data/FlashCards/Very Long Deck Name About Mathematics.md",
        "# A Rather Long Deck Title For Small Screens\n\n"
        "Q: This is a very long question that keeps going and going to test how the layout "
        "handles a lot of words at once, including $x^2 + y^2 = z^2$ and more words at the end?\n"
        "- [ ] This first answer is also quite long and wraps over several lines on the small screen\n"
        "- [x] And the second answer is long too so the buttons need extra height to fit it all\n"
        "- [ ] Short\n"
        "- [ ] Another answer with some words\n\n"
        "Q: Short?\n- [x] Yes\n- [ ] No\n");
    reset_sdk();
    boot();
    CHECK_INT(g_app.n_entries, 4);
    int idx = find_entry("Very Long Deck Name About Mathematics.md");
    CHECK(idx >= 0);
    if (idx >= 0) {
        int page = idx / FC_ROWS_PER_PAGE;
        if (page != g_app.page) tap_rect(&g_app.page_rect[1]);
        tap_rect(&g_app.row_rect[idx % FC_ROWS_PER_PAGE]);
        CHECK_INT(g_app.screen, FC_SCR_DECK);
        CHECK_STR(g_app.deck.title, "A Rather Long Deck Title For Small Screens");
        gfx_clip_reset();
        shot("deck_long_title");
        tap_rect(&g_app.menu_rect[0]);
        CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
        CHECK(g_app.q_scale == 1 || g_app.o_scale == 1);  /* had to shrink to fit */
        CHECK(g_app.opt_rect[0].y + g_app.opt_rect[0].h <= 390);
        shot("practice_long_wrap");
    }
}

/* ============================ sounds ============================ */
static void test_sound(void)
{
    static const char *WAVS[5] = {
        FC_DATA_DIR "/.sfx/tap.wav", FC_DATA_DIR "/.sfx/correct.wav", FC_DATA_DIR "/.sfx/wrong.wav",
        FC_DATA_DIR "/.sfx/done.wav", FC_DATA_DIR "/.sfx/best.wav",
    };
    static const uint32_t MINS[5] = { 1000, 4000, 4500, 8000, 11000 };

    /* first boot copies the five WAVs; the browser still lists only the deck */
    fs_start();
    h_add_str("/Data/FlashCards/Deck.md",
        "# Two\n\nQ: One?\n- [x] Right\n- [ ] Wrong\n\n"
        "Q: Two?\n- [x] Yes\n- [ ] No\n");
    boot();
    CHECK_INT(g_app.n_entries, 1);
    CHECK_STR(g_app.entries[0].name, "Deck.md");
    for (int i = 0; i < 5; i++) {
        HEnt *w = h_find(WAVS[i]);
        CHECK(w && w->size > MINS[i]);
        CHECK(w && w->data[0] == 'R' && w->data[1] == 'I' && w->data[2] == 'F' && w->data[3] == 'F');
    }
    CHECK_INT(g_wav_count, 0);                        /* boot itself is silent */

    /* opening a deck taps */
    wav_clear();
    tap_entry("Deck.md");
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[0]);

    /* back, then a quick tap on the deck while the click still plays:
       the deck opens but the second click is dropped */
    frame_ms(200, 0, 0, 0);
    tap_at(20, 20);
    CHECK_INT(g_app.screen, FC_SCR_BROWSE);
    CHECK_STR(wav_last(), WAVS[0]);
    wav_clear();
    tap_entry("Deck.md");
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_INT(g_wav_count, 0);

    /* practice: right answer chimes, wrong answer tones */
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[0]);                    /* Practice */
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[0]);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_opt(0);                                       /* right answer */
    CHECK_INT(g_app.chosen, 0);
    CHECK_INT(g_app.score, 1);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[1]);
    /* Next tapped at once: the chime is still busy, so the click drops */
    wav_clear();
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.q_pos, 1);
    CHECK_INT(g_app.chosen, -1);
    CHECK_INT(g_wav_count, 0);
    frame_ms(300, 0, 0, 0);
    wav_clear();
    tap_opt(1);                                       /* wrong (right is 0) */
    CHECK_INT(g_app.chosen, 1);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[2]);
    /* Finish at once: DONE waits for the wrong tone, then plays */
    wav_clear();
    tap_rect(&g_app.next_rect);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_wav_count, 0);
    frame_ms(400, 0, 0, 0);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[3]);
    CHECK_INT(g_app.result_score, 1);
    CHECK_INT(g_app.result_total, 2);

    /* perfect practice: BEST fanfare after the Finish tap */
    frame_ms(700, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[1]);                    /* Done -> deck */
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_STR(wav_last(), WAVS[0]);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[0]);                    /* Practice */
    CHECK_INT(g_app.screen, FC_SCR_PRACTICE);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_opt(0);
    CHECK_STR(wav_last(), WAVS[1]);
    wav_clear();
    tap_rect(&g_app.next_rect);                       /* Next at once: click drops */
    CHECK_INT(g_app.chosen, -1);
    CHECK_INT(g_wav_count, 0);
    frame_ms(300, 0, 0, 0);
    wav_clear();
    tap_opt(0);
    CHECK_STR(wav_last(), WAVS[1]);
    wav_clear();
    tap_rect(&g_app.next_rect);                       /* Finish at once: BEST queues */
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_wav_count, 0);
    frame_ms(400, 0, 0, 0);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[4]);
    CHECK_INT(g_app.result_score, 2);

    /* custom test: answers only click; no right/wrong hint is played */
    frame_ms(800, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[1]);                    /* Done -> deck */
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[1]);                    /* Custom Test */
    CHECK_INT(g_app.screen, FC_SCR_SETUP);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[0]);                    /* All 2 */
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[0]);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_opt(0);                                       /* right answer in a test */
    CHECK_INT(g_app.q_pos, 1);
    CHECK_INT(g_app.score, 1);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[0]);                   /* neutral click, not the chime */
    /* last answer tapped at once: click drops, score still counts, BEST queued */
    wav_clear();
    tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 2);
    CHECK_INT(g_app.result_new, 1);
    CHECK_INT(g_wav_count, 0);
    frame_ms(600, 0, 0, 0);
    CHECK_INT(g_wav_count, 1);
    CHECK_STR(wav_last(), WAVS[4]);

    /* another test with a lower score: DONE, not BEST, and not a new best */
    frame_ms(800, 0, 0, 0);
    wav_clear();
    tap_rect(&g_app.menu_rect[0]);                    /* Try Again */
    CHECK_INT(g_app.screen, FC_SCR_TEST);
    CHECK_STR(wav_last(), WAVS[0]);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    int wrong = 1 - (int)cur_card()->correct;
    tap_opt(wrong);
    CHECK_INT(g_app.q_pos, 1);
    CHECK_STR(wav_last(), WAVS[0]);
    frame_ms(200, 0, 0, 0);
    wav_clear();
    tap_opt((int)cur_card()->correct);
    CHECK_INT(g_app.screen, FC_SCR_RESULT);
    CHECK_INT(g_app.result_score, 1);
    CHECK_INT(g_app.result_new, 0);
    frame_ms(200, 0, 0, 0);                           /* let the click finish */
    CHECK_STR(wav_last(), WAVS[3]);

    /* if the WAVs cannot be written, the app still works and stays silent */
    fs_start();
    h_add_str("/Data/FlashCards/Deck.md", "Q: One?\n- [x] Yes\n- [ ] No\n");
    g_fs_fail_writes = 1;
    boot();
    g_fs_fail_writes = 0;
    CHECK(!hb_fs_exists(WAVS[0]));
    CHECK(!hb_fs_exists(WAVS[4]));
    wav_clear();
    tap_entry("Deck.md");
    CHECK_INT(g_app.screen, FC_SCR_DECK);
    CHECK_INT(g_wav_count, 0);
}

/* ---------- main ---------- */
int main(void)
{
    test_parse();
    test_boot();
    test_folders();
    test_practice();
    test_custom();
    test_progress_file();
    test_latex();
    test_screens();
    test_sound();
    printf("checks %d, fails %d\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
