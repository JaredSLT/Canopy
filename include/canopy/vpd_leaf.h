#ifndef CANOPY_VPD_LEAF_H
#define CANOPY_VPD_LEAF_H

/* Leaf VPD = e°(Tleaf) - e°(Tair) * RH/100. Both temperatures are Fahrenheit.
 * Call this only when leaf temperature was measured or explicitly assumed.
 */
double canopy_vpd_leaf_kpa(double temp_air_f, double rh_percent, double temp_leaf_f);

#endif
