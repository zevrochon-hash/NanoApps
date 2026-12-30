/*
 * sfx.c - short generated WAV effects played through the OS single-shot WAV
 * player. The WAV data lives in the app (sfx_data.h) and is copied to the
 * hidden folder /Data/FlashCards/.sfx on first launch (the browser skips
 * names that start with '.', so they never show up as decks). Only one sound
 * plays at a time: a sound that arrives while another still plays is dropped,
 * except DONE and BEST (end-of-round jingles) which wait their turn. wait_ms
 * is the WAV length, so a new sound never cuts the tail of the previous one.
 */
#include "hb_sdk.h"
#include "deck.h"
#include "sfx.h"
#include "sfx_data.h"

#define FC_SFX_DIR FC_DATA_DIR "/.sfx"

static const struct {
    const char *path;
    const uint8_t *wav;
    uint32_t size;
    uint16_t wait_ms;
    uint16_t volume;
} FILES[SFX_COUNT] = {
    { FC_SFX_DIR "/tap.wav",     SFX_TAP_WAV,     (uint32_t)sizeof SFX_TAP_WAV,     70u, 0x2600u },
    { FC_SFX_DIR "/correct.wav", SFX_CORRECT_WAV, (uint32_t)sizeof SFX_CORRECT_WAV, 250u, 0x3000u },
    { FC_SFX_DIR "/wrong.wav",   SFX_WRONG_WAV,   (uint32_t)sizeof SFX_WRONG_WAV,   290u, 0x2c00u },
    { FC_SFX_DIR "/done.wav",    SFX_DONE_WAV,    (uint32_t)sizeof SFX_DONE_WAV,    450u, 0x3200u },
    { FC_SFX_DIR "/best.wav",    SFX_BEST_WAV,    (uint32_t)sizeof SFX_BEST_WAV,    630u, 0x3400u },
};

static uint8_t s_ok;              /* bit i set: sound i is on disk */
static uint32_t s_busy_until;     /* uptime (ms) when the playing WAV ends */
static int s_pending = -1;        /* a DONE/BEST waiting for its turn */

static void sfx_start(int id, uint32_t now)
{
    if (hb_audio_play_wav_main(FILES[id].path, FILES[id].volume))
        s_busy_until = now + FILES[id].wait_ms;
}

void sfx_init(void)
{
    s_ok = 0;
    s_busy_until = 0;
    s_pending = -1;
    hb_fs_mkdir(FC_SFX_DIR);
    for (int i = 0; i < SFX_COUNT; i++) {
        if (hb_fs_size(FILES[i].path) == FILES[i].size ||
            hb_fs_write(FILES[i].path, FILES[i].wav, FILES[i].size))
            s_ok |= (uint8_t)(1u << i);
    }
}

void sfx_play(int id)
{
    if (id < 0 || id >= SFX_COUNT || !(s_ok & (uint8_t)(1u << id))) return;
    uint32_t now = hb_time_uptime_ms();
    if ((int32_t)(now - s_busy_until) < 0) {
        if (id == SFX_DONE || id == SFX_BEST) s_pending = id;
        return;
    }
    s_pending = -1;
    sfx_start(id, now);
}

void sfx_tick(uint32_t now_ms)
{
    if (s_pending < 0) return;
    if ((int32_t)(now_ms - s_busy_until) < 0) return;
    int id = s_pending;
    s_pending = -1;
    sfx_start(id, now_ms);
}
