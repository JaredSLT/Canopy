#ifndef CANOPY_REPO_H
#define CANOPY_REPO_H

#include "canopy/store.h"

#include <sqlite3.h>

int canopy_repo_operator_count(sqlite3 *db, int *out);
int canopy_repo_operator_by_name(sqlite3 *db, const char *name, canopy_operator *out);
int canopy_repo_operator_insert(sqlite3 *db, const canopy_operator *in, int64_t *id);
int canopy_repo_operator_set_units(sqlite3 *db, int64_t id, int unit_metric);
int canopy_repo_operator_set_rates(sqlite3 *db, int64_t id, int has_hourly, double hourly_rate, int has_kwh,
                                   double kwh_rate);
int canopy_repo_operator_list(sqlite3 *db, canopy_operator *out, int cap, int *count);
int canopy_repo_operator_set_role(sqlite3 *db, int64_t id, int role);
int canopy_repo_operator_set_pin(sqlite3 *db, int64_t id, const unsigned char *salt, const unsigned char *pin_hash);
int canopy_repo_operator_commander_count(sqlite3 *db, int *out);

int canopy_repo_room_insert(sqlite3 *db, const char *name, double cubic_feet, int has_volume, int64_t *id);
int canopy_repo_room_count(sqlite3 *db, int *out);
int canopy_repo_room_at(sqlite3 *db, int index, canopy_room *out);
int canopy_repo_room_by_id(sqlite3 *db, int64_t id, canopy_room *out);
int canopy_repo_room_set_active_batch(sqlite3 *db, int64_t room_id, int64_t batch_id);
int canopy_repo_room_rename(sqlite3 *db, int64_t id, const char *name);
int canopy_repo_room_set_volume(sqlite3 *db, int64_t id, double cubic_feet, int has_volume);

int canopy_repo_zone_insert(sqlite3 *db, int64_t room_id, const char *name, double area_ft2, int has_area,
                            double watts, int has_watts, int64_t *id);
int canopy_repo_zone_count_for_room(sqlite3 *db, int64_t room_id, int *out);
int canopy_repo_zone_at_for_room(sqlite3 *db, int64_t room_id, int index, canopy_zone *out);
int canopy_repo_zone_by_id(sqlite3 *db, int64_t id, canopy_zone *out);
int canopy_repo_zone_set_load(sqlite3 *db, int64_t id, double area_ft2, int has_area, double watts, int has_watts);
int canopy_repo_zone_rename(sqlite3 *db, int64_t id, const char *name);

int canopy_repo_batch_insert(sqlite3 *db, const canopy_batch *in, int64_t *id);
int canopy_repo_batch_by_id(sqlite3 *db, int64_t id, canopy_batch *out);
int canopy_repo_batch_for_zone(sqlite3 *db, int64_t zone_id, canopy_batch *out, int cap, int *count);
int canopy_repo_batch_update(sqlite3 *db, const canopy_batch *in);

int canopy_repo_plant_insert(sqlite3 *db, const canopy_plant *in, int64_t *id);
int canopy_repo_plant_by_code(sqlite3 *db, const char *code, canopy_plant *out);
int canopy_repo_plant_search(sqlite3 *db, const char *prefix, canopy_plant *out, int cap, int *count);
int canopy_repo_plant_update(sqlite3 *db, const canopy_plant *in);
int canopy_repo_plant_list_batch(sqlite3 *db, int64_t batch_id, canopy_plant *out, int cap, int *count);

int canopy_repo_mix_insert(sqlite3 *db, const canopy_mix_record *in, int64_t *id);
int canopy_repo_mix_for_batch(sqlite3 *db, int64_t batch_id, canopy_mix_record *out, int cap, int *count);
int canopy_repo_irrigation_insert(sqlite3 *db, const canopy_irrigation *in, int64_t *id);
int canopy_repo_irrigation_last(sqlite3 *db, int64_t zone_id, canopy_irrigation *out);
int canopy_repo_irrigation_list(sqlite3 *db, int64_t zone_id, canopy_irrigation *out, int cap, int *count);

int canopy_repo_sample_insert(sqlite3 *db, const canopy_sample *in, int64_t *id);
int canopy_repo_sample_latest_room(sqlite3 *db, int64_t room_id, int role, canopy_sample *out);
int canopy_repo_latest_by_entity(sqlite3 *db, int64_t entity_row, canopy_sample *out);

int canopy_repo_task_insert(sqlite3 *db, const canopy_task *in, int64_t *id);
int canopy_repo_task_due(sqlite3 *db, int64_t now_unix, canopy_task *out, int cap, int *count);
int canopy_repo_task_complete(sqlite3 *db, int64_t id);
int canopy_repo_task_for_zone(sqlite3 *db, int64_t zone_id, canopy_task *out, int cap, int *count);
int canopy_repo_task_open(sqlite3 *db, int64_t room_id, canopy_task *out, int cap, int *count);

int canopy_repo_scout_insert(sqlite3 *db, const canopy_scout *in, int64_t *id);
int canopy_repo_scout_list(sqlite3 *db, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                           int *count);
int canopy_repo_harvest_insert(sqlite3 *db, const canopy_harvest *in, int64_t *id);
int canopy_repo_harvest_dry_total(sqlite3 *db, int64_t batch_id, double *grams, int *has);
int canopy_repo_harvest_list(sqlite3 *db, int64_t batch_id, canopy_harvest *out, int cap, int *count);

int canopy_repo_alert_insert(sqlite3 *db, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id);
int canopy_repo_alert_open(sqlite3 *db, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated);
int canopy_repo_alert_ack(sqlite3 *db, int64_t id);

int canopy_repo_entity_upsert(sqlite3 *db, const canopy_entity *in, int64_t *id);
int canopy_repo_entity_by_ha_id(sqlite3 *db, const char *entity_id, canopy_entity *out);
int canopy_repo_entity_list(sqlite3 *db, canopy_entity *out, int cap, int *count);

int canopy_repo_package_upsert(sqlite3 *db, const canopy_package *in, int64_t *id);
int canopy_repo_package_by_product(sqlite3 *db, const char *product_key, canopy_package *out);
int canopy_repo_package_set_remaining(sqlite3 *db, int64_t id, double remaining_ml);
int canopy_repo_package_list(sqlite3 *db, canopy_package *out, int cap, int *count);

int canopy_repo_setting_get(sqlite3 *db, const char *key, char *buf, int cap);
int canopy_repo_setting_set(sqlite3 *db, const char *key, const char *value);
int canopy_repo_command_log_insert(sqlite3 *db, int64_t operator_id, int64_t unix_time, const char *entity_id,
                                   const char *domain, const char *service, const char *body, int http_status);
int canopy_repo_login_guard_get(sqlite3 *db, const char *name, int *fails, int64_t *locked_until);
int canopy_repo_login_guard_set(sqlite3 *db, const char *name, int fails, int64_t locked_until);
int canopy_repo_backup(sqlite3 *db, const char *path);

#endif
