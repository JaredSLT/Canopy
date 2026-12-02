#include "ui_private.h"

#include "canopy/batch_cost.h"
#include "canopy/batch_week.h"
#include "canopy/inventory_draw.h"

#include <stdio.h>
#include <string.h>

static int prepare_week(canopy_ui *ui, canopy_store *store, canopy_clock *clock, canopy_batch *batch,
                        canopy_conflict *conflict)
{
    int64_t now;
    int week;
    if (ui->batch_id <= 0 || store->batch_by_id(store->ctx, ui->batch_id, batch) != CANOPY_OK) {
        snprintf(ui->status, sizeof ui->status, "Select a plant or batch first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    now = clock == NULL ? batch->start_unix : clock->now_ms(clock->ctx) / 1000;
    week = canopy_batch_week(now, batch->start_unix, batch->days_per_week, batch->week_count,
                             batch->has_week_override ? batch->week_override : 0);
    return canopy_default_mix(batch->recipe_source, batch->strength, week, batch->reservoir_gal,
                              ui->op.unit_metric, batch->extras_mask, ui->mix, CANOPY_MIX_LINES,
                              &ui->mix_count, &ui->mix_display_volume, conflict);
}

static void remember_lines(const canopy_ui *ui, char *dst, size_t cap)
{
    size_t used = 0;
    int i;
    dst[0] = '\0';
    for (i = 0; i < ui->mix_count; i++) {
        char piece[80];
        int n;
        if (ui->mix[i].ml_per_gal < 0.0) {
            continue;
        }
        n = snprintf(piece, sizeof piece, "%s %.1f ml; ", ui->mix[i].name, ui->mix[i].total_ml);
        if (n < 0 || used + (size_t)n >= cap) {
            break;
        }
        memcpy(dst + used, piece, (size_t)n);
        used += (size_t)n;
        dst[used] = '\0';
    }
}

static int price_mix(canopy_ui *ui, canopy_store *store, int64_t *ids, double *remain, int *draws,
                     int *blank, double *cost, int *shortfall)
{
    canopy_cost_part parts[CANOPY_MIX_LINES];
    int part_n = 0;
    int i;
    *draws = 0;
    *blank = 0;
    *cost = 0.0;
    *shortfall = 0;
    for (i = 0; i < ui->mix_count; i++) {
        canopy_package pkg;
        canopy_package_view view;
        canopy_draw draw;
        if (ui->mix[i].ml_per_gal < 0.0 || ui->mix[i].total_ml <= 0.0 || store->package_by_product == NULL) {
            continue;
        }
        if (store->package_by_product(store->ctx, ui->mix[i].name, &pkg) != CANOPY_OK) {
            continue;
        }
        view.size_ml = pkg.size_ml;
        view.remaining_ml = pkg.remaining_ml;
        view.has_price = pkg.has_price;
        view.price = pkg.price;
        if (canopy_inventory_draw(&view, ui->mix[i].total_ml, &draw) != CANOPY_OK) {
            continue;
        }
        ids[*draws] = pkg.id;
        remain[*draws] = draw.remaining_ml;
        if (draw.shortfall) {
            *shortfall = 1;
        }
        parts[part_n].included = 1;
        parts[part_n].has_price = draw.has_cost;
        parts[part_n].amount = draw.cost;
        part_n++;
        (*draws)++;
    }
    if (part_n == 0) {
        return CANOPY_OK;
    }
    {
        canopy_cost_total total = canopy_batch_cost_sum(parts, part_n);
        if (!total.has_value) {
            *blank = 1;
            return CANOPY_OK;
        }
        *cost = total.amount;
    }
    return CANOPY_OK;
}

static int save_mix(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_batch batch;
    canopy_conflict conflict;
    canopy_mix_record row;
    int64_t ids[CANOPY_MIX_LINES];
    double remain[CANOPY_MIX_LINES];
    int draws = 0;
    int blank = 0;
    int shortfall = 0;
    double cost = 0.0;
    int status;
    int i;
    if (ui->mix_count <= 0) {
        snprintf(ui->status, sizeof ui->status, "Press Enter to calculate, then type save.");
        return CANOPY_OK;
    }
    status = prepare_week(ui, store, clock, &batch, &conflict);
    ui->mix_metric = ui->op.unit_metric;
    if (status == CANOPY_ERR_CONFLICT) {
        canopy_copy(ui->status, sizeof ui->status, conflict.text);
        return status;
    }
    if (status != CANOPY_OK) {
        return status;
    }
    price_mix(ui, store, ids, remain, &draws, &blank, &cost, &shortfall);
    memset(&row, 0, sizeof row);
    row.batch_id = batch.id;
    row.operator_id = ui->op.id;
    row.unix_time = clock == NULL ? batch.start_unix : clock->now_ms(clock->ctx) / 1000;
    row.gallons = batch.reservoir_gal;
    remember_lines(ui, row.lines_text, sizeof row.lines_text);
    if (blank) {
        row.has_cost = 1;
        row.cost = -1.0;
    } else if (draws > 0) {
        row.has_cost = 1;
        row.cost = cost;
    }
    if (store->mix_insert == NULL || store->mix_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    for (i = 0; i < draws; i++) {
        if (store->package_set_remaining != NULL) {
            store->package_set_remaining(store->ctx, ids[i], remain[i]);
        }
    }
    ui->field[0] = '\0';
    if (blank) {
        snprintf(ui->status, sizeof ui->status, "Mix saved. A package has no price, so batch cost stays blank.");
    } else if (draws > 0) {
        snprintf(ui->status, sizeof ui->status, "Mix saved. Nutrient cost $%.2f.%s", cost,
                 shortfall ? " A bottle ran short." : "");
    } else {
        snprintf(ui->status, sizeof ui->status, "Mix saved. No matching bottles, so this mix adds no cost.");
    }
    return conflict.level == CANOPY_CONFLICT_ADVISORY ? CANOPY_OK : status;
}

int canopy_ui_mix_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_batch batch;
    canopy_conflict conflict;
    int status;
    if (!canopy_role_can_log(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Viewers cannot mix.");
        return CANOPY_ERR_DENIED;
    }
    if (strncmp(ui->field, "stock", 5) == 0) {
        return canopy_ui_stock_enter(ui, store);
    }
    if (strcmp(ui->field, "save") == 0) {
        return save_mix(ui, store, clock);
    }
    status = prepare_week(ui, store, clock, &batch, &conflict);
    ui->mix_metric = ui->op.unit_metric;
    if (status == CANOPY_ERR_NOT_FOUND) {
        return status;
    }
    if (status == CANOPY_ERR_CONFLICT || conflict.level == CANOPY_CONFLICT_ADVISORY) {
        canopy_copy(ui->status, sizeof ui->status, conflict.text);
        return status;
    }
    snprintf(ui->status, sizeof ui->status, "Week mix, %.2f %s. Type save to draw bottles.",
             ui->mix_display_volume, ui->op.unit_metric ? "L" : "gal");
    return status;
}
