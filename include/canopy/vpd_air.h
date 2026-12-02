#ifndef CANOPY_VPD_AIR_H
#define CANOPY_VPD_AIR_H

/* Workbook saturation vapor pressure, liquid-water branch, kPa.
 * Prefactor 0.61078. VPD.csv cents match FAO-56's 0.6108. The workbook
 * value stays within 0.01 kPa of every chart cell.
 */
double canopy_sat_vapor_kpa(double temp_c);

/* FAO-56 equation 11. The prefactor is 0.6108, not the workbook 0.61078. */
double canopy_sat_vapor_fao56_kpa(double temp_c);

/* Air VPD = e°(Tair) * (1 - RH/100). Temperature is Fahrenheit. */
double canopy_vpd_air_kpa(double temp_f, double rh_percent);

#endif
