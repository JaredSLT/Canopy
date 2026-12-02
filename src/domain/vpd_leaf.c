#include "canopy/vpd_leaf.h"

#include "canopy/units.h"
#include "canopy/vpd_air.h"

double canopy_vpd_leaf_kpa(double temp_air_f, double rh_percent, double temp_leaf_f)
{
    double es_leaf = canopy_sat_vapor_kpa(canopy_f_to_c(temp_leaf_f));
    double ea = canopy_sat_vapor_kpa(canopy_f_to_c(temp_air_f)) * rh_percent / 100.0;
    return es_leaf - ea;
}
