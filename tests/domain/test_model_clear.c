#include "support.h"

#include "canopy/gh_week.h"
#include "canopy/model.h"
#include "canopy/status.h"

#include <string.h>

static void poison(void *ptr, size_t n)
{
    memset(ptr, 0xA5, n);
}

static void check_operator(void)
{
    canopy_operator row;
    canopy_operator zero;
    double ppm;

    poison(&row, sizeof row);
    canopy_operator_clear(&row);
    EXPECT_NEAR(row.ppm_scale, 500.0, 0.0);
    ppm = row.ppm_scale;
    row.ppm_scale = 0.0;
    memset(&zero, 0, sizeof zero);
    EXPECT(memcmp(&row, &zero, sizeof row) == 0);
    EXPECT_NEAR(ppm, 500.0, 0.0);
    canopy_operator_clear(NULL);
}

static void check_batch(void)
{
    canopy_batch row;
    canopy_batch zero;

    poison(&row, sizeof row);
    canopy_batch_clear(&row);
    EXPECT_EQ(row.calendar_kind, CANOPY_CAL_PHOTOPERIOD);
    EXPECT_EQ(row.week_count, 13);
    EXPECT_EQ(row.days_per_week, 7);
    EXPECT_EQ(row.recipe_source, 0);
    EXPECT_EQ(row.recipe_source, CANOPY_GH_SOURCE_PDF);
    EXPECT_EQ(row.strength, 1);
    EXPECT_EQ(row.strength, CANOPY_GH_MEDIUM);
    row.calendar_kind = 0;
    row.week_count = 0;
    row.days_per_week = 0;
    row.recipe_source = 0;
    row.strength = 0;
    memset(&zero, 0, sizeof zero);
    EXPECT(memcmp(&row, &zero, sizeof row) == 0);
    canopy_batch_clear(NULL);
}

static void check_zeroed(void)
{
    canopy_plant plant;
    canopy_plant plant_zero;
    canopy_irrigation irrigation;
    canopy_irrigation irrigation_zero;
    canopy_sample sample;
    canopy_sample sample_zero;

    poison(&plant, sizeof plant);
    canopy_plant_clear(&plant);
    memset(&plant_zero, 0, sizeof plant_zero);
    EXPECT(memcmp(&plant, &plant_zero, sizeof plant) == 0);

    poison(&irrigation, sizeof irrigation);
    canopy_irrigation_clear(&irrigation);
    memset(&irrigation_zero, 0, sizeof irrigation_zero);
    EXPECT(memcmp(&irrigation, &irrigation_zero, sizeof irrigation) == 0);

    poison(&sample, sizeof sample);
    canopy_sample_clear(&sample);
    memset(&sample_zero, 0, sizeof sample_zero);
    EXPECT(memcmp(&sample, &sample_zero, sizeof sample) == 0);

    canopy_plant_clear(NULL);
    canopy_irrigation_clear(NULL);
    canopy_sample_clear(NULL);
}

static void check_copy(void)
{
    char dst[8];
    char keep[8];

    memset(dst, 0xAB, sizeof dst);
    canopy_copy(dst, 4, "HELLO");
    EXPECT(strcmp(dst, "HEL") == 0);
    EXPECT((unsigned char)dst[4] == 0xAB);

    memset(keep, 0xCD, sizeof keep);
    canopy_copy(keep, sizeof keep, "plant");
    EXPECT(strcmp(keep, "plant") == 0);

    canopy_copy(keep, sizeof keep, NULL);
    EXPECT_EQ(keep[0], 0);

    canopy_copy(keep, sizeof keep, "");
    EXPECT_EQ(keep[0], 0);

    canopy_copy(keep, 1, "abc");
    EXPECT_EQ(keep[0], 0);

    canopy_copy(NULL, 4, "abc");
    canopy_copy(keep, 0, "abc");
}

static void check_status(void)
{
    static const char *const text[] = {
        "ok",
        "bad argument",
        "not found",
        "denied",
        "conflict",
        "bad state",
        "io error",
        "already exists",
        "out of range",
        "http error"
    };
    int status;

    for (status = 0; status <= 9; status++) {
        const char *s = canopy_status_text(status);
        EXPECT(s != NULL);
        EXPECT(s[0] != '\0');
        EXPECT(strcmp(s, text[status]) == 0);
    }
    EXPECT(canopy_status_text(10) != NULL);
    EXPECT(strcmp(canopy_status_text(10), "unknown") == 0);
    EXPECT(canopy_status_text(-1) != NULL);
    EXPECT(strcmp(canopy_status_text(-1), "unknown") == 0);
    EXPECT(strcmp(canopy_status_text(99), "unknown") == 0);
}

int main(void)
{
    check_operator();
    check_batch();
    check_zeroed();
    check_copy();
    check_status();
    FINISH();
}
