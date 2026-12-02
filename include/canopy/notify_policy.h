#ifndef CANOPY_NOTIFY_POLICY_H
#define CANOPY_NOTIFY_POLICY_H

#include "canopy/status.h"
#include "canopy/transport.h"

typedef struct canopy_notify_target {
    int enabled;
    char domain[32];
    char service[64];
    char entity_id[128];
} canopy_notify_target;

/* The only Home Assistant call the logger may make. Disabled means zero calls. */
int canopy_notify_policy(canopy_transport *transport, const canopy_notify_target *target,
                         const char *message);

#endif
