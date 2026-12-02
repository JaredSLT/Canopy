#define _POSIX_C_SOURCE 200809L

#include "canopy/clock.h"

#include <time.h>

int64_t canopy_clock_realtime_ms(void *ctx)
{
    struct timespec ts;
    (void)ctx;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + (int64_t)ts.tv_nsec / 1000000;
}
