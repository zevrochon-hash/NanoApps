/*
 * music.c - looping demo song through the equalizer for iTunes EQ.
 *
 * One OS sound-pool voice loops the mono 44.1 kHz PCM buffer (self-loop
 * through descriptor+0x54, same mechanism as the Hill Climb and Balatro
 * loops). The buffer holds the equalized song. The module follows g_eq:
 * when the curve, the on/off switch or the track changes it cuts the voice,
 * fades the unread tail, waits for the voice to let go, then rebuilds the
 * buffer (synth + eq_render) and starts the loop again. On pause (or Home)
 * it stops the voice the same way. prepare_unload() holds a new launch until
 * the voice has let go of the descriptor.
 */
#include "hb_sdk.h"
#include "music.h"
#include "eq.h"
#include "dsp.h"
#include "hb_shared.h"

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

#define MUSIC_VOLUME    0x2600u
#define MUSIC_SAFETY_MS 250u
#define MUSIC_FADE_MS   80u
#define MUSIC_TAIL_MS   120u
#define MUSIC_STOP_LIMIT 5000u

#define FRAMES_OF_MS(ms) ((EQ_RATE * (uint32_t)(ms)) / 1000u)
#define SAFETY_FRAMES    FRAMES_OF_MS(MUSIC_SAFETY_MS)
#define FADE_FRAMES      FRAMES_OF_MS(MUSIC_FADE_MS)
#define TAIL_FRAMES      FRAMES_OF_MS(MUSIC_TAIL_MS)

enum { MS_OFF = 0, MS_RUNNING, MS_STOPPING };

static int16_t s_pcm[EQ_FRAMES];
static uint8_t s_desc[0x80] __attribute__((aligned(8)));
static int s_state;
static int s_dirty;
static int s_attached;
static uint32_t s_rate;
static uint32_t s_start_ms;
static uint32_t s_stop_ms;
static int s_rebuilds;

/* What is rendered in s_pcm right now. */
static int s_r_valid, s_r_track, s_r_on, s_r_pre;
static int8_t s_r_band[EQ_BANDS];

/* ---- voice bridge (host tests swap the OS calls for a simulator) ---- */
#ifdef EQ_TEST
extern void     eq_host_voice_ctor(void *d);
extern int      eq_host_voice_play(void *d);
extern uint32_t eq_host_voice_fix(void *d, uint32_t frames);
extern void     eq_host_voice_cut(void *d, uint32_t frames);
extern int      eq_host_voice_busy(void *d);
#endif

static void desc_wr32(int off, uint32_t v) { *(volatile uint32_t *)(s_desc + off) = v; }
#ifndef EQ_TEST
static uint32_t desc_rd32(int off) { return *(volatile uint32_t *)(s_desc + off); }
#endif

static void voice_ctor(void)
{
#ifdef EQ_TEST
    eq_host_voice_ctor(s_desc);
#else
    typedef void *(*ctor_t)(void *);
    ((ctor_t)(uintptr_t)SFX_CTOR_ADDR)(s_desc);
#endif
}

