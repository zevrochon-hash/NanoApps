#ifndef HB_SDK_H
#define HB_SDK_H
#include <stdint.h>
#include <stdbool.h>

bool hb_fs_mkdir(const char *path);
uint32_t hb_fs_size(const char *path);
bool hb_fs_write(const char *path, const void *data, uint32_t size);
uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size);
bool hb_audio_play_wav_main(const char *path, uint32_t volume);
uint32_t hb_time_uptime_ms(void);

typedef enum {
    HB_BTN_VOL_UP = 0,
    HB_BTN_VOL_DOWN = 1,
    HB_BTN_HOME = 2,
    HB_BTN_POWER = 3,
    HB_BTN_PLAY_PAUSE = 4,
} hb_button_t;
bool hb_button_pressed(hb_button_t btn);
#endif
