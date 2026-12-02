#include "canopy/yield.h"

int canopy_yield_compute(double dry_g, int plant_count, int has_area, double area_ft2,
                         int has_watts, double watts, canopy_yield *out)
{
    if (out == NULL || dry_g < 0.0) {
        return CANOPY_ERR_ARG;
    }
    out->has_per_plant = 0;
    out->has_per_ft2 = 0;
    out->has_per_watt = 0;
    out->g_per_plant = 0.0;
    out->g_per_ft2 = 0.0;
    out->g_per_watt = 0.0;
    if (plant_count > 0) {
        out->has_per_plant = 1;
        out->g_per_plant = dry_g / plant_count;
    }
    if (has_area && area_ft2 > 0.0) {
        out->has_per_ft2 = 1;
        out->g_per_ft2 = dry_g / area_ft2;
    }
    if (has_watts && watts > 0.0) {
        out->has_per_watt = 1;
        out->g_per_watt = dry_g / watts;
    }
    return CANOPY_OK;
}