static int voice_play(void)
{
#ifdef EQ_TEST
    return eq_host_voice_play(s_desc);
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
   pass's sample count by hand (the descriptor went out with duration 0). */
static uint32_t voice_fix(uint32_t frames)
{
#ifdef EQ_TEST
    return eq_host_voice_fix(s_desc, frames);
#else
    uint32_t v = desc_rd32(SFX_OFF_VOICE);
    if (!v || (v & 3u)) return 0;
    uint32_t r = *(volatile uint32_t *)(uintptr_t)(v + 0x0Cu);
    if (r < 8000u || r > 192000u) return 0;
    *(volatile uint32_t *)(uintptr_t)(v + 0x48u) = frames;
    return r;
#endif
}

static void voice_cut(uint32_t frames)
{
#ifdef EQ_TEST
    eq_host_voice_cut(s_desc, frames);
#else
    uint32_t v = desc_rd32(SFX_OFF_VOICE);
    if (v && !(v & 3u)) *(volatile uint32_t *)(uintptr_t)(v + 0x48u) = frames;
#endif
}

static int voice_busy(void)
{
#ifdef EQ_TEST
    return eq_host_voice_busy(s_desc);
#else
    return *(volatile uint8_t *)(s_desc + SFX_OFF_PLAYING) != 0;
#endif
}

/* Descriptor+0x34 is milliseconds; return a value that converts back to
   exactly `frames`, or 0 when the mixer rate does not divide it. */
static uint32_t duration_ms(uint32_t frames, uint32_t rate)
{
    if (!rate) return 0;
    uint32_t num = frames * 1000u;
    if (num % rate) return 0;
    uint32_t ms = num / rate;
    if ((ms * rate) / 1000u != frames) return 0;
    return ms;
}

/* ---- buffer rebuild ---- */
static void rebuild_buffer(void)
{
    track_synth(g_eq.track, s_pcm, (int)EQ_FRAMES);
    if (g_eq.on) eq_render(s_pcm, (int)EQ_FRAMES, (int)g_eq.pre, g_eq.band);
    s_r_track = g_eq.track;
    s_r_on = g_eq.on;
    s_r_pre = g_eq.pre;
    for (int i = 0; i < EQ_BANDS; i++) s_r_band[i] = g_eq.band[i];
    s_r_valid = 1;
    s_dirty = 0;
    s_rebuilds++;
}

static int params_match(void)
{
    if (!s_r_valid || s_r_track != g_eq.track || s_r_on != g_eq.on || s_r_pre != g_eq.pre)
        return 0;
    for (int i = 0; i < EQ_BANDS; i++)
        if (s_r_band[i] != g_eq.band[i]) return 0;
    return 1;
}

/* ---- voice control ---- */
static void music_start(void)
{
    for (int i = 0; i < 0x80; i++) s_desc[i] = 0;
    voice_ctor();
    desc_wr32(SFX_OFF_BUF_A, (uint32_t)(uintptr_t)s_pcm);
    desc_wr32(SFX_OFF_BUF_B, (uint32_t)(uintptr_t)s_pcm);
    desc_wr32(SFX_OFF_BUF_LEN, EQ_FRAMES * 2u);
    desc_wr32(SFX_OFF_TYPE, 0u);               /* linear PCM */
    desc_wr32(SFX_OFF_RATE, EQ_RATE);
    desc_wr32(SFX_OFF_CHANNELS, 1u);
    desc_wr32(SFX_OFF_BITS, 16u);
    desc_wr32(SFX_OFF_TRIM_LO, 0u);
    desc_wr32(SFX_OFF_TRIM_HI, 0u);
    desc_wr32(SFX_OFF_VOLUME, MUSIC_VOLUME);
    s_desc[SFX_OFF_PLAYMODE] = 1;
    s_desc[SFX_OFF_FLAGS] = 0;
    /* loop: the audio task re-arms this voice from the same descriptor */
    desc_wr32(SFX_OFF_NEXT, (uint32_t)(uintptr_t)s_desc);
    s_desc[SFX_OFF_PLAYING] = 0;

    if (!voice_play()) { s_state = MS_OFF; return; }
    s_rate = voice_fix(EQ_FRAMES);
    s_attached = s_rate != 0;
    desc_wr32(SFX_OFF_DURATION, duration_ms(EQ_FRAMES, s_rate));
    s_start_ms = hb_time_uptime_ms();
    s_state = MS_RUNNING;
}

static void music_stop_now(void)
{
    if (s_state != MS_RUNNING) return;
    s_state = MS_STOPPING;
    s_dirty = 1;
    s_stop_ms = hb_time_uptime_ms();
    desc_wr32(SFX_OFF_NEXT, 0u);               /* do not loop again */
    if (!s_attached) return;

    /* Where the voice is now: time since start, wrapped to the loop. */
    uint32_t pos = (((s_stop_ms - s_start_ms) % EQ_LOOP_MS) * EQ_RATE) / 1000u;
    pos %= EQ_FRAMES;
    uint32_t from = pos + SAFETY_FRAMES;
    if (from >= EQ_FRAMES) return;             /* runs out by itself shortly */

    /* Fade the part the voice has not read yet, then leave silence up to the
       buffer end, so the voice never repeats the song. */
    uint32_t fade = FADE_FRAMES;
    if (from + fade > EQ_FRAMES) fade = EQ_FRAMES - from;
    for (uint32_t i = from + fade; i < EQ_FRAMES; i++) s_pcm[i] = 0;
    for (uint32_t k = 0; k < fade; k++) {
        int32_t f = (int32_t)(fade - k);
        s_pcm[from + k] = (int16_t)(((int32_t)s_pcm[from + k] * f) / (int32_t)fade);
    }
    /* The voice reaches zeroed audio before this many samples run out. */
    uint32_t rem = SAFETY_FRAMES + FADE_FRAMES + TAIL_FRAMES;
    if (pos + rem > EQ_FRAMES) rem = EQ_FRAMES - pos;
    voice_cut(rem);
}

static int stop_finished(void)
{
    return !voice_busy() || hb_time_uptime_ms() - s_stop_ms > MUSIC_STOP_LIMIT;
}

void music_tick(void)
{
    int home = hb_button_pressed(HB_BTN_HOME);

    if (s_state == MS_RUNNING && home) {
        g_eq.playing = 0;
        music_stop_now();
    }
    if (s_state == MS_RUNNING && (!g_eq.playing || !params_match()))
        music_stop_now();
    if (s_state == MS_STOPPING && stop_finished()) {
        s_state = MS_OFF;
        s_attached = 0;
    }
    if (s_state == MS_OFF && g_eq.playing && !home) {
        if (s_dirty || !params_match()) rebuild_buffer();
        music_start();
    }
}

static int music_unload_ready(void)
{
    g_eq.playing = 0;
    if (s_state == MS_RUNNING) { music_stop_now(); return 0; }
    if (s_state == MS_STOPPING) {
        if (stop_finished()) { s_state = MS_OFF; s_attached = 0; }
        return s_state == MS_OFF;
    }
    return 1;
}

void music_init(void)
{
    for (int i = 0; i < 0x80; i++) s_desc[i] = 0;
    s_state = MS_OFF;
    s_dirty = 0;
    s_attached = 0;
    s_rebuilds = 0;
    s_rate = 0;
    s_start_ms = 0;
    s_stop_ms = 0;
    s_r_valid = 0;
    if (hb_shared && hb_shared->magic == HB_SHARED_MAGIC)
        hb_shared->prepare_unload = music_unload_ready;
    rebuild_buffer();
}

#ifdef EQ_TEST
int eq_test_music_state(void) { return s_state; }
const uint8_t *eq_test_music_desc(void) { return s_desc; }
const int16_t *eq_test_music_pcm(void) { return s_pcm; }
int eq_test_music_frames(void) { return (int)EQ_FRAMES; }
int eq_test_music_rebuilds(void) { return s_rebuilds; }
uint32_t eq_test_music_loop_ms(void) { return EQ_LOOP_MS; }
#endif
