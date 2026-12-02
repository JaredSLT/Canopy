#include "ui_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void take_weight(char **cursor, int *has, double *grams)
{
    while (**cursor == ' ') {
        (*cursor)++;
    }
    if (**cursor == '\0') {
        return;
    }
    if (**cursor == '-') {
        (*cursor)++;
        return;
    }
    *has = 1;
    *grams = strtod(*cursor, cursor);
}

int canopy_ui_harvest_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_harvest row;
    char *cursor;
    if (!canopy_role_can_log(ui->op.role) || ui->batch_id <= 0) {
        snprintf(ui->status, sizeof ui->status, "Select a batch. Growers log harvest.");
        return CANOPY_ERR_DENIED;
    }
    memset(&row, 0, sizeof row);
    row.batch_id = ui->batch_id;
    row.unix_time = clock == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
    cursor = ui->field;
    take_weight(&cursor, &row.has_wet, &row.wet_g);
    take_weight(&cursor, &row.has_dry, &row.dry_g);
    take_weight(&cursor, &row.has_waste, &row.waste_g);
    if (store->harvest_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Harvest lot saved.");
    return CANOPY_OK;
}
