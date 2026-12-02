#ifndef CANOPY_INVENTORY_DRAW_H
#define CANOPY_INVENTORY_DRAW_H

#include "canopy/status.h"

typedef struct canopy_package_view {
    double size_ml;
    double remaining_ml;
    int has_price;
    double price;
} canopy_package_view;

typedef struct canopy_draw {
    double drawn_ml;
    double remaining_ml;
    int shortfall;
    int has_cost;
    double cost;
} canopy_draw;

/* A blank price leaves has_cost clear. Cost is never invented as zero. */
int canopy_inventory_draw(const canopy_package_view *package, double need_ml, canopy_draw *out);

#endif
