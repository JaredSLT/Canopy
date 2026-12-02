#ifndef CANOPY_UNITS_H
#define CANOPY_UNITS_H

/* Storage stays Fahrenheit, US gallons, and EC in mS/cm. */
#define CANOPY_L_PER_GAL 3.785411784
#define CANOPY_G_PER_LB 453.59237

double canopy_f_to_c(double fahrenheit);
double canopy_c_to_f(double celsius);
double canopy_gal_to_l(double gallons);
double canopy_l_to_gal(double litres);
double canopy_ec_to_ppm(double ec_ms, double scale);
double canopy_lb_to_g(double pounds);

#endif
