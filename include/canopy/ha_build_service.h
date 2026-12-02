#ifndef CANOPY_HA_BUILD_SERVICE_H
#define CANOPY_HA_BUILD_SERVICE_H

#include "canopy/status.h"

/* Path is /api/services/<domain>/<service>. Never /api/states.
 * value is required for set_value, set_temperature, set_humidity,
 * set_percentage, and set_valve_position.
 */
int canopy_ha_service_allowed(const char *domain, const char *service);
int canopy_ha_build_service(const char *domain, const char *service, const char *entity_id,
                            const char *value, char *path, int path_cap, char *body, int body_cap);

#endif
