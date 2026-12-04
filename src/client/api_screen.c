#include "api_priv.h"

#include <stdio.h>
#include <string.h>

int canopy_api_scouts(canopy_api *api, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                     int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "scout.list");
    if (zone_id > 0) {
        cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    }
    if (plant_id > 0) {
        cJSON_AddNumberToObject(req, "plant_id", (double)plant_id);
    }
    cJSON_AddNumberToObject(req, "zone_only", zone_only ? 1 : 0);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, canopy_api_parse_scout);
}

int canopy_api_package_save(canopy_api *api, const char *name, double size_ml, double remaining_ml, int has_price,
                           double price)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "packages.save");
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    cJSON_AddNumberToObject(req, "size_ml", size_ml);
    cJSON_AddNumberToObject(req, "remaining_ml", remaining_ml);
    if (has_price) {
        cJSON_AddNumberToObject(req, "price", price);
    }
    return canopy_api_round(api, req, NULL);
}

int canopy_api_rates(canopy_api *api, int has_hourly, double hourly_rate, int has_kwh, double kwh_rate)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "rates.set");
    if (has_hourly) {
        cJSON_AddNumberToObject(req, "hourly_rate", hourly_rate);
    }
    if (has_kwh) {
        cJSON_AddNumberToObject(req, "kwh_rate", kwh_rate);
    }
    status = canopy_api_round(api, req, NULL);
    if (status == CANOPY_OK && api != NULL) {
        api->has_hourly = has_hourly ? 1 : 0;
        api->hourly_rate = has_hourly ? hourly_rate : 0.0;
        api->has_kwh = has_kwh ? 1 : 0;
        api->kwh_rate = has_kwh ? kwh_rate : 0.0;
    }
    return status;
}

int canopy_api_operator_role(canopy_api *api, int64_t id, int role)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "operators.role");
    cJSON_AddNumberToObject(req, "id", (double)id);
    cJSON_AddNumberToObject(req, "role", role);
    status = canopy_api_round(api, req, NULL);
    if (status == CANOPY_OK && api != NULL && id == api->operator_id) {
        api->role = role;
    }
    return status;
}

int canopy_api_alerts(canopy_api *api, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    if (truncated != NULL) {
        *truncated = 0;
    }
    cJSON_AddStringToObject(req, "op", "alerts.list");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    status = canopy_api_round(api, req, &root);
    if (count != NULL) {
        *count = 0;
    }
    if (root != NULL && status == CANOPY_OK) {
        cJSON *rows = cJSON_GetObjectItemCaseSensitive(root, "rows");
        cJSON *item;
        int n = 0;
        if (cJSON_IsArray(rows) && out != NULL && cap > 0) {
            cJSON_ArrayForEach(item, rows) {
                if (n >= cap) {
                    break;
                }
                canopy_api_parse_alert(item, &out[n]);
                n++;
            }
        }
        if (count != NULL) {
            *count = n;
        }
        if (truncated != NULL) {
            *truncated = canopy_api_jint(root, "truncated") ? 1 : 0;
        }
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_entity_state(canopy_api *api, int64_t entity_id, char *state, int cap)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    if (state == NULL || cap < 1) {
        cJSON_Delete(req);
        return CANOPY_ERR_ARG;
    }
    state[0] = '\0';
    cJSON_AddStringToObject(req, "op", "entities.state");
    cJSON_AddNumberToObject(req, "id", (double)entity_id);
    status = canopy_api_round(api, req, &root);
    if (status == CANOPY_OK && root != NULL) {
        snprintf(state, (size_t)cap, "%s", canopy_api_jstr(root, "state"));
    }
    cJSON_Delete(root);
    return status;
}
