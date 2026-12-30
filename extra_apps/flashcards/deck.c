/*
 * deck.c - Flash Cards deck format: parse a markdown deck into cards and
 * load it from the on-device folder. Format (see FORMAT.md):
 *
 *   # Deck Title
 *   Q: Question text
 *   - [ ] wrong answer
 *   - [x] right answer
 *
 * Two options "True" and "False" make a true/false card. Cards with a
 * format error (wrong option count, zero or two [x]) are skipped.
 */
#include "hb_sdk.h"
#include "fcstr.h"
#include "deck.h"

static FcCard s_cur;                     /* card being parsed */
static char s_text[FC_MAX_FILE + 1];     /* one deck file at a time */

/* Append a fragment with a single space separator; cut at cap - 1. */
static void append_frag(char *dst, int cap, const char *src, int n)
{
    while (n > 0 && (src[0] == ' ' || src[0] == '\t')) { src++; n--; }
    while (n > 0 && (src[n - 1] == ' ' || src[n - 1] == '\t')) n--;
    if (n <= 0) return;
    int len = fc_strlen(dst);
    if (len >= cap - 1) return;
    if (len > 0) {
        dst[len++] = ' ';
        dst[len] = 0;
    }
    for (int i = 0; i < n && len < cap - 1; i++) dst[len++] = src[i];
    dst[len] = 0;
}

static void finish_card(FcDeck *d, int *in_card, int *bad, int *correct, int *n_opts)
{
    if (!*in_card) return;
    *in_card = 0;
    if (!s_cur.q[0] && *n_opts == 0) return;
    int ok = !*bad && s_cur.q[0] && *n_opts >= 2 && *n_opts <= FC_MAX_OPTS &&
             *correct >= 0 && *correct < *n_opts;
    for (int i = 0; i < *n_opts && ok; i++)
        if (!s_cur.opt[i][0]) ok = 0;
    if (!ok) { d->skipped++; return; }
    if (d->n_cards >= FC_MAX_CARDS) { d->skipped++; return; }
    s_cur.correct = (uint8_t)*correct;
    s_cur.n_opts = (uint8_t)*n_opts;
    s_cur.is_tf = (uint8_t)(*n_opts == 2 &&
        ((fc_eq_nocase(s_cur.opt[0], "true") && fc_eq_nocase(s_cur.opt[1], "false")) ||
         (fc_eq_nocase(s_cur.opt[0], "false") && fc_eq_nocase(s_cur.opt[1], "true"))));
    d->cards[d->n_cards++] = s_cur;
}

static void start_card(int *in_card, int *bad, int *correct, int *n_opts)
{
    *in_card = 1;
    *bad = 0;
    *correct = -1;
    *n_opts = 0;
    s_cur.q[0] = 0;
    for (int i = 0; i < FC_MAX_OPTS; i++) s_cur.opt[i][0] = 0;
}

