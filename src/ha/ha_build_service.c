#include "canopy/ha_build_service.h"

#include <stdio.h>
#include <string.h>

static int is_name(const char *text)
{
    int i;
    if (text == NULL || text[0] == '\0') {
        return 0;
    }
    for (i = 0; text[i] != '\0'; i++) {
        char c = text[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

static int pair(const char *domain, const char *service, const char *want_d, const char *want_s)
{
    return strcmp(domain, want_d) == 0 && strcmp(service, want_s) == 0;
}

static int needs_value(const char *service)
{
    return strcmp(service, "set_value") == 0 || strcmp(service, "set_temperature") == 0
        || strcmp(service, "set_humidity") == 0 || strcmp(service, "set_percentage") == 0
        || strcmp(service, "set_valve_position") == 0;
}

int canopy_ha_service_allowed(const char *domain, const char *service)
{
    if (domain == NULL || service == NULL) {
        return 0;
    }
    return pair(domain, service, "number", "set_value")
        || pair(domain, service, "climate", "set_temperature")
        || pair(domain, service, "humidifier", "set_humidity")
        || pair(domain, service, "light", "turn_on")
        || pair(domain, service, "light", "turn_off")
        || pair(domain, service, "fan", "set_percentage")
        || pair(domain, service, "fan", "turn_on")
        || pair(domain, service, "fan", "turn_off")
        || pair(domain, service, "switch", "turn_on")
        || pair(domain, service, "switch", "turn_off")
        || pair(domain, service, "valve", "open_valve")
        || pair(domain, service, "valve", "close_valve")
        || pair(domain, service, "valve", "set_valve_position");
}

int canopy_ha_build_service(const char *domain, const char *service, const char *entity_id,
                            const char *value, char *path, int path_cap, char *body, int body_cap)
{
    const char *field = NULL;
    if (!canopy_ha_service_allowed(domain, service) || !is_name(entity_id) || path == NULL || body == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (strstr(entity_id, "..") != NULL) {
        return CANOPY_ERR_ARG;
    }
    if (needs_value(service) && (value == NULL || value[0] == '\0')) {
        return CANOPY_ERR_ARG;
    }
    if (snprintf(path, (size_t)path_cap, "/api/services/%s/%s", domain, service) >= path_cap) {
        return CANOPY_ERR_RANGE;
    }
    if (strncmp(path, "/api/services/", 14) != 0 || strstr(path, "/api/states") != NULL) {
        return CANOPY_ERR_DENIED;
    }
    if (strcmp(service, "set_value") == 0) {
        field = "value";
    } else if (strcmp(service, "set_temperature") == 0) {
        field = "temperature";
    } else if (strcmp(service, "set_humidity") == 0) {
        field = "humidity";
    } else if (strcmp(service, "set_percentage") == 0) {
        field = "percentage";
    } else if (strcmp(service, "set_valve_position") == 0) {
        field = "position";
    }
    if (field != NULL) {
        if (snprintf(body, (size_t)body_cap, "{\"entity_id\":\"%s\",\"%s\":%s}", entity_id, field, value) >= body_cap) {
            return CANOPY_ERR_RANGE;
        }
    } else if (snprintf(body, (size_t)body_cap, "{\"entity_id\":\"%s\"}", entity_id) >= body_cap) {
        return CANOPY_ERR_RANGE;
    }
    return CANOPY_OK;
}
