#include "ui_private.h"

#include "canopy/batch_week.h"
#include "canopy/units.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int log_climate(canopy_ui *ui, canopy_store *store, canopy_clock *clock, const char *prefix, int role)
{
    canopy_sample sample;
    double value;
    size_t n = strlen(prefix);
    if (strncmp(ui->field, prefix, n) != 0) {
        return 0;
    }
    if (!canopy_role_can_log(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Viewers cannot log readings.");
        return CANOPY_ERR_DENIED;
    }
    if (ui->room_id <= 0 || store->sample_insert == NULL) {
        snprintf(ui->status, sizeof ui->status, "Select a room first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    value = atof(ui->field + n);
    if (ui->op.unit_metric && (role == CANOPY_SENSOR_AIR_TEMP || role == CANOPY_SENSOR_LEAF_TEMP)) {
        value = canopy_c_to_f(value);
    }
    canopy_sample_clear(&sample);
    sample.room_id = ui->room_id;
    sample.zone_id = ui->zone_id;
    sample.unix_ms = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx);
    sample.role = role;
    sample.has_value = 1;
    sample.value = value;
    snprintf(sample.state_text, sizeof sample.state_text, "%.4g", value);
    if (store->sample_insert(store->ctx, &sample, &sample.id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Reading stored. Air VPD uses Fahrenheit in the database.");
    return CANOPY_OK;
}

static void select_room(canopy_ui *ui, canopy_store *store, const canopy_room *room)
{
    canopy_zone zone;
    ui->room_id = room->id;
    ui->zone_count = 0;
    ui->ask_zone = 1;
    ui->zone_id = 0;
    ui->zone_name[0] = '\0';
    if (store->zone_count_for_room(store->ctx, room->id, &ui->zone_count) != CANOPY_OK) {
        return;
    }
    if (ui->zone_count == 1 && store->zone_at_for_room(store->ctx, room->id, 0, &zone) == CANOPY_OK) {
        canopy_copy(ui->zone_name, sizeof ui->zone_name, zone.name);
        ui->zone_id = zone.id;
        ui->ask_zone = strcmp(zone.name, "Main") == 0 ? 0 : 1;
    }
}

int canopy_ui_rooms_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_room room;
    int64_t id = 0;
    if (strncmp(ui->field, "add ", 4) == 0) {
        if (!canopy_role_can_log(ui->op.role)) {
            snprintf(ui->status, sizeof ui->status, "Viewers cannot add rooms.");
            return CANOPY_ERR_DENIED;
        }
        if (store->room_insert(store->ctx, ui->field + 4, 0, 0, &id) != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        store->zone_insert(store->ctx, id, "Main", 0, 0, 0, 0, &ui->zone_id);
        ui->room_id = id;
        ui->zone_count = 1;
        ui->ask_zone = 0;
        canopy_copy(ui->zone_name, sizeof ui->zone_name, "Main");
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Room added with zone Main.");
        return CANOPY_OK;
    }
    if (strncmp(ui->field, "batch ", 6) == 0 && ui->zone_id > 0) {
        canopy_batch batch;
        int64_t now = clock == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
        canopy_batch_clear(&batch);
        batch.zone_id = ui->zone_id;
        canopy_copy(batch.name, sizeof batch.name, ui->field + 6);
        batch.start_unix = now;
        batch.recipe_source = CANOPY_GH_SOURCE_PDF;
        batch.strength = CANOPY_GH_MEDIUM;
        if (store->batch_insert(store->ctx, &batch, &ui->batch_id) != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Batch %lld on %s. Printed chart, medium.",
                 (long long)ui->batch_id, ui->zone_name);
        return CANOPY_OK;
    }
    if (strcmp(ui->field, "active") == 0 && ui->room_id > 0 && ui->batch_id > 0) {
        if (!canopy_role_can_log(ui->op.role)) {
            snprintf(ui->status, sizeof ui->status, "Viewers cannot pick the climate batch.");
            return CANOPY_ERR_DENIED;
        }
        if (store->room_set_active_batch == NULL
            || store->room_set_active_batch(store->ctx, ui->room_id, ui->batch_id) != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "This batch is the room's climate target.");
        return CANOPY_OK;
    }
    if (strncmp(ui->field, "temp ", 5) == 0) {
        return log_climate(ui, store, clock, "temp ", CANOPY_SENSOR_AIR_TEMP);
    }
    if (strncmp(ui->field, "rh ", 3) == 0) {
        return log_climate(ui, store, clock, "rh ", CANOPY_SENSOR_RH);
    }
    if (strncmp(ui->field, "leaf ", 5) == 0) {
        return log_climate(ui, store, clock, "leaf ", CANOPY_SENSOR_LEAF_TEMP);
    }
    if (strncmp(ui->field, "co2 ", 4) == 0) {
        return log_climate(ui, store, clock, "co2 ", CANOPY_SENSOR_CO2);
    }
    if (strncmp(ui->field, "ppfd ", 5) == 0) {
        return log_climate(ui, store, clock, "ppfd ", CANOPY_SENSOR_PPFD);
    }
    if ((strncmp(ui->field, "area ", 5) == 0 || strncmp(ui->field, "watts ", 6) == 0) && ui->zone_id > 0) {
        canopy_zone zone;
        int area_cmd = strncmp(ui->field, "area ", 5) == 0;
        if (!canopy_role_can_log(ui->op.role)) {
            snprintf(ui->status, sizeof ui->status, "Viewers cannot edit the zone.");
            return CANOPY_ERR_DENIED;
        }
        if (store->zone_by_id == NULL || store->zone_set_load == NULL
            || store->zone_by_id(store->ctx, ui->zone_id, &zone) != CANOPY_OK) {
            return CANOPY_ERR_NOT_FOUND;
        }
        if (area_cmd) {
            zone.has_area = 1;
            zone.area_ft2 = atof(ui->field + 5);
        } else {
            zone.has_watts = 1;
            zone.watts = atof(ui->field + 6);
        }
        if (store->zone_set_load(store->ctx, zone.id, zone.area_ft2, zone.has_area, zone.watts, zone.has_watts)
            != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, area_cmd ? "Area stored in square feet." : "Fixture watts stored.");
        return CANOPY_OK;
    }
    if (strncmp(ui->field, "gal ", 4) == 0 && ui->batch_id > 0) {
        canopy_batch batch;
        if (store->batch_by_id(store->ctx, ui->batch_id, &batch) != CANOPY_OK) {
            return CANOPY_ERR_NOT_FOUND;
        }
        batch.reservoir_gal = ui->op.unit_metric ? canopy_l_to_gal(atof(ui->field + 4)) : atof(ui->field + 4);
        store->batch_update(store->ctx, &batch);
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Reservoir stored in US gallons.");
        return CANOPY_OK;
    }
    if (ui->list_count <= 0) {
        snprintf(ui->status, sizeof ui->status, "No rooms. Type: add Name");
        return CANOPY_OK;
    }
    if (store->room_at(store->ctx, ui->cursor, &room) != CANOPY_OK) {
        return CANOPY_ERR_NOT_FOUND;
    }
    select_room(ui, store, &room);
    snprintf(ui->status, sizeof ui->status, ui->ask_zone ? "Room %s. Choose a zone." : "Room %s, zone Main.", room.name);
    return CANOPY_OK;
}