void deck_parse(FcDeck *d, char *text, int size, const char *fallback_title)
{
    d->error = FC_ERR_NONE;
    d->n_cards = 0;
    d->skipped = 0;
    fc_copy(d->title, FC_TITLE_LEN, fallback_title ? fallback_title : "Deck");
    int title_set = 0;
    int in_card = 0, bad = 0, correct = -1, n_opts = 0;

    /* skip a UTF-8 byte order mark so "# Title" still counts as a heading */
    if (size >= 3 && (unsigned char)text[0] == 0xef &&
        (unsigned char)text[1] == 0xbb && (unsigned char)text[2] == 0xbf) {
        text += 3;
        size -= 3;
    }
    char *p = text;
    char *end = text + size;
    while (p < end) {
        char *line = p;
        while (p < end && *p != '\n' && *p != '\r') p++;
        if (p < end) {
            char nl = *p;
            *p++ = 0;
            if (nl == '\r' && p < end && *p == '\n') p++;
        }
        /* trim leading and trailing spaces */
        while (*line == ' ' || *line == '\t') line++;
        int ll = fc_strlen(line);
        while (ll > 0 && (line[ll - 1] == ' ' || line[ll - 1] == '\t')) line[--ll] = 0;

        if (ll == 0) {
            finish_card(d, &in_card, &bad, &correct, &n_opts);
            continue;
        }
        if (line[0] == '#' && (line[1] == ' ' || line[1] == 0)) {
            if (!title_set) {
                const char *t = line + 1;
                while (*t == ' ') t++;
                if (*t) {
                    fc_copy(d->title, FC_TITLE_LEN, t);
                    title_set = 1;
                }
            }
            finish_card(d, &in_card, &bad, &correct, &n_opts);
            continue;
        }
        if ((line[0] == 'Q' || line[0] == 'q') && line[1] == ':') {
            finish_card(d, &in_card, &bad, &correct, &n_opts);
            start_card(&in_card, &bad, &correct, &n_opts);
            const char *t = line + 2;
            append_frag(s_cur.q, (int)sizeof s_cur.q, t, ll - 2);
            continue;
        }
        if (!in_card) continue;

        if (line[0] == '-' || line[0] == '*') {
            const char *q = line + 1;
            if (*q == ' ') q++;
            if (q[0] == '[' && q[2] == ']' &&
                (q[1] == ' ' || q[1] == 'x' || q[1] == 'X')) {
                int checked = q[1] != ' ';
                q += 3;
                if (*q == ' ') q++;
                if (n_opts >= FC_MAX_OPTS) {
                    bad = 1;
                } else {
                    int idx = n_opts++;
                    append_frag(s_cur.opt[idx], (int)sizeof s_cur.opt[idx], q, fc_strlen(q));
                    if (checked) {
                        if (correct >= 0) bad = 1;
                        else correct = idx;
                    }
                }
                continue;
            }
        }
        /* continuation line: joins the last option, or the question */
        if (n_opts > 0) append_frag(s_cur.opt[n_opts - 1], (int)sizeof s_cur.opt[0], line, ll);
        else append_frag(s_cur.q, (int)sizeof s_cur.q, line, ll);
    }
    finish_card(d, &in_card, &bad, &correct, &n_opts);
}

int deck_path(char *out, int cap, const char *rel_path)
{
    int k = 0;
    const char *base = FC_DATA_DIR;
    while (*base) { if (k >= cap - 1) return 0; out[k++] = *base++; }
    if (rel_path && rel_path[0]) {
        if (k >= cap - 1) return 0;
        out[k++] = '/';
        while (*rel_path) { if (k >= cap - 1) return 0; out[k++] = *rel_path++; }
    }
    out[k] = 0;
    return 1;
}

/* Deck name from a file name: drop the folder and the .md extension. */
static void fallback_title(const char *rel, char *out, int cap)
{
    const char *name = rel;
    for (const char *p = rel; *p; p++) if (*p == '/') name = p + 1;
    int n = fc_strlen(name);
    if (n >= 3 && name[n - 3] == '.' &&
        (name[n - 2] == 'm' || name[n - 2] == 'M') &&
        (name[n - 1] == 'd' || name[n - 1] == 'D'))
        n -= 3;
    int i = 0;
    while (i < n && i < cap - 1) { out[i] = name[i]; i++; }
    out[i] = 0;
}

static void deck_fail(FcDeck *d, const char *ft, uint8_t err)
{
    fc_copy(d->title, FC_TITLE_LEN, ft);
    d->error = err;
}

void deck_load(FcDeck *d, const char *rel_path)
{
    d->error = FC_ERR_NONE;
    d->n_cards = 0;
    d->skipped = 0;
    char ft[FC_TITLE_LEN];
    fallback_title(rel_path, ft, FC_TITLE_LEN);

    char path[FC_PATH_LEN];
    if (!deck_path(path, FC_PATH_LEN, rel_path)) { deck_fail(d, ft, FC_ERR_UNREADABLE); return; }
    uint32_t sz = hb_fs_size(path);
    if (sz > FC_MAX_FILE) { deck_fail(d, ft, FC_ERR_TOO_BIG); return; }
    uint32_t got = sz ? hb_fs_read(path, s_text, FC_MAX_FILE) : 0;
    if (got == 0) { deck_fail(d, ft, FC_ERR_UNREADABLE); return; }
    s_text[got] = 0;
    deck_parse(d, s_text, (int)got, ft);      /* sets the title and cards */
    if (d->n_cards == 0) d->error = FC_ERR_NO_CARDS;
}

/* ---------- text written to the device ---------- */

