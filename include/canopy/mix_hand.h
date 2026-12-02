#ifndef CANOPY_MIX_HAND_H
#define CANOPY_MIX_HAND_H

#include "canopy/conflict.h"

#define CANOPY_MIX_LINES 24

typedef struct canopy_hand_total {
    char name[48];
    double ml_per_gal;
    double display_rate;
    double total_ml;
    int differs;
    double other_ml_per_gal;
} canopy_hand_total;

/* Totals are ml_per_gal * gallons. There is no coco or soil multiplier. */
int canopy_mix_hand_totals(const canopy_formula_line *lines, int count, double gallons,
                           canopy_hand_total *out, int cap, int *out_count);

/* metric selects the displayed volume and per-volume rate. Totals stay millilitres. */
int canopy_default_mix(int source, int strength, int week, double gallons, int metric,
                       int extras_mask, canopy_hand_total *out, int cap, int *out_count,
                       double *display_volume, canopy_conflict *conflict);

const char *canopy_mix_order_note(void);

#endif
