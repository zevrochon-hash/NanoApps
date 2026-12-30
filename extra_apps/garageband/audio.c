/*
 * audio.c - looped song playback for Garage Band.
 *
 * One OS sound-pool voice loops a rendered PCM buffer. descriptor+0x54 is
 * the voice's "next" pointer: when the buffer ends, the audio task re-arms
 * the voice from the descriptor it points at itself, with no gap (see
 * apps/entrain/platform/audio_device.c and the Balatro music player).
 *
 * Two buffers are kept so an edit made during playback does not stop the
 * music. The changed song is rendered into the idle buffer; the sounding
 * descriptor's next pointer is then aimed at it (one aligned 32-bit store),
 * and the voice picks it up at the end of the current pass. The next tick
 * sees the swap in the descriptor playing flags and flips which buffer is
 * current. A re-render of the pending buffer is only allowed well before the
 * pass ends, so the audio task never reads a half-written descriptor.
 *
 * Stop fades the part of the sounding buffer the voice has not reached yet
 * and cuts the voice short, the same way the Balatro music player does.
 * Every timestamp comes from hb_time_uptime_ms(), the clock the unload hook
 * also reads.
 */
#include "hb_sdk.h"
#include "hb_shared.h"
#include "song.h"
#include "synth.h"
#include "audio.h"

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

#define GB_RATE           22050u
#define GB_VOLUME         0x2800u
#define GB_SAFETY_MS      250u
#define GB_FADE_MS        80u
#define GB_TAIL_MS        120u
#define GB_GUARD_MS       220u   /* do not touch the next buffer nearer than this to the pass end */
#define GB_LOST_MS        250u   /* playing flag gone this long = the voice is really lost */
#define GB_STOP_LIMIT_MS  5000u  /* give up waiting for the voice */

#define FRAMES_OF_MS(ms)  ((GB_RATE * (uint32_t)(ms)) / 1000u)
#define SAFETY_FRAMES     FRAMES_OF_MS(GB_SAFETY_MS)
#define FADE_FRAMES       FRAMES_OF_MS(GB_FADE_MS)
#define TAIL_FRAMES       FRAMES_OF_MS(GB_TAIL_MS)

enum { A_OFF = 0, A_PLAY, A_STOPPING };

static int16_t s_pcm[2][GB_MAX_LOOP_FRAMES * 2u] __attribute__((aligned(4)));
static uint8_t s_desc[2][0x80] __attribute__((aligned(8)));
static uint32_t s_frames[2];
static int s_state, s_want, s_cur, s_switch, s_dirty, s_missing;
static uint32_t s_loop_ms, s_start_ms, s_stop_ms, s_miss_ms, s_rate;

#ifndef GB_TEST
static uint32_t desc_rd32(const uint8_t *d, int off);
#endif

/* ---- voice bridge (host tests swap the OS calls for a simulator) ---- */
#ifdef GB_TEST
extern void     gb_host_voice_setup(const void *a, const void *b);
extern void     gb_host_voice_ctor(void *d);
extern int      gb_host_voice_play(void *d);
extern uint32_t gb_host_voice_fix(void *d, uint32_t frames);
extern void     gb_host_voice_cut(void *d, uint32_t frames);
#endif

static void voice_ctor(void *d)
{
#ifdef GB_TEST
    gb_host_voice_ctor(d);
#else
    typedef void *(*ctor_t)(void *);
    ((ctor_t)(uintptr_t)SFX_CTOR_ADDR)(d);
#endif
}

static int voice_play_desc(int i)
{
#ifdef GB_TEST
    return gb_host_voice_play(s_desc[i]);
#else
    typedef void *(*inst_t)(void);
    typedef void (*play_t)(void *, void *, void *, void *);
    void *player = ((inst_t)(uintptr_t)SFX_PLAYER_INST_ADDR)();
    if (!player) return 0;
    ((play_t)(uintptr_t)SFX_PLAYER_PLAY_ADDR)(player, s_desc[i], (void *)0, (void *)0);
    return 1;
#endif
}

