#include "actions_private.h"

#include "canopy/units.h"

int canopy_act_task_add(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t zone_id,
                        int64_t plant_id, const char *title, int minutes, int64_t due_unix, int64_t *id, char *msg,
                        int cap)
{
    canopy_task task;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->task_insert == NULL || id == NULL || title == NULL || title[0] == '\0'
        || strlen(title) >= CANOPY_NAME || minutes < 0) {
        canopy_act_say(msg, cap, "A task needs a title.");
        return CANOPY_ERR_ARG;
    }
    memset(&task, 0, sizeof task);
    task.zone_id = zone_id;
    task.plant_id = plant_id;
    task.assignee_id = actor->id;
    task.due_unix = due_unix > 0 ? due_unix : canopy_act_now(clock);
    task.minutes = minutes;
    canopy_copy(task.title, sizeof task.title, title);
    if (store->task_insert(store->ctx, &task, id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not add the task.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Task added.");
    return CANOPY_OK;
}

int canopy_act_task_complete(canopy_store *store, const canopy_operator *actor, int64_t id, char *msg, int cap)
{
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->task_complete == NULL || id <= 0
        || store->task_complete(store->ctx, id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not complete that task.");
        return CANOPY_ERR_NOT_FOUND;
    }
    canopy_act_say(msg, cap, "Task done.");
    return CANOPY_OK;
}

int canopy_act_irrigation_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t zone_id,
                               const canopy_irrigation_entry *entry, char *msg, int cap)
{
    canopy_irrigation row;
    canopy_zone zone;
    int metric;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || entry == NULL || zone_id <= 0 || store->zone_by_id == NULL || store->irrigation_insert == NULL
        || store->zone_by_id(store->ctx, zone_id, &zone) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Choose a zone before logging irrigation.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (entry->shots < 0 || entry->vol_in_display < 0.0) {
        canopy_act_say(msg, cap, "Shots and volume cannot be negative.");
        return CANOPY_ERR_ARG;
    }
    metric = actor->unit_metric;
    canopy_irrigation_clear(&row);
    row.zone_id = zone_id;
    row.operator_id = actor->id;
    row.unix_time = canopy_act_now(clock);
    row.has_shots = 1;
    row.shots = entry->shots;
    row.has_vol_in = 1;
    row.vol_in_gal = metric ? canopy_l_to_gal(entry->vol_in_display) : entry->vol_in_display;
    if (entry->has_vol_out) {
        row.has_vol_out = 1;
        row.vol_out_gal = metric ? canopy_l_to_gal(entry->vol_out_display) : entry->vol_out_display;
    }
    row.has_runoff = entry->has_runoff;
    row.runoff_pct = entry->runoff_pct;
    row.has_in_ec = entry->has_in_ec;
    row.in_ec = entry->in_ec;
    row.has_in_ph = entry->has_in_ph;
    row.in_ph = entry->in_ph;
    row.has_out_ec = entry->has_out_ec;
    row.out_ec = entry->out_ec;
    row.has_out_ph = entry->has_out_ph;
    row.out_ph = entry->out_ph;
    if (store->irrigation_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the irrigation.");
        return CANOPY_ERR_IO;
    }
    snprintf(msg, (size_t)cap, "Saved %d shots, %.2f %s.", entry->shots, entry->vol_in_display, metric ? "L" : "gal");
    return CANOPY_OK;
}

int canopy_act_harvest_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                            int has_wet, double wet_g, int has_dry, double dry_g, int has_waste, double waste_g,
                            char *msg, int cap)
{
    canopy_harvest row;
    canopy_batch batch;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->harvest_insert == NULL || store->batch_by_id == NULL
        || store->batch_by_id(store->ctx, batch_id, &batch) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Choose a batch before logging harvest.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if ((has_wet && wet_g < 0.0) || (has_dry && dry_g < 0.0) || (has_waste && waste_g < 0.0)) {
        canopy_act_say(msg, cap, "Weights cannot be negative.");
        return CANOPY_ERR_ARG;
    }
    memset(&row, 0, sizeof row);
    row.batch_id = batch_id;
    row.unix_time = canopy_act_now(clock);
    row.has_wet = has_wet;
    row.wet_g = wet_g;
    row.has_dry = has_dry;
    row.dry_g = dry_g;
    row.has_waste = has_waste;
    row.waste_g = waste_g;
    if (store->harvest_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the harvest.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Harvest lot saved.");
    return CANOPY_OK;
}

int canopy_act_scout_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t zone_id,
                          int64_t plant_id, const char *label, int severity, const char *action, char *msg, int cap)
{
    canopy_scout note;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (zone_id <= 0 && plant_id <= 0) {
        canopy_act_say(msg, cap, "Choose a plant or a zone first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (label == NULL || label[0] == '\0' || strlen(label) >= CANOPY_NAME || severity < 0 || severity > 5) {
        canopy_act_say(msg, cap, "A scout note needs a label and a severity from 0 to 5.");
        return CANOPY_ERR_ARG;
    }
    if (store == NULL || store->scout_insert == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(&note, 0, sizeof note);
    note.zone_id = zone_id;
    note.plant_id = plant_id;
    note.operator_id = actor->id;
    note.unix_time = canopy_act_now(clock);
    note.severity = severity;
    canopy_copy(note.label, sizeof note.label, label);
    if (action != NULL) {
        canopy_copy(note.action, sizeof note.action, action);
    }
    if (store->scout_insert(store->ctx, &note, &note.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the scout note.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Scout note saved.");
    return CANOPY_OK;
}

int canopy_act_climate_log(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t room_id,
                           int64_t zone_id, int role, double display_value, char *msg, int cap)
{
    canopy_sample sample;
    canopy_room room;
    double stored = display_value;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (role != CANOPY_SENSOR_AIR_TEMP && role != CANOPY_SENSOR_RH && role != CANOPY_SENSOR_LEAF_TEMP
        && role != CANOPY_SENSOR_CO2 && role != CANOPY_SENSOR_PPFD) {
        canopy_act_say(msg, cap, "That reading is not one this screen stores.");
        return CANOPY_ERR_ARG;
    }
    if (store == NULL || store->sample_insert == NULL || store->room_by_id == NULL
        || store->room_by_id(store->ctx, room_id, &room) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Choose a room first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (actor->unit_metric && (role == CANOPY_SENSOR_AIR_TEMP || role == CANOPY_SENSOR_LEAF_TEMP)) {
        stored = canopy_c_to_f(display_value);
    }
    canopy_sample_clear(&sample);
    sample.room_id = room_id;
    sample.zone_id = zone_id;
    sample.unix_ms = canopy_act_now(clock) * 1000;
    sample.role = role;
    sample.has_value = 1;
    sample.value = stored;
    snprintf(sample.state_text, sizeof sample.state_text, "%.4g", stored);
    if (store->sample_insert(store->ctx, &sample, &sample.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not store the reading.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Reading stored.");
    return CANOPY_OK;
}
