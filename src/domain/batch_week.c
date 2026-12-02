#include "canopy/batch_week.h"

int canopy_batch_week(int64_t now_unix, int64_t start_unix, int days_per_week,
                      int week_count, int week_override)
{
    int week;
    int64_t days;

    if (week_count < 1) {
        return 1;
    }
    if (week_override > 0) {
        return week_override > week_count ? week_count : week_override;
    }
    if (days_per_week < 1) {
        days_per_week = 7;
    }
    if (now_unix < start_unix) {
        return 1;
    }
    days = (now_unix - start_unix) / 86400;
    week = (int)(days / days_per_week) + 1;
    if (week < 1) {
        week = 1;
    }
    if (week > week_count) {
        week = week_count;
    }
    return week;
}

int canopy_plant_age_days(int64_t now_unix, int64_t origin_unix)
{
    if (now_unix < origin_unix) {
        return 0;
    }
    return (int)((now_unix - origin_unix) / 86400);
}
