#include "canopy/model.h"

#include <stdio.h>
#include <string.h>

void canopy_copy(char *dst, size_t cap, const char *src)
{
    if (dst == NULL || cap == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

void canopy_operator_clear(canopy_operator *row)
{
    if (row == NULL) {
        return;
    }
    memset(row, 0, sizeof(*row));
    row->ppm_scale = 500.0;
}

void canopy_batch_clear(canopy_batch *row)
{
    if (row == NULL) {
        return;
    }
    memset(row, 0, sizeof(*row));
    row->calendar_kind = CANOPY_CAL_PHOTOPERIOD;
    row->week_count = 13;
    row->days_per_week = 7;
    row->recipe_source = 0;
    row->strength = 1;
}

void canopy_plant_clear(canopy_plant *row)
{
    if (row == NULL) {
        return;
    }
    memset(row, 0, sizeof(*row));
}

void canopy_irrigation_clear(canopy_irrigation *row)
{
    if (row == NULL) {
        return;
    }
    memset(row, 0, sizeof(*row));
}

void canopy_sample_clear(canopy_sample *row)
{
    if (row == NULL) {
        return;
    }
    memset(row, 0, sizeof(*row));
}
