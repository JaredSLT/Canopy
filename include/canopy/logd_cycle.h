#ifndef CANOPY_LOGD_CYCLE_H
#define CANOPY_LOGD_CYCLE_H

#include "canopy/alert_eval.h"
#include "canopy/clock.h"
#include "canopy/store.h"
#include "canopy/transport.h"

#define CANOPY_LOGD_SLOTS 64

/* One Home Assistant pass. The host timer and canopy-logd --once both call this.
 * A second poller beside the host fires each alert twice.
 * transport NULL is manual mode and does nothing.
 */
int canopy_logd_cycle(canopy_store *store, canopy_transport *transport, canopy_clock *clock,
                      canopy_alert_track *saved, int64_t *track_ids, int *track_count);

#endif
