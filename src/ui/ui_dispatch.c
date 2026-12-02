#include "ui_private.h"

#include <stdio.h>

static int function_key(canopy_ui *ui, int key)
{
    if (!ui->authed || key < CANOPY_KEY_F1 || key > CANOPY_KEY_F9) {
        return 0;
    }
    ui->screen = CANOPY_SCREEN_WORKLIST + (key - CANOPY_KEY_F1);
    ui->field[0] = '\0';
    ui->step = 0;
    ui->confirm_dialog = 0;
    if (key == CANOPY_KEY_F1) {
        snprintf(ui->status, sizeof ui->status, "Work list.");
    }
    return 1;
}

int canopy_ui_handle_key(canopy_ui *ui, canopy_store *store, canopy_clock *clock,
                         canopy_transport *transport, int key)
{
    int status = CANOPY_OK;
    if (ui == NULL || store == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (key == CANOPY_KEY_UP && ui->cursor > 0) {
        ui->cursor--;
    } else if (key == CANOPY_KEY_DOWN && ui->cursor + 1 < ui->list_count) {
        ui->cursor++;
    } else if (function_key(ui, key)) {
        status = CANOPY_OK;
    } else if (key != CANOPY_KEY_ENTER) {
        canopy_ui_field_key(ui, key);
    } else if (!ui->authed || ui->screen == CANOPY_SCREEN_LOGIN) {
        status = canopy_ui_login_enter(ui, store);
    } else if (ui->screen == CANOPY_SCREEN_WORKLIST) {
        status = canopy_ui_worklist_enter(ui, store);
    } else if (ui->screen == CANOPY_SCREEN_TASKS) {
        status = canopy_ui_tasks_enter(ui, store, clock);
    } else if (ui->screen == CANOPY_SCREEN_ROOMS) {
        status = canopy_ui_rooms_enter(ui, store, clock);
    } else if (ui->screen == CANOPY_SCREEN_PLANT) {
        status = canopy_ui_plant_enter(ui, store, clock);
    } else if (ui->screen == CANOPY_SCREEN_MIX) {
        status = canopy_ui_mix_enter(ui, store, clock);
    } else if (ui->screen == CANOPY_SCREEN_IRRIGATE) {
        status = canopy_ui_irrigate_enter(ui, store, clock);
    } else if (ui->screen == CANOPY_SCREEN_HARVEST) {
        status = canopy_ui_harvest_enter(ui, store, clock);
    } else if (ui->screen == CANOPY_SCREEN_SETTINGS) {
        status = canopy_ui_settings_enter(ui, store);
    } else if (ui->screen == CANOPY_SCREEN_COMMAND) {
        status = canopy_ui_command_enter(ui, store, clock, transport);
    }
    canopy_ui_refresh(ui, store, clock);
    return status;
}
