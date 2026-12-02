#ifndef CANOPY_BATCH_COST_H
#define CANOPY_BATCH_COST_H

#include <stddef.h>

typedef struct canopy_cost_part {
    int included;
    int has_price;
    double amount;
} canopy_cost_part;

typedef struct canopy_cost_total {
    int has_value;
    double amount;
} canopy_cost_total;

/* Any included part with a blank price leaves the sum blank. */
canopy_cost_total canopy_batch_cost_sum(const canopy_cost_part *parts, int count);

/* watts * hours * days * $/kWh / 1000. has_rate clear means the part is not included. */
int canopy_energy_cost(double watts, double photoperiod_hours, double days, int has_rate,
                       double dollars_per_kwh, canopy_cost_part *out);

int canopy_labor_cost(int minutes, int has_rate, double hourly_rate, canopy_cost_part *out);

#endif
