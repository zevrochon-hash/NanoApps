/*
 * song.c - the riffs, the song state and the save file.
 *
 * All riffs are original and stay on the white keys (A minor / C major), so
 * any mix of riffs and tracks sounds consonant.
 */
#include "song.h"
#include "hb_sdk.h"

const uint16_t GB_BPM[NUM_TEMPOS] = { 100, 125, 150 };

/* Loop frames at 22050 Hz. Each is an exact number of mixer milliseconds at
   44100 (and a multiple of 441 frames), so the loop join never drifts. */
const uint32_t GB_LOOP_FRAMES[NUM_TEMPOS] = { 52920u, 42336u, 35280u };

const ChordDef GB_CHORDS[NUM_CHORDS] = {
    { "AM", { 57, 60, 64 } },   /* A3  C4  E4 */
    { "F",  { 53, 57, 60 } },   /* F3  A3  C4 */
    { "C",  { 48, 52, 55 } },   /* C3  E3  G3 */
    { "G",  { 55, 59, 62 } },   /* G3  B3  D4 */
    { "DM", { 50, 53, 57 } },   /* D3  F3  A3 */
    { "EM", { 52, 55, 59 } },   /* E3  G3  B3 */
};

static const char *const DRUM_TAG[4] = { "KK", "SN", "HH", "CP" };

const TrackDef GB_TRACKS[NUM_TRACKS] = {
    { "DRUMS", {
        { "BOOM", { 0,2,2,2, 1,2,2,0, 2,2,0,2, 1,2,2,2 }, 0x54d5u },
        { "FUNK", { 0,2,1,2, 3,0,2,2, 0,2,2,0, 1,2,3,2 }, 0xfb7fu },
        { "HALF", { 0,2,2,2, 2,2,2,2, 1,2,0,2, 2,2,3,2 }, 0x5555u },
    } },
    { "BASS", {
        { "WALK", { 33,33,45,33, 41,41,48,41, 36,36,48,36, 43,43,50,43 }, 0x5d5du },
        { "OCTA", { 33,45,33,45, 41,53,41,53, 36,48,36,48, 43,55,43,55 }, 0xffffu },
        { "LONG", { 33,33,33,33, 41,41,41,41, 36,36,36,36, 43,43,43,43 }, 0x1111u },
    } },
    { "CHORDS", {
        { "STAB", { 0,0,0,0, 1,1,1,1, 2,2,2,2, 3,3,3,3 }, 0x4445u },
        { "PADS", { 0,0,0,0, 4,4,4,4, 1,1,1,1, 5,5,5,5 }, 0x1111u },
        { "SKIP", { 2,2,2,2, 0,0,0,0, 1,1,1,1, 3,3,3,3 }, 0x9999u },
    } },
    { "LEAD", {
        { "TUNE", { 69,72,76,74, 72,69,67,69, 72,76,79,76, 74,72,71,69 }, 0x5555u },
        { "ARP",  { 69,72,76,72, 69,72,76,72, 65,69,72,69, 65,69,72,69 }, 0xffffu },
        { "RIFF", { 76,76,74,76, 67,69,76,74, 72,72,71,72, 74,76,74,71 }, 0xdb6bu },
    } },
};

void song_default(Song *s)
{
    s->tempo = 1;                       /* 125 BPM */
    for (int t = 0; t < NUM_TRACKS; t++) {
        s->phrase[t] = 0;
        s->on[t] = GB_TRACKS[t].ph[0].mask;
    }
}

int song_valid(const Song *s)
{
    if (s->tempo >= NUM_TEMPOS) return 0;
    for (int t = 0; t < NUM_TRACKS; t++)
        if (s->phrase[t] >= NUM_PHRASES) return 0;
    return 1;
}

void song_toggle(Song *s, int track, int step)
{
    if (track < 0 || track >= NUM_TRACKS || step < 0 || step >= STEPS) return;
    s->on[track] ^= (uint16_t)(1u << step);
}

