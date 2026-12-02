#include "ui_private.h"

#include "canopy/pin_hash.h"
#include "canopy/pin_verify.h"
#include "canopy/role.h"

#include <openssl/rand.h>
#include <string.h>

static int finish_login(canopy_ui *ui)
{
    ui->authed = 1;
    ui->armed = 0;
    ui->screen = CANOPY_SCREEN_WORKLIST;
    ui->step = 0;
    ui->field[0] = '\0';
    ui->pin_hold[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Work list.");
    return CANOPY_OK;
}

int canopy_ui_login_enter(canopy_ui *ui, canopy_store *store)
{
    int count = 0;
    canopy_operator found;
    unsigned char salt[16];
    unsigned char hash[32];

    if (store == NULL || store->operator_count == NULL || store->operator_by_name == NULL) {
        return CANOPY_ERR_ARG;
    }
    store->operator_count(store->ctx, &count);
    if (ui->step == 0) {
        if (ui->field[0] == '\0') {
            snprintf(ui->status, sizeof ui->status, "Name required.");
            return CANOPY_ERR_ARG;
        }
        canopy_copy(ui->op.name, sizeof ui->op.name, ui->field);
        ui->field[0] = '\0';
        ui->step = 1;
        snprintf(ui->status, sizeof ui->status, "PIN for %s.", ui->op.name);
        return CANOPY_OK;
    }
    if (!canopy_pin_format_ok(ui->field)) {
        snprintf(ui->status, sizeof ui->status, "PIN is 6 digits.");
        ui->field[0] = '\0';
        return CANOPY_ERR_ARG;
    }
    if (count == 0) {
        if (ui->step == 1) {
            canopy_copy(ui->pin_hold, sizeof ui->pin_hold, ui->field);
            ui->field[0] = '\0';
            ui->step = 2;
            snprintf(ui->status, sizeof ui->status, "Repeat the PIN. First operator is commander.");
            return CANOPY_OK;
        }
        if (strcmp(ui->pin_hold, ui->field) != 0) {
            ui->field[0] = '\0';
            ui->step = 1;
            snprintf(ui->status, sizeof ui->status, "PIN did not match. Enter it again.");
            return CANOPY_ERR_DENIED;
        }
        if (RAND_bytes(salt, 16) != 1) {
            return CANOPY_ERR_IO;
        }
        if (canopy_pin_hash(ui->field, salt, hash) != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        {
            char name[CANOPY_NAME];
            canopy_copy(name, sizeof name, ui->op.name);
            canopy_operator_clear(&ui->op);
            canopy_copy(ui->op.name, sizeof ui->op.name, name);
        }
        memcpy(ui->op.salt, salt, 16);
        memcpy(ui->op.pin_hash, hash, 32);
        ui->op.role = CANOPY_ROLE_COMMANDER;
        ui->op.ppm_scale = 500.0;
        if (store->operator_insert(store->ctx, &ui->op, &ui->op.id) != CANOPY_OK) {
            return CANOPY_ERR_IO;
        }
        return finish_login(ui);
    }
    if (store->operator_by_name(store->ctx, ui->op.name, &found) != CANOPY_OK) {
        ui->step = 0;
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Unknown operator.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (canopy_pin_verify(ui->field, found.salt, found.pin_hash) != CANOPY_OK) {
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Wrong PIN.");
        return CANOPY_ERR_DENIED;
    }
    ui->op = found;
    return finish_login(ui);
}