/* After play(): learn the mixer rate off the live voice and set the first
   pass's sample count by hand (the descriptor went out with duration 0). */
static uint32_t voice_fix_desc(int i, uint32_t frames)
{
#ifdef GB_TEST
    return gb_host_voice_fix(s_desc[i], frames);
#else
    uint32_t v = desc_rd32(s_desc[i], SFX_OFF_VOICE);
    if (!v || (v & 3u)) return 0;
    uint32_t r = *(volatile uint32_t *)(uintptr_t)(v + 0x0Cu);
    if (r < 8000u || r > 192000u) return 0;
    *(volatile uint32_t *)(uintptr_t)(v + 0x48u) = frames;
    return r;
#endif
}

/* Ask the sounding voice to run out after `frames` more samples. */
static void voice_cut_desc(const uint8_t *d, uint32_t frames)
{
#ifdef GB_TEST
    gb_host_voice_cut((void *)(uintptr_t)d, frames);
#else
    uint32_t v = *(volatile uint32_t *)(d + SFX_OFF_VOICE);
    if (v && !(v & 3u)) *(volatile uint32_t *)(uintptr_t)(v + 0x48u) = frames;
#endif
}

/* ---- descriptors ---- */
#ifndef GB_TEST
static uint32_t desc_rd32(const uint8_t *d, int off)
{
    return *(volatile uint32_t *)(d + off);
}
#endif

static void desc_wr32(int i, int off, uint32_t v)
{
    *(volatile uint32_t *)(s_desc[i] + off) = v;
}

/* The OS sets this when a voice takes the descriptor up and clears it when
   the buffer has been played out. Volatile because the audio task writes it. */
static int desc_playing(int i)
{
    return *(volatile uint8_t *)(s_desc[i] + SFX_OFF_PLAYING) != 0;
}

/* Value for descriptor+0x34 that converts back to exactly `frames` samples
   at the mixer rate, or 0 when no whole millisecond does (safe fallback). */
static uint32_t duration_ms(uint32_t frames)
{
    if (!s_rate || !frames) return 0;
    uint32_t num = frames * 1000u;
    if (num % s_rate) return 0;
    uint32_t ms = num / s_rate;
    if ((ms * s_rate) / 1000u != frames) return 0;
    return ms;
}

static void desc_build(int i, uint32_t frames, int self_loop)
{
    uint8_t *d = s_desc[i];
    uint32_t ptr = (uint32_t)(uintptr_t)s_pcm[i];
    for (int k = 0; k < 0x80; k++) d[k] = 0;
    voice_ctor(d);
    desc_wr32(i, SFX_OFF_BUF_A, ptr);
    desc_wr32(i, SFX_OFF_BUF_B, ptr);
    desc_wr32(i, SFX_OFF_BUF_LEN, frames * 4u);
    desc_wr32(i, SFX_OFF_TYPE, 0u);               /* linear PCM */
    desc_wr32(i, SFX_OFF_RATE, GB_RATE);
    desc_wr32(i, SFX_OFF_CHANNELS, 2u);
    desc_wr32(i, SFX_OFF_BITS, 16u);
    desc_wr32(i, SFX_OFF_TRIM_LO, 0u);
    desc_wr32(i, SFX_OFF_TRIM_HI, 0u);
    desc_wr32(i, SFX_OFF_DURATION, duration_ms(frames));
    desc_wr32(i, SFX_OFF_VOLUME, GB_VOLUME);
    d[SFX_OFF_PLAYMODE] = 1;
    d[SFX_OFF_FLAGS] = 0;
    /* loop: the audio task re-arms the voice from the same descriptor */
    desc_wr32(i, SFX_OFF_NEXT, self_loop ? (uint32_t)(uintptr_t)d : 0u);
    d[SFX_OFF_PLAYING] = 0;
}

