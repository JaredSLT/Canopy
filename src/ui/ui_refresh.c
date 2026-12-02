#include "ui_private.h"

#include "canopy/band.h"
#include "canopy/batch_week.h"
#include "canopy/vpd_air.h"
#include "canopy/workbook_climate.h"

#include <stdio.h>

static void refresh_login(canopy_ui *ui)
{
    canopy_ui_add_line(ui, "Canopy");
    canopy_ui_add_line(ui, ui->step == 0 ? "Operator name" : "6-digit PIN");
    canopy_ui_add_line(ui, ui->field);
}

static void refresh_worklist(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_alert alerts[8];
    canopy_task tasks[8];
    int alert_n = 0;
    int task_n = 0;
    int i;
    int64_t now = clock == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
    canopy_ui_add_line(ui, "Work list");
    ui->list_count = 0;
    if (store->alert_open != NULL && store->alert_open(store->ctx, alerts, 8, &alert_n) == CANOPY_OK) {
        for (i = 0; i < alert_n; i++) {
            char line[256];
            snprintf(line, sizeof line, "Alert: %s", alerts[i].message);
            canopy_ui_add_line(ui, line);
        }
    }
    if (store->task_due != NULL && store->task_due(store->ctx, now, tasks, 8, &task_n) == CANOPY_OK) {
        for (i = 0; i < task_n && ui->list_count < CANOPY_UI_LINES; i++) {
            ui->list_ids[ui->list_count++] = tasks[i].id;
            canopy_ui_add_line(ui, tasks[i].title);
        }
    }
    if (store->room_count != NULL && store->room_at != NULL) {
        int rooms = 0;
        store->room_count(store->ctx, &rooms);
        for (i = 0; i < rooms; i++) {
            canopy_room room;
            canopy_sample temp;
            canopy_sample rh;
            if (store->room_at(store->ctx, i, &room) != CANOPY_OK || !room.has_active_batch) {
                continue;
            }
            if (store->sample_latest_room(store->ctx, room.id, CANOPY_SENSOR_AIR_TEMP, &temp) != CANOPY_OK
                || store->sample_latest_room(store->ctx, room.id, CANOPY_SENSOR_RH, &rh) != CANOPY_OK) {
                continue;
            }
            if (!temp.gap && temp.has_value && !rh.gap && rh.has_value) {
                canopy_batch batch;
                char line[CANOPY_UI_COLS];
                double vpd = canopy_vpd_air_kpa(temp.value, rh.value);
                const char *mark = "";
                if (store->batch_by_id(store->ctx, room.active_batch_id, &batch) == CANOPY_OK) {
                    int week = canopy_batch_week(now, batch.start_unix, batch.days_per_week, batch.week_count,
                                                 batch.has_week_override ? batch.week_override : 0);
                    const canopy_workbook_row *target = canopy_workbook_week(week);
                    if (target != NULL && (!canopy_in_band(temp.value, target->day_lo, target->day_hi)
                                           || !canopy_in_band(vpd, target->vpd_lo, target->vpd_hi))) {
                        mark = " out of band";
                    }
                }
                snprintf(line, sizeof line, "%s air VPD %.2f kPa%s", room.name, vpd, mark);
                canopy_ui_add_line(ui, line);
            }
        }
    }
    if (ui->line_count == 1) {
        canopy_ui_add_line(ui, "Nothing open.");
    }
}

static void refresh_rooms(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    int count = 0;
    int i;
    canopy_ui_add_line(ui, ui->ask_zone ? "Rooms. This room has more than one zone." : "Rooms.");
    if (store->room_count == NULL) {
        return;
    }
    store->room_count(store->ctx, &count);
    ui->list_count = 0;
    for (i = 0; i < count && i < CANOPY_UI_LINES - 1; i++) {
        canopy_room room;
        if (store->room_at(store->ctx, i, &room) == CANOPY_OK) {
            ui->list_ids[ui->list_count++] = room.id;
            canopy_ui_add_line(ui, room.name);
        }
    }
    canopy_ui_batch_facts(ui, store, clock);
}

static void refresh_plant(canopy_ui *ui, canopy_store *store)
{
    canopy_plant matches[8];
    int n = 0;
    int i;
    canopy_ui_add_line(ui, "Plant code");
    canopy_ui_add_line(ui, ui->field);
    if (store->plant_search != NULL && ui->field[0] != '\0'
        && store->plant_search(store->ctx, ui->field, matches, 8, &n) == CANOPY_OK) {
        for (i = 0; i < n; i++) {
            canopy_ui_add_line(ui, matches[i].code);
        }
    }
    if (ui->plant_id > 0) {
        canopy_plant selected;
        char line[256];
        snprintf(line, sizeof line, "Selected %s", ui->plant_code);
        canopy_ui_add_line(ui, line);
        if (store->plant_by_code != NULL
            && store->plant_by_code(store->ctx, ui->plant_code, &selected) == CANOPY_OK) {
            snprintf(line, sizeof line, "%s %s gen %d %s",
                     selected.breeder[0] ? selected.breeder : "-",
                     selected.cultivar[0] ? selected.cultivar : "-",
                     selected.clone_generation,
                     selected.disposition[0] ? selected.disposition : "-");
            canopy_ui_add_line(ui, line);
        }
    }
}

