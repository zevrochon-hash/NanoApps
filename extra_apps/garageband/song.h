/*
 * Garage Band (fan clone for NanoApps, iPod nano 7) - song data and save file.
 * Original code, riffs and sounds; not a copy of any existing app.
 */
#ifndef GB_SONG_H
#define GB_SONG_H

#include <stdint.h>

#define GB_FB_W 240
#define GB_FB_H 432

#define STEPS 16            /* steps in the loop (two bars of 8) */
#define PAGE_STEPS 8        /* steps shown on one bar tab */
#define NUM_TRACKS 4
#define NUM_PHRASES 3       /* riffs per track */
#define NUM_TEMPOS 3
#define NUM_CHORDS 6

#define GB_DATA_DIR "/Data/GarageBand"
#define GB_SAVE_PATH GB_DATA_DIR "/save"
#define GB_SAVE_BYTES 16

/* 100 BPM, 16 steps at 22050 Hz stereo 16-bit: the longest loop */
#define GB_MAX_LOOP_FRAMES 52920u

enum { TR_DRUM = 0, TR_BASS, TR_CHORD, TR_LEAD };

/* drum sounds (value stored in a drum phrase step) */
enum { DR_KICK = 0, DR_SNARE, DR_HAT, DR_CLAP };

typedef struct {
    const char *name;       /* short cell label, e.g. "AM" */
    uint8_t n[3];           /* three midi notes */
} ChordDef;

typedef struct {
    const char *name;       /* short riff name shown on the track label */
    uint8_t note[STEPS];    /* drum id, chord id or midi note per step */
    uint16_t mask;          /* steps that sound when the riff is picked */
} PhraseDef;

typedef struct {
    const char *name;
    PhraseDef ph[NUM_PHRASES];
} TrackDef;

typedef struct {
    uint8_t tempo;              /* index into GB_BPM */
    uint8_t phrase[NUM_TRACKS]; /* riff picked for each track */
    uint16_t on[NUM_TRACKS];    /* bit per step: 1 = sounds */
} Song;

extern const ChordDef GB_CHORDS[NUM_CHORDS];
extern const TrackDef GB_TRACKS[NUM_TRACKS];
extern const uint16_t GB_BPM[NUM_TEMPOS];
extern const uint32_t GB_LOOP_FRAMES[NUM_TEMPOS];

void song_default(Song *s);
int song_valid(const Song *s);
void song_toggle(Song *s, int track, int step);
void song_cycle_phrase(Song *s, int track);
void song_cycle_tempo(Song *s);

/* midi note name, e.g. 33 -> "A1" (only the white keys are used) */
void song_midi_name(int midi, char out[4]);
/* label drawn on a cell: "KK" (drum), "AM" (chord) or "A1" (note) */
void song_cell_label(int track, int phrase, int step, char out[6]);

uint8_t song_checksum(const uint8_t *buf, int n);
int song_save(const Song *s);
int song_load(Song *s);     /* 1 = loaded; on failure *s is not touched */

#endif /* GB_SONG_H */
