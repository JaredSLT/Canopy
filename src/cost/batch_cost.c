#include "canopy/batch_cost.h"

canopy_cost_total canopy_batch_cost_sum(const canopy_cost_part *parts, int count)
{
    canopy_cost_total total;
    int i;
    total.has_value = 0;
    total.amount = 0.0;
    if (parts == NULL || count <= 0) {
        return total;
    }
    for (i = 0; i < count; i++) {
        if (!parts[i].included) {
            continue;
        }
        if (!parts[i].has_price) {
            total.has_value = 0;
            total.amount = 0.0;
            return total;
        }
        total.amount += parts[i].amount;
        total.has_value = 1;
    }
    return total;
}

int canopy_energy_cost(double watts, double photoperiod_hours, double days, int has_rate,
                       double dollars_per_kwh, canopy_cost_part *out)
{
    if (out == NULL || watts < 0.0 || photoperiod_hours < 0.0 || days < 0.0) {
        return 1;
    }
    out->included = has_rate ? 1 : 0;
    out->has_price = has_rate ? 1 : 0;
    out->amount = has_rate ? watts * photoperiod_hours * days * dollars_per_kwh / 1000.0 : 0.0;
    return 0;
}

int canopy_labor_cost(int minutes, int has_rate, double hourly_rate, canopy_cost_part *out)
{
    if (out == NULL || minutes < 0) {
        return 1;
    }
    out->included = has_rate ? 1 : 0;
    out->has_price = has_rate ? 1 : 0;
    out->amount = has_rate ? (minutes / 60.0) * hourly_rate : 0.0;
    return 0;
}
