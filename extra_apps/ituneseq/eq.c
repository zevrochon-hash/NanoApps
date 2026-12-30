/*
 * eq.c - iTunes EQ (fan clone): equalizer state, presets, MY EQ curve,
 * eq.txt import, save file and touch handling. Pure integer code.
 *
 * The screen follows the iTunes Equalizer window: an ON box, a preset
 * selector with < > arrows, a preamp slider and ten band sliders from 32 Hz
 * to 16 kHz, each -12 .. +12 dB. Dragging any knob while a preset is
 * selected copies that preset into MY EQ and edits it there.
 */
#include "hb_sdk.h"
#include "eq.h"
#include "dsp.h"

EqState g_eq;

const char *const TRACK_NAMES[EQ_TRACKS] = { "GROOVE", "CHILL" };

/* Original preset curves (preamp + 10 band gains in dB). */
static const Preset PRESETS[PRESET_MY] = {
    { "FLAT",            0, {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 } },
    { "ROCK",           -2, {  5,  4,  2,  0, -1,  0,  1,  3,  4,  5 } },
    { "POP",            -1, { -1,  1,  2,  3,  2,  1,  0,  0,  1,  2 } },
    { "JAZZ",           -1, {  3,  2,  1,  1,  0, -1, -1,  0,  1,  2 } },
    { "CLASSICAL",       0, {  4,  3,  2,  1,  0, -1,  0,  1,  2,  3 } },
    { "DANCE",          -2, {  6,  5,  3,  1,  0,  1,  2,  4,  5,  4 } },
    { "HIP-HOP",        -3, {  7,  5,  2,  1, -1,  1,  1,  2,  3,  2 } },
    { "ELECTRONIC",     -2, {  5,  4,  1,  0, -2,  1,  1,  4,  5,  5 } },
    { "ACOUSTIC",       -1, {  3,  2,  1,  1,  1,  1,  2,  2,  3,  2 } },
    { "LOUDNESS",       -4, {  6,  5,  2,  0, -1,  0,  1,  4,  6,  3 } },
    { "BASS BOOSTER",   -3, {  8,  7,  6,  4,  2,  0,  0,  0,  0,  0 } },
    { "TREBLE BOOSTER", -2, {  0,  0,  0,  0,  0,  1,  3,  5,  7,  8 } },
    { "VOCAL BOOSTER",  -3, {  0,  1,  2,  4,  5,  5,  4,  2,  1,  0 } },
    { "SPOKEN WORD",    -3, { -2, -1,  1,  3,  5,  5,  4,  2,  0, -1 } },
};

static void zero_mem(void *p, int n)
{
    uint8_t *b = (uint8_t *)p;
    for (int i = 0; i < n; i++) b[i] = 0;
}

static void copy_dB(int8_t *dst, const int8_t *src, int n)
{
    for (int i = 0; i < n; i++) dst[i] = src[i];
}

const Preset *preset_get(int id)
{
    if (id < 0 || id >= PRESET_MY) return &PRESETS[PRESET_FLAT];
    return &PRESETS[id];
}

int preset_count(void)
{
    return PRESET_MY + 1 + (g_eq.imp_ok ? 1 : 0);
}

int preset_id_at(int slot)
{
    int n = preset_count();
    if (slot < 0) return 0;
    if (slot >= n) return n - 1;
    return slot;
}

const char *preset_name(int id)
{
    if (id == PRESET_MY) return "MY EQ";
    if (id == PRESET_IMPORT) return "IMPORTED";
    return PRESETS[id].name;
}

const char *track_name(int t)
{
    if (t < 0 || t >= EQ_TRACKS) t = 0;
    return TRACK_NAMES[t];
}

/* Load the current curve (pre/band) from preset id MY, IMPORT or a built-in. */
static void apply_curve(int id)
{
    if (id == PRESET_MY) {
        g_eq.pre = g_eq.my_pre;
        copy_dB(g_eq.band, g_eq.my_band, EQ_BANDS);
    } else if (id == PRESET_IMPORT && g_eq.imp_ok) {
        g_eq.pre = g_eq.imp_pre;
        copy_dB(g_eq.band, g_eq.imp_band, EQ_BANDS);
    } else {
        const Preset *p = preset_get(id);
        g_eq.pre = p->pre;
        copy_dB(g_eq.band, p->band, EQ_BANDS);
    }
}

int eq_value(int col)
{
    if (col <= 0) return (int)g_eq.pre;
    if (col > EQ_BANDS) return 0;
    return (int)g_eq.band[col - 1];
}

/* Set slider `col` (0 = preamp, 1..10 = bands) to db. Returns 1 if it
   changed. A change to a non-MY preset first copies that curve into MY EQ. */
