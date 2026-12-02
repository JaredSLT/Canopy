#ifndef CANOPY_RECIPE_LOOKUP_H
#define CANOPY_RECIPE_LOOKUP_H

#include "canopy/gh_week.h"

/* week is 1..13. Returns NULL when source, strength, or week is out of range.
 * Official rows are immutable. Custom weeks copy from here; they are not a stretch.
 */
const canopy_gh_week *canopy_gh_lookup(int source, int strength, int week);
int canopy_gh_cell_differs(int strength, int week, int product);

#endif