void song_cycle_phrase(Song *s, int track)
{
    if (track < 0 || track >= NUM_TRACKS) return;
    int p = (s->phrase[track] + 1) % NUM_PHRASES;
    s->phrase[track] = (uint8_t)p;
    s->on[track] = GB_TRACKS[track].ph[p].mask;
}

void song_cycle_tempo(Song *s)
{
    s->tempo = (uint8_t)((s->tempo + 1) % NUM_TEMPOS);
}

/* Only used for the white-key notes 24..96, so the octave fits one digit. */
void song_midi_name(int midi, char out[4])
{
    static const char NAME[12] = { 'C', '?', 'D', '?', 'E', 'F', '?', 'G', '?', 'A', '?', 'B' };
    int pc = midi % 12;
    if (pc < 0) pc += 12;
    out[0] = NAME[pc];
    out[1] = (char)('0' + midi / 12 - 1);
    out[2] = 0;
}

void song_cell_label(int track, int phrase, int step, char out[6])
{
    if (track < 0 || track >= NUM_TRACKS || phrase < 0 || phrase >= NUM_PHRASES ||
        step < 0 || step >= STEPS) {
        out[0] = 0;
        return;
    }
    uint8_t v = GB_TRACKS[track].ph[phrase].note[step];
    out[0] = 0;
    if (track == TR_DRUM) {
        const char *d = DRUM_TAG[v & 3u];
        int i = 0;
        while (d[i] && i < 5) { out[i] = d[i]; i++; }
        out[i] = 0;
    } else if (track == TR_CHORD) {
        const char *d = GB_CHORDS[v % NUM_CHORDS].name;
        int i = 0;
        while (d[i] && i < 5) { out[i] = d[i]; i++; }
        out[i] = 0;
    } else {
        song_midi_name(v, out);
    }
}

uint8_t song_checksum(const uint8_t *b, int n)
{
    uint8_t cs = 0x5au;
    for (int i = 0; i < n; i++) cs = (uint8_t)(((cs + (uint8_t)(b[i] ^ (uint8_t)(i * 17))) * 3u) + 7u);
    return cs;
}

int song_save(const Song *s)
{
    uint8_t b[GB_SAVE_BYTES];
    if (!song_valid(s)) return 0;
    b[0] = 0x47u;                       /* 'G' */
    b[1] = 1u;                          /* format version */
    b[2] = s->tempo;
    for (int t = 0; t < NUM_TRACKS; t++) b[3 + t] = s->phrase[t];
    for (int t = 0; t < NUM_TRACKS; t++) {
        b[7 + t * 2] = (uint8_t)(s->on[t] & 0xffu);
        b[8 + t * 2] = (uint8_t)(s->on[t] >> 8);
    }
    b[15] = song_checksum(b, 15);
    hb_fs_mkdir(GB_DATA_DIR);
    return hb_fs_write(GB_SAVE_PATH, b, GB_SAVE_BYTES) ? 1 : 0;
}

int song_load(Song *s)
{
    uint8_t b[GB_SAVE_BYTES];
    if (hb_fs_size(GB_SAVE_PATH) != GB_SAVE_BYTES) return 0;
    if (hb_fs_read(GB_SAVE_PATH, b, GB_SAVE_BYTES) != GB_SAVE_BYTES) return 0;
    if (b[0] != 0x47u || b[1] != 1u) return 0;
    if (song_checksum(b, 15) != b[15]) return 0;
    if (b[2] >= NUM_TEMPOS) return 0;
    for (int t = 0; t < NUM_TRACKS; t++)
        if (b[3 + t] >= NUM_PHRASES) return 0;
    s->tempo = b[2];
    for (int t = 0; t < NUM_TRACKS; t++) s->phrase[t] = b[3 + t];
    for (int t = 0; t < NUM_TRACKS; t++)
        s->on[t] = (uint16_t)(b[7 + t * 2] | ((uint16_t)b[8 + t * 2] << 8));
    return 1;
}