static const char HOWTO_TEXT[] =
"FLASH CARDS - DECK FORMAT\n"
"=========================\n"
"\n"
"Put .md files in this folder (/Data/FlashCards) or in subfolders.\n"
"Each folder shows up in the app. Tap a folder to open it, then tap\n"
"a deck to study it.\n"
"\n"
"DECK FILE (.md, up to 16 KB, up to 80 cards)\n"
"--------------------------------------------\n"
"# Deck Title\n"
"\n"
"Q: What is the capital of France?\n"
"- [ ] London\n"
"- [x] Paris\n"
"- [ ] Berlin\n"
"- [ ] Madrid\n"
"\n"
"Q: The Sun is a star.\n"
"- [x] True\n"
"- [ ] False\n"
"\n"
"- Start a card with \"Q: \" and write the question on that line.\n"
"- Put each answer on its own line: \"- [ ] text\" for a wrong\n"
"  answer and \"- [x] text\" for the right answer.\n"
"- A card needs 2 to 4 answers with exactly one [x].\n"
"- Two answers \"True\" and \"False\" make a True/False card.\n"
"- Lines under the question or an answer are joined to it with a\n"
"  space. Use that for long questions or answers.\n"
"- Put a blank line between cards. Bad cards are skipped.\n"
"- \"# Title\" at the top sets the deck name. Without it, the file\n"
"  name is the deck name.\n"
"- Text may use **bold** and *italic* markdown.\n"
"\n"
"MATH (LaTeX)\n"
"------------\n"
"Wrap math in $ signs, for example:\n"
"\n"
"  $x^2 + y^2 = r^2$\n"
"  $\\frac{1}{2} + \\frac{1}{3} = \\frac{5}{6}$\n"
"  $\\sqrt{a^2 + b^2}$\n"
"  $H_2O$, $E = mc^2$, $\\alpha + \\beta = \\pi$\n"
"\n"
"Supported inside $...$: ^ and _ scripts, \\frac{a}{b}, \\sqrt{x},\n"
"\\left( \\right), \\text{...}, and these symbols and Greek letters:\n"
"\\times \\div \\pm \\le \\ge \\ne \\approx \\equiv \\to \\infty\n"
"\\pi \\alpha \\beta \\gamma \\delta \\epsilon \\theta \\lambda \\mu\n"
"\\rho \\sigma \\tau \\phi \\omega \\Delta \\Sigma \\Omega \\sum\n"
"\\int \\in \\partial \\cdot \\ldots\n"
"\n"
"PROGRESS\n"
"--------\n"
"Answers, seen cards and the best test score are saved per deck in\n"
"this folder. Use \"Reset progress\" on a deck page to clear them.\n"
"Tap the Home button to leave the app.\n";

static const char SAMPLE_TEXT[] =
"# Sample Deck\n"
"\n"
"Q: What is the capital of France?\n"
"- [ ] London\n"
"- [x] Paris\n"
"- [ ] Berlin\n"
"- [ ] Madrid\n"
"\n"
"Q: The Sun is a star.\n"
"- [x] True\n"
"- [ ] False\n"
"\n"
"Q: Which formula gives the area of a circle?\n"
"- [ ] $2 \\pi r$\n"
"- [x] $\\pi r^2$\n"
"- [ ] $\\frac{4}{3} \\pi r^3$\n"
"- [ ] $2 \\pi r^2$\n"
"\n"
"Q: Solve $x^2 = 9$ for $x > 0$.\n"
"- [x] $x = 3$\n"
"- [ ] $x = 2$\n"
"- [ ] $x = 9$\n"
"- [ ] $x = 6$\n"
"\n"
"Q: $\\frac{1}{2} + \\frac{1}{3} = \\frac{2}{5}$\n"
"- [ ] True\n"
"- [x] False\n"
"\n"
"Q: What is $\\sqrt{16}$?\n"
"- [ ] $2$\n"
"- [x] $4$\n"
"- [ ] $8$\n"
"- [ ] $256$\n"
"\n"
"Q: The derivative of $x^2$ is $2x$.\n"
"- [x] True\n"
"- [ ] False\n"
"\n"
"Q: Which value is $\\sin(90^\\circ)$?\n"
"- [ ] $0$\n"
"- [ ] $\\frac{1}{2}$\n"
"- [x] $1$\n"
"- [ ] $\\infty$\n";

const char *deck_howto_text(void) { return HOWTO_TEXT; }
const char *deck_sample_text(void) { return SAMPLE_TEXT; }
