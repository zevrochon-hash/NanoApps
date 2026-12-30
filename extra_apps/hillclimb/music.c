/*
 * music.c - short looping tune for Hill Climb (fan clone).
 *
 * The SDK's hb_audio_play_wav_main() holds one sound at a time, so the music
 * cannot go through it: it would clobber (or be clobbered by) the game sound
 * effects. The OS sound pool mixes voices, and a voice takes a plain PCM
 * buffer in a descriptor. descriptor+0x54 is a "next" pointer: when the voice
 * reaches the end of its buffer, the audio task re-arms the voice from that
 * descriptor itself. Pointed at the same descriptor, the voice loops the
 * buffer with no gap (same method as the Balatro and Office Jerk apps).
 *
 * The tune is a hoedown-style loop made from scratch in C at launch into a
 * static buffer, so the package carries no audio data. It plays on one looped
 * voice during a run: music_play() at run start, music_stop() at run end.
 *
 * Stopping: the loop link is cut, the part of the buffer the voice has not
 * reached yet is faded to zero, and the voice is told to count out early
 * (voice+0x48 is its remaining-sample counter). That changes the buffer, so
 * once the voice has let go (music_tick) the tune is built again for the next
 * run. Leaving the app: each frame checks the Home button, and
 * prepare_unload() holds a new launch until the voice has let go of the
 * descriptor.
 */
#include "hb_sdk.h"
#include "hb_shared.h"
#include "music.h"

/* ---- OS sound-pool voice (retailos 1.1.2, see apps/entrain) ---- */
#define SFX_CTOR_ADDR        (0x08417efcu | 1u)
#define SFX_PLAYER_INST_ADDR (0x08417eb8u | 1u)
#define SFX_PLAYER_PLAY_ADDR (0x0841828cu | 1u)

#define SFX_OFF_BUF_A    0x04
#define SFX_OFF_BUF_B    0x08
#define SFX_OFF_BUF_LEN  0x0C
#define SFX_OFF_TYPE     0x10
#define SFX_OFF_RATE     0x14
#define SFX_OFF_CHANNELS 0x18
#define SFX_OFF_BITS     0x1C
#define SFX_OFF_VOLUME   0x24
#define SFX_OFF_DURATION 0x34
#define SFX_OFF_TRIM_LO  0x38
#define SFX_OFF_TRIM_HI  0x3C
#define SFX_OFF_VOICE    0x48
#define SFX_OFF_PLAYMODE 0x51
#define SFX_OFF_FLAGS    0x52
#define SFX_OFF_NEXT     0x54
#define SFX_OFF_PLAYING  0x64

/* ---- tune layout: 4 bars of 2 beats, 32 sixteenth notes at 120 ms ---- */
#define MUSIC_RATE        22050u
#define STEPS             32
#define STEP_FRAMES       2646u                   /* 0.12 s, 16th at 125 BPM */
#define MUSIC_FRAMES      (STEPS * STEP_FRAMES)   /* 84672 frames */
#define MUSIC_LOOP_MS     3840u                   /* MUSIC_FRAMES at MUSIC_RATE */
#define MUSIC_VOLUME      0x2200u                 /* under the sound effects */
#define MUSIC_SAFETY_MS   250u
#define MUSIC_FADE_MS     80u
#define MUSIC_TAIL_MS     120u
#define MUSIC_STOP_LIMIT  5000u                   /* ms: give up waiting for the voice */

#define FRAMES_OF_MS(ms)  ((MUSIC_RATE * (uint32_t)(ms)) / 1000u)
#define SAFETY_FRAMES     FRAMES_OF_MS(MUSIC_SAFETY_MS)
#define FADE_FRAMES       FRAMES_OF_MS(MUSIC_FADE_MS)
#define TAIL_FRAMES       FRAMES_OF_MS(MUSIC_TAIL_MS)

enum { M_OFF = 0, M_RUNNING, M_STOPPING, M_DONE };

