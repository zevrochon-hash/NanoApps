/* Host stand-in for sdk/hb_shared.h: only the fields music.c touches. */
#ifndef HB_SHARED_H
#define HB_SHARED_H
#include <stdint.h>

#define HB_SHARED_MAGIC 0x48534248u

typedef struct hb_shared {
    uint32_t magic;
    int (*prepare_unload)(void);
} hb_shared_t;

extern hb_shared_t *hb_shared;
#endif
