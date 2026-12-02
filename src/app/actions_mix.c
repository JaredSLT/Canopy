#include "actions_private.h"

#include "canopy/batch_cost.h"
#include "canopy/batch_week.h"
#include "canopy/inventory_draw.h"

static int prepare(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                   canopy_batch *batch, canopy_mix_view *view, char *msg, int cap)
{
    canopy_conflict conflict;
    int64_t now;
    int week;
    int status;
    if (store == NULL || store->batch_by_id == NULL || view == NULL
        || store->batch_by_id(store->ctx, batch_id, batch) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Select a batch first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (batch->reservoir_gal <= 0.0) {
        canopy_act_say(msg, cap, "Set the reservoir volume before mixing.");
        return CANOPY_ERR_STATE;
    }
    now = canopy_act_now(clock);
    if (now == 0) {
        now = batch->start_unix;
    }
    week = canopy_batch_week(now, batch->start_unix, batch->days_per_week, batch->week_count,
                             batch->has_week_override ? batch->week_override : 0);
    memset(view, 0, sizeof(*view));
    memset(&conflict, 0, sizeof conflict);
    status = canopy_default_mix(batch->recipe_source, batch->strength, week, batch->reservoir_gal, actor->unit_metric,
                                batch->extras_mask, view->lines, CANOPY_MIX_LINES, &view->count, &view->display_volume,
                                &conflict);
    view->metric = actor->unit_metric;
    view->week = week;
    view->conflict_level = conflict.level;
    canopy_copy(view->conflict, sizeof view->conflict, conflict.text);
    canopy_copy(view->order_note, sizeof view->order_note, canopy_mix_order_note());
    if (status == CANOPY_ERR_CONFLICT) {
        canopy_act_say(msg, cap, conflict.text);
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not build the week mix.");
        return status;
    }
    if (conflict.level == CANOPY_CONFLICT_ADVISORY) {
        canopy_act_say(msg, cap, conflict.text);
    } else {
        snprintf(msg, (size_t)cap, "Week %d mix, %.2f %s.", week, view->display_volume, actor->unit_metric ? "L" : "gal");
    }
    return conflict.level == CANOPY_CONFLICT_ADVISORY ? CANOPY_OK : status;
}

int canopy_act_mix_preview(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                           canopy_mix_view *view, char *msg, int cap)
{
    canopy_batch batch;
    if (actor == NULL || !canopy_role_can_view(actor->role)) {
        canopy_act_say(msg, cap, "Sign in first.");
        return CANOPY_ERR_DENIED;
    }
    return prepare(store, actor, clock, batch_id, &batch, view, msg, cap);
}

int canopy_act_mix_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                        canopy_mix_view *view, char *msg, int cap)
{
    canopy_batch batch;
    canopy_mix_record row;
    canopy_cost_part parts[CANOPY_MIX_LINES];
    int64_t ids[CANOPY_MIX_LINES];
    double remain[CANOPY_MIX_LINES];
    int draws = 0;
    int part_n = 0;
    int blank = 0;
    int shortfall = 0;
    int i;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    status = prepare(store, actor, clock, batch_id, &batch, view, msg, cap);
    if (status == CANOPY_ERR_CONFLICT || status != CANOPY_OK) {
        return status;
    }
    for (i = 0; i < view->count; i++) {
        canopy_package pkg;
        canopy_package_view package;
        canopy_draw draw;
        if (view->lines[i].ml_per_gal < 0.0 || view->lines[i].total_ml <= 0.0 || store->package_by_product == NULL) {
            continue;
        }
        if (store->package_by_product(store->ctx, view->lines[i].name, &pkg) != CANOPY_OK) {
            continue;
        }
        package.size_ml = pkg.size_ml;
        package.remaining_ml = pkg.remaining_ml;
        package.has_price = pkg.has_price;
        package.price = pkg.price;
        if (canopy_inventory_draw(&package, view->lines[i].total_ml, &draw) != CANOPY_OK) {
            continue;
        }
        ids[draws] = pkg.id;
        remain[draws] = draw.remaining_ml;
        if (draw.shortfall) {
            shortfall = 1;
        }
        parts[part_n].included = 1;
        parts[part_n].has_price = draw.has_cost;
        parts[part_n].amount = draw.cost;
        part_n++;
        draws++;
    }
    memset(&row, 0, sizeof row);
    row.batch_id = batch.id;
    row.operator_id = actor->id;
    row.unix_time = canopy_act_now(clock);
    if (row.unix_time == 0) {
        row.unix_time = batch.start_unix;
    }
    row.gallons = batch.reservoir_gal;
    if (part_n > 0) {
        canopy_cost_total total = canopy_batch_cost_sum(parts, part_n);
        row.has_cost = 1;
        if (!total.has_value) {
            blank = 1;
            row.cost = -1.0;
        } else {
            row.cost = total.amount;
        }
    }
    {
        size_t used = 0;
        row.lines_text[0] = '\0';
        for (i = 0; i < view->count; i++) {
            char piece[80];
            int n;
            if (view->lines[i].ml_per_gal < 0.0) {
                continue;
            }
            n = snprintf(piece, sizeof piece, "%s %.1f ml; ", view->lines[i].name, view->lines[i].total_ml);
            if (n < 0 || used + (size_t)n >= sizeof row.lines_text) {
                break;
            }
            memcpy(row.lines_text + used, piece, (size_t)n);
            used += (size_t)n;
            row.lines_text[used] = '\0';
        }
    }
    if (store->mix_insert == NULL || store->mix_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not save the mix.");
        return CANOPY_ERR_IO;
    }
    for (i = 0; i < draws; i++) {
        if (store->package_set_remaining != NULL) {
            store->package_set_remaining(store->ctx, ids[i], remain[i]);
        }
    }
    view->has_cost = row.has_cost;
    view->blank_cost = blank;
    view->shortfall = shortfall;
    view->cost = blank ? 0.0 : row.cost;
    if (blank) {
        canopy_act_say(msg, cap, "Mix saved. A bottle has no price, so the batch cost stays blank.");
    } else if (draws > 0) {
        snprintf(msg, (size_t)cap, "Mix saved. Nutrient cost $%.2f.%s", row.cost,
                 shortfall ? " A bottle ran short." : "");
    } else {
        canopy_act_say(msg, cap, "Mix saved. No matching bottles, so this mix adds no cost.");
    }
    return CANOPY_OK;
}
