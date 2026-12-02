#include "canopy/mix_injector.h"

#include "canopy/status.h"
#include "canopy/units.h"

#include <stdio.h>
#include <string.h>

int canopy_mix_injector(const canopy_injector_line *lines, int count, double reservoir_gal,
                        const char *same_tank_reason, canopy_injector_out *out, int cap,
                        int *out_count, char *warning, int warning_cap)
{
    int i;
    int j;
    int needs_reason = 0;

    if (out_count == NULL || reservoir_gal < 0.0 || (lines == NULL && count > 0)) {
        return CANOPY_ERR_ARG;
    }
    *out_count = 0;
    if (warning != NULL && warning_cap > 0) {
        warning[0] = '\0';
    }
    for (i = 0; i < count; i++) {
        if (lines[i].tank[0] == '\0' || lines[i].ratio <= 0.0 || lines[i].strength < 0.0) {
            return CANOPY_ERR_ARG;
        }
        for (j = i + 1; j < count; j++) {
            if (strcmp(lines[i].tank, lines[j].tank) == 0) {
                needs_reason = 1;
            }
        }
    }
    if (needs_reason && (same_tank_reason == NULL || same_tank_reason[0] == '\0')) {
        return CANOPY_ERR_CONFLICT;
    }
    if (count > 0 && warning != NULL && warning_cap > 0) {
        snprintf(warning, (size_t)warning_cap,
                 "Keep calcium stock out of the phosphate or sulfate tank.");
    }
    for (i = 0; i < count; i++) {
        double stock_litres;
        double delivered;
        if (*out_count >= cap) {
            return CANOPY_ERR_RANGE;
        }
        stock_litres = canopy_gal_to_l(reservoir_gal) / lines[i].ratio;
        if (lines[i].strength_kind == CANOPY_STOCK_LB_PER_GAL) {
            delivered = canopy_lb_to_g((reservoir_gal / lines[i].ratio) * lines[i].strength);
        } else if (lines[i].strength_kind == CANOPY_STOCK_G_PER_L) {
            delivered = stock_litres * lines[i].strength;
        } else {
            return CANOPY_ERR_ARG;
        }
        memset(&out[*out_count], 0, sizeof out[*out_count]);
        snprintf(out[*out_count].tank, sizeof out[*out_count].tank, "%s", lines[i].tank);
        snprintf(out[*out_count].product, sizeof out[*out_count].product, "%s", lines[i].product);
        out[*out_count].stock_litres = stock_litres;
        out[*out_count].delivered_g = delivered;
        (*out_count)++;
    }
    return CANOPY_OK;
}
