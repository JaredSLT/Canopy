#include "support.h"

#include "canopy/band.h"
#include "canopy/batch_week.h"
#include "canopy/cfm.h"
#include "canopy/dli.h"
#include "canopy/workbook_climate.h"

static double rounded_dli(double ppfd, int hours)
{
    return floor(ppfd * (double)hours * 0.0036 + 0.5);
}

static void check_week_one(void)
{
    const canopy_workbook_row *w = canopy_workbook_week(1);

    EXPECT(w != NULL);
    if (w == NULL) {
        return;
    }
    EXPECT(strcmp(w->label, "Veg 1") == 0);
    EXPECT(strcmp(w->stage, "Seedling/Clone") == 0);
    EXPECT_EQ(w->hours, 18);
    EXPECT_NEAR(w->rh_lo, 69.0, 1e-9);
    EXPECT_NEAR(w->rh_hi, 75.0, 1e-9);
    EXPECT_NEAR(w->vpd_lo, 0.8, 1e-9);
    EXPECT_NEAR(w->vpd_hi, 1.0, 1e-9);
    EXPECT_NEAR(w->day_lo, 75.0, 1e-9);
    EXPECT_NEAR(w->day_hi, 80.0, 1e-9);
    EXPECT_NEAR(w->night_lo, 68.0, 1e-9);
    EXPECT_NEAR(w->night_hi, 72.0, 1e-9);
    EXPECT_NEAR(w->root_lo, 68.0, 1e-9);
    EXPECT_NEAR(w->root_hi, 72.0, 1e-9);
    EXPECT_EQ(w->co2_ambient, 1);
    EXPECT_NEAR(w->ach_lo, 20.0, 1e-9);
    EXPECT_NEAR(w->ach_hi, 30.0, 1e-9);
    EXPECT_NEAR(w->ppfd_lo, 100.0, 1e-9);
    EXPECT_NEAR(w->ppfd_hi, 300.0, 1e-9);
    EXPECT_NEAR(w->ppfd_co2_lo, 100.0, 1e-9);
    EXPECT_NEAR(w->ppfd_co2_hi, 300.0, 1e-9);
    EXPECT_NEAR(w->dli_lo, 6.0, 1e-9);
    EXPECT_NEAR(w->dli_hi, 19.0, 1e-9);
    EXPECT_NEAR(w->dli_co2_lo, 6.0, 1e-9);
    EXPECT_NEAR(w->dli_co2_hi, 19.0, 1e-9);
    EXPECT_NEAR(w->ph_hydro_lo, 5.5, 1e-9);
    EXPECT_NEAR(w->ph_hydro_hi, 6.2, 1e-9);
    EXPECT_NEAR(w->ph_coco_lo, 5.8, 1e-9);
    EXPECT_NEAR(w->ph_coco_hi, 6.2, 1e-9);
    EXPECT_NEAR(w->ph_soil_lo, 6.2, 1e-9);
    EXPECT_NEAR(w->ph_soil_hi, 6.8, 1e-9);
}

static void check_week_flush(void)
{
    const canopy_workbook_row *w = canopy_workbook_week(13);

    EXPECT(w != NULL);
    if (w == NULL) {
        return;
    }
    EXPECT(strcmp(w->label, "Flush") == 0);
    EXPECT(strcmp(w->stage, "Flush") == 0);
    EXPECT_EQ(w->co2_ambient, 1);
    EXPECT_NEAR(w->ph_hydro_lo, 5.5, 1e-9);
    EXPECT_NEAR(w->ph_hydro_hi, 6.5, 1e-9);
    EXPECT_NEAR(w->ph_coco_lo, 5.8, 1e-9);
    EXPECT_NEAR(w->ph_coco_hi, 6.3, 1e-9);
    EXPECT_NEAR(w->ph_soil_lo, 6.2, 1e-9);
    EXPECT_NEAR(w->ph_soil_hi, 6.8, 1e-9);
}

static void check_dli_columns(void)
{
    int week;

    for (week = 1; week <= 13; week++) {
        const canopy_workbook_row *w = canopy_workbook_week(week);

        EXPECT(w != NULL);
        if (w == NULL) {
            continue;
        }
        EXPECT_NEAR(w->dli_lo, rounded_dli(w->ppfd_lo, w->hours), 1e-9);
        EXPECT_NEAR(w->dli_hi, rounded_dli(w->ppfd_hi, w->hours), 1e-9);
        EXPECT_NEAR(w->dli_co2_lo, rounded_dli(w->ppfd_co2_lo, w->hours), 1e-9);
        EXPECT_NEAR(w->dli_co2_hi, rounded_dli(w->ppfd_co2_hi, w->hours), 1e-9);
    }
    EXPECT(canopy_workbook_week(0) == NULL);
    EXPECT(canopy_workbook_week(14) == NULL);
    EXPECT(canopy_workbook_week(-1) == NULL);
}

