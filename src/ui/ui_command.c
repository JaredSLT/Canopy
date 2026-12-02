#include "ui_private.h"

#include "canopy/command_policy.h"
#include "canopy/pin_verify.h"
#include "canopy/role.h"

#include <string.h>

static int climate_domain(const char *domain)
{
    return strcmp(domain, "climate") == 0 || strcmp(domain, "humidifier") == 0
        || strcmp(domain, "fan") == 0 || strcmp(domain, "light") == 0
        || strcmp(domain, "number") == 0;
}

static void disarm(canopy_ui *ui)
{
    ui->armed = 0;
    ui->confirm_dialog = 0;
    ui->step = 0;
    ui->field[0] = '\0';
}

static void remember_state(canopy_ui *ui, canopy_store *store)
{
    canopy_entity entity;
    canopy_sample latest;
    ui->cmd_state[0] = '\0';
    memset(&entity, 0, sizeof entity);
    if (store == NULL || store->entity_by_ha_id == NULL) {
        return;
    }
    if (store->entity_by_ha_id(store->ctx, ui->cmd_entity, &entity) != CANOPY_OK) {
        canopy_copy(ui->cmd_state, sizeof ui->cmd_state, "unmapped");
        return;
    }
    if (store->latest_by_entity != NULL
        && store->latest_by_entity(store->ctx, entity.id, &latest) == CANOPY_OK) {
        if (latest.gap) {
            canopy_copy(ui->cmd_state, sizeof ui->cmd_state, "unavailable");
        } else {
            canopy_copy(ui->cmd_state, sizeof ui->cmd_state, latest.state_text);
        }
    }
}

static int save_step(canopy_ui *ui, canopy_store *store)
{
    if (ui->step == 1) {
        canopy_copy(ui->cmd_entity, sizeof ui->cmd_entity, ui->field);
        ui->step = 2;
    } else if (ui->step == 2) {
        canopy_copy(ui->cmd_domain, sizeof ui->cmd_domain, ui->field);
        ui->step = 3;
    } else if (ui->step == 3) {
        canopy_copy(ui->cmd_service, sizeof ui->cmd_service, ui->field);
        ui->step = 4;
    } else if (ui->step == 4) {
        canopy_copy(ui->cmd_value, sizeof ui->cmd_value, ui->field);
        remember_state(ui, store);
        ui->step = 5;
        ui->confirm_dialog = 1;
    }
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Step %d. Confirm names you, the entity, and the payload.",
             ui->step);
    return CANOPY_OK;
}

int canopy_ui_command_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock,
                            canopy_transport *transport)
{
    canopy_arm arm;
    canopy_command_request req;
    canopy_command_result result;
    canopy_entity entity;
    canopy_sample latest;
    canopy_room room;
    int status;

    if (!canopy_role_can_arm(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Only a commander can arm commands.");
        return CANOPY_ERR_DENIED;
    }
    if (ui->step == 0) {
        if (canopy_pin_verify(ui->field, ui->op.salt, ui->op.pin_hash) != CANOPY_OK) {
            ui->field[0] = '\0';
            snprintf(ui->status, sizeof ui->status, "Commander PIN required to arm.");
            return CANOPY_ERR_DENIED;
        }
        ui->armed = 1;
        ui->step = 1;
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Armed. Entity id.");
        return CANOPY_OK;
    }
    if (ui->step < 5) {
        return save_step(ui, store);
    }
    if (transport == NULL) {
        snprintf(ui->status, sizeof ui->status, "No Home Assistant transport.");
        return CANOPY_ERR_STATE;
    }
    memset(&req, 0, sizeof req);
    memset(&arm, 0, sizeof arm);
    memset(&entity, 0, sizeof entity);
    arm.armed = ui->armed;
    arm.role = ui->op.role;
    canopy_copy(arm.operator_name, sizeof arm.operator_name, ui->op.name);
    canopy_copy(req.entity_id, sizeof req.entity_id, ui->cmd_entity);
    canopy_copy(req.domain, sizeof req.domain, ui->cmd_domain);
    canopy_copy(req.service, sizeof req.service, ui->cmd_service);
    canopy_copy(req.value, sizeof req.value, ui->cmd_value);
    canopy_copy(req.state, sizeof req.state, ui->cmd_state);
    req.mapped = store->entity_by_ha_id != NULL
        && store->entity_by_ha_id(store->ctx, req.entity_id, &entity) == CANOPY_OK;
    if (req.mapped && store->latest_by_entity != NULL
        && store->latest_by_entity(store->ctx, entity.id, &latest) == CANOPY_OK) {
        if (latest.gap) {
            canopy_copy(req.state, sizeof req.state, "unavailable");
        } else if (latest.state_text[0] != '\0') {
            canopy_copy(req.state, sizeof req.state, latest.state_text);
        }
    }
    if (climate_domain(req.domain)) {
        int ready = req.mapped && store->room_by_id != NULL
            && store->room_by_id(store->ctx, entity.room_id, &room) == CANOPY_OK
            && room.has_active_batch;
        if (!ready) {
            disarm(ui);
            snprintf(ui->status, sizeof ui->status,
                     "Pick the room's active climate batch before this command.");
            return CANOPY_ERR_STATE;
        }
    }
    status = canopy_command_commit(&arm, &req, transport, &result);
    disarm(ui);
    if (status == CANOPY_OK && store->command_log_insert != NULL && clock != NULL && clock->now_ms != NULL) {
        store->command_log_insert(store->ctx, ui->op.id, clock->now_ms(clock->ctx) / 1000,
                                  req.entity_id, req.domain, req.service, result.body, result.http_status);
    }
    snprintf(ui->status, sizeof ui->status, "%s %s", ui->op.name, canopy_status_text(status));
    return status;
}
