#ifndef CANOPY_GH_WEEK_H
#define CANOPY_GH_WEEK_H

#include <stddef.h>

#define CANOPY_GH_WEEKS 13
#define CANOPY_GH_PRODUCTS 10
#define CANOPY_GH_ABSENT (-1.0)

enum {
    CANOPY_GH_MICRO = 0,
    CANOPY_GH_GRO = 1,
    CANOPY_GH_BLOOM = 2,
    CANOPY_GH_CAL = 3,
    CANOPY_GH_FLOR = 4,
    CANOPY_GH_KOOL = 5,
    CANOPY_GH_RAPID = 6,
    CANOPY_GH_ARMOR = 7,
    CANOPY_GH_RIPEN = 8,
    CANOPY_GH_KLEEN = 9
};

enum {
    CANOPY_GH_SOURCE_PDF = 0,
    CANOPY_GH_SOURCE_PROGRAM = 1
};

enum {
    CANOPY_GH_LIGHT = 0,
    CANOPY_GH_MEDIUM = 1,
    CANOPY_GH_AGGRESSIVE = 2
};

enum {
    CANOPY_LINE_OTHER = 0,
    CANOPY_LINE_BASE = 1,
    CANOPY_LINE_CALMAG = 2,
    CANOPY_LINE_SILICA = 3,
    CANOPY_LINE_PK = 4,
    CANOPY_LINE_FLUSH = 5,
    CANOPY_LINE_ROOT = 6,
    CANOPY_LINE_ORGANIC = 7,
    CANOPY_LINE_INOCULANT = 8,
    CANOPY_LINE_ENZYME = 9,
    CANOPY_LINE_SURFACTANT = 10
};

typedef struct canopy_gh_week {
    const char *label;
    const char *stage;
    int hours;
    double nitrogen_ppm;
    double ec_lo;
    double ec_hi;
    int ppm_lo;
    int ppm_hi;
    double ml[CANOPY_GH_PRODUCTS];
} canopy_gh_week;

const char *canopy_gh_product_name(int product);
int canopy_gh_product_role(int product);
int canopy_rate_present(double ml_per_gal);

#endif
