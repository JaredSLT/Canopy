#include "canopy/band.h"

int canopy_in_band(double value, double lo, double hi)
{
    return value >= lo && value <= hi;
}

double canopy_band_mid(double lo, double hi)
{
    return (lo + hi) / 2.0;
}

int canopy_co2_below_band(int enrichment_on, double ppfd, double band_lo)
{
    return enrichment_on && ppfd < band_lo;
}
