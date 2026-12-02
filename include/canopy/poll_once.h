#ifndef CANOPY_POLL_ONCE_H
#define CANOPY_POLL_ONCE_H

#include "canopy/alert_eval.h"
#include "canopy/clock.h"
#include "canopy/notify_policy.h"
#include "canopy/store.h"

typedef struct canopy_poll_target {
    int64_t entity_row;
    int64_t room_id;
    int64_t zone_id;
    int role;
    int ec_kind;
    int has_band;
    double band_lo;
    double band_hi;
    char entity_id[128];
} canopy_poll_target;

/* GET /api/states/<id> only, plus the optional notify call. Never a setpoint. */
int canopy_poll_once(canopy_transport *transport, canopy_clock *clock, canopy_store *store,
                     const canopy_poll_target *targets, int count, canopy_alert_track *tracks,
                     const canopy_notify_target *notify);

#endif
