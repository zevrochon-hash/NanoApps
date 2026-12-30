/*
 * progress.c - per-deck progress save file for Flash Cards.
 *
 * File layout (little endian):
 *   'F' 'C' 1 count
 *   per deck: hash u32, n_cards u16, tests u16, best_score u16,
 *             best_total u16, correct[n] bytes, wrong[n] bytes
 *   checksum byte (rolling sum over all bytes before it)
 * A bad magic, version, size or checksum drops the whole file.
 */
#include "hb_sdk.h"
#include "progress.h"

/* 4-byte file header, 12-byte record header + correct[] + wrong[] per deck,
   1 checksum byte: the largest file progress_save can produce. */
#define PROG_MAX_BYTES (4 + FC_MAX_PDECKS * (12 + 2 * FC_MAX_CARDS) + 1)

static FcProgressDeck s_decks[FC_MAX_PDECKS];
static int s_count;
static uint8_t s_buf[PROG_MAX_BYTES];

static void put16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get16(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t checksum(const uint8_t *b, int n)
{
    uint8_t s = 0x5au;
    for (int i = 0; i < n; i++) s = (uint8_t)((s + b[i]) * 5u + 11u);
    return s;
}

uint32_t progress_hash(const char *rel_path)
{
    uint32_t h = 2166136261u;
    while (rel_path && *rel_path) {
        h ^= (uint8_t)*rel_path++;
        h *= 16777619u;
    }
    return h;
}

void progress_init(void)
{
    s_count = 0;
    uint32_t sz = hb_fs_size(FC_PROGRESS_PATH);
    if (sz < 5 || sz > PROG_MAX_BYTES) return;
    if (hb_fs_read(FC_PROGRESS_PATH, s_buf, PROG_MAX_BYTES) != sz) return;
    if (s_buf[0] != 'F' || s_buf[1] != 'C' || s_buf[2] != 1) return;
    int count = s_buf[3];
    if (count > FC_MAX_PDECKS) return;
    if (checksum(s_buf, (int)sz - 1) != s_buf[sz - 1]) return;

    int pos = 4;
    int end = (int)sz - 1;
    int n = 0;
    while (n < count) {
        if (pos + 12 > end) return;
        uint32_t hash = get32(s_buf + pos);
        uint32_t nc = get16(s_buf + pos + 4);
        uint32_t tests = get16(s_buf + pos + 6);
        uint32_t bs = get16(s_buf + pos + 8);
        uint32_t bt = get16(s_buf + pos + 10);
        if (nc < 1 || nc > FC_MAX_CARDS) return;
        if (bt > nc || bs > bt) return;
        pos += 12;
        if (pos + 2 * (int)nc > end) return;
        FcProgressDeck *r = &s_decks[n];
        r->hash = hash;
        r->n_cards = (uint16_t)nc;
        r->tests = (uint16_t)tests;
        r->best_score = (uint16_t)bs;
        r->best_total = (uint16_t)bt;
        for (int i = 0; i < FC_MAX_CARDS; i++) {
            r->correct[i] = i < (int)nc ? s_buf[pos + i] : 0;
            r->wrong[i] = i < (int)nc ? s_buf[pos + nc + i] : 0;
        }
        pos += 2 * (int)nc;
        n++;
    }
    if (pos != end) return;              /* trailing bytes: reject */
    s_count = n;
}

void progress_save(void)
{
    int pos = 0;
    s_buf[pos++] = 'F';
    s_buf[pos++] = 'C';
    s_buf[pos++] = 1;
    s_buf[pos++] = (uint8_t)s_count;
    for (int n = 0; n < s_count; n++) {
        FcProgressDeck *r = &s_decks[n];
        int nc = r->n_cards;
        if (nc < 1) nc = 1;
        if (nc > FC_MAX_CARDS) nc = FC_MAX_CARDS;
        put32(s_buf + pos, r->hash);
        put16(s_buf + pos + 4, (uint32_t)nc);
        put16(s_buf + pos + 6, r->tests);
        put16(s_buf + pos + 8, r->best_score);
        put16(s_buf + pos + 10, r->best_total);
        pos += 12;
        for (int i = 0; i < nc; i++) s_buf[pos++] = r->correct[i];
        for (int i = 0; i < nc; i++) s_buf[pos++] = r->wrong[i];
    }
    s_buf[pos] = checksum(s_buf, pos);
    pos++;
    hb_fs_write(FC_PROGRESS_PATH, s_buf, (uint32_t)pos);
}

FcProgressDeck *progress_find(uint32_t hash, int n_cards)
{
    for (int i = 0; i < s_count; i++) {
        if (s_decks[i].hash != hash) continue;
        if ((int)s_decks[i].n_cards != n_cards) return 0;
        return &s_decks[i];
    }
    return 0;
}

int progress_has(uint32_t hash)
{
    for (int i = 0; i < s_count; i++)
        if (s_decks[i].hash == hash) return 1;
    return 0;
}

FcProgressDeck *progress_get(uint32_t hash, int n_cards)
{
    if (n_cards < 1 || n_cards > FC_MAX_CARDS) return 0;
    for (int i = 0; i < s_count; i++) {
        if (s_decks[i].hash != hash) continue;
        FcProgressDeck *r = &s_decks[i];
        if ((int)r->n_cards != n_cards) {
            /* deck changed size: start its stats over */
            for (int k = 0; k < FC_MAX_CARDS; k++) { r->correct[k] = 0; r->wrong[k] = 0; }
            r->n_cards = (uint16_t)n_cards;
            r->tests = 0;
            r->best_score = 0;
            r->best_total = 0;
        }
        return r;
    }
    if (s_count >= FC_MAX_PDECKS) return 0;
    FcProgressDeck *r = &s_decks[s_count++];
    for (int k = 0; k < FC_MAX_CARDS; k++) { r->correct[k] = 0; r->wrong[k] = 0; }
    r->hash = hash;
    r->n_cards = (uint16_t)n_cards;
    r->tests = 0;
    r->best_score = 0;
    r->best_total = 0;
    return r;
}

int progress_seen(const FcProgressDeck *rec)
{
    if (!rec) return 0;
    int seen = 0;
    for (int i = 0; i < rec->n_cards; i++)
        if (rec->correct[i] || rec->wrong[i]) seen++;
    return seen;
}

void progress_note_answer(FcProgressDeck *rec, int card, int right)
{
    if (!rec) return;
    if (card < 0 || card >= rec->n_cards) return;
    uint8_t *cnt = right ? &rec->correct[card] : &rec->wrong[card];
    if (*cnt < 255) (*cnt)++;
    progress_save();
}

void progress_reset(uint32_t hash)
{
    for (int i = 0; i < s_count; i++) {
        if (s_decks[i].hash != hash) continue;
        for (int k = i; k + 1 < s_count; k++) s_decks[k] = s_decks[k + 1];
        s_count--;
        break;
    }
    progress_save();
}
