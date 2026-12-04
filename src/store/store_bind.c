#include "repo.h"
#include "canopy/db_open.h"

#include <string.h>

static int bind_operator_count(void *ctx, int *out)
{
    return canopy_repo_operator_count((sqlite3 *)ctx, out);
}

static int bind_operator_by_name(void *ctx, const char *name, canopy_operator *out)
{
    return canopy_repo_operator_by_name((sqlite3 *)ctx, name, out);
}

static int bind_operator_insert(void *ctx, const canopy_operator *in, int64_t *id)
{
    return canopy_repo_operator_insert((sqlite3 *)ctx, in, id);
}

static int bind_operator_set_units(void *ctx, int64_t id, int unit_metric)
{
    return canopy_repo_operator_set_units((sqlite3 *)ctx, id, unit_metric);
}

static int bind_operator_set_rates(void *ctx, int64_t id, int has_hourly, double hourly_rate, int has_kwh,
                                   double kwh_rate)
{
    return canopy_repo_operator_set_rates((sqlite3 *)ctx, id, has_hourly, hourly_rate, has_kwh, kwh_rate);
}

static int bind_operator_list(void *ctx, canopy_operator *out, int cap, int *count)
{
    return canopy_repo_operator_list((sqlite3 *)ctx, out, cap, count);
}

static int bind_operator_set_role(void *ctx, int64_t id, int role)
{
    return canopy_repo_operator_set_role((sqlite3 *)ctx, id, role);
}

static int bind_operator_set_pin(void *ctx, int64_t id, const unsigned char *salt, const unsigned char *pin_hash)
{
    return canopy_repo_operator_set_pin((sqlite3 *)ctx, id, salt, pin_hash);
}

static int bind_operator_commander_count(void *ctx, int *out)
{
    return canopy_repo_operator_commander_count((sqlite3 *)ctx, out);
}

static int bind_room_insert(void *ctx, const char *name, double cubic_feet, int has_volume, int64_t *id)
{
    return canopy_repo_room_insert((sqlite3 *)ctx, name, cubic_feet, has_volume, id);
}

static int bind_room_count(void *ctx, int *out)
{
    return canopy_repo_room_count((sqlite3 *)ctx, out);
}

static int bind_room_at(void *ctx, int index, canopy_room *out)
{
    return canopy_repo_room_at((sqlite3 *)ctx, index, out);
}

static int bind_room_by_id(void *ctx, int64_t id, canopy_room *out)
{
    return canopy_repo_room_by_id((sqlite3 *)ctx, id, out);
}

static int bind_room_set_active_batch(void *ctx, int64_t room_id, int64_t batch_id)
{
    return canopy_repo_room_set_active_batch((sqlite3 *)ctx, room_id, batch_id);
}

static int bind_room_rename(void *ctx, int64_t id, const char *name)
{
    return canopy_repo_room_rename((sqlite3 *)ctx, id, name);
}

static int bind_room_set_volume(void *ctx, int64_t id, double cubic_feet, int has_volume)
{
    return canopy_repo_room_set_volume((sqlite3 *)ctx, id, cubic_feet, has_volume);
}

static int bind_zone_insert(void *ctx, int64_t room_id, const char *name, double area_ft2, int has_area,
                            double watts, int has_watts, int64_t *id)
{
    return canopy_repo_zone_insert((sqlite3 *)ctx, room_id, name, area_ft2, has_area, watts, has_watts, id);
}

static int bind_zone_count_for_room(void *ctx, int64_t room_id, int *out)
{
    return canopy_repo_zone_count_for_room((sqlite3 *)ctx, room_id, out);
}

static int bind_zone_at_for_room(void *ctx, int64_t room_id, int index, canopy_zone *out)
{
    return canopy_repo_zone_at_for_room((sqlite3 *)ctx, room_id, index, out);
}

static int bind_zone_by_id(void *ctx, int64_t id, canopy_zone *out)
{
    return canopy_repo_zone_by_id((sqlite3 *)ctx, id, out);
}

