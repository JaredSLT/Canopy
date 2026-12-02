#include "canopy/ha_parse_state.h"

#include "cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int same_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int parse_number(const char *text, double *out)
{
    char *end = NULL;
    double value;
    if (text == NULL || text[0] == '\0') {
        return 0;
    }
    value = strtod(text, &end);
    if (end == text || *end != '\0') {
        return 0;
    }
    *out = value;
    return 1;
}

int canopy_ha_parse_state(const char *json, canopy_ha_state *out)
{
    cJSON *root;
    cJSON *item;
    if (json == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(out, 0, sizeof(*out));
    root = cJSON_Parse(json);
    if (root == NULL) {
        return CANOPY_ERR_ARG;
    }
    item = cJSON_GetObjectItemCaseSensitive(root, "entity_id");
    if (cJSON_IsString(item) && item->valuestring != NULL) {
        snprintf(out->entity_id, sizeof out->entity_id, "%s", item->valuestring);
    }
    item = cJSON_GetObjectItemCaseSensitive(root, "state");
    if (cJSON_IsString(item) && item->valuestring != NULL) {
        snprintf(out->state, sizeof out->state, "%s", item->valuestring);
    }
    out->gap = same_ci(out->state, "unavailable") || same_ci(out->state, "unknown");
    if (!out->gap && parse_number(out->state, &out->number)) {
        out->has_number = 1;
    }
    item = cJSON_GetObjectItemCaseSensitive(root, "attributes");
    if (cJSON_IsObject(item)) {
        cJSON *temp = cJSON_GetObjectItemCaseSensitive(item, "temperature");
        cJSON *unit = cJSON_GetObjectItemCaseSensitive(item, "unit_of_measurement");
        if (cJSON_IsNumber(temp)) {
            out->has_temperature = 1;
            out->temperature = temp->valuedouble;
        }
        if (cJSON_IsString(unit) && unit->valuestring != NULL) {
            snprintf(out->unit, sizeof out->unit, "%s", unit->valuestring);
        }
    }
    cJSON_Delete(root);
    return CANOPY_OK;
}
