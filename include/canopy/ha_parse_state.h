#ifndef CANOPY_HA_PARSE_STATE_H
#define CANOPY_HA_PARSE_STATE_H

#include "canopy/status.h"

typedef struct canopy_ha_state {
    char entity_id[128];
    char state[256];
    int gap;
    int has_number;
    double number;
    int has_temperature;
    double temperature;
    char unit[32];
} canopy_ha_state;

/* One Home Assistant state object. unavailable and unknown set gap.
 * climate state is the HVAC mode. temperature is the setpoint attribute.
 */
int canopy_ha_parse_state(const char *json, canopy_ha_state *out);

#endif
