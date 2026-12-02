#include "ui_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int canopy_ui_irrigate_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_irrigation row;
    canopy_irrigation last;
    int shots = ui->last_shots;
    double volume = ui->last_vol_in;
    int from_store = 0;
    char *end = NULL;

    if (!canopy_role_can_log(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Viewers cannot log irrigation.");
        return CANOPY_ERR_DENIED;
    }
    if (ui->zone_id <= 0) {
        snprintf(ui->status, sizeof ui->status, "Select a plant or a room first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (ui->ask_zone && ui->zone_name[0] == '\0') {
        snprintf(ui->status, sizeof ui->status, "This room has more than one zone.");
        return CANOPY_ERR_ARG;
    }
    canopy_irrigation_clear(&row);
    if (ui->field[0] != '\0') {
        shots = (int)strtol(ui->field, &end, 10);
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            volume = strtod(end, &end);
        }
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            row.has_vol_out = 1;
            row.vol_out_gal = strtod(end, &end);
        } else if (end != NULL && *end == '-') {
            end++;
        }
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            row.has_runoff = 1;
            row.runoff_pct = strtod(end, &end);
        } else if (end != NULL && *end == '-') {
            end++;
        }
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            row.has_in_ec = 1;
            row.in_ec = strtod(end, &end);
        } else if (end != NULL && *end == '-') {
            end++;
        }
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            row.has_in_ph = 1;
            row.in_ph = strtod(end, &end);
        } else if (end != NULL && *end == '-') {
            end++;
        }
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            row.has_out_ec = 1;
            row.out_ec = strtod(end, &end);
        } else if (end != NULL && *end == '-') {
            end++;
        }
        while (end != NULL && *end == ' ') {
            end++;
        }
        if (end != NULL && *end != '\0' && *end != '-') {
            row.has_out_ph = 1;
            row.out_ph = strtod(end, &end);
        }
    } else if (store->irrigation_last != NULL && store->irrigation_last(store->ctx, ui->zone_id, &last) == CANOPY_OK) {
        from_store = 1;
        if (last.has_shots) {
            shots = last.shots;
        }
        if (last.has_vol_in) {
            volume = last.vol_in_gal;
        }
    }
    row.zone_id = ui->zone_id;
    row.operator_id = ui->op.id;
    row.unix_time = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
    row.has_shots = 1;
    row.shots = shots;
    row.has_vol_in = 1;
    if (ui->op.unit_metric && !from_store) {
        row.vol_in_gal = canopy_l_to_gal(volume);
        if (row.has_vol_out) {
            row.vol_out_gal = canopy_l_to_gal(row.vol_out_gal);
        }
    } else {
        row.vol_in_gal = volume;
    }
    if (store->irrigation_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    ui->has_last_shot = 1;
    ui->last_shots = shots;
    ui->last_vol_in = from_store && ui->op.unit_metric ? canopy_gal_to_l(volume) : volume;
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Saved %d shots, %.2f %s.", shots, ui->last_vol_in,
             ui->op.unit_metric ? "L" : "gal");
    return CANOPY_OK;
}
