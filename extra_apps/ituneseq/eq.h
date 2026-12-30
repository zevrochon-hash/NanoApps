#ifndef EQ_H
#define EQ_H

#include <stdint.h>

#define SCREEN_W     240
#define SCREEN_H     432
#define EQ_BANDS     10
#define EQ_TRACKS    2

#define DATA_DIR     "/Data/iTunesEQ"
#define SAVE_PATH    DATA_DIR "/save"
#define IMPORT_PATH  DATA_DIR "/eq.txt"
#define SAVE_BYTES   17
#define IMPORT_MAX   160

/* preset ids: 0..13 built in, then MY EQ, then the optional imported curve */
enum {
    PRESET_FLAT = 0,
    PRESET_ROCK,
    PRESET_POP,
    PRESET_JAZZ,
    PRESET_CLASSICAL,
    PRESET_DANCE,
    PRESET_HIPHOP,
    PRESET_ELECTRONIC,
    PRESET_ACOUSTIC,
    PRESET_LOUDNESS,
    PRESET_BASS,
    PRESET_TREBLE,
    PRESET_VOCAL,
    PRESET_SPOKEN,
    PRESET_MY,
    PRESET_IMPORT,
    PRESET_NONE = PRESET_MY          /* number of built-in slots */
};

typedef struct {
    const char *name;
    int8_t pre;
    int8_t band[EQ_BANDS];
} Preset;

typedef struct {
    int preset;                      /* current preset id */
    int on;                          /* equalizer active */
    int track;                       /* demo track 0..EQ_TRACKS-1 */
    int playing;                     /* 1 = demo song should sound */
    int8_t pre;                      /* current preamp, dB -12..+12 */
    int8_t band[EQ_BANDS];           /* current band gains, dB -12..+12 */
    int8_t my_pre;                   /* saved MY EQ curve */
    int8_t my_band[EQ_BANDS];
    int8_t imp_pre;                  /* imported curve from eq.txt */
    int8_t imp_band[EQ_BANDS];
    int imp_ok;                      /* 1 = eq.txt loaded and valid */
    int drag_col;                    /* -1 none, 0 preamp, 1..10 bands */
} EqState;

extern EqState g_eq;

const Preset *preset_get(int id);
int preset_count(void);              /* built-in + MY EQ (+ IMPORT if loaded) */
int preset_id_at(int slot);
const char *preset_name(int id);
const char *track_name(int t);

void eq_init(void);
void eq_touch(int down, int x, int y);
void eq_save(void);
void eq_cycle_preset(int dir);
int  eq_value(int col);
int  eq_set_value(int col, int db);
void eq_test_reset_touch(void);

#ifdef EQ_TEST
int eq_test_parse_import(const char *text, int len, int8_t *pre, int8_t *band);
int eq_test_slot_of(int id);
#endif

#endif /* EQ_H */
