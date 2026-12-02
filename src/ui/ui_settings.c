#include "ui_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *token_before(const char *begin, const char *token)
{
    const char *s = token;
    while (s > begin && s[-1] == ' ') {
        s--;
    }
    while (s > begin && s[-1] != ' ') {
        s--;
    }
    return s == token ? NULL : s;
}

static int number_token(const char *token)
{
    char *end;
    if (token == NULL || *token == '\0') {
        return 0;
    }
    strtod(token, &end);
    return end != token && (*end == '\0' || *end == ' ');
}

static int save_rates(canopy_ui *ui, canopy_store *store)
{
    if (store->operator_set_rates == NULL || ui->op.id <= 0) {
        return CANOPY_ERR_IO;
    }
    return store->operator_set_rates(store->ctx, ui->op.id, ui->op.has_hourly, ui->op.hourly_rate,
                                     ui->op.has_kwh, ui->op.kwh_rate);
}

static int save_package(canopy_ui *ui, canopy_store *store)
{
    const char *body = ui->field + 4;
    const char *last;
    const char *size_at;
    const char *price_at = NULL;
    canopy_package pkg;
    canopy_package existing;
    char name[CANOPY_NAME];
    size_t name_len;
    if (strncmp(ui->field, "pkg ", 4) != 0) {
        return 0;
    }
    last = body + strlen(body);
    while (last > body && last[-1] == ' ') {
        last--;
    }
    while (last > body && last[-1] != ' ') {
        last--;
    }
    if (!number_token(last)) {
        snprintf(ui->status, sizeof ui->status, "pkg Name size_ml [price]");
        return CANOPY_ERR_ARG;
    }
    size_at = token_before(body, last);
    if (size_at != NULL && number_token(size_at)) {
        price_at = last;
    } else {
        size_at = last;
    }
    name_len = (size_t)(size_at - body);
    while (name_len > 0 && ui->field[4 + name_len - 1] == ' ') {
        name_len--;
    }
    if (name_len == 0 || name_len >= sizeof name) {
        snprintf(ui->status, sizeof ui->status, "pkg Name size_ml [price]");
        return CANOPY_ERR_ARG;
    }
    memcpy(name, ui->field + 4, name_len);
    name[name_len] = '\0';
    memset(&pkg, 0, sizeof pkg);
    canopy_copy(pkg.product_key, sizeof pkg.product_key, name);
    pkg.size_ml = strtod(size_at, NULL);
    pkg.remaining_ml = pkg.size_ml;
    if (store->package_by_product != NULL && store->package_by_product(store->ctx, name, &existing) == CANOPY_OK) {
        pkg.remaining_ml = existing.remaining_ml;
        if (pkg.remaining_ml > pkg.size_ml) {
            pkg.remaining_ml = pkg.size_ml;
        }
    }
    if (price_at != NULL) {
        pkg.has_price = 1;
        pkg.price = strtod(price_at, NULL);
    }
    if (pkg.size_ml <= 0.0 || store->package_upsert == NULL
        || store->package_upsert(store->ctx, &pkg, &pkg.id) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    ui->field[0] = '\0';
    if (pkg.has_price) {
        snprintf(ui->status, sizeof ui->status, "Package %s, $%.2f.", pkg.product_key, pkg.price);
    } else {
        snprintf(ui->status, sizeof ui->status, "Package %s, price blank.", pkg.product_key);
    }
    return CANOPY_OK;
}

int canopy_ui_settings_enter(canopy_ui *ui, canopy_store *store)
{
    int status;
    if (strncmp(ui->field, "wage ", 5) == 0) {
        ui->op.has_hourly = 1;
        ui->op.hourly_rate = strtod(ui->field + 5, NULL);
        status = save_rates(ui, store);
        if (status == CANOPY_OK) {
            ui->field[0] = '\0';
            snprintf(ui->status, sizeof ui->status, "Labor rate $%.2f per hour.", ui->op.hourly_rate);
        }
        return status;
    }
    if (strncmp(ui->field, "kwh ", 4) == 0) {
        ui->op.has_kwh = 1;
        ui->op.kwh_rate = strtod(ui->field + 4, NULL);
        status = save_rates(ui, store);
        if (status == CANOPY_OK) {
            ui->field[0] = '\0';
            snprintf(ui->status, sizeof ui->status, "Energy rate $%.4f per kWh.", ui->op.kwh_rate);
        }
        return status;
    }
    if (strncmp(ui->field, "pkg ", 4) == 0) {
        return save_package(ui, store);
    }
    if (ui->field[0] != '\0') {
        snprintf(ui->status, sizeof ui->status, "Enter alone switches units. wage, kwh, or pkg Name size [price].");
        return CANOPY_OK;
    }
    ui->op.unit_metric = ui->op.unit_metric ? 0 : 1;
    if (store->operator_set_units != NULL && ui->op.id > 0) {
        store->operator_set_units(store->ctx, ui->op.id, ui->op.unit_metric);
    }
    snprintf(ui->status, sizeof ui->status, "Display units: %s. Storage stays F and US gallons.",
             ui->op.unit_metric ? "C and litres" : "F and gallons");
    return CANOPY_OK;
}
