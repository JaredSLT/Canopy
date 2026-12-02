#ifndef CANOPY_YIELD_H
#define CANOPY_YIELD_H

#include "canopy/status.h"

typedef struct canopy_yield {
    int has_per_plant;
    int has_per_ft2;
    int has_per_watt;
    double g_per_plant;
    double g_per_ft2;
    double g_per_watt;
} canopy_yield;

int canopy_yield_compute(double dry_g, int plant_count, int has_area, double area_ft2,
                         int has_watts, double watts, canopy_yield *out);

#endif