int eq_set_value(int col, int db)
{
    if (col < 0 || col > EQ_BANDS) return 0;
    if (db < -12) db = -12;
    if (db > 12) db = 12;
    if (eq_value(col) == db) return 0;
    if (g_eq.preset != PRESET_MY) {
        g_eq.my_pre = g_eq.pre;
        copy_dB(g_eq.my_band, g_eq.band, EQ_BANDS);
        g_eq.preset = PRESET_MY;
    }
    if (col == 0) {
        g_eq.my_pre = (int8_t)db;
        g_eq.pre = (int8_t)db;
    } else {
        g_eq.my_band[col - 1] = (int8_t)db;
        g_eq.band[col - 1] = (int8_t)db;
    }
    return 1;
}

void eq_cycle_preset(int dir)
{
    int n = preset_count();
    int slot = g_eq.preset;
    if (slot < 0 || slot >= n) slot = 0;
    slot += dir;
    if (slot < 0) slot = n - 1;
    else if (slot >= n) slot = 0;
    g_eq.preset = slot;
    apply_curve(slot);
    eq_save();
}

/* ---------- eq.txt import ----------
   Eleven whole-dB numbers separated by spaces or newlines:
   preamp then 32, 64, 125, 250, 500, 1K, 2K, 4K, 8K, 16K, each -12..12. */
static int is_space(char ch)
{
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}

int eq_test_parse_import(const char *text, int len, int8_t *pre, int8_t *band)
{
    int i = 0, n = 0;
    int vals[1 + EQ_BANDS];
    if (!text || len <= 0) return 0;
    while (n < 1 + EQ_BANDS) {
        while (i < len && is_space(text[i])) i++;
        if (i >= len) return 0;
        int sign = 1;
        if (text[i] == '+') i++;
        else if (text[i] == '-') { sign = -1; i++; }
        if (i >= len || text[i] < '0' || text[i] > '9') return 0;
        int v = 0, digits = 0;
        while (i < len && text[i] >= '0' && text[i] <= '9') {
            if (digits < 3) v = v * 10 + (text[i] - '0');
            digits++;
            i++;
        }
        if (digits > 2) return 0;
        v *= sign;
        if (v < -12 || v > 12) return 0;
        vals[n++] = v;
    }
    while (i < len && is_space(text[i])) i++;
    if (i != len) return 0;
    *pre = (int8_t)vals[0];
    for (int k = 0; k < EQ_BANDS; k++) band[k] = (int8_t)vals[1 + k];
    return 1;
}

static void load_import(void)
{
    char buf[IMPORT_MAX];
    uint32_t sz = hb_fs_size(IMPORT_PATH);
    if (sz == 0 || sz > IMPORT_MAX) return;
    uint32_t r = hb_fs_read(IMPORT_PATH, buf, IMPORT_MAX);
    if (r == 0 || r > IMPORT_MAX) return;
    int8_t pre, band[EQ_BANDS];
    if (eq_test_parse_import(buf, (int)r, &pre, band)) {
        g_eq.imp_pre = pre;
        copy_dB(g_eq.imp_band, band, EQ_BANDS);
        g_eq.imp_ok = 1;
    }
}

/* ---------- save file ----------
   17 bytes: 'E' 'Q' 1, preset, flags (bit0 on, bit1 track), my_pre,
   10 my_band, checksum. */
static uint8_t save_checksum(const uint8_t *b)
{
    uint8_t s = 0x5au;
    for (int i = 0; i < SAVE_BYTES - 1; i++)
        s = (uint8_t)((s + (uint8_t)(b[i] ^ (uint8_t)(i * 29))) * 5u + 11u);
    return s;
}

void eq_save(void)
{
    uint8_t b[SAVE_BYTES];
    b[0] = 'E';
    b[1] = 'Q';
    b[2] = 1;
    b[3] = (uint8_t)g_eq.preset;
    b[4] = (uint8_t)((g_eq.on ? 1 : 0) | ((g_eq.track & 1) << 1));
    b[5] = (uint8_t)g_eq.my_pre;
    for (int i = 0; i < EQ_BANDS; i++) b[6 + i] = (uint8_t)g_eq.my_band[i];
    b[SAVE_BYTES - 1] = save_checksum(b);
    hb_fs_write(SAVE_PATH, b, SAVE_BYTES);
}