static int bind_zone_set_load(void *ctx, int64_t id, double area_ft2, int has_area, double watts, int has_watts)
{
    return canopy_repo_zone_set_load((sqlite3 *)ctx, id, area_ft2, has_area, watts, has_watts);
}

static int bind_zone_rename(void *ctx, int64_t id, const char *name)
{
    return canopy_repo_zone_rename((sqlite3 *)ctx, id, name);
}

static int bind_batch_insert(void *ctx, const canopy_batch *in, int64_t *id)
{
    return canopy_repo_batch_insert((sqlite3 *)ctx, in, id);
}

static int bind_batch_by_id(void *ctx, int64_t id, canopy_batch *out)
{
    return canopy_repo_batch_by_id((sqlite3 *)ctx, id, out);
}

static int bind_batch_for_zone(void *ctx, int64_t zone_id, canopy_batch *out, int cap, int *count)
{
    return canopy_repo_batch_for_zone((sqlite3 *)ctx, zone_id, out, cap, count);
}

static int bind_batch_update(void *ctx, const canopy_batch *in)
{
    return canopy_repo_batch_update((sqlite3 *)ctx, in);
}

static int bind_plant_insert(void *ctx, const canopy_plant *in, int64_t *id)
{
    return canopy_repo_plant_insert((sqlite3 *)ctx, in, id);
}

static int bind_plant_by_code(void *ctx, const char *code, canopy_plant *out)
{
    return canopy_repo_plant_by_code((sqlite3 *)ctx, code, out);
}

static int bind_plant_search(void *ctx, const char *prefix, canopy_plant *out, int cap, int *count)
{
    return canopy_repo_plant_search((sqlite3 *)ctx, prefix, out, cap, count);
}

static int bind_plant_update(void *ctx, const canopy_plant *in)
{
    return canopy_repo_plant_update((sqlite3 *)ctx, in);
}

static int bind_plant_list_batch(void *ctx, int64_t batch_id, canopy_plant *out, int cap, int *count)
{
    return canopy_repo_plant_list_batch((sqlite3 *)ctx, batch_id, out, cap, count);
}

static int bind_mix_insert(void *ctx, const canopy_mix_record *in, int64_t *id)
{
    return canopy_repo_mix_insert((sqlite3 *)ctx, in, id);
}

static int bind_mix_for_batch(void *ctx, int64_t batch_id, canopy_mix_record *out, int cap, int *count)
{
    return canopy_repo_mix_for_batch((sqlite3 *)ctx, batch_id, out, cap, count);
}

static int bind_irrigation_insert(void *ctx, const canopy_irrigation *in, int64_t *id)
{
    return canopy_repo_irrigation_insert((sqlite3 *)ctx, in, id);
}

static int bind_irrigation_last(void *ctx, int64_t zone_id, canopy_irrigation *out)
{
    return canopy_repo_irrigation_last((sqlite3 *)ctx, zone_id, out);
}

static int bind_irrigation_list(void *ctx, int64_t zone_id, canopy_irrigation *out, int cap, int *count)
{
    return canopy_repo_irrigation_list((sqlite3 *)ctx, zone_id, out, cap, count);
}

static int bind_sample_insert(void *ctx, const canopy_sample *in, int64_t *id)
{
    return canopy_repo_sample_insert((sqlite3 *)ctx, in, id);
}

static int bind_sample_latest_room(void *ctx, int64_t room_id, int role, canopy_sample *out)
{
    return canopy_repo_sample_latest_room((sqlite3 *)ctx, room_id, role, out);
}

static int bind_latest_by_entity(void *ctx, int64_t entity_row, canopy_sample *out)
{
    return canopy_repo_latest_by_entity((sqlite3 *)ctx, entity_row, out);
}

static int bind_task_insert(void *ctx, const canopy_task *in, int64_t *id)
{
    return canopy_repo_task_insert((sqlite3 *)ctx, in, id);
}

static int bind_task_due(void *ctx, int64_t now_unix, canopy_task *out, int cap, int *count)
{
    return canopy_repo_task_due((sqlite3 *)ctx, now_unix, out, cap, count);
}

