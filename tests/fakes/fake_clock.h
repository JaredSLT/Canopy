#ifndef CANOPY_FAKE_CLOCK_H
#define CANOPY_FAKE_CLOCK_H

#include "canopy/clock.h"

typedef struct fake_clock {
    int64_t ms;
} fake_clock;

int64_t fake_clock_now(void *ctx);
void fake_clock_bind(canopy_clock *clock, fake_clock *ctx);

#endif