static int16_t s_pcm[MUSIC_FRAMES * 2u] __attribute__((aligned(4)));
static uint8_t s_desc[0x80] __attribute__((aligned(8)));
static int s_state;
static int s_want_start;      /* play as soon as the voice is free */
static int s_dirty;           /* buffer tail was faded: build the tune again */
static int s_attached;
static int s_rebuilds;
static uint32_t s_rate;
static uint32_t s_start_ms;
static uint32_t s_stop_ms;
static uint32_t s_clipped;

/* ---- voice bridge (host tests swap the OS calls for a simulator) ---- */
#ifdef HC_TEST
extern void     hc_host_voice_ctor(void *d);
extern int      hc_host_voice_play(void *d);
extern uint32_t hc_host_voice_fix(void *d, uint32_t frames);
extern void     hc_host_voice_cut(void *d, uint32_t frames);
extern int      hc_host_voice_busy(void *d);
#endif

static void desc_wr32(int off, uint32_t v) { *(volatile uint32_t *)(s_desc + off) = v; }
#ifndef HC_TEST
static uint32_t desc_rd32(int off) { return *(volatile uint32_t *)(s_desc + off); }
#endif

static void voice_ctor(void)
{
#ifdef HC_TEST
    hc_host_voice_ctor(s_desc);
#else
    typedef void *(*ctor_t)(void *);
    ((ctor_t)(uintptr_t)SFX_CTOR_ADDR)(s_desc);
#endif
}

static int voice_play(void)
{
#ifdef HC_TEST
    return hc_host_voice_play(s_desc);
#else
    typedef void *(*inst_t)(void);
    typedef void (*play_t)(void *, void *, void *, void *);
    void *player = ((inst_t)(uintptr_t)SFX_PLAYER_INST_ADDR)();
    if (!player) return 0;
    ((play_t)(uintptr_t)SFX_PLAYER_PLAY_ADDR)(player, s_desc, (void *)0, (void *)0);
    return 1;
#endif
}

/* After play(): learn the mixer rate off the live voice and set the first
   pass's sample count by hand (the descriptor went out with duration 0).
   Later passes read the duration music_start() writes into the descriptor. */
static uint32_t voice_fix(uint32_t frames)
{
#ifdef HC_TEST
    return hc_host_voice_fix(s_desc, frames);
#else
    uint32_t v = desc_rd32(SFX_OFF_VOICE);
    if (!v || (v & 3u)) return 0;
    uint32_t r = *(volatile uint32_t *)(uintptr_t)(v + 0x0Cu);
    if (r < 8000u || r > 192000u) return 0;
    *(volatile uint32_t *)(uintptr_t)(v + 0x48u) = frames;
    return r;
#endif
}

/* Ask the sounding voice to run out after `frames` more samples. */
static void voice_cut(uint32_t frames)
{
#ifdef HC_TEST
    hc_host_voice_cut(s_desc, frames);
#else
    uint32_t v = desc_rd32(SFX_OFF_VOICE);
    if (v && !(v & 3u)) *(volatile uint32_t *)(uintptr_t)(v + 0x48u) = frames;
#endif
}

static int voice_busy(void)
{
#ifdef HC_TEST
    return hc_host_voice_busy(s_desc);
#else
    return *(volatile uint8_t *)(s_desc + SFX_OFF_PLAYING) != 0;
#endif
}

/* Descriptor+0x34 is milliseconds; the voice turns it into samples as
   ms * mixer_rate / 1000. Return a value that converts back to exactly
   `frames`, or 0 when no whole millisecond does (the safe fallback). */
static uint32_t duration_ms(uint32_t frames, uint32_t rate)
{
    if (!rate) return 0;
    uint32_t num = frames * 1000u;
    if (num % rate) return 0;
    uint32_t ms = num / rate;
    if ((ms * rate) / 1000u != frames) return 0;
    return ms;
}

