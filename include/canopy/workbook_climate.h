#ifndef CANOPY_WORKBOOK_CLIMATE_H
#define CANOPY_WORKBOOK_CLIMATE_H

#include "canopy/gh_week.h"

/* Workbook targets. Not a General Hydroponics publication and not a
 * peer-reviewed optimum. pH bands are the workbook media rows.
 */
typedef struct canopy_workbook_row {
    const char *label;
    const char *stage;
    int hours;
    double rh_lo, rh_hi;
    double vpd_lo, vpd_hi;
    double day_lo, day_hi;
    double night_lo, night_hi;
    double root_lo, root_hi;
    double co2_lo, co2_hi;
    int co2_ambient;
    double ach_lo, ach_hi;
    double ppfd_lo, ppfd_hi;
    double ppfd_co2_lo, ppfd_co2_hi;
    double dli_lo, dli_hi;
    double dli_co2_lo, dli_co2_hi;
    double ph_hydro_lo, ph_hydro_hi;
    double ph_coco_lo, ph_coco_hi;
    double ph_soil_lo, ph_soil_hi;
} canopy_workbook_row;

const canopy_workbook_row *canopy_workbook_week(int week);

#endif
