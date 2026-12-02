#ifndef CANOPY_CLOCK_H
#define CANOPY_CLOCK_H

#include <stdint.h>

typedef struct canopy_clock {
    void *ctx;
    int64_t (*now_ms)(void *ctx);
} canopy_clock;

int64_t canopy_clock_realtime_ms(void *ctx);

#endif
