#include "canopy/gh_week.h"

const char *canopy_gh_product_name(int product)
{
    static const char *names[CANOPY_GH_PRODUCTS] = {
        "FloraMicro", "FloraGro", "FloraBloom", "CALiMAGic", "Floralicious Plus",
        "Liquid KoolBloom", "RapidStart", "Armor Si", "Ripen", "FloraKleen"
    };
    if (product < 0 || product >= CANOPY_GH_PRODUCTS) {
        return "";
    }
    return names[product];
}

int canopy_gh_product_role(int product)
{
    switch (product) {
    case CANOPY_GH_MICRO:
    case CANOPY_GH_GRO:
    case CANOPY_GH_BLOOM:
        return CANOPY_LINE_BASE;
    case CANOPY_GH_CAL:
        return CANOPY_LINE_CALMAG;
    case CANOPY_GH_FLOR:
        return CANOPY_LINE_ORGANIC;
    case CANOPY_GH_KOOL:
    case CANOPY_GH_RIPEN:
        return CANOPY_LINE_PK;
    case CANOPY_GH_RAPID:
        return CANOPY_LINE_ROOT;
    case CANOPY_GH_ARMOR:
        return CANOPY_LINE_SILICA;
    case CANOPY_GH_KLEEN:
        return CANOPY_LINE_FLUSH;
    default:
        return CANOPY_LINE_OTHER;
    }
}

int canopy_rate_present(double ml_per_gal)
{
    return ml_per_gal >= 0.0;
}