static int bind_task_complete(void *ctx, int64_t id)
{
    return canopy_repo_task_complete((sqlite3 *)ctx, id);
}

static int bind_task_for_zone(void *ctx, int64_t zone_id, canopy_task *out, int cap, int *count)
{
    return canopy_repo_task_for_zone((sqlite3 *)ctx, zone_id, out, cap, count);
}

static int bind_task_open(void *ctx, int64_t room_id, canopy_task *out, int cap, int *count)
{
    return canopy_repo_task_open((sqlite3 *)ctx, room_id, out, cap, count);
}

static int bind_scout_insert(void *ctx, const canopy_scout *in, int64_t *id)
{
    return canopy_repo_scout_insert((sqlite3 *)ctx, in, id);
}

static int bind_scout_list(void *ctx, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                           int *count)
{
    return canopy_repo_scout_list((sqlite3 *)ctx, zone_id, plant_id, zone_only, out, cap, count);
}

static int bind_harvest_insert(void *ctx, const canopy_harvest *in, int64_t *id)
{
    return canopy_repo_harvest_insert((sqlite3 *)ctx, in, id);
}

static int bind_harvest_dry_total(void *ctx, int64_t batch_id, double *grams, int *has)
{
    return canopy_repo_harvest_dry_total((sqlite3 *)ctx, batch_id, grams, has);
}

static int bind_harvest_list(void *ctx, int64_t batch_id, canopy_harvest *out, int cap, int *count)
{
    return canopy_repo_harvest_list((sqlite3 *)ctx, batch_id, out, cap, count);
}

static int bind_alert_insert(void *ctx, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id)
{
    return canopy_repo_alert_insert((sqlite3 *)ctx, entity_row, unix_ms, message, id);
}

static int bind_alert_open(void *ctx, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated)
{
    return canopy_repo_alert_open((sqlite3 *)ctx, room_id, out, cap, count, truncated);
}

static int bind_alert_ack(void *ctx, int64_t id)
{
    return canopy_repo_alert_ack((sqlite3 *)ctx, id);
}

static int bind_entity_upsert(void *ctx, const canopy_entity *in, int64_t *id)
{
    return canopy_repo_entity_upsert((sqlite3 *)ctx, in, id);
}

static int bind_entity_by_ha_id(void *ctx, const char *entity_id, canopy_entity *out)
{
    return canopy_repo_entity_by_ha_id((sqlite3 *)ctx, entity_id, out);
}

static int bind_entity_list(void *ctx, canopy_entity *out, int cap, int *count)
{
    return canopy_repo_entity_list((sqlite3 *)ctx, out, cap, count);
}

static int bind_package_upsert(void *ctx, const canopy_package *in, int64_t *id)
{
    return canopy_repo_package_upsert((sqlite3 *)ctx, in, id);
}

static int bind_package_by_product(void *ctx, const char *product_key, canopy_package *out)
{
    return canopy_repo_package_by_product((sqlite3 *)ctx, product_key, out);
}

static int bind_package_set_remaining(void *ctx, int64_t id, double remaining_ml)
{
    return canopy_repo_package_set_remaining((sqlite3 *)ctx, id, remaining_ml);
}

static int bind_package_list(void *ctx, canopy_package *out, int cap, int *count)
{
    return canopy_repo_package_list((sqlite3 *)ctx, out, cap, count);
}

static int bind_setting_get(void *ctx, const char *key, char *buf, int cap)
{
    return canopy_repo_setting_get((sqlite3 *)ctx, key, buf, cap);
}

static int bind_setting_set(void *ctx, const char *key, const char *value)
{
    return canopy_repo_setting_set((sqlite3 *)ctx, key, value);
}

static int bind_command_log_insert(void *ctx, int64_t operator_id, int64_t unix_time, const char *entity_id,
                                   const char *domain, const char *service, const char *body, int http_status)
{
    return canopy_repo_command_log_insert((sqlite3 *)ctx, operator_id, unix_time, entity_id, domain, service,
                                          body, http_status);
}

