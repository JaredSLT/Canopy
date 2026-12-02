#include "fake_clock.h"

#include <stddef.h>

int64_t fake_clock_now(void *ctx)
{
    fake_clock *clock = ctx;
    return clock == NULL ? 0 : clock->ms;
}

void fake_clock_bind(canopy_clock *clock, fake_clock *ctx)
{
    if (clock == NULL) {
        return;
    }
    clock->ctx = ctx;
    clock->now_ms = fake_clock_now;
}
