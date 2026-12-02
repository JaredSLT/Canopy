#ifndef CANOPY_EXTRAS_H
#define CANOPY_EXTRAS_H

#include "canopy/gh_week.h"

/* Workbook extras. Default off. Not on either 10-part artifact.
 * Mycorrhizae is a transplant event, not a weekly dose.
 */
enum {
    CANOPY_EXTRA_BIOROOT = 0,
    CANOPY_EXTRA_DIAMOND = 1,
    CANOPY_EXTRA_MOLASSES = 2,
    CANOPY_EXTRA_MAMMOTH = 3,
    CANOPY_EXTRA_HYDROGUARD = 4,
    CANOPY_EXTRA_HYGROZYME = 5,
    CANOPY_EXTRA_MAXICROP = 6,
    CANOPY_EXTRA_YUCCA = 7,
    CANOPY_EXTRA_COUNT = 8
};

double canopy_extra_ml_per_gal(int extra, int strength, int week);
const char *canopy_extra_name(int extra);
int canopy_extra_role(int extra);
const char *canopy_mycorrhizae_note(void);

#endif
