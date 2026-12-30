/* Host stand-in for sdk/hb_sdk.h: only the calls the app makes. */
#ifndef HB_SDK_H
#define HB_SDK_H
#include <stdint.h>
#include <stdbool.h>

bool hb_fs_exists(const char *path);
bool hb_fs_is_dir(const char *path);
bool hb_fs_mkdir(const char *path);
bool hb_fs_write(const char *path, const void *data, uint32_t size);
uint32_t hb_fs_size(const char *path);
uint32_t hb_fs_read(const char *path, void *buf, uint32_t max_size);

typedef struct { uint8_t opaque[0x50]; } hb_dir_t;
bool hb_fs_dir_open (hb_dir_t *iter, const char *path, bool recursive);
bool hb_fs_dir_next (hb_dir_t *iter, char *out_name, int out_size, bool *out_is_dir);
void hb_fs_dir_close(hb_dir_t *iter);

bool hb_audio_play_wav_main(const char *path, uint32_t volume);
uint32_t hb_time_uptime_ms(void);
#endif
