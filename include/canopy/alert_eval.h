#ifndef CANOPY_ALERT_EVAL_H
#define CANOPY_ALERT_EVAL_H

#include <stddef.h>

typedef struct canopy_alert_track {
    int streak;
    int alerted;
} canopy_alert_track;

/* Returns 1 on the sample that reaches three consecutive out-of-band values.
 * A gap or an in-band sample resets the streak.
 */
int canopy_alert_push(canopy_alert_track *track, int out_of_band, int gap);

#endif
