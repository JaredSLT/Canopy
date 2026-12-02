#include "canopy/vpd_air.h"

#include "canopy/units.h"

#include <math.h>

double canopy_sat_vapor_kpa(double temp_c)
{
    return 0.61078 * exp(17.27 * temp_c / (temp_c + 237.3));
}

double canopy_sat_vapor_fao56_kpa(double temp_c)
{
    return 0.6108 * exp(17.27 * temp_c / (temp_c + 237.3));
}

double canopy_vpd_air_kpa(double temp_f, double rh_percent)
{
    double es = canopy_sat_vapor_kpa(canopy_f_to_c(temp_f));
    return es * (1.0 - rh_percent / 100.0);
}
