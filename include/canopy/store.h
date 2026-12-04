#ifndef CANOPY_STORE_H
#define CANOPY_STORE_H

#include "canopy/model.h"
#include "canopy/status.h"

typedef struct canopy_store {
    void *ctx;
    int (*operator_count)(void *ctx, int *out);
    int (*operator_by_name)(void *ctx, const char *name, canopy_operator *out);
    int (*operator_insert)(void *ctx, const canopy_operator *in, int64_t *id);
    int (*operator_set_units)(void *ctx, int64_t id, int unit_metric);
    int (*operator_set_rates)(void *ctx, int64_t id, int has_hourly, double hourly_rate, int has_kwh,
                              double kwh_rate);
    int (*operator_list)(void *ctx, canopy_operator *out, int cap, int *count);
    int (*operator_set_role)(void *ctx, int64_t id, int role);
    int (*operator_set_pin)(void *ctx, int64_t id, const unsigned char *salt, const unsigned char *pin_hash);
    int (*operator_commander_count)(void *ctx, int *out);

    int (*room_insert)(void *ctx, const char *name, double cubic_feet, int has_volume, int64_t *id);
    int (*room_count)(void *ctx, int *out);
    int (*room_at)(void *ctx, int index, canopy_room *out);
    int (*room_by_id)(void *ctx, int64_t id, canopy_room *out);
    int (*room_set_active_batch)(void *ctx, int64_t room_id, int64_t batch_id);
    int (*room_rename)(void *ctx, int64_t id, const char *name);
    int (*room_set_volume)(void *ctx, int64_t id, double cubic_feet, int has_volume);

    int (*zone_insert)(void *ctx, int64_t room_id, const char *name, double area_ft2, int has_area,
                       double watts, int has_watts, int64_t *id);
    int (*zone_count_for_room)(void *ctx, int64_t room_id, int *out);
    int (*zone_at_for_room)(void *ctx, int64_t room_id, int index, canopy_zone *out);
    int (*zone_by_id)(void *ctx, int64_t id, canopy_zone *out);
    int (*zone_set_load)(void *ctx, int64_t id, double area_ft2, int has_area, double watts, int has_watts);
    int (*zone_rename)(void *ctx, int64_t id, const char *name);

    int (*batch_insert)(void *ctx, const canopy_batch *in, int64_t *id);
    int (*batch_by_id)(void *ctx, int64_t id, canopy_batch *out);
    int (*batch_for_zone)(void *ctx, int64_t zone_id, canopy_batch *out, int cap, int *count);
    int (*batch_update)(void *ctx, const canopy_batch *in);

    int (*plant_insert)(void *ctx, const canopy_plant *in, int64_t *id);
    int (*plant_by_code)(void *ctx, const char *code, canopy_plant *out);
    int (*plant_search)(void *ctx, const char *prefix, canopy_plant *out, int cap, int *count);
    int (*plant_update)(void *ctx, const canopy_plant *in);
    int (*plant_list_batch)(void *ctx, int64_t batch_id, canopy_plant *out, int cap, int *count);

    int (*mix_insert)(void *ctx, const canopy_mix_record *in, int64_t *id);
    int (*mix_for_batch)(void *ctx, int64_t batch_id, canopy_mix_record *out, int cap, int *count);
    int (*irrigation_insert)(void *ctx, const canopy_irrigation *in, int64_t *id);
    int (*irrigation_last)(void *ctx, int64_t zone_id, canopy_irrigation *out);
    int (*irrigation_list)(void *ctx, int64_t zone_id, canopy_irrigation *out, int cap, int *count);

    int (*sample_insert)(void *ctx, const canopy_sample *in, int64_t *id);
    int (*sample_latest_room)(void *ctx, int64_t room_id, int role, canopy_sample *out);
    int (*latest_by_entity)(void *ctx, int64_t entity_row, canopy_sample *out);

    int (*task_insert)(void *ctx, const canopy_task *in, int64_t *id);
    int (*task_due)(void *ctx, int64_t now_unix, canopy_task *out, int cap, int *count);
    int (*task_complete)(void *ctx, int64_t id);
    int (*task_for_zone)(void *ctx, int64_t zone_id, canopy_task *out, int cap, int *count);
    int (*task_open)(void *ctx, int64_t room_id, canopy_task *out, int cap, int *count);

    int (*scout_insert)(void *ctx, const canopy_scout *in, int64_t *id);
    int (*scout_list)(void *ctx, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                      int *count);
    int (*harvest_insert)(void *ctx, const canopy_harvest *in, int64_t *id);
    int (*harvest_dry_total)(void *ctx, int64_t batch_id, double *grams, int *has);
    int (*harvest_list)(void *ctx, int64_t batch_id, canopy_harvest *out, int cap, int *count);

    int (*alert_insert)(void *ctx, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id);
    int (*alert_open)(void *ctx, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated);
    int (*alert_ack)(void *ctx, int64_t id);

    int (*entity_upsert)(void *ctx, const canopy_entity *in, int64_t *id);
    int (*entity_by_ha_id)(void *ctx, const char *entity_id, canopy_entity *out);
    int (*entity_list)(void *ctx, canopy_entity *out, int cap, int *count);

    int (*package_upsert)(void *ctx, const canopy_package *in, int64_t *id);
    int (*package_by_product)(void *ctx, const char *product_key, canopy_package *out);
    int (*package_set_remaining)(void *ctx, int64_t id, double remaining_ml);
    int (*package_list)(void *ctx, canopy_package *out, int cap, int *count);

    int (*setting_get)(void *ctx, const char *key, char *buf, int cap);
    int (*setting_set)(void *ctx, const char *key, const char *value);
    int (*command_log_insert)(void *ctx, int64_t operator_id, int64_t unix_time, const char *entity_id,
                              const char *domain, const char *service, const char *body, int http_status);
    int (*login_guard_get)(void *ctx, const char *name, int *fails, int64_t *locked_until);
    int (*login_guard_set)(void *ctx, const char *name, int fails, int64_t locked_until);
    int (*backup_to)(void *ctx, const char *path);
} canopy_store;

#endif