static void refresh_mix(canopy_ui *ui)
{
    int i;
    char line[CANOPY_UI_COLS];
    snprintf(line, sizeof line, "Mix %.2f %s", ui->mix_display_volume, ui->mix_metric ? "L" : "gal");
    canopy_ui_add_line(ui, line);
    for (i = 0; i < ui->mix_count; i++) {
        if (ui->mix[i].differs) {
            snprintf(line, sizeof line, "%s other %.2f", ui->mix[i].name, ui->mix[i].other_ml_per_gal);
        } else {
            snprintf(line, sizeof line, "%s %.2f ml", ui->mix[i].name, ui->mix[i].total_ml);
        }
        canopy_ui_add_line(ui, line);
    }
    for (i = 0; i < ui->stock_count; i++) {
        snprintf(line, sizeof line, "%.12s %.16s %.2f L %.2f g", ui->stock[i].tank, ui->stock[i].product,
                 ui->stock_out[i].stock_litres, ui->stock_out[i].delivered_g);
        canopy_ui_add_line(ui, line);
    }
    if (ui->stock_warning[0] != '\0') {
        canopy_ui_add_line(ui, ui->stock_warning);
    }
    canopy_ui_add_line(ui, canopy_mix_order_note());
}

void canopy_ui_refresh(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    if (ui == NULL) {
        return;
    }
    canopy_ui_clear_lines(ui);
    if (!ui->authed || ui->screen == CANOPY_SCREEN_LOGIN) {
        refresh_login(ui);
        return;
    }
    if (store == NULL) {
        return;
    }
    switch (ui->screen) {
    case CANOPY_SCREEN_WORKLIST:
        refresh_worklist(ui, store, clock);
        break;
    case CANOPY_SCREEN_ROOMS:
        refresh_rooms(ui, store, clock);
        break;
    case CANOPY_SCREEN_PLANT:
        refresh_plant(ui, store);
        break;
    case CANOPY_SCREEN_MIX:
        refresh_mix(ui);
        break;
    case CANOPY_SCREEN_IRRIGATE:
        canopy_ui_add_line(ui, ui->ask_zone ? "Zone required." : "Shots and volume. Enter saves.");
        canopy_ui_add_line(ui, "Nutrient bottles are drawn when a mix is saved.");
        canopy_ui_add_line(ui, ui->zone_name);
        break;
    case CANOPY_SCREEN_HARVEST:
        canopy_ui_add_line(ui, "Wet dry waste grams. Enter saves.");
        canopy_ui_batch_facts(ui, store, clock);
        break;
    case CANOPY_SCREEN_TASKS:
        canopy_ui_add_line(ui, "Enter completes the selected task. add 30 Title sets minutes.");
        break;
    case CANOPY_SCREEN_SETTINGS:
        canopy_ui_add_line(ui, ui->op.unit_metric ? "Display: C and litres" : "Display: F and gallons");
        canopy_ui_add_line(ui, "wage 20    kwh 0.15    pkg Name size_ml [price]");
        break;
    case CANOPY_SCREEN_COMMAND:
        if (!ui->armed) {
            canopy_ui_add_line(ui, "Disarmed. Commander PIN.");
        } else if (ui->step < 5) {
            canopy_ui_add_line(ui, ui->step == 1 ? "Entity id."
                                : ui->step == 2 ? "Domain."
                                : ui->step == 3 ? "Service."
                                                : "Value.");
        } else {
            char line[256];
            snprintf(line, sizeof line, "Operator %s", ui->op.name);
            canopy_ui_add_line(ui, line);
            snprintf(line, sizeof line, "Entity %s", ui->cmd_entity);
            canopy_ui_add_line(ui, line);
            snprintf(line, sizeof line, "Service %s.%s", ui->cmd_domain, ui->cmd_service);
            canopy_ui_add_line(ui, line);
            snprintf(line, sizeof line, "Payload %s", ui->cmd_value);
            canopy_ui_add_line(ui, line);
            snprintf(line, sizeof line, "State %s", ui->cmd_state[0] ? ui->cmd_state : "none");
            canopy_ui_add_line(ui, line);
        }
        break;
    default:
        canopy_ui_add_line(ui, "Canopy");
        break;
    }
}
