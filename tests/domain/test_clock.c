#define _POSIX_C_SOURCE 200809L

#include "support.h"

#include "canopy/clock.h"

#include <time.h>

int main(void)
{
    int64_t before = (int64_t)time(NULL) * 1000;
    int64_t now = canopy_clock_realtime_ms(NULL);
    int64_t after = (int64_t)time(NULL) * 1000 + 1000;

    EXPECT(now >= before);
    EXPECT(now <= after);
    EXPECT(now > 1700000000000LL);
    FINISH();
}