/* ---- state changes ---- */
static void start_voice(const Song *song)
{
    uint32_t now = hb_time_uptime_ms();
    int cur = s_cur;
    s_desc[cur ^ 1][SFX_OFF_PLAYING] = 0;
    uint32_t frames = synth_render(song, s_pcm[cur], 0);
    s_frames[cur] = frames;
    desc_build(cur, frames, 1);
    if (!voice_play_desc(cur)) { s_state = A_OFF; s_want = 0; return; }
    s_rate = voice_fix_desc(cur, frames);
    desc_wr32(cur, SFX_OFF_DURATION, duration_ms(frames));
    s_loop_ms = (frames * 1000u) / GB_RATE;
    s_start_ms = now;
    s_state = A_PLAY;
    s_switch = 0;
    s_dirty = 0;
    s_missing = 0;
}

static void stop_now(void)
{
    uint32_t now = hb_time_uptime_ms();
    s_want = 0;
    if (s_state != A_PLAY) return;
    s_state = A_STOPPING;
    s_stop_ms = now;
    s_missing = 0;
    int cur = s_cur, o = cur ^ 1;
    desc_wr32(cur, SFX_OFF_NEXT, 0u);            /* do not loop again */
    desc_wr32(o, SFX_OFF_NEXT, 0u);
    int cur_p = desc_playing(cur), o_p = desc_playing(o);
    if (s_switch) {
        /* the other buffer is about to play: blank it in case it still does */
        for (uint32_t k = 0; k < s_frames[o] * 2u; k++) s_pcm[o][k] = 0;
    }
    int t = cur_p ? cur : (o_p ? o : -1);
    if (t >= 0) {
        uint32_t frames = s_frames[t];
        uint32_t loop = (frames * 1000u) / GB_RATE;
        if (!loop) loop = 1u;
        uint32_t pos;
        if (t == cur) {
            pos = (((now - s_start_ms) % loop) * GB_RATE) / 1000u;
        } else {
            /* the voice already moved on: the swap happened at the end of
               the pass that started at s_start_ms */
            uint32_t el = now - s_start_ms;
            uint32_t into = el >= s_loop_ms ? el - s_loop_ms : 0u;
            pos = ((into % loop) * GB_RATE) / 1000u;
        }
        if (pos >= frames) pos = frames - 1u;
        uint32_t from = pos + SAFETY_FRAMES;
        if (from + FADE_FRAMES < frames) {
            for (uint32_t k = 0; k < FADE_FRAMES; k++) {
                uint32_t j = from + k;
                int32_t f = (int32_t)(FADE_FRAMES - k);
                for (int c = 0; c < 2; c++)
                    s_pcm[t][j * 2u + (uint32_t)c] =
                        (int16_t)(((int32_t)s_pcm[t][j * 2u + (uint32_t)c] * f) / (int32_t)FADE_FRAMES);
            }
            for (uint32_t j = from + FADE_FRAMES; j < frames; j++) {
                s_pcm[t][j * 2u] = 0;
                s_pcm[t][j * 2u + 1u] = 0;
            }
        }
        uint32_t rem = SAFETY_FRAMES + FADE_FRAMES + TAIL_FRAMES;
        if (pos + rem > frames) rem = frames - pos;
        voice_cut_desc(s_desc[t], rem);
    } else {
        voice_cut_desc(s_desc[cur], 1u);         /* flag gone: make sure it stops */
    }
    s_switch = 0;
}

static int voice_free(void)
{
    return !desc_playing(0) && !desc_playing(1);
}

static int unload_ready(void)
{
    if (s_state == A_OFF && !s_want) return 1;
    if (s_state == A_PLAY) stop_now();
    s_want = 0;
    if (s_state == A_STOPPING) {
        if (voice_free() || hb_time_uptime_ms() - s_stop_ms > GB_STOP_LIMIT_MS)
            s_state = A_OFF;
    }
    return s_state == A_OFF;
}

