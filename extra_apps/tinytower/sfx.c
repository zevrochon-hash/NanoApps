/*
 * sfx.c - short generated WAV effects played through the OS single-shot WAV
 * player. The WAV data lives in the app (sfx_data.h) and is copied to
 * /Data/TinyTower on first launch. Only one sound plays at a time: a sound
 * that arrives while another plays is dropped, except BUILD which waits its
 * turn.
 */
#include "hb_sdk.h"
#include "game.h"
#include "sfx.h"
#include "sfx_data.h"

static const struct {
    const char *path;
    const uint8_t *wav;
    uint32_t size;
    uint16_t wait_ms;
    uint16_t volume;
} FILES[SFX_COUNT] = {
    { DATA_DIR "/sell.wav",   SFX_SELL_WAV,   (uint32_t)sizeof SFX_SELL_WAV,   150u, 0x3000u },
    { DATA_DIR "/stock.wav",  SFX_STOCK_WAV,  (uint32_t)sizeof SFX_STOCK_WAV,  130u, 0x2c00u },
    { DATA_DIR "/build.wav",  SFX_BUILD_WAV,  (uint32_t)sizeof SFX_BUILD_WAV,  420u, 0x3400u },
    { DATA_DIR "/ding.wav",   SFX_DING_WAV,   (uint32_t)sizeof SFX_DING_WAV,   260u, 0x2c00u },
    { DATA_DIR "/movein.wav", SFX_MOVEIN_WAV, (uint32_t)sizeof SFX_MOVEIN_WAV, 300u, 0x2e00u },
    { DATA_DIR "/deny.wav",   SFX_DENY_WAV,   (uint32_t)sizeof SFX_DENY_WAV,   140u, 0x2800u },
};

static uint8_t s_ok;
static uint32_t s_busy_ms;
static int s_pending = -1;

void sfx_init(void)
{
    s_ok = 0;
    s_busy_ms = 0;
    s_pending = -1;
    hb_fs_mkdir(DATA_DIR);
    for (int i = 0; i < SFX_COUNT; i++) {
        if (hb_fs_size(FILES[i].path) == FILES[i].size ||
            hb_fs_write(FILES[i].path, FILES[i].wav, FILES[i].size))
            s_ok |= (uint8_t)(1u << i);
    }
}

static void sfx_start(int id)
{
    if (hb_audio_play_wav_main(FILES[id].path, FILES[id].volume))
        s_busy_ms = FILES[id].wait_ms;
}

void sfx_play(int id)
{
    if (id < 0 || id >= SFX_COUNT || !(s_ok & (uint8_t)(1u << id))) return;
    if (s_busy_ms > 0) {
        if (id == SFX_BUILD) s_pending = id;
        return;
    }
    sfx_start(id);
}

void sfx_tick(uint32_t dt_ms)
{
    if (s_busy_ms > 0) {
        s_busy_ms = dt_ms >= s_busy_ms ? 0 : s_busy_ms - dt_ms;
    }
    if (s_busy_ms == 0 && s_pending >= 0) {
        int id = s_pending;
        s_pending = -1;
        sfx_start(id);
    }
}
