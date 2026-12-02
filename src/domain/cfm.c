#include "canopy/cfm.h"

double canopy_exhaust_cfm(double cubic_feet, double ach)
{
    return cubic_feet * ach / 60.0;
}