/* ---- tune data ---- */
/* Phase step per frame at 22050 Hz for MIDI notes 36..84 (f * 2^32 / 22050) */
static const uint32_t NOTE_INC[49] = {
    12740059u, 13497623u, 14300233u, 15150569u,
    16051469u, 17005939u, 18017165u, 19088521u,
    20223584u, 21426141u, 22700205u, 24050030u,
    25480119u, 26995246u, 28600467u, 30301139u,
    32102938u, 34011878u, 36034330u, 38177043u,
    40447168u, 42852281u, 45400411u, 48100060u,
    50960238u, 53990491u, 57200933u, 60602278u,
    64205876u, 68023757u, 72068660u, 76354085u,
    80894335u, 85704563u, 90800821u, 96200119u,
    101920476u, 107980983u, 114401866u, 121204555u,
    128411753u, 136047513u, 144137319u, 152708170u,
    161788671u, 171409126u, 181601643u, 192400238u,
    203840952u,
};
#define INC_OF(note) (NOTE_INC[(note) - 36])

/* Four two-beat bars: G | C | D | G */
static const uint8_t CHORDS[4][3] = {
    { 55, 59, 62 },     /* G3  B3  D4 */
    { 60, 64, 67 },     /* C4  E4  G4 */
    { 62, 66, 69 },     /* D4  F#4 A4 */
    { 55, 59, 62 },     /* G3  B3  D4 */
};
static const uint8_t PLUCK_TONE[4] = { 0, 1, 2, 1 };
/* Bass "oom-pah" on every beat: root, fifth, root, fifth ... */
static const uint8_t BASS_NOTE[8] = {
    43, 50, 48, 55, 50, 57, 43, 50,   /* G2 D3 | C3 G3 | D3 A3 | G2 D3 */
};
typedef struct { uint8_t step, note, len; } LeadEv;
static const LeadEv LEAD[] = {
    {  0, 71, 2 }, {  2, 74, 1 }, {  3, 79, 1 }, {  4, 76, 2 }, {  6, 74, 2 },
    {  8, 72, 2 }, { 10, 76, 1 }, { 11, 74, 1 }, { 12, 72, 2 }, { 14, 67, 2 },
    { 16, 69, 2 }, { 18, 74, 1 }, { 19, 78, 1 }, { 20, 81, 2 }, { 22, 78, 2 },
    { 24, 79, 2 }, { 26, 76, 1 }, { 27, 74, 1 }, { 28, 71, 1 }, { 29, 74, 1 },
    { 30, 67, 2 },
};
#define LEAD_N ((int)(sizeof LEAD / sizeof LEAD[0]))

/* Voice gains, in 1/256 of full scale */
#define G_LEAD  94
#define G_BASS  58
#define G_PLUCK 58
#define G_KICK  86
#define G_SNARE 54
#define G_HAT   20

/* Envelopes are 16-bit fractions of full scale (1.0 = 65536). */
#define ENV_1   65536
#define ENV_OFF 512

typedef struct { uint32_t ph, inc; int32_t env; int on; } Osc;

static int32_t wave_tri(uint32_t ph)
{
    uint32_t t = (ph & 0x80000000u) ? ~ph : ph;
    return (int32_t)(t >> 15) - 32768;
}

/* 25% duty square with no DC offset: mean(+22500 * 1/4 - 7500 * 3/4) = 0 */
static int32_t wave_sq(uint32_t ph)
{
    return ph < 0x40000000u ? 22500 : -7500;
}

static void put_sample(uint32_t idx, int32_t mix)
{
    int32_t out = mix >> 8;
    if (out > 30000) { out = 30000; s_clipped++; }
    else if (out < -30000) { out = -30000; s_clipped++; }
    s_pcm[idx * 2u] = (int16_t)out;
    s_pcm[idx * 2u + 1u] = (int16_t)out;
}

