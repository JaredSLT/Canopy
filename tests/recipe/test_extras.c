#include "support.h"

#include "canopy/extras.h"
#include "canopy/gh_week.h"

static void expect_rate(int extra, int strength, int week, double want)
{
    double got = canopy_extra_ml_per_gal(extra, strength, week);

    if (want < 0.0) {
        EXPECT(!canopy_rate_present(got));
        EXPECT_NEAR(got, -1.0, 1e-6);
    } else {
        EXPECT(canopy_rate_present(got));
        EXPECT_NEAR(got, want, 1e-6);
    }
}

static void expect_all_strengths(int extra, int week, double light, double medium, double aggressive)
{
    expect_rate(extra, CANOPY_GH_LIGHT, week, light);
    expect_rate(extra, CANOPY_GH_MEDIUM, week, medium);
    expect_rate(extra, CANOPY_GH_AGGRESSIVE, week, aggressive);
}

static void expect_flat_weeks(int extra, int first, int last, double rate)
{
    int week;

    for (week = first; week <= last; week++) {
        expect_all_strengths(extra, week, rate, rate, rate);
    }
}

static void expect_scaled_weeks(int extra, int first, int last)
{
    int week;

    for (week = first; week <= last; week++) {
        expect_all_strengths(extra, week, 5.0, 7.5, 10.0);
    }
}

static void rates(void)
{
    int week;

    expect_scaled_weeks(CANOPY_EXTRA_BIOROOT, 1, 6);
    expect_flat_weeks(CANOPY_EXTRA_BIOROOT, 7, 13, -1.0);

    expect_scaled_weeks(CANOPY_EXTRA_DIAMOND, 1, 12);
    expect_all_strengths(CANOPY_EXTRA_DIAMOND, 13, -1.0, -1.0, -1.0);

    expect_flat_weeks(CANOPY_EXTRA_MOLASSES, 1, 12, 5.0);
    expect_all_strengths(CANOPY_EXTRA_MOLASSES, 13, -1.0, -1.0, -1.0);

    expect_flat_weeks(CANOPY_EXTRA_MAMMOTH, 1, 12, 0.6);
    expect_all_strengths(CANOPY_EXTRA_MAMMOTH, 13, -1.0, -1.0, -1.0);

    expect_flat_weeks(CANOPY_EXTRA_HYDROGUARD, 1, 12, 2.0);
    expect_all_strengths(CANOPY_EXTRA_HYDROGUARD, 13, -1.0, -1.0, -1.0);

    expect_all_strengths(CANOPY_EXTRA_HYGROZYME, 1, 5.7, 5.7, 5.7);
    for (week = 2; week <= 12; week++) {
        expect_all_strengths(CANOPY_EXTRA_HYGROZYME, week, 7.6, 8.5, 9.5);
    }
    expect_all_strengths(CANOPY_EXTRA_HYGROZYME, 13, -1.0, -1.0, -1.0);

    expect_flat_weeks(CANOPY_EXTRA_MAXICROP, 1, 12, 0.6);
    expect_all_strengths(CANOPY_EXTRA_MAXICROP, 13, -1.0, -1.0, -1.0);

    expect_flat_weeks(CANOPY_EXTRA_YUCCA, 1, 13, 5.0);
}

static void expect_identity(int extra, const char *name, int role)
{
    const char *got = canopy_extra_name(extra);
    int got_role = canopy_extra_role(extra);

    EXPECT(got != NULL && got[0] != '\0');
    if (got != NULL) {
        EXPECT(strcmp(got, name) == 0);
    }
    EXPECT_EQ(got_role, role);
    EXPECT(got_role >= CANOPY_LINE_OTHER && got_role <= CANOPY_LINE_SURFACTANT);
}

static void names_and_roles(void)
{
    expect_identity(CANOPY_EXTRA_BIOROOT, "BioRoot", CANOPY_LINE_ROOT);
    expect_identity(CANOPY_EXTRA_DIAMOND, "Diamond Nectar", CANOPY_LINE_ORGANIC);
    expect_identity(CANOPY_EXTRA_MOLASSES, "Blackstrap molasses", CANOPY_LINE_ORGANIC);
    expect_identity(CANOPY_EXTRA_MAMMOTH, "Mammoth P", CANOPY_LINE_INOCULANT);
    expect_identity(CANOPY_EXTRA_HYDROGUARD, "Hydroguard", CANOPY_LINE_INOCULANT);
    expect_identity(CANOPY_EXTRA_HYGROZYME, "Hygrozyme", CANOPY_LINE_ENZYME);
    expect_identity(CANOPY_EXTRA_MAXICROP, "Maxicrop", CANOPY_LINE_ORGANIC);
    expect_identity(CANOPY_EXTRA_YUCCA, "Yucca extract", CANOPY_LINE_SURFACTANT);
}

static void mycorrhizae(void)
{
    const char *note = canopy_mycorrhizae_note();
    int extra;

    EXPECT(note != NULL && note[0] != '\0');
    if (note != NULL) {
        EXPECT(strstr(note, "not a weekly") != NULL);
    }
    EXPECT_EQ(CANOPY_EXTRA_COUNT, 8);
    for (extra = 0; extra < CANOPY_EXTRA_COUNT; extra++) {
        const char *name = canopy_extra_name(extra);

        EXPECT(name != NULL && strstr(name, "Mycorrhiz") == NULL);
    }
    EXPECT_NEAR(canopy_extra_ml_per_gal(CANOPY_EXTRA_COUNT, CANOPY_GH_LIGHT, 1), -1.0, 1e-6);
    EXPECT_NEAR(canopy_extra_ml_per_gal(-1, CANOPY_GH_LIGHT, 1), -1.0, 1e-6);
}

int main(void)
{
    rates();
    names_and_roles();
    mycorrhizae();
    FINISH();
}
