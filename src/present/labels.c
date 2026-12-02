#include "canopy/present.h"

#include "canopy/batch_week.h"
#include "canopy/extras.h"
#include "canopy/gh_week.h"
#include "canopy/units.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const char *canopy_calendar_name(int kind)
{
    switch (kind) {
    case CANOPY_CAL_PHOTOPERIOD:
        return "photoperiod";
    case CANOPY_CAL_AUTOFLOWER:
        return "autoflower";
    case CANOPY_CAL_CUSTOM:
        return "custom";
    default:
        return "calendar";
    }
}

const char *canopy_media_name(int media)
{
    switch (media) {
    case CANOPY_MEDIA_HYDRO:
        return "hydro";
    case CANOPY_MEDIA_COCO:
        return "coco";
    case CANOPY_MEDIA_SOIL:
        return "soil";
    default:
        return "media";
    }
}

const char *canopy_source_name(int source)
{
    if (source == CANOPY_GH_SOURCE_PROGRAM) {
        return "program chart";
    }
    return "printed chart";
}

const char *canopy_strength_name(int strength)
{
    switch (strength) {
    case CANOPY_GH_LIGHT:
        return "light";
    case CANOPY_GH_AGGRESSIVE:
        return "aggressive";
    default:
        return "medium";
    }
}

const char *canopy_sensor_name(int role)
{
    switch (role) {
    case CANOPY_SENSOR_AIR_TEMP:
        return "Air temperature";
    case CANOPY_SENSOR_RH:
        return "Humidity";
    case CANOPY_SENSOR_LEAF_TEMP:
        return "Leaf temperature";
    case CANOPY_SENSOR_CO2:
        return "CO2";
    case CANOPY_SENSOR_PPFD:
        return "PPFD";
    case CANOPY_SENSOR_VWC:
        return "Water content";
    case CANOPY_SENSOR_EC:
        return "EC";
    case CANOPY_SENSOR_SUBSTRATE_TEMP:
        return "Substrate temperature";
    case CANOPY_SENSOR_NOTIFY:
        return "Notify";
    default:
        return "Unmapped";
    }
}

const char *canopy_ec_name(int kind)
{
    switch (kind) {
    case CANOPY_EC_BULK:
        return "bulk";
    case CANOPY_EC_PORE:
        return "pore water";
    default:
        return "none";
    }
}

const char *canopy_volume_word(int metric)
{
    return metric ? "litres" : "gallons";
}

const char *canopy_temp_word(int metric)
{
    return metric ? "C" : "F";
}

int canopy_message_needs_login(const char *message)
{
    if (message == NULL) {
        return 0;
    }
    return strstr(message, "Sign in") != NULL || strstr(message, "timed out") != NULL;
}

int canopy_parse_double(const char *text, double *out)
{
    char *end = NULL;
    double value;
    if (text == NULL || text[0] == '\0' || out == NULL) {
        return -1;
    }
    value = strtod(text, &end);
    if (end == text || *end != '\0') {
        return -1;
    }
    *out = value;
    return 0;
}

void canopy_format_fingerprint(const char *hex, char *buf, int cap)
{
    int i;
    int n = 0;
    if (buf == NULL || cap < 8) {
        return;
    }
    buf[0] = '\0';
    if (hex == NULL) {
        return;
    }
    for (i = 0; hex[i] != '\0' && n + 2 < cap; i++) {
        if (i > 0 && (i % 4) == 0 && n + 2 < cap) {
            buf[n++] = (i % 32) == 0 ? '\n' : ' ';
        }
        buf[n++] = hex[i];
    }
    buf[n] = '\0';
}

void canopy_batch_summary(const canopy_batch *batch, int metric, char *buf, int cap)
{
    double shown;
    int week = 0;
    if (buf == NULL || cap < 8) {
        return;
    }
    if (batch == NULL) {
        snprintf(buf, (size_t)cap, "No batch");
        return;
    }
    if (batch->start_unix > 0 || batch->has_week_override) {
        week = canopy_batch_week((int64_t)time(NULL), batch->start_unix, batch->days_per_week, batch->week_count,
                                 batch->has_week_override ? batch->week_override : 0);
    }
    shown = metric ? canopy_gal_to_l(batch->reservoir_gal) : batch->reservoir_gal;
    snprintf(buf, (size_t)cap, "%s, %s, week %d of %d, %s, %s, %s, %.2f %s", batch->name,
             canopy_calendar_name(batch->calendar_kind), week, batch->week_count, canopy_strength_name(batch->strength),
             canopy_source_name(batch->recipe_source), canopy_media_name(batch->media), shown, canopy_volume_word(metric));
}

static void fill_choice(canopy_service_choice *row, const char *label, const char *domain, const char *service,
                        int needs, const char *value_label)
{
    row->label = label;
    row->domain = domain;
    row->service = service;
    row->needs_value = needs;
    row->value_label = value_label;
}

int canopy_service_choices(const char *entity_id, canopy_service_choice *out, int cap)
{
    const char *dot;
    char domain[32];
    int n = 0;
    size_t len;
    if (entity_id == NULL || out == NULL || cap < 1) {
        return 0;
    }
    dot = strchr(entity_id, '.');
    if (dot == NULL || dot == entity_id) {
        return 0;
    }
    len = (size_t)(dot - entity_id);
    if (len >= sizeof domain) {
        return 0;
    }
    memcpy(domain, entity_id, len);
    domain[len] = '\0';
    if (strcmp(domain, "light") == 0 && cap >= 2) {
        fill_choice(&out[n++], "Turn on", "light", "turn_on", 0, "");
        fill_choice(&out[n++], "Turn off", "light", "turn_off", 0, "");
    } else if (strcmp(domain, "switch") == 0 && cap >= 2) {
        fill_choice(&out[n++], "Turn on", "switch", "turn_on", 0, "");
        fill_choice(&out[n++], "Turn off", "switch", "turn_off", 0, "");
    } else if (strcmp(domain, "fan") == 0 && cap >= 3) {
        fill_choice(&out[n++], "Turn on", "fan", "turn_on", 0, "");
        fill_choice(&out[n++], "Turn off", "fan", "turn_off", 0, "");
        fill_choice(&out[n++], "Set percent", "fan", "set_percentage", 1, "Fan percent");
    } else if (strcmp(domain, "valve") == 0 && cap >= 3) {
        fill_choice(&out[n++], "Open", "valve", "open_valve", 0, "");
        fill_choice(&out[n++], "Close", "valve", "close_valve", 0, "");
        fill_choice(&out[n++], "Set position", "valve", "set_valve_position", 1, "Valve position percent");
    } else if (strcmp(domain, "climate") == 0 && cap >= 1) {
        fill_choice(&out[n++], "Set temperature", "climate", "set_temperature", 1, "Temperature");
    } else if (strcmp(domain, "humidifier") == 0 && cap >= 1) {
        fill_choice(&out[n++], "Set humidity", "humidifier", "set_humidity", 1, "Humidity percent");
    } else if (strcmp(domain, "number") == 0 && cap >= 1) {
        fill_choice(&out[n++], "Set value", "number", "set_value", 1, "Value");
    }
    return n;
}
