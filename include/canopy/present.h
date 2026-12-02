#ifndef CANOPY_PRESENT_H
#define CANOPY_PRESENT_H

#include "canopy/model.h"

typedef struct canopy_service_choice {
    const char *label;
    const char *domain;
    const char *service;
    int needs_value;
    const char *value_label;
} canopy_service_choice;

const char *canopy_calendar_name(int kind);
const char *canopy_media_name(int media);
const char *canopy_source_name(int source);
const char *canopy_strength_name(int strength);
const char *canopy_sensor_name(int role);
const char *canopy_ec_name(int kind);
const char *canopy_volume_word(int metric);
const char *canopy_temp_word(int metric);

int canopy_parse_double(const char *text, double *out);
int canopy_message_needs_login(const char *message);
void canopy_format_fingerprint(const char *hex, char *buf, int cap);
void canopy_batch_summary(const canopy_batch *batch, int metric, char *buf, int cap);
int canopy_service_choices(const char *entity_id, canopy_service_choice *out, int cap);

#endif
