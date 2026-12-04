#ifndef CANOPY_FAKE_STORE_H
#define CANOPY_FAKE_STORE_H

#include "canopy/store.h"

#define FAKE_STORE_CAP 64
#define FAKE_KEY 128
#define FAKE_VALUE 1024
#define FAKE_DOMAIN 64
#define FAKE_BODY 1024

typedef struct fake_setting {
    char key[FAKE_KEY];
    char value[FAKE_VALUE];
} fake_setting;

typedef struct fake_command {
    int64_t operator_id;
    int64_t unix_time;
    char entity_id[CANOPY_ENTITY];
    char domain[FAKE_DOMAIN];
    char service[FAKE_DOMAIN];
    char body[FAKE_BODY];
    int http_status;
} fake_command;

typedef struct fake_store {
    int64_t next_id;
    int operator_n;
    canopy_operator operators[FAKE_STORE_CAP];
    int room_n;
    canopy_room rooms[FAKE_STORE_CAP];
    int zone_n;
    canopy_zone zones[FAKE_STORE_CAP];
    int batch_n;
    canopy_batch batches[FAKE_STORE_CAP];
    int plant_n;
    canopy_plant plants[FAKE_STORE_CAP];
    int mix_n;
    canopy_mix_record mixes[FAKE_STORE_CAP];
    int irrigation_n;
    canopy_irrigation irrigations[FAKE_STORE_CAP];
    int sample_n;
    canopy_sample samples[FAKE_STORE_CAP];
    int latest_n;
    canopy_sample latest[FAKE_STORE_CAP];
    int task_n;
    canopy_task tasks[FAKE_STORE_CAP];
    int scout_n;
    canopy_scout scouts[FAKE_STORE_CAP];
    int harvest_n;
    canopy_harvest harvests[FAKE_STORE_CAP];
    int alert_n;
    canopy_alert alerts[FAKE_STORE_CAP];
    int entity_n;
    canopy_entity entities[FAKE_STORE_CAP];
    int package_n;
    canopy_package packages[FAKE_STORE_CAP];
    int setting_n;
    fake_setting settings[FAKE_STORE_CAP];
    int command_n;
    fake_command commands[FAKE_STORE_CAP];
    int guard_n;
    char guard_name[FAKE_STORE_CAP][CANOPY_NAME];
    int guard_fails[FAKE_STORE_CAP];
    int64_t guard_until[FAKE_STORE_CAP];
} fake_store;

void fake_store_bind_extra(canopy_store *out);

void fake_store_init(fake_store *s);
void fake_store_bind(fake_store *s, canopy_store *out);
void fake_store_bind_queries(canopy_store *out);
int64_t fake_take_id(fake_store *s);
int fake_fit_copy(char *dst, size_t cap, const char *src);
int fake_alert_insert(void *ctx, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id);
int fake_alert_open(void *ctx, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated);
int fake_alert_ack(void *ctx, int64_t id);

#endif
