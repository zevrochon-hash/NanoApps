/*
 * progress.h - per-deck progress for Flash Cards. Stored in
 * /Data/FlashCards/.progress, keyed by a hash of the deck path.
 */
#ifndef FC_PROGRESS_H
#define FC_PROGRESS_H

#include <stdint.h>
#include "deck.h"

#define FC_MAX_PDECKS 32

typedef struct {
    uint32_t hash;
    uint16_t n_cards;
    uint16_t tests;
    uint16_t best_score;
    uint16_t best_total;
    uint8_t correct[FC_MAX_CARDS];
    uint8_t wrong[FC_MAX_CARDS];
} FcProgressDeck;

/* Load the progress file; bad files are ignored. */
void progress_init(void);

/* FNV-1a hash of a deck path relative to FC_DATA_DIR. */
uint32_t progress_hash(const char *rel_path);

/* Record for a deck of n_cards cards, or NULL. Does not create. */
FcProgressDeck *progress_find(uint32_t hash, int n_cards);

/* True if any record exists for this deck, even one saved for another
   card count (a stale record that Reset progress can clear). */
int progress_has(uint32_t hash);

/* Record for a deck, created (or reset) if missing or its size changed. */
FcProgressDeck *progress_get(uint32_t hash, int n_cards);

/* Count cards answered at least once. */
int progress_seen(const FcProgressDeck *rec);

/* Add one answer to a card and save the file. */
void progress_note_answer(FcProgressDeck *rec, int card, int right);

/* Remove a deck's record and save. */
void progress_reset(uint32_t hash);

/* Write the progress file. */
void progress_save(void);

#endif /* FC_PROGRESS_H */
