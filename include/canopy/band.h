#ifndef CANOPY_BAND_H
#define CANOPY_BAND_H

int canopy_in_band(double value, double lo, double hi);
double canopy_band_mid(double lo, double hi);

/* Enrichment is on and canopy PPFD is below that week's with-CO2 band. */
int canopy_co2_below_band(int enrichment_on, double ppfd, double band_lo);

#endif
