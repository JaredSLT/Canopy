#include "canopy/alert_eval.h"

int canopy_alert_push(canopy_alert_track *track, int out_of_band, int gap)
{
    if (track == NULL) {
        return 0;
    }
    if (gap || !out_of_band) {
        track->streak = 0;
        track->alerted = 0;
        return 0;
    }
    if (track->streak < 3) {
        track->streak++;
    }
    if (track->streak >= 3 && !track->alerted) {
        track->alerted = 1;
        return 1;
    }
    return 0;
}
