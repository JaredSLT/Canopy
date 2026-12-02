#include "ui_private.h"

#include "canopy/mix_injector.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int token(char **cursor, char *dst, size_t cap)
{
    size_t n = 0;
    while (**cursor == ' ') {
        (*cursor)++;
    }
    if (**cursor == '\0') {
        return 0;
    }
    while (**cursor != '\0' && **cursor != ' ') {
        if (n + 1 < cap) {
            dst[n++] = **cursor;
        }
        (*cursor)++;
    }
    dst[n] = '\0';
    return 1;
}

static int show_stock(canopy_ui *ui, canopy_store *store)
{
    canopy_batch batch;
    char warning[160];
    int count = 0;
    int status;
    if (ui->batch_id <= 0 || store->batch_by_id(store->ctx, ui->batch_id, &batch) != CANOPY_OK) {
        snprintf(ui->status, sizeof ui->status, "Select a batch before a stock tank.");
        return CANOPY_ERR_NOT_FOUND;
    }
    status = canopy_mix_injector(ui->stock, ui->stock_count, batch.reservoir_gal, ui->stock_reason,
                                 ui->stock_out, 8, &count, warning, (int)sizeof warning);
    if (status == CANOPY_ERR_CONFLICT) {
        snprintf(ui->status, sizeof ui->status, "Two lines share a tank. Type: stock reason your note");
        return status;
    }
    if (status != CANOPY_OK) {
        snprintf(ui->status, sizeof ui->status, "Stock line needs a tank, product, g or lb, strength, and ratio.");
        return status;
    }
    canopy_copy(ui->stock_warning, sizeof ui->stock_warning, warning);
    snprintf(ui->status, sizeof ui->status, "%d stock line%s. %s", ui->stock_count,
             ui->stock_count == 1 ? "" : "s", warning);
    return CANOPY_OK;
}

int canopy_ui_stock_enter(canopy_ui *ui, canopy_store *store)
{
    char *cursor = ui->field + 5;
    char tank[48];
    char kind[8];
    char number[32];
    canopy_injector_line line;
    if (!canopy_role_can_log(ui->op.role)) {
        snprintf(ui->status, sizeof ui->status, "Viewers cannot mix.");
        return CANOPY_ERR_DENIED;
    }
    while (*cursor == ' ') {
        cursor++;
    }
    if (strcmp(cursor, "clear") == 0) {
        ui->stock_count = 0;
        ui->stock_reason[0] = '\0';
        ui->stock_warning[0] = '\0';
        ui->field[0] = '\0';
        snprintf(ui->status, sizeof ui->status, "Stock lines cleared.");
        return CANOPY_OK;
    }
    if (strncmp(cursor, "reason ", 7) == 0) {
        canopy_copy(ui->stock_reason, sizeof ui->stock_reason, cursor + 7);
        ui->field[0] = '\0';
        show_stock(ui, store);
        return CANOPY_OK;
    }
    memset(&line, 0, sizeof line);
    if (!token(&cursor, tank, sizeof tank)) {
        snprintf(ui->status, sizeof ui->status, "stock Tank Product g|lb strength ratio");
        return CANOPY_OK;
    }
    canopy_copy(line.tank, sizeof line.tank, tank);
    line.product[0] = '\0';
    while (*cursor == ' ') {
        cursor++;
    }
    while (*cursor != '\0') {
        if (!token(&cursor, kind, sizeof kind)) {
            break;
        }
        if (strcmp(kind, "g") == 0 || strcmp(kind, "lb") == 0) {
            break;
        }
        if (line.product[0] != '\0') {
            strncat(line.product, " ", sizeof line.product - strlen(line.product) - 1);
        }
        strncat(line.product, kind, sizeof line.product - strlen(line.product) - 1);
    }
    if (strcmp(kind, "g") != 0 && strcmp(kind, "lb") != 0) {
        snprintf(ui->status, sizeof ui->status, "Strength kind is g per litre or lb per gallon.");
        return CANOPY_ERR_ARG;
    }
    line.strength_kind = strcmp(kind, "lb") == 0 ? CANOPY_STOCK_LB_PER_GAL : CANOPY_STOCK_G_PER_L;
    if (!token(&cursor, number, sizeof number) || !token(&cursor, kind, sizeof kind)) {
        snprintf(ui->status, sizeof ui->status, "stock Tank Product g|lb strength ratio");
        return CANOPY_ERR_ARG;
    }
    line.strength = strtod(number, NULL);
    line.ratio = strtod(kind, NULL);
    if (ui->stock_count >= 8) {
        snprintf(ui->status, sizeof ui->status, "Eight stock lines is the limit. stock clear starts over.");
        return CANOPY_ERR_RANGE;
    }
    ui->stock[ui->stock_count++] = line;
    ui->field[0] = '\0';
    {
        int status = show_stock(ui, store);
        if (status != CANOPY_OK) {
            ui->stock_count--;
            return status;
        }
    }
    return CANOPY_OK;
}