/* ---- interface ---- */
void audio_init(void)
{
    s_state = A_OFF;
    s_want = 0;
    s_cur = 0;
    s_switch = 0;
    s_dirty = 0;
    s_missing = 0;
    s_loop_ms = 0;
    s_start_ms = 0;
    s_stop_ms = 0;
    s_miss_ms = 0;
    s_rate = 0;
    s_frames[0] = 0;
    s_frames[1] = 0;
#ifdef GB_TEST
    gb_host_voice_setup(s_desc[0], s_desc[1]);
#endif
    if (hb_shared && hb_shared->magic == HB_SHARED_MAGIC)
        hb_shared->prepare_unload = unload_ready;
}

void audio_play(void)
{
    s_want = 1;
}

void audio_stop(void)
{
    stop_now();
}

int audio_active(void)
{
    return s_state == A_PLAY || s_want;
}

int audio_step(void)
{
    if (s_state != A_PLAY || !s_loop_ms) return -1;
    uint32_t now = hb_time_uptime_ms();
    uint32_t el = (now - s_start_ms) % s_loop_ms;
    int st = (int)((el * STEPS) / s_loop_ms);
    if (st < 0) st = 0;
    if (st >= STEPS) st = STEPS - 1;
    return st;
}

void audio_song_changed(void)
{
    if (s_state == A_PLAY) s_dirty = 1;
}

void audio_tick(const Song *song)
{
    uint32_t now = hb_time_uptime_ms();
    if (s_state == A_PLAY && hb_button_pressed(HB_BTN_HOME)) stop_now();

    if (s_state == A_OFF) {
        if (s_want) start_voice(song);
        return;
    }
    if (s_state == A_STOPPING) {
        if (voice_free() || now - s_stop_ms > GB_STOP_LIMIT_MS) s_state = A_OFF;
        if (s_state == A_OFF && s_want) start_voice(song);
        return;
    }

    /* A_PLAY: did the voice move on to the other buffer? */
    int o = s_cur ^ 1;
    if (s_switch && desc_playing(o) && !desc_playing(s_cur)) {
        s_cur = o;
        s_loop_ms = (s_frames[s_cur] * 1000u) / GB_RATE;
        s_start_ms = now;                        /* pass just started: resync playhead */
        s_switch = 0;
        o = s_cur ^ 1;
    }
    if (!desc_playing(s_cur) && !(s_switch && desc_playing(o))) {
        /* The playing flag can dip for a moment at a self re-arm. Only give
           up on the voice when it stays gone; then cut any leftover. */
        if (!s_missing) { s_missing = 1; s_miss_ms = now; }
        if (now - s_miss_ms > GB_LOST_MS) {
            desc_wr32(0, SFX_OFF_NEXT, 0u);
            desc_wr32(1, SFX_OFF_NEXT, 0u);
            voice_cut_desc(s_desc[s_cur], 1u);
            s_state = A_OFF;
            s_want = 0;
            s_switch = 0;
            s_missing = 0;
        }
        return;
    }
    s_missing = 0;
    if (s_dirty) {
        uint32_t el = (now - s_start_ms) % s_loop_ms;
        uint32_t remain = s_loop_ms - el;
        if (remain > GB_GUARD_MS) {
            uint32_t frames = synth_render(song, s_pcm[o], 0);
            s_frames[o] = frames;
            desc_build(o, frames, 1);
            /* one aligned store hands the new pass to the audio task */
            desc_wr32(s_cur, SFX_OFF_NEXT, (uint32_t)(uintptr_t)s_desc[o]);
            s_switch = 1;
            s_dirty = 0;
        }
    }
}

#ifdef GB_TEST
int gb_test_audio_state(void) { return s_state; }
int gb_test_audio_cur(void) { return s_cur; }
int gb_test_audio_switch(void) { return s_switch; }
uint32_t gb_test_audio_frames(int i) { return s_frames[i & 1]; }
uint32_t gb_test_audio_loop_ms(void) { return s_loop_ms; }
const uint8_t *gb_test_audio_desc(int i) { return s_desc[i & 1]; }
const int16_t *gb_test_audio_pcm(int i) { return s_pcm[i & 1]; }
#endif
