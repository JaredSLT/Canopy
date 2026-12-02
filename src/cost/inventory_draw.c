#include "canopy/inventory_draw.h"

int canopy_inventory_draw(const canopy_package_view *package, double need_ml, canopy_draw *out)
{
    if (package == NULL || out == NULL || need_ml < 0.0 || package->remaining_ml < 0.0 || package->size_ml <= 0.0) {
        return CANOPY_ERR_ARG;
    }
    out->drawn_ml = need_ml <= package->remaining_ml ? need_ml : package->remaining_ml;
    out->remaining_ml = package->remaining_ml - out->drawn_ml;
    out->shortfall = need_ml > package->remaining_ml;
    if (package->has_price) {
        out->has_cost = 1;
        out->cost = package->price * (out->drawn_ml / package->size_ml);
    } else {
        out->has_cost = 0;
        out->cost = 0.0;
    }
    return CANOPY_OK;
}
