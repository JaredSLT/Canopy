#include "support.h"

#include "canopy/gh_week.h"
#include "canopy/recipe_lookup.h"

static void expect_cell(int source, int strength, int week, int product, double want)
{
    const canopy_gh_week *row = canopy_gh_lookup(source, strength, week);

    EXPECT(row != NULL);
    if (row == NULL) {
        return;
    }
    if (want < 0.0) {
        EXPECT(!canopy_rate_present(row->ml[product]));
        EXPECT_NEAR(row->ml[product], -1.0, 1e-6);
    } else {
        EXPECT(canopy_rate_present(row->ml[product]));
        EXPECT_NEAR(row->ml[product], want, 1e-6);
    }
}

static void named_cells(void)
{
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 1, CANOPY_GH_MICRO, 1.7);
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 1, CANOPY_GH_CAL, -1.0);
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 1, CANOPY_GH_FLOR, -1.0);
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 1, CANOPY_GH_ARMOR, -1.0);

    expect_cell(CANOPY_GH_SOURCE_PROGRAM, CANOPY_GH_LIGHT, 1, CANOPY_GH_CAL, 1.8);
    expect_cell(CANOPY_GH_SOURCE_PROGRAM, CANOPY_GH_LIGHT, 1, CANOPY_GH_FLOR, 1.0);
    expect_cell(CANOPY_GH_SOURCE_PROGRAM, CANOPY_GH_LIGHT, 1, CANOPY_GH_ARMOR, 2.5);

    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_AGGRESSIVE, 4, CANOPY_GH_MICRO, 7.6);

    expect_cell(CANOPY_GH_SOURCE_PROGRAM, CANOPY_GH_AGGRESSIVE, 11, CANOPY_GH_RIPEN, 4.0);
    expect_cell(CANOPY_GH_SOURCE_PROGRAM, CANOPY_GH_AGGRESSIVE, 11, CANOPY_GH_CAL, -1.0);

    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_AGGRESSIVE, 11, CANOPY_GH_CAL, 1.0);
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_AGGRESSIVE, 11, CANOPY_GH_FLOR, 1.0);
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_AGGRESSIVE, 11, CANOPY_GH_ARMOR, 2.5);
    expect_cell(CANOPY_GH_SOURCE_PDF, CANOPY_GH_AGGRESSIVE, 11, CANOPY_GH_RIPEN, 4.0);
}

static void flush_kleen_all(void)
{
    int source;
    int strength;

    for (source = CANOPY_GH_SOURCE_PDF; source <= CANOPY_GH_SOURCE_PROGRAM; source++) {
        for (strength = CANOPY_GH_LIGHT; strength <= CANOPY_GH_AGGRESSIVE; strength++) {
            expect_cell(source, strength, 13, CANOPY_GH_KLEEN, 10.0);
        }
    }
}

static void kool_and_ripen_exclusive(void)
{
    int source;
    int strength;
    int week;

    for (source = 0; source <= 1; source++) {
        for (strength = 0; strength <= 2; strength++) {
            for (week = 1; week <= 13; week++) {
                const canopy_gh_week *row = canopy_gh_lookup(source, strength, week);
                int kool;
                int ripen;

                EXPECT(row != NULL);
                if (row == NULL) {
                    continue;
                }
                kool = canopy_rate_present(row->ml[CANOPY_GH_KOOL]);
                ripen = canopy_rate_present(row->ml[CANOPY_GH_RIPEN]);
                EXPECT(!(kool && ripen));
            }
        }
    }
}

static void cell_differs(void)
{
    EXPECT_EQ(canopy_gh_cell_differs(CANOPY_GH_LIGHT, 1, CANOPY_GH_CAL), 1);
    EXPECT_EQ(canopy_gh_cell_differs(CANOPY_GH_LIGHT, 1, CANOPY_GH_MICRO), 0);
}

static void invalid_lookup(void)
{
    EXPECT(canopy_gh_lookup(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 0) == NULL);
    EXPECT(canopy_gh_lookup(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 14) == NULL);
    EXPECT(canopy_gh_lookup(CANOPY_GH_SOURCE_PDF, 3, 1) == NULL);
    EXPECT(canopy_gh_lookup(2, CANOPY_GH_LIGHT, 1) == NULL);
}

static void product_names(void)
{
    static const char *names[CANOPY_GH_PRODUCTS] = {
        "FloraMicro", "FloraGro", "FloraBloom", "CALiMAGic", "Floralicious Plus",
        "Liquid KoolBloom", "RapidStart", "Armor Si", "Ripen", "FloraKleen"
    };
    int i;

    EXPECT(strcmp(canopy_gh_product_name(0), "FloraMicro") == 0);
    EXPECT(strcmp(canopy_gh_product_name(7), "Armor Si") == 0);
    EXPECT(strcmp(canopy_gh_product_name(9), "FloraKleen") == 0);
    for (i = 0; i < CANOPY_GH_PRODUCTS; i++) {
        const char *name = canopy_gh_product_name(i);

        EXPECT(strcmp(name, names[i]) == 0);
        EXPECT(strcmp(name, "FloraNectar") != 0);
        EXPECT(strcmp(name, "Dry KoolBloom") != 0);
    }
}

int main(void)
{
    named_cells();
    flush_kleen_all();
    kool_and_ripen_exclusive();
    cell_differs();
    invalid_lookup();
    product_names();
    FINISH();
}