static int bind_login_guard_get(void *ctx, const char *name, int *fails, int64_t *locked_until)
{
    return canopy_repo_login_guard_get((sqlite3 *)ctx, name, fails, locked_until);
}

static int bind_login_guard_set(void *ctx, const char *name, int fails, int64_t locked_until)
{
    return canopy_repo_login_guard_set((sqlite3 *)ctx, name, fails, locked_until);
}

static int bind_backup_to(void *ctx, const char *path)
{
    return canopy_repo_backup((sqlite3 *)ctx, path);
}

void canopy_sqlite_bind(canopy_store *store, sqlite3 *db)
{
    if (store == NULL) {
        return;
    }
    memset(store, 0, sizeof(*store));
    store->ctx = db;
    store->operator_count = bind_operator_count;
    store->operator_by_name = bind_operator_by_name;
    store->operator_insert = bind_operator_insert;
    store->operator_set_units = bind_operator_set_units;
    store->operator_set_rates = bind_operator_set_rates;
    store->operator_list = bind_operator_list;
    store->operator_set_role = bind_operator_set_role;
    store->operator_set_pin = bind_operator_set_pin;
    store->operator_commander_count = bind_operator_commander_count;
    store->room_insert = bind_room_insert;
    store->room_count = bind_room_count;
    store->room_at = bind_room_at;
    store->room_by_id = bind_room_by_id;
    store->room_set_active_batch = bind_room_set_active_batch;
    store->room_rename = bind_room_rename;
    store->room_set_volume = bind_room_set_volume;
    store->zone_insert = bind_zone_insert;
    store->zone_count_for_room = bind_zone_count_for_room;
    store->zone_at_for_room = bind_zone_at_for_room;
    store->zone_by_id = bind_zone_by_id;
    store->zone_set_load = bind_zone_set_load;
    store->zone_rename = bind_zone_rename;
    store->batch_insert = bind_batch_insert;
    store->batch_by_id = bind_batch_by_id;
    store->batch_for_zone = bind_batch_for_zone;
    store->batch_update = bind_batch_update;
    store->plant_insert = bind_plant_insert;
    store->plant_by_code = bind_plant_by_code;
    store->plant_search = bind_plant_search;
    store->plant_update = bind_plant_update;
    store->plant_list_batch = bind_plant_list_batch;
    store->mix_insert = bind_mix_insert;
    store->mix_for_batch = bind_mix_for_batch;
    store->irrigation_insert = bind_irrigation_insert;
    store->irrigation_last = bind_irrigation_last;
    store->irrigation_list = bind_irrigation_list;
    store->sample_insert = bind_sample_insert;
    store->sample_latest_room = bind_sample_latest_room;
    store->latest_by_entity = bind_latest_by_entity;
    store->task_insert = bind_task_insert;
    store->task_due = bind_task_due;
    store->task_complete = bind_task_complete;
    store->task_for_zone = bind_task_for_zone;
    store->task_open = bind_task_open;
    store->scout_insert = bind_scout_insert;
    store->scout_list = bind_scout_list;
    store->harvest_insert = bind_harvest_insert;
    store->harvest_dry_total = bind_harvest_dry_total;
    store->harvest_list = bind_harvest_list;
    store->alert_insert = bind_alert_insert;
    store->alert_open = bind_alert_open;
    store->alert_ack = bind_alert_ack;
    store->entity_upsert = bind_entity_upsert;
    store->entity_by_ha_id = bind_entity_by_ha_id;
    store->entity_list = bind_entity_list;
    store->package_upsert = bind_package_upsert;
    store->package_by_product = bind_package_by_product;
    store->package_set_remaining = bind_package_set_remaining;
    store->package_list = bind_package_list;
    store->setting_get = bind_setting_get;
    store->setting_set = bind_setting_set;
    store->command_log_insert = bind_command_log_insert;
    store->login_guard_get = bind_login_guard_get;
    store->login_guard_set = bind_login_guard_set;
    store->backup_to = bind_backup_to;
}
