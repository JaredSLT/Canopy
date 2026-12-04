#define _POSIX_C_SOURCE 200809L

#include "actions_private.h"

#include "canopy/band.h"
#include "canopy/batch_cost.h"
#include "canopy/batch_week.h"
#include "canopy/command_policy.h"
#include "canopy/recipe_lookup.h"
#include "canopy/units.h"
#include "canopy/vpd_air.h"
#include "canopy/workbook_climate.h"
#include "canopy/yield.h"

#include <sys/stat.h>
#include <time.h>

int canopy_act_cost(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                    canopy_cost_view *view, char *msg, int cap)
{
    canopy_batch batch;
    canopy_zone zone;
    canopy_mix_record mixes[32];
    canopy_task tasks[32];
    canopy_cost_part parts[40];
    canopy_cost_part labor;
    canopy_cost_part energy;
    double nutrient_amt = 0.0;
    int show_nutrient = 0;
    int show_labor = 0;
    int show_energy = 0;
    canopy_cost_total total;
    canopy_plant plants[64];
    canopy_yield yield;
    int mix_n = 0;
    int task_n = 0;
    int plant_n = 0;
    int part_n = 0;
    int minutes = 0;
    int blank = 0;
    int i;
    int week;
    int hours = 0;
    double days;
    double dry = 0.0;
    int has_dry = 0;
    int64_t now;
    if (view == NULL || actor == NULL || store == NULL || store->batch_by_id == NULL
        || store->batch_by_id(store->ctx, batch_id, &batch) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Select a batch first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    memset(view, 0, sizeof(*view));
    memset(&labor, 0, sizeof labor);
    memset(&energy, 0, sizeof energy);
    now = canopy_act_now(clock);
    if (now == 0) {
        now = batch.start_unix;
    }
    week = canopy_batch_week(now, batch.start_unix, batch.days_per_week, batch.week_count,
                             batch.has_week_override ? batch.week_override : 0);
    view->week = week;
    if (store->mix_for_batch != NULL) {
        store->mix_for_batch(store->ctx, batch.id, mixes, 32, &mix_n);
    }
    for (i = 0; i < mix_n && part_n < 32; i++) {
        if (!mixes[i].has_cost) {
            continue;
        }
        parts[part_n].included = 1;
        parts[part_n].has_price = mixes[i].cost >= 0.0;
        parts[part_n].amount = mixes[i].cost >= 0.0 ? mixes[i].cost : 0.0;
        if (!parts[part_n].has_price) {
            blank = 1;
        } else {
            show_nutrient = 1;
            nutrient_amt += mixes[i].cost;
        }
        part_n++;
    }
    if (store->task_for_zone != NULL) {
        store->task_for_zone(store->ctx, batch.zone_id, tasks, 32, &task_n);
    }
    for (i = 0; i < task_n; i++) {
        if (tasks[i].done) {
            minutes += tasks[i].minutes;
        }
    }
    if (minutes > 0 && part_n < 40 && canopy_labor_cost(minutes, actor->has_hourly, actor->hourly_rate, &labor) == 0) {
        parts[part_n++] = labor;
        if (labor.included) {
            show_labor = 1;
        }
    }
    if (canopy_gh_lookup(batch.recipe_source, batch.strength, week) != NULL) {
        hours = canopy_gh_lookup(batch.recipe_source, batch.strength, week)->hours;
    }
    days = now > batch.start_unix ? (double)(now - batch.start_unix) / 86400.0 : 0.0;
    if (hours > 0 && days > 0.0 && store->zone_by_id != NULL
        && store->zone_by_id(store->ctx, batch.zone_id, &zone) == CANOPY_OK && zone.has_watts && part_n < 40
        && canopy_energy_cost(zone.watts, (double)hours, days, actor->has_kwh, actor->kwh_rate, &energy) == 0) {
        parts[part_n++] = energy;
        if (energy.included) {
            show_energy = 1;
        }
    }
    total = canopy_batch_cost_sum(parts, part_n);
    view->blank = blank;
    view->has_cost = total.has_value;
    view->amount = total.has_value ? total.amount : 0.0;
    if (store->harvest_dry_total != NULL && store->harvest_dry_total(store->ctx, batch.id, &dry, &has_dry) == CANOPY_OK
        && has_dry) {
        int has_area = 0;
        int has_watts = 0;
        double area = 0.0;
        double watts = 0.0;
        view->has_dry = 1;
        view->dry_g = dry;
        if (store->plant_list_batch != NULL) {
            store->plant_list_batch(store->ctx, batch.id, plants, 64, &plant_n);
        }
        if (store->zone_by_id != NULL && store->zone_by_id(store->ctx, batch.zone_id, &zone) == CANOPY_OK) {
            has_area = zone.has_area;
            area = zone.area_ft2;
            has_watts = zone.has_watts;
            watts = zone.watts;
        }
        if (canopy_yield_compute(dry, plant_n, has_area, area, has_watts, watts, &yield) == CANOPY_OK) {
            view->has_per_plant = yield.has_per_plant;
            view->has_per_ft2 = yield.has_per_ft2;
            view->has_per_watt = yield.has_per_watt;
            view->g_per_plant = yield.g_per_plant;
            view->g_per_ft2 = yield.g_per_ft2;
            view->g_per_watt = yield.g_per_watt;
        }
    }
    if (blank) {
        canopy_copy(view->text, sizeof view->text, "Cost stays blank until every used price is set.");
    } else if (!view->has_cost) {
        canopy_copy(view->text, sizeof view->text, "No cost yet.");
    } else {
        int used = 0;
        if (show_nutrient) {
            used += snprintf(view->text + used, sizeof view->text - (size_t)used, "Nutrients $%.2f", nutrient_amt);
        }
        if (show_labor && used < (int)sizeof view->text) {
            used += snprintf(view->text + used, sizeof view->text - (size_t)used, "%sLabor $%.2f", used > 0 ? "\n" : "",
                             labor.amount);
        }
        if (show_energy && used < (int)sizeof view->text) {
            used += snprintf(view->text + used, sizeof view->text - (size_t)used, "%sEnergy $%.2f", used > 0 ? "\n" : "",
                             energy.amount);
        }
        if (used < (int)sizeof view->text) {
            snprintf(view->text + used, sizeof view->text - (size_t)used, "%sCost $%.2f.", used > 0 ? "\n" : "",
                     view->amount);
        }
    }
    canopy_act_say(msg, cap, view->text);
    return CANOPY_OK;
}

static void read_role(canopy_store *store, int64_t room_id, int role, int *has, double *value)
{
    canopy_sample sample;
    *has = 0;
    if (store->sample_latest_room == NULL
        || store->sample_latest_room(store->ctx, room_id, role, &sample) != CANOPY_OK) {
        return;
    }
    if (!sample.gap && sample.has_value) {
        *has = 1;
        *value = sample.value;
    }
}

int canopy_act_climate(canopy_store *store, canopy_clock *clock, int64_t room_id, int unit_metric,
                       canopy_climate_view *view, char *msg, int cap)
{
    canopy_room room;
    canopy_batch batch;
    const canopy_workbook_row *target;
    int64_t now;
    if (view == NULL || store == NULL || store->room_by_id == NULL
        || store->room_by_id(store->ctx, room_id, &room) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Choose a room first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    memset(view, 0, sizeof(*view));
    view->metric = unit_metric;
    read_role(store, room_id, CANOPY_SENSOR_AIR_TEMP, &view->has_temp, &view->temp);
    read_role(store, room_id, CANOPY_SENSOR_RH, &view->has_rh, &view->rh);
    read_role(store, room_id, CANOPY_SENSOR_LEAF_TEMP, &view->has_leaf, &view->leaf);
    read_role(store, room_id, CANOPY_SENSOR_CO2, &view->has_co2, &view->co2);
    read_role(store, room_id, CANOPY_SENSOR_PPFD, &view->has_ppfd, &view->ppfd);
    if (view->has_temp && unit_metric) {
        view->temp = canopy_f_to_c(view->temp);
    }
    if (view->has_leaf && unit_metric) {
        view->leaf = canopy_f_to_c(view->leaf);
    }
    if (view->has_temp && view->has_rh) {
        double temp_f = unit_metric ? canopy_c_to_f(view->temp) : view->temp;
        view->has_vpd = 1;
        view->vpd = canopy_vpd_air_kpa(temp_f, view->rh);
    }
    now = canopy_act_now(clock);
    if (room.has_active_batch && store->batch_by_id != NULL
        && store->batch_by_id(store->ctx, room.active_batch_id, &batch) == CANOPY_OK) {
        view->week = canopy_batch_week(now == 0 ? batch.start_unix : now, batch.start_unix, batch.days_per_week,
                                       batch.week_count, batch.has_week_override ? batch.week_override : 0);
        target = canopy_workbook_week(view->week);
        if (target != NULL && view->has_temp && view->has_vpd) {
            double temp_f = unit_metric ? canopy_c_to_f(view->temp) : view->temp;
            if (!canopy_in_band(temp_f, target->day_lo, target->day_hi)
                || !canopy_in_band(view->vpd, target->vpd_lo, target->vpd_hi)) {
                view->out_of_band = 1;
            }
        }
    }
    if (!view->has_temp && !view->has_rh) {
        canopy_copy(view->text, sizeof view->text, "No air reading yet.");
    } else if (view->has_vpd) {
        snprintf(view->text, sizeof view->text, "Air VPD %.2f kPa%s.", view->vpd, view->out_of_band ? ", out of band" : "");
    } else {
        canopy_copy(view->text, sizeof view->text, "Waiting for both temperature and humidity.");
    }
    canopy_act_say(msg, cap, view->text);
    return CANOPY_OK;
}

int canopy_act_package_save(canopy_store *store, const canopy_operator *actor, const char *name, double size_ml,
                            double remaining_ml, int has_price, double price, char *msg, int cap)
{
    canopy_package pkg;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (name == NULL || name[0] == '\0' || strlen(name) >= CANOPY_NAME || size_ml <= 0.0) {
        canopy_act_say(msg, cap, "A bottle needs a name and a size in millilitres.");
        return CANOPY_ERR_ARG;
    }
    if (remaining_ml < 0.0 || remaining_ml > size_ml) {
        canopy_act_say(msg, cap, "Remaining millilitres must be from 0 through the bottle size.");
        return CANOPY_ERR_ARG;
    }
    memset(&pkg, 0, sizeof pkg);
    canopy_copy(pkg.product_key, sizeof pkg.product_key, name);
    pkg.size_ml = size_ml;
    pkg.remaining_ml = remaining_ml;
    pkg.has_price = has_price;
    pkg.price = price;
    if (store == NULL || store->package_upsert == NULL || store->package_upsert(store->ctx, &pkg, &pkg.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the bottle.");
        return CANOPY_ERR_IO;
    }
    if (has_price) {
        snprintf(msg, (size_t)cap, "Bottle %s, $%.2f.", name, price);
    } else {
        snprintf(msg, (size_t)cap, "Bottle %s, price blank.", name);
    }
    return CANOPY_OK;
}

int canopy_act_units(canopy_store *store, canopy_operator *actor, int unit_metric, char *msg, int cap)
{
    if (actor == NULL) {
        return CANOPY_ERR_ARG;
    }
    actor->unit_metric = unit_metric ? 1 : 0;
    if (store != NULL && store->operator_set_units != NULL && actor->id > 0
        && store->operator_set_units(store->ctx, actor->id, actor->unit_metric) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the display units.");
        return CANOPY_ERR_IO;
    }
    snprintf(msg, (size_t)cap, "Display units: %s. Storage stays F and US gallons.",
             actor->unit_metric ? "C and litres" : "F and gallons");
    return CANOPY_OK;
}

int canopy_act_rates(canopy_store *store, canopy_operator *actor, int has_hourly, double hourly_rate, int has_kwh,
                     double kwh_rate, char *msg, int cap)
{
    if (actor == NULL || hourly_rate < 0.0 || kwh_rate < 0.0) {
        canopy_act_say(msg, cap, "Rates cannot be negative.");
        return CANOPY_ERR_ARG;
    }
    actor->has_hourly = has_hourly;
    actor->hourly_rate = hourly_rate;
    actor->has_kwh = has_kwh;
    actor->kwh_rate = kwh_rate;
    if (store == NULL || store->operator_set_rates == NULL
        || store->operator_set_rates(store->ctx, actor->id, has_hourly, hourly_rate, has_kwh, kwh_rate) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the rates.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Labor and energy rates saved.");
    return CANOPY_OK;
}

int canopy_act_alert_ack(canopy_store *store, const canopy_operator *actor, int64_t id, char *msg, int cap)
{
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->alert_ack == NULL || store->alert_ack(store->ctx, id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not acknowledge the alert.");
        return CANOPY_ERR_NOT_FOUND;
    }
    canopy_act_say(msg, cap, "Alert acknowledged.");
    return CANOPY_OK;
}

int canopy_act_entity_map(canopy_store *store, const canopy_operator *actor, const canopy_entity *entity, char *msg,
                          int cap)
{
    canopy_entity row;
    int64_t id = 0;
    int status = canopy_act_need_arm(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (entity == NULL || entity->entity_id[0] == '\0' || store == NULL || store->entity_upsert == NULL) {
        canopy_act_say(msg, cap, "An entity id is required.");
        return CANOPY_ERR_ARG;
    }
    row = *entity;
    if (store->entity_upsert(store->ctx, &row, &id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not map the entity.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Entity mapped.");
    return CANOPY_OK;
}

static int climate_domain(const char *domain)
{
    return strcmp(domain, "climate") == 0 || strcmp(domain, "humidifier") == 0 || strcmp(domain, "fan") == 0
        || strcmp(domain, "light") == 0 || strcmp(domain, "number") == 0;
}

int canopy_act_command(canopy_store *store, const canopy_operator *actor, canopy_clock *clock,
                       canopy_transport *transport, int armed, const char *entity_id, const char *domain,
                       const char *service, const char *value, char *msg, int cap)
{
    canopy_arm arm;
    canopy_command_request req;
    canopy_command_result result;
    canopy_entity entity;
    canopy_sample latest;
    canopy_room room;
    int status = canopy_act_need_arm(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (!armed) {
        canopy_act_say(msg, cap, "Enter your PIN to arm device commands.");
        return CANOPY_ERR_DENIED;
    }
    if (transport == NULL || transport->exchange == NULL) {
        canopy_act_say(msg, cap, "Home Assistant is not configured.");
        return CANOPY_ERR_STATE;
    }
    memset(&req, 0, sizeof req);
    memset(&arm, 0, sizeof arm);
    memset(&entity, 0, sizeof entity);
    arm.armed = 1;
    arm.role = actor->role;
    canopy_copy(arm.operator_name, sizeof arm.operator_name, actor->name);
    canopy_copy(req.entity_id, sizeof req.entity_id, entity_id == NULL ? "" : entity_id);
    canopy_copy(req.domain, sizeof req.domain, domain == NULL ? "" : domain);
    canopy_copy(req.service, sizeof req.service, service == NULL ? "" : service);
    canopy_copy(req.value, sizeof req.value, value == NULL ? "" : value);
    req.mapped = store != NULL && store->entity_by_ha_id != NULL
        && store->entity_by_ha_id(store->ctx, req.entity_id, &entity) == CANOPY_OK;
    if (!req.mapped) {
        canopy_act_say(msg, cap, "That entity is not mapped.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (!entity.writable) {
        canopy_act_say(msg, cap, "That entity is not marked writable.");
        return CANOPY_ERR_DENIED;
    }
    if (store->latest_by_entity != NULL && store->latest_by_entity(store->ctx, entity.id, &latest) == CANOPY_OK) {
        if (latest.gap) {
            canopy_copy(req.state, sizeof req.state, "unavailable");
        } else {
            canopy_copy(req.state, sizeof req.state, latest.state_text);
        }
    }
    if (climate_domain(req.domain)) {
        int ready = store->room_by_id != NULL && store->room_by_id(store->ctx, entity.room_id, &room) == CANOPY_OK
            && room.has_active_batch;
        if (!ready) {
            canopy_act_say(msg, cap, "Pick the room's active climate batch before this command.");
            return CANOPY_ERR_STATE;
        }
    }
    status = canopy_command_commit(&arm, &req, transport, &result);
    if (status == CANOPY_OK && store->command_log_insert != NULL) {
        store->command_log_insert(store->ctx, actor->id, canopy_act_now(clock), req.entity_id, req.domain, req.service,
                                  result.body, result.http_status);
    }
    if (status == CANOPY_OK) {
        snprintf(msg, (size_t)cap, "%s sent %s.%s.", actor->name, req.entity_id, req.service);
    } else if (status == CANOPY_ERR_STATE) {
        canopy_act_say(msg, cap, "The entity is unavailable.");
    } else if (status == CANOPY_ERR_DENIED) {
        canopy_act_say(msg, cap, "That service is not allowed.");
    } else {
        canopy_act_say(msg, cap, "The command was not sent.");
    }
    return status;
}

int canopy_act_backup(canopy_store *store, const canopy_operator *actor, const char *db_path, char *out_path, int out_cap,
                      char *msg, int cap)
{
    char dir[512];
    time_t now;
    struct tm parts;
    int n;
    int status = canopy_act_need_arm(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->backup_to == NULL || db_path == NULL || out_path == NULL || out_cap < 16) {
        canopy_act_say(msg, cap, "Backup is not available.");
        return CANOPY_ERR_ARG;
    }
    n = snprintf(dir, sizeof dir, "%s", db_path);
    while (n > 0 && dir[n - 1] != '/') {
        dir[--n] = '\0';
    }
    if (n <= 0 || n + 48 >= (int)sizeof dir) {
        canopy_act_say(msg, cap, "Could not choose a backup folder.");
        return CANOPY_ERR_IO;
    }
    memcpy(dir + n, "backups", 8);
    mkdir(dir, 0700);
    now = time(NULL);
    gmtime_r(&now, &parts);
    n = snprintf(out_path, (size_t)out_cap, "%s/canopy-%04d%02d%02d-%02d%02d%02d.sqlite", dir, parts.tm_year + 1900,
                 parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min, parts.tm_sec);
    if (n < 0 || n >= out_cap) {
        canopy_act_say(msg, cap, "Could not name the backup.");
        return CANOPY_ERR_RANGE;
    }
    if (store->backup_to(store->ctx, out_path) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not write the backup.");
        return CANOPY_ERR_IO;
    }
    snprintf(msg, (size_t)cap, "Backup written to %s.", out_path);
    return CANOPY_OK;
}