int main(void)
{
    const int64_t start = 1700000000;
    const int64_t day = 86400;
    int64_t now;
    int week_before;
    int week_after;
    int age;

    EXPECT_NEAR(canopy_dli_mol(100.0, 18.0), 100.0 * 18.0 * 0.0036, 1e-12);
    EXPECT_NEAR(canopy_dli_mol(550.0, 12.0), 550.0 * 12.0 * 0.0036, 1e-12);
    EXPECT_NEAR(canopy_dli_mol(0.0, 18.0), 0.0, 1e-12);

    /* cfm.c returns the product. Zero and negative inputs are not clamped. */
    EXPECT_NEAR(canopy_exhaust_cfm(1200.0, 30.0), 1200.0 * 30.0 / 60.0, 1e-12);
    EXPECT_NEAR(canopy_exhaust_cfm(0.0, 30.0), 0.0, 1e-12);
    EXPECT_NEAR(canopy_exhaust_cfm(100.0, 0.0), 0.0, 1e-12);
    EXPECT_NEAR(canopy_exhaust_cfm(-100.0, 30.0), -100.0 * 30.0 / 60.0, 1e-12);
    EXPECT_NEAR(canopy_exhaust_cfm(100.0, -30.0), 100.0 * -30.0 / 60.0, 1e-12);
    EXPECT_NEAR(canopy_exhaust_cfm(0.0, 0.0), 0.0, 1e-12);
    EXPECT_NEAR(canopy_exhaust_cfm(-10.0, -60.0), 10.0, 1e-12);

    EXPECT_EQ(canopy_in_band(5.0, 5.0, 10.0), 1);
    EXPECT_EQ(canopy_in_band(10.0, 5.0, 10.0), 1);
    EXPECT_EQ(canopy_in_band(7.5, 5.0, 10.0), 1);
    EXPECT_EQ(canopy_in_band(5.0, 5.0, 5.0), 1);
    EXPECT_EQ(canopy_in_band(4.999, 5.0, 10.0), 0);
    EXPECT_EQ(canopy_in_band(10.001, 5.0, 10.0), 0);

    EXPECT_NEAR(canopy_band_mid(5.0, 10.0), 7.5, 1e-12);
    EXPECT_NEAR(canopy_band_mid(-2.0, 2.0), 0.0, 1e-12);
    EXPECT_NEAR(canopy_band_mid(3.0, 3.0), 3.0, 1e-12);
    EXPECT_NEAR(canopy_band_mid(68.0, 72.0), 70.0, 1e-12);

    EXPECT_EQ(canopy_co2_below_band(0, 50.0, 100.0), 0);
    EXPECT_EQ(canopy_co2_below_band(1, 50.0, 100.0), 1);
    EXPECT_EQ(canopy_co2_below_band(1, 100.0, 100.0), 0);
    EXPECT_EQ(canopy_co2_below_band(1, 150.0, 100.0), 0);
    EXPECT_EQ(canopy_co2_below_band(2, 10.0, 100.0), 1);
    EXPECT_EQ(canopy_co2_below_band(-1, 10.0, 100.0), 1);
    EXPECT_EQ(canopy_co2_below_band(0, 10.0, 100.0), 0);

    EXPECT_EQ(canopy_batch_week(start, start, 7, 0, 0), 1);
    EXPECT_EQ(canopy_batch_week(start, start, 7, -3, 5), 1);
    EXPECT_EQ(canopy_batch_week(start + 100 * day, start, 7, 13, 4), 4);
    EXPECT_EQ(canopy_batch_week(start, start, 7, 13, 13), 13);
    EXPECT_EQ(canopy_batch_week(start, start, 7, 13, 99), 13);
    EXPECT_EQ(canopy_batch_week(start + 50 * day, start, 7, 13, 1), 1);
    EXPECT_EQ(canopy_batch_week(start + 14 * day, start, 7, 13, 0), 3);
    EXPECT_EQ(canopy_batch_week(start + 14 * day, start, 7, 13, -2), 3);

    EXPECT_EQ(canopy_batch_week(start - 1, start, 7, 13, 0), 1);
    EXPECT_EQ(canopy_batch_week(start - day, start, 1, 13, 0), 1);
    EXPECT_EQ(canopy_batch_week(start, start, 7, 13, 0), 1);
    EXPECT_EQ(canopy_batch_week(start + 6 * day, start, 7, 13, 0), 1);
    EXPECT_EQ(canopy_batch_week(start + 7 * day, start, 7, 13, 0), 2);
    EXPECT_EQ(canopy_batch_week(start + 13 * day, start, 7, 13, 0), 2);
    EXPECT_EQ(canopy_batch_week(start + 14 * day, start, 7, 13, 0), 3);
    EXPECT_EQ(canopy_batch_week(start + 12 * 7 * day, start, 7, 13, 0), 13);
    EXPECT_EQ(canopy_batch_week(start + 100 * 7 * day, start, 7, 13, 0), 13);
    EXPECT_EQ(canopy_batch_week(start + day - 1, start, 1, 13, 0), 1);
    EXPECT_EQ(canopy_batch_week(start + day, start, 1, 13, 0), 2);
    EXPECT_EQ(canopy_batch_week(start + 3 * day, start, 3, 13, 0), 2);

    EXPECT_EQ(canopy_batch_week(start + 7 * day, start, 0, 13, 0), 2);
    EXPECT_EQ(canopy_batch_week(start + 7 * day, start, -4, 13, 0), 2);
    EXPECT_EQ(canopy_batch_week(start + 6 * day, start, 0, 13, 0), 1);

    now = start + 14 * day;
    week_before = canopy_batch_week(now, start, 7, 13, 0);
    age = canopy_plant_age_days(now, start - 10 * day);
    week_after = canopy_batch_week(now, start, 7, 13, 0);
    EXPECT_EQ(week_before, 3);
    EXPECT_EQ(week_after, week_before);
    EXPECT_EQ(age, 24);
    EXPECT(age != week_before);
    EXPECT_EQ(canopy_plant_age_days(start - 1, start), 0);
    EXPECT_EQ(canopy_plant_age_days(start, start), 0);
    EXPECT_EQ(canopy_plant_age_days(start + day - 1, start), 0);
    EXPECT_EQ(canopy_plant_age_days(start + day, start), 1);
    EXPECT_EQ(canopy_plant_age_days(start + 10 * day + 100, start), 10);

    check_week_one();
    check_week_flush();
    check_dli_columns();
    FINISH();
}
