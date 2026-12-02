#include "canopy/extras.h"

const char *canopy_extra_name(int extra)
{
    static const char *names[CANOPY_EXTRA_COUNT] = {
        "BioRoot", "Diamond Nectar", "Blackstrap molasses", "Mammoth P",
        "Hydroguard", "Hygrozyme", "Maxicrop", "Yucca extract"
    };
    if (extra < 0 || extra >= CANOPY_EXTRA_COUNT) {
        return "";
    }
    return names[extra];
}

int canopy_extra_role(int extra)
{
    switch (extra) {
    case CANOPY_EXTRA_BIOROOT:
        return CANOPY_LINE_ROOT;
    case CANOPY_EXTRA_DIAMOND:
    case CANOPY_EXTRA_MOLASSES:
    case CANOPY_EXTRA_MAXICROP:
        return CANOPY_LINE_ORGANIC;
    case CANOPY_EXTRA_MAMMOTH:
    case CANOPY_EXTRA_HYDROGUARD:
        return CANOPY_LINE_INOCULANT;
    case CANOPY_EXTRA_HYGROZYME:
        return CANOPY_LINE_ENZYME;
    case CANOPY_EXTRA_YUCCA:
        return CANOPY_LINE_SURFACTANT;
    default:
        return CANOPY_LINE_OTHER;
    }
}

const char *canopy_mycorrhizae_note(void)
{
    return "Mycorrhizae are a transplant event, not a weekly reservoir dose.";
}
