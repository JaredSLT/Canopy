#include "canopy/units.h"

double canopy_f_to_c(double fahrenheit)
{
    return (fahrenheit - 32.0) * 5.0 / 9.0;
}

double canopy_c_to_f(double celsius)
{
    return celsius * 9.0 / 5.0 + 32.0;
}

double canopy_gal_to_l(double gallons)
{
    return gallons * CANOPY_L_PER_GAL;
}

double canopy_l_to_gal(double litres)
{
    return litres / CANOPY_L_PER_GAL;
}

double canopy_ec_to_ppm(double ec_ms, double scale)
{
    return ec_ms * scale;
}

double canopy_lb_to_g(double pounds)
{
    return pounds * CANOPY_G_PER_LB;
}