static void synth_build(void)
{
    Osc lead = {0, 0, 0, 0}, bass = {0, 0, 0, 0}, pluck = {0, 0, 0, 0}, kick = {0, 0, 0, 0};
    int32_t lead_left = 0, bass_left = 0;
    int32_t snare_env = 0, hat_env = 0;
    uint32_t sn_tone_ph = 0, noise = 0x2545f491u;
    int32_t hat_prev = 0;
    uint32_t idx = 0;
    s_clipped = 0;
    s_rebuilds++;

    for (int step = 0; step < STEPS; step++) {
        int seg = step >> 3;
        for (int e = 0; e < LEAD_N; e++) {
            if (LEAD[e].step == step) {
                lead.inc = INC_OF(LEAD[e].note);
                lead.ph = 0;
                lead.env = ENV_1 - (ENV_1 >> 5);   /* 240/256 */
                lead.on = 1;
                lead_left = (int32_t)LEAD[e].len * (int32_t)STEP_FRAMES - 500;
            }
        }
        if ((step & 1) == 0) {                     /* rolling eighth-note pluck */
            int tone = PLUCK_TONE[(step >> 1) & 3];
            pluck.inc = INC_OF(CHORDS[seg][tone]);
            pluck.ph = 0;
            pluck.env = ENV_1 - (ENV_1 >> 3);      /* 200/256 */
            pluck.on = 1;
        }
        if ((step & 3) == 0) {                     /* bass on every beat */
            bass.inc = INC_OF(BASS_NOTE[step >> 2]);
            bass.ph = 0;
            bass.env = ENV_1;
            bass.on = 1;
            bass_left = 4 * (int32_t)STEP_FRAMES - 450;
        }
        if (step == 0 || step == 8 || step == 16 || step == 24) {   /* kick on beat 1 */
            kick.inc = INC_OF(50);
            kick.ph = 0;
            kick.env = ENV_1;
            kick.on = 1;
        }
        if (step == 4 || step == 12 || step == 20 || step == 28) {   /* snare on beat 2 */
            snare_env = ENV_1 - (ENV_1 >> 3);
            sn_tone_ph = 0;
        }
        hat_env = (step & 1) ? (ENV_1 >> 9) : (ENV_1 >> 8);  /* 28 or 54 / 256 */
        noise ^= 0x51ed270bu + (uint32_t)step;

        for (int k = 0; k < (int)STEP_FRAMES; k++) {
            int32_t mix = 0;
            if (lead.on) {
                lead.ph += lead.inc;
                mix += (((wave_sq(lead.ph) * lead.env) >> 16) * G_LEAD);
                if (lead_left > 0) lead_left--; else lead.env -= lead.env >> 7;
                lead.env -= lead.env >> 10;
                if (lead.env < ENV_OFF) lead.on = 0;
            }
            if (bass.on) {
                bass.ph += bass.inc;
                mix += (((wave_tri(bass.ph) * bass.env) >> 16) * G_BASS);
                if (bass_left > 0) bass_left--; else bass.env -= bass.env >> 8;
                bass.env -= bass.env >> 12;
                if (bass.env < ENV_OFF) bass.on = 0;
            }
            if (pluck.on) {
                pluck.ph += pluck.inc;
                mix += (((wave_tri(pluck.ph) * pluck.env) >> 16) * G_PLUCK);
                pluck.env -= pluck.env >> 10;
                if (pluck.env < ENV_OFF) pluck.on = 0;
            }
            if (kick.on) {
                kick.ph += kick.inc;
                kick.inc -= kick.inc >> 8;
                mix += (((wave_tri(kick.ph) * kick.env) >> 16) * G_KICK);
                kick.env -= kick.env >> 9;
                if (kick.env < ENV_OFF) kick.on = 0;
            }
            noise ^= noise << 13;
            noise ^= noise >> 17;
            noise ^= noise << 5;
            int32_t nz = (int32_t)(noise >> 16) - 32768;
            if (snare_env > 0) {
                sn_tone_ph += INC_OF(54);
                int32_t body = wave_tri(sn_tone_ph);
                int32_t sn = (nz * 3 + body) >> 2;
                mix += (((sn * snare_env) >> 16) * G_SNARE);
                snare_env -= snare_env >> 10;
                if (snare_env < ENV_OFF) snare_env = 0;
            }
            if (hat_env > 0) {
                int32_t hp = nz - hat_prev;
                mix += (((hp * hat_env) >> 16) * G_HAT);
                hat_env -= hat_env >> 7;
                if (hat_env < ENV_OFF) hat_env = 0;
            }
            hat_prev = nz;
            put_sample(idx++, mix);
        }
    }

    /* Take out any DC offset, normalize if hot, then fade both loop ends to
       zero so the join cannot click. */
    {
        int64_t sum = 0;
        for (uint32_t i = 0; i < MUSIC_FRAMES; i++) sum += s_pcm[i * 2u];
        int32_t dc = (int32_t)(sum / (int64_t)MUSIC_FRAMES);
        int32_t peak = 0;
        for (uint32_t i = 0; i < MUSIC_FRAMES * 2u; i++) {
            int32_t v = (int32_t)s_pcm[i] - dc;
            if (v > 31000) v = 31000;
            else if (v < -31000) v = -31000;
            s_pcm[i] = (int16_t)v;
            if (v < 0) v = -v;
            if (v > peak) peak = v;
        }
        if (peak > 28000) {
            for (uint32_t i = 0; i < MUSIC_FRAMES * 2u; i++)
                s_pcm[i] = (int16_t)(((int32_t)s_pcm[i] * 28000) / peak);
        }
        const uint32_t seam = 48;
        for (uint32_t i = 0; i < seam; i++) {
            int32_t g = (int32_t)((i * 256u) / seam);
            uint32_t j = MUSIC_FRAMES - 1u - i;
            for (int c = 0; c < 2; c++) {
                s_pcm[i * 2u + (uint32_t)c] = (int16_t)((s_pcm[i * 2u + (uint32_t)c] * g) >> 8);
                s_pcm[j * 2u + (uint32_t)c] = (int16_t)((s_pcm[j * 2u + (uint32_t)c] * g) >> 8);
            }
        }
    }
}

