/*
 * sfx.c - short generated WAV effects played through the OS single-shot WAV
 * player. The WAV data lives in the app (sfx_data.h) and is copied to
 * /Data/FlyingGorilla on first launch. Only one sound plays at a time: a
 * sound that arrives while another plays is dropped, except POINT and CRASH
 * which wait their turn (CRASH goes first if both wait). wait_ms is the WAV
 * length, so the next sound never cuts the tail of the previous one (the OS
 * WAV player uses one shared job).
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
    { DATA_DIR "/flap.wav",  SFX_FLAP_WAV,  (uint32_t)sizeof SFX_FLAP_WAV,   90u, 0x2e00u },
    { DATA_DIR "/point.wav", SFX_POINT_WAV, (uint32_t)sizeof SFX_POINT_WAV, 140u, 0x3000u },
    { DATA_DIR "/crash.wav", SFX_CRASH_WAV, (uint32_t)sizeof SFX_CRASH_WAV, 300u, 0x3600u },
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
        if (id == SFX_CRASH || (id == SFX_POINT && s_pending < 0)) s_pending = id;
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
