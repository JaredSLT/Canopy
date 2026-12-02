#include "canopy/dli.h"

double canopy_dli_mol(double ppfd_umol, double hours)
{
    return ppfd_umol * hours * 0.0036;
}