/* ---- voice control ---- */
static void music_start(void)
{
    for (int i = 0; i < 0x80; i++) s_desc[i] = 0;
    voice_ctor();
    desc_wr32(SFX_OFF_BUF_A, (uint32_t)(uintptr_t)s_pcm);
    desc_wr32(SFX_OFF_BUF_B, (uint32_t)(uintptr_t)s_pcm);
    desc_wr32(SFX_OFF_BUF_LEN, MUSIC_FRAMES * 4u);
    desc_wr32(SFX_OFF_TYPE, 0u);               /* linear PCM */
    desc_wr32(SFX_OFF_RATE, MUSIC_RATE);
    desc_wr32(SFX_OFF_CHANNELS, 2u);
    desc_wr32(SFX_OFF_BITS, 16u);
    desc_wr32(SFX_OFF_TRIM_LO, 0u);
    desc_wr32(SFX_OFF_TRIM_HI, 0u);
    desc_wr32(SFX_OFF_VOLUME, MUSIC_VOLUME);
    s_desc[SFX_OFF_PLAYMODE] = 1;
    s_desc[SFX_OFF_FLAGS] = 0;
    /* loop: the audio task re-arms this voice from the same descriptor */
    desc_wr32(SFX_OFF_NEXT, (uint32_t)(uintptr_t)s_desc);
    s_desc[SFX_OFF_PLAYING] = 0;

    if (!voice_play()) { s_state = M_DONE; return; }
    s_rate = voice_fix(MUSIC_FRAMES);
    s_attached = s_rate != 0;
    desc_wr32(SFX_OFF_DURATION, duration_ms(MUSIC_FRAMES, s_rate));
    s_start_ms = hb_time_uptime_ms();
    s_state = M_RUNNING;
}

