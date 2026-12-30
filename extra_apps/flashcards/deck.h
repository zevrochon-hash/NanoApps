/*
 * deck.h - deck file format for Flash Cards. A deck is a markdown file in
 * /Data/FlashCards (or a subfolder). See deck_howto_text() for the format.
 */
#ifndef FC_DECK_H
#define FC_DECK_H

#include <stdint.h>

#define FC_DATA_DIR       "/Data/FlashCards"
#define FC_PROGRESS_PATH  FC_DATA_DIR "/.progress"
#define FC_HOWTO_PATH     FC_DATA_DIR "/HOWTO.txt"
#define FC_SAMPLE_PATH    FC_DATA_DIR "/Sample Deck.md"

#define FC_MAX_FILE       16384
#define FC_MAX_CARDS      80
#define FC_MAX_Q          140
#define FC_MAX_OPT        72
#define FC_MAX_OPTS       4
#define FC_TITLE_LEN      48
#define FC_PATH_LEN       160
#define FC_NAME_LEN       64

#define FC_ERR_NONE       0
#define FC_ERR_NO_CARDS   1
#define FC_ERR_TOO_BIG    2
#define FC_ERR_UNREADABLE 3

typedef struct {
    uint8_t correct;                 /* index of the right option */
    uint8_t n_opts;                  /* 2..4 */
    uint8_t is_tf;                   /* two options True and False */
    char q[FC_MAX_Q + 1];
    char opt[FC_MAX_OPTS][FC_MAX_OPT + 1];
} FcCard;

typedef struct {
    char title[FC_TITLE_LEN];
    uint8_t error;                   /* FC_ERR_* */
    int n_cards;
    int skipped;                     /* cards with a format error */
    FcCard cards[FC_MAX_CARDS];
} FcDeck;

/* Build "out" = FC_DATA_DIR "/" rel_path. Returns 0 if it does not fit. */
int deck_path(char *out, int cap, const char *rel_path);

/* Parse deck text in place (newlines are overwritten). fallback_title names
   the deck when the file has no "# Title" line. */
void deck_parse(FcDeck *d, char *text, int size, const char *fallback_title);

/* Read and parse rel_path (relative to FC_DATA_DIR) into d. */
void deck_load(FcDeck *d, const char *rel_path);

/* The text written to HOWTO.txt on the device (also in FORMAT.md). */
const char *deck_howto_text(void);

/* The sample deck written on first run. */
const char *deck_sample_text(void);

#endif /* FC_DECK_H */
