#ifndef CANOPY_BATCH_WEEK_H
#define CANOPY_BATCH_WEEK_H

#include <stdint.h>

/* week_override > 0 wins. Otherwise the week advances from the start date.
 * The result is clamped to 1..week_count. Plant age does not change it.
 */
int canopy_batch_week(int64_t now_unix, int64_t start_unix, int days_per_week,
                      int week_count, int week_override);

int canopy_plant_age_days(int64_t now_unix, int64_t origin_unix);

#endif
