#include "ui_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int canopy_ui_tasks_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    if (!canopy_role_can_log(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Viewers cannot log tasks.");
        return CANOPY_ERR_DENIED;
    }
    if (ui->field[0] != '\0' && strncmp(ui->field, "add ", 4) == 0) {
        canopy_task task;
        const char *title = ui->field + 4;
        char *end = NULL;
        double minutes = strtod(title, &end);
        memset(&task, 0, sizeof task);
        task.zone_id = ui->zone_id;
        task.plant_id = ui->plant_id;
        task.assignee_id = ui->op.id;
        task.due_unix = clock == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
        if (end != title && *end == ' ' && minutes >= 0.0) {
            task.minutes = (int)minutes;
            title = end + 1;
        }
        canopy_copy(task.title, sizeof task.title, title);
        if (store->task_insert(store->ctx, &task, &task.id) != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Task added.");
        return CANOPY_OK;
    }
    if (ui->cursor >= 0 && ui->cursor < ui->list_count && store->task_complete != NULL) {
        store->task_complete(store->ctx, ui->list_ids[ui->cursor]);
        snprintf(ui->status, sizeof ui->status, "Task done.");
        return CANOPY_OK;
    }
    snprintf(ui->status, sizeof ui->status, "No task selected.");
    return CANOPY_OK;
}

int canopy_ui_worklist_enter(canopy_ui *ui, canopy_store *store)
{
    return canopy_ui_tasks_enter(ui, store, NULL);
}