static void music_stop_now(void)
{
    if (s_state != M_RUNNING) return;
    s_state = M_STOPPING;
    s_dirty = 1;
    s_stop_ms = hb_time_uptime_ms();
    desc_wr32(SFX_OFF_NEXT, 0u);               /* do not loop again */
    if (!s_attached) return;

    /* Where the voice is now: time since start, wrapped to the loop. */
    uint32_t pos = (((s_stop_ms - s_start_ms) % MUSIC_LOOP_MS) * MUSIC_RATE) / 1000u;
    pos %= MUSIC_FRAMES;
    uint32_t from = pos + SAFETY_FRAMES;
    if (from >= MUSIC_FRAMES) return;          /* runs out by itself shortly */

    /* Fade the part the voice has not read yet, then leave silence up to the
       buffer end, so the voice never plays the tune again. */
    uint32_t fade = FADE_FRAMES;
    if (from + fade > MUSIC_FRAMES) fade = MUSIC_FRAMES - from;
    for (uint32_t i = from + fade; i < MUSIC_FRAMES; i++) {
        s_pcm[i * 2u] = 0;
        s_pcm[i * 2u + 1u] = 0;
    }
    for (uint32_t k = 0; k < fade; k++) {
        int32_t f = (int32_t)(fade - k);
        for (int c = 0; c < 2; c++) {
            int32_t v = s_pcm[(from + k) * 2u + (uint32_t)c];
            s_pcm[(from + k) * 2u + (uint32_t)c] = (int16_t)((v * f) / (int32_t)fade);
        }
    }
    /* The voice reaches zeroed audio before this many samples run out. */
    uint32_t rem = SAFETY_FRAMES + FADE_FRAMES + TAIL_FRAMES;
    if (pos + rem > MUSIC_FRAMES) rem = MUSIC_FRAMES - pos;
    voice_cut(rem);
}

/* The voice has let go: the faded buffer is no longer in use. */
static int stop_finished(void)
{
    return !voice_busy() || hb_time_uptime_ms() - s_stop_ms > MUSIC_STOP_LIMIT;
}

static void music_restore(void)
{
    if (s_dirty) {
        synth_build();
        s_dirty = 0;
    }
}

void music_play(void)
{
    if (s_state == M_RUNNING) return;
    s_want_start = 1;
    if (s_state == M_STOPPING && stop_finished()) s_state = M_DONE;
    if (s_state == M_OFF || s_state == M_DONE) {
        s_want_start = 0;
        music_restore();
        music_start();
    }
}

void music_stop(void)
{
    s_want_start = 0;
    music_stop_now();
}

void music_tick(void)
{
    if (s_state == M_RUNNING && hb_button_pressed(HB_BTN_HOME)) {
        s_want_start = 0;
        music_stop_now();
    }
    if (s_state == M_STOPPING && stop_finished()) {
        s_state = M_DONE;
        music_restore();
    }
    if (s_want_start && (s_state == M_OFF || s_state == M_DONE)) {
        s_want_start = 0;
        music_restore();
        music_start();
    }
}

static int music_unload_ready(void)
{
    s_want_start = 0;
    if (s_state == M_RUNNING) { music_stop_now(); return 0; }
    if (s_state == M_STOPPING) {
        if (stop_finished()) s_state = M_DONE;
        return s_state == M_DONE;
    }
    return 1;
}

void music_init(void)
{
    for (int i = 0; i < 0x80; i++) s_desc[i] = 0;
    s_state = M_OFF;
    s_want_start = 0;
    s_dirty = 0;
    s_attached = 0;
    s_rebuilds = 0;
    s_rate = 0;
    s_start_ms = 0;
    s_stop_ms = 0;
    if (hb_shared && hb_shared->magic == HB_SHARED_MAGIC)
        hb_shared->prepare_unload = music_unload_ready;
    synth_build();
}

#ifdef HC_TEST
int hc_test_music_state(void) { return s_state; }
const uint8_t *hc_test_music_desc(void) { return s_desc; }
const int16_t *hc_test_music_pcm(void) { return s_pcm; }
int hc_test_music_frames(void) { return (int)MUSIC_FRAMES; }
uint32_t hc_test_music_clipped(void) { return s_clipped; }
uint32_t hc_test_music_loop_ms(void) { return MUSIC_LOOP_MS; }
int hc_test_music_rebuilds(void) { return s_rebuilds; }
#endif
