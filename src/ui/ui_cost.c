#include "ui_private.h"

#include "canopy/batch_cost.h"
#include "canopy/batch_week.h"
#include "canopy/recipe_lookup.h"
#include "canopy/yield.h"

#include <stdio.h>

static void append_cost(canopy_ui *ui, canopy_store *store, canopy_clock *clock, const canopy_batch *batch)
{
    canopy_mix_record mixes[32];
    canopy_task tasks[32];
    canopy_cost_part parts[36];
    canopy_zone zone;
    canopy_cost_part energy;
    canopy_cost_part labor;
    canopy_cost_total total;
    int mix_n = 0;
    int task_n = 0;
    int part_n = 0;
    int minutes = 0;
    int blank = 0;
    int i;
    int64_t now;
    int week;
    int hours = 0;
    double days;
    char line[CANOPY_UI_COLS];
    if (store->mix_for_batch != NULL) {
        store->mix_for_batch(store->ctx, batch->id, mixes, 32, &mix_n);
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
        }
        part_n++;
    }
    if (store->task_for_zone != NULL && ui->zone_id > 0) {
        store->task_for_zone(store->ctx, ui->zone_id, tasks, 32, &task_n);
    }
    for (i = 0; i < task_n; i++) {
        if (tasks[i].done) {
            minutes += tasks[i].minutes;
        }
    }
    if (minutes > 0 && part_n < 36 && canopy_labor_cost(minutes, ui->op.has_hourly, ui->op.hourly_rate, &labor) == 0) {
        parts[part_n++] = labor;
        if (labor.included && !labor.has_price) {
            blank = 1;
        }
    }
    now = clock == NULL || clock->now_ms == NULL ? batch->start_unix : clock->now_ms(clock->ctx) / 1000;
    week = canopy_batch_week(now, batch->start_unix, batch->days_per_week, batch->week_count,
                             batch->has_week_override ? batch->week_override : 0);
    if (canopy_gh_lookup(batch->recipe_source, batch->strength, week) != NULL) {
        hours = canopy_gh_lookup(batch->recipe_source, batch->strength, week)->hours;
    }
    days = now > batch->start_unix ? (double)(now - batch->start_unix) / 86400.0 : 0.0;
    if (hours > 0 && days > 0.0 && ui->zone_id > 0 && store->zone_by_id != NULL
        && store->zone_by_id(store->ctx, ui->zone_id, &zone) == CANOPY_OK && zone.has_watts && part_n < 36
        && canopy_energy_cost(zone.watts, (double)hours, days, ui->op.has_kwh, ui->op.kwh_rate, &energy) == 0) {
        parts[part_n++] = energy;
    }
    total = canopy_batch_cost_sum(parts, part_n);
    if (total.has_value) {
        snprintf(line, sizeof line, "Cost $%.2f", total.amount);
    } else if (blank) {
        snprintf(line, sizeof line, "Cost blank until every used price is set.");
    } else {
        snprintf(line, sizeof line, "Cost blank.");
    }
    canopy_ui_add_line(ui, line);
}

static void append_yield(canopy_ui *ui, canopy_store *store, const canopy_batch *batch)
{
    canopy_plant plants[64];
    canopy_zone zone;
    canopy_yield yield;
    double dry = 0.0;
    int has = 0;
    int plant_n = 0;
    int has_area = 0;
    int has_watts = 0;
    double area = 0.0;
    double watts = 0.0;
    char line[CANOPY_UI_COLS];
    int used = 0;
    if (store->harvest_dry_total == NULL
        || store->harvest_dry_total(store->ctx, batch->id, &dry, &has) != CANOPY_OK || !has) {
        return;
    }
    if (store->plant_list_batch != NULL) {
        store->plant_list_batch(store->ctx, batch->id, plants, 64, &plant_n);
    }
    if (ui->zone_id > 0 && store->zone_by_id != NULL && store->zone_by_id(store->ctx, ui->zone_id, &zone) == CANOPY_OK) {
        has_area = zone.has_area;
        area = zone.area_ft2;
        has_watts = zone.has_watts;
        watts = zone.watts;
    }
    if (canopy_yield_compute(dry, plant_n, has_area, area, has_watts, watts, &yield) != CANOPY_OK) {
        return;
    }
    used = snprintf(line, sizeof line, "Yield");
    if (yield.has_per_plant && used > 0 && used < (int)sizeof line) {
        used += snprintf(line + used, sizeof line - (size_t)used, " %.2f g/plant", yield.g_per_plant);
    }
    if (yield.has_per_ft2 && used > 0 && used < (int)sizeof line) {
        used += snprintf(line + used, sizeof line - (size_t)used, " %.2f g/ft2", yield.g_per_ft2);
    }
    if (yield.has_per_watt && used > 0 && used < (int)sizeof line) {
        used += snprintf(line + used, sizeof line - (size_t)used, " %.3f g/W", yield.g_per_watt);
    }
    if (used > 5) {
        canopy_ui_add_line(ui, line);
    }
}

void canopy_ui_batch_facts(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_batch batch;
    if (ui->batch_id <= 0 || store->batch_by_id == NULL
        || store->batch_by_id(store->ctx, ui->batch_id, &batch) != CANOPY_OK) {
        return;
    }
    append_cost(ui, store, clock, &batch);
    append_yield(ui, store, &batch);
}