static void load_save(void)
{
    uint8_t b[SAVE_BYTES];
    if (hb_fs_size(SAVE_PATH) != SAVE_BYTES) return;
    if (hb_fs_read(SAVE_PATH, b, SAVE_BYTES) != SAVE_BYTES) return;
    if (b[0] != 'E' || b[1] != 'Q' || b[2] != 1) return;
    if (b[SAVE_BYTES - 1] != save_checksum(b)) return;
    int id = (int)b[3];
    if (id > PRESET_IMPORT) return;
    int pre = (int)(int8_t)b[5];
    if (pre < -12 || pre > 12) return;
    int8_t mb[EQ_BANDS];
    for (int i = 0; i < EQ_BANDS; i++) {
        int v = (int)(int8_t)b[6 + i];
        if (v < -12 || v > 12) return;
        mb[i] = (int8_t)v;
    }
    int tr = (int)((b[4] >> 1) & 1);
    if (tr >= EQ_TRACKS) tr = 0;
    g_eq.on = (int)(b[4] & 1);
    g_eq.track = tr;
    g_eq.my_pre = (int8_t)pre;
    copy_dB(g_eq.my_band, mb, EQ_BANDS);
    if (id == PRESET_IMPORT && !g_eq.imp_ok) id = PRESET_MY;
    g_eq.preset = id;
}

void eq_init(void)
{
    zero_mem(&g_eq, (int)sizeof g_eq);
    g_eq.preset = PRESET_FLAT;
    g_eq.on = 1;
    g_eq.track = 0;
    g_eq.playing = 1;
    g_eq.drag_col = -1;
    eq_test_reset_touch();
    hb_fs_mkdir(DATA_DIR);
    load_import();
    load_save();
    apply_curve(g_eq.preset);
}

/* ---------- touch handling ---------- */
#define ZONE_NONE   0
#define ZONE_SLIDER 1
#define ZONE_TAP    2

static int s_down, s_zone, s_px, s_py, s_slider, s_changed;

void eq_test_reset_touch(void)
{
    s_down = 0;
    s_zone = ZONE_NONE;
    s_px = s_py = 0;
    s_slider = 0;
    s_changed = 0;
}

/* Slider columns: centers 37 + 19*col (col 0 = preamp, 1..10 = 32..16K). */
static int slider_col(int x, int y)
{
    if (y < 90 || y > 350) return -1;
    if (x < 24 || x > 238) return -1;
    int col = (x - 28) / 19;
    if (col < 0) col = 0;
    if (col > EQ_BANDS) col = EQ_BANDS;
    int cx = 37 + 19 * col;
    if (x < cx - 11 || x > cx + 11) return -1;
    return col;
}

static int db_from_y(int y)
{
    int raw = 220 - y;
    int db = raw >= 0 ? (raw + 4) / 10 : -((-raw + 4) / 10);
    if (db < -12) db = -12;
    if (db > 12) db = 12;
    return db;
}

static void tap_at(int x, int y)
{
    if (y >= 24 && y <= 58) {
        if (x >= 4 && x <= 56) { g_eq.on = !g_eq.on; eq_save(); return; }
        if (x >= 60 && x <= 90) { eq_cycle_preset(-1); return; }
        if (x >= 200 && x <= 230) { eq_cycle_preset(1); return; }
        if (x > 90 && x < 200) { eq_cycle_preset(1); return; }
    }
    if (y >= 366 && y <= 398) {
        if (x >= 6 && x <= 152) {
            g_eq.track = (g_eq.track + 1) % EQ_TRACKS;
            eq_save();
            return;
        }
        if (x >= 154 && x <= 234) {
            g_eq.playing = !g_eq.playing;
            eq_save();
            return;
        }
    }
}

void eq_touch(int down, int x, int y)
{
    if (down) {
        if (!s_down) {
            s_down = 1;
            int col = slider_col(x, y);
            if (col >= 0) {
                s_zone = ZONE_SLIDER;
                s_slider = col;
                s_changed = 0;
                g_eq.drag_col = col;
                if (eq_set_value(col, db_from_y(y))) s_changed = 1;
            } else {
                s_zone = ZONE_TAP;
                s_px = x;
                s_py = y;
            }
        } else if (s_zone == ZONE_SLIDER) {
            if (eq_set_value(s_slider, db_from_y(y))) s_changed = 1;
        } else if (s_zone == ZONE_TAP) {
            int dx = x - s_px, dy = y - s_py;
            if (dx > 10 || dx < -10 || dy > 10 || dy < -10) s_zone = ZONE_NONE;
        }
    } else if (s_down) {
        s_down = 0;
        if (s_zone == ZONE_SLIDER) {
            if (s_changed) eq_save();
            g_eq.drag_col = -1;
        } else if (s_zone == ZONE_TAP) {
            tap_at(s_px, s_py);
        }
        s_zone = ZONE_NONE;
    }
}

#ifdef EQ_TEST
int eq_test_slot_of(int id)
{
    int n = preset_count();
    if (id < 0 || id >= n) return -1;
    return id;
}
#endif
