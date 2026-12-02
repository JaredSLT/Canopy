#include "ui_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void bind_plant(canopy_ui *ui, canopy_store *store, const canopy_plant *plant)
{
    canopy_batch batch;
    canopy_zone zone;
    ui->plant_id = plant->id;
    ui->batch_id = plant->batch_id;
    canopy_copy(ui->plant_code, sizeof ui->plant_code, plant->code);
    if (store->batch_by_id(store->ctx, plant->batch_id, &batch) == CANOPY_OK) {
        ui->zone_id = batch.zone_id;
        if (store->zone_by_id(store->ctx, batch.zone_id, &zone) == CANOPY_OK) {
            ui->room_id = zone.room_id;
            canopy_copy(ui->zone_name, sizeof ui->zone_name, zone.name);
            ui->zone_count = 0;
            store->zone_count_for_room(store->ctx, zone.room_id, &ui->zone_count);
            ui->ask_zone = (ui->zone_count == 1 && strcmp(zone.name, "Main") == 0) ? 0 : 1;
        }
    }
}

static int load_selected(canopy_ui *ui, canopy_store *store, canopy_plant *plant)
{
    if (ui->plant_id <= 0 || ui->plant_code[0] == '\0' || store->plant_by_code == NULL) {
        snprintf(ui->status, sizeof ui->status, "Select a plant code first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (store->plant_by_code(store->ctx, ui->plant_code, plant) != CANOPY_OK) {
        return CANOPY_ERR_NOT_FOUND;
    }
    return CANOPY_OK;
}

static int save_plant(canopy_ui *ui, canopy_store *store, canopy_plant *plant)
{
    if (store->plant_update == NULL || store->plant_update(store->ctx, plant) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    ui->field[0] = '\0';
    return CANOPY_OK;
}

static int is_lineage(const char *field)
{
    return strncmp(field, "new ", 4) == 0 || strncmp(field, "scout ", 6) == 0
        || strncmp(field, "breeder ", 8) == 0 || strncmp(field, "cultivar ", 9) == 0
        || strncmp(field, "lot ", 4) == 0 || strncmp(field, "mother ", 7) == 0
        || strncmp(field, "pheno ", 6) == 0 || strncmp(field, "note ", 5) == 0
        || strncmp(field, "gen ", 4) == 0 || strcmp(field, "keep") == 0
        || strcmp(field, "cut") == 0;
}

static int command_new(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_plant plant;
    int64_t id = 0;
    if (ui->batch_id <= 0) {
        snprintf(ui->status, sizeof ui->status, "Select a batch before adding a plant.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (ui->field[4] == '\0') {
        return CANOPY_ERR_ARG;
    }
    canopy_plant_clear(&plant);
    plant.batch_id = ui->batch_id;
    plant.origin_unix = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
    canopy_copy(plant.code, sizeof plant.code, ui->field + 4);
    if (store->plant_insert(store->ctx, &plant, &id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    plant.id = id;
    bind_plant(ui, store, &plant);
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Plant %s added.", ui->plant_code);
    return CANOPY_OK;
}

static int command_scout(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_scout note;
    char *severity_end = NULL;
    const char *rest;
    if (ui->plant_id <= 0 && ui->zone_id <= 0) {
        snprintf(ui->status, sizeof ui->status, "Select a plant or a zone first.");
        return CANOPY_ERR_NOT_FOUND;
    }
    memset(&note, 0, sizeof note);
    note.zone_id = ui->zone_id;
    note.plant_id = ui->plant_id;
    note.operator_id = ui->op.id;
    note.unix_time = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
    rest = ui->field + 6;
    while (*rest == ' ') {
        rest++;
    }
    if (*rest == '\0') {
        return CANOPY_ERR_ARG;
    }
    canopy_copy(note.label, sizeof note.label, rest);
    rest = strchr(note.label, ' ');
    if (rest != NULL) {
        char *label_end = note.label + (rest - note.label);
        *label_end = '\0';
        note.severity = (int)strtol(label_end + 1, &severity_end, 10);
        if (severity_end != NULL && *severity_end == ' ') {
            canopy_copy(note.action, sizeof note.action, severity_end + 1);
        }
    }
    if (store->scout_insert(store->ctx, &note, &note.id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Scout note saved.");
    return CANOPY_OK;
}

static int lineage_command(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_plant plant;
    int status;
    if (!canopy_role_can_log(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Viewers cannot change plants.");
        return CANOPY_ERR_DENIED;
    }
    if (strncmp(ui->field, "new ", 4) == 0) {
        return command_new(ui, store, clock);
    }
    if (strncmp(ui->field, "scout ", 6) == 0) {
        return command_scout(ui, store, clock);
    }
    if (strcmp(ui->field, "keep") == 0 || strcmp(ui->field, "cut") == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.disposition, sizeof plant.disposition, ui->field);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "%s marked %s.", ui->plant_code, plant.disposition);
        }
        return status;
    }
    if (strncmp(ui->field, "breeder ", 8) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.breeder, sizeof plant.breeder, ui->field + 8);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Breeder set.");
        }
        return status;
    }
    if (strncmp(ui->field, "cultivar ", 9) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.cultivar, sizeof plant.cultivar, ui->field + 9);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Cultivar set.");
        }
        return status;
    }
    if (strncmp(ui->field, "lot ", 4) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.seed_lot, sizeof plant.seed_lot, ui->field + 4);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Seed lot set.");
        }
        return status;
    }
    if (strncmp(ui->field, "mother ", 7) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.mother, sizeof plant.mother, ui->field + 7);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Mother set.");
        }
        return status;
    }
    if (strncmp(ui->field, "pheno ", 6) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.phenotype, sizeof plant.phenotype, ui->field + 6);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Phenotype set.");
        }
        return status;
    }
    if (strncmp(ui->field, "note ", 5) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        canopy_copy(plant.notes, sizeof plant.notes, ui->field + 5);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Note saved.");
        }
        return status;
    }
    if (strncmp(ui->field, "gen ", 4) == 0) {
        status = load_selected(ui, store, &plant);
        if (status != CANOPY_OK) {
            return status;
        }
        plant.clone_generation = atoi(ui->field + 4);
        status = save_plant(ui, store, &plant);
        if (status == CANOPY_OK) {
            snprintf(ui->status, sizeof ui->status, "Clone generation %d.", plant.clone_generation);
        }
        return status;
    }
    return CANOPY_ERR_NOT_FOUND;
}

int canopy_ui_plant_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    canopy_plant plant;
    if (ui->field[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (is_lineage(ui->field)) {
        return lineage_command(ui, store, clock);
    }
    if (store->plant_by_code == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (store->plant_by_code(store->ctx, ui->field, &plant) != CANOPY_OK) {
        snprintf(ui->status, sizeof ui->status, "No plant %s.", ui->field);
        return CANOPY_ERR_NOT_FOUND;
    }
    bind_plant(ui, store, &plant);
    ui->field[0] = '\0';
    snprintf(ui->status, sizeof ui->status, "Selected %s.", ui->plant_code);
    return CANOPY_OK;
}
