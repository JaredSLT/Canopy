#include "support.h"

#include "canopy/extras.h"
#include "canopy/gh_week.h"
#include "canopy/mix_hand.h"
#include "canopy/recipe_lookup.h"
#include "canopy/status.h"
#include "canopy/units.h"

static const canopy_hand_total *find_named(const canopy_hand_total *rows, int count, const char *name)
{
    int i;

    for (i = 0; i < count; i++) {
        if (strcmp(rows[i].name, name) == 0) {
            return &rows[i];
        }
    }
    return NULL;
}

static void hand_totals_unscaled(void)
{
    canopy_formula_line line;
    canopy_hand_total total;
    int count = -1;
    int status;

    memset(&line, 0, sizeof line);
    snprintf(line.name, sizeof line.name, "%s", canopy_gh_product_name(CANOPY_GH_MICRO));
    line.role = canopy_gh_product_role(CANOPY_GH_MICRO);
    line.ml_per_gal = 10.0;
    status = canopy_mix_hand_totals(&line, 1, 10.0, &total, 1, &count);
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(count, 1);
    if (status != CANOPY_OK || count != 1) {
        return;
    }
    EXPECT_NEAR(total.ml_per_gal, 10.0, 1e-6);
    EXPECT_NEAR(total.total_ml, 100.0, 1e-6);
    EXPECT(fabs(total.total_ml - 85.0) > 1e-6);
    EXPECT(fabs(total.total_ml - 50.0) > 1e-6);
    EXPECT(fabs(total.ml_per_gal - (10.0 * 0.85)) > 1e-6);
    EXPECT(fabs(total.ml_per_gal - (10.0 * 0.50)) > 1e-6);
}

static void pdf_light_week1(void)
{
    canopy_hand_total rows[CANOPY_MIX_LINES];
    canopy_conflict conflict;
    const canopy_hand_total *micro;
    const canopy_hand_total *armor;
    double display = 0.0;
    int count = 0;
    int status;

    memset(&conflict, 0, sizeof conflict);
    status = canopy_default_mix(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 1, 11.0, 0, 0,
                                rows, CANOPY_MIX_LINES, &count, &display, &conflict);
    EXPECT_EQ(status, CANOPY_OK);
    micro = find_named(rows, count, "FloraMicro");
    armor = find_named(rows, count, "Armor Si");
    EXPECT(micro != NULL);
    EXPECT(armor != NULL);
    if (micro != NULL) {
        EXPECT_NEAR(micro->ml_per_gal, 1.7, 1e-6);
        EXPECT_NEAR(micro->total_ml, 18.7, 1e-6);
        EXPECT_NEAR(micro->total_ml, 1.7 * 11.0, 1e-6);
        EXPECT_EQ(micro->differs, 0);
    }
    if (armor != NULL) {
        EXPECT(armor->ml_per_gal < 0.0);
        EXPECT_NEAR(armor->total_ml, 0.0, 1e-6);
        EXPECT(fabs(armor->total_ml - 27.5) > 1e-6);
        EXPECT(fabs(armor->total_ml - (2.5 * 11.0)) > 1e-6);
        EXPECT_EQ(armor->differs, 1);
        EXPECT_NEAR(armor->other_ml_per_gal, 2.5, 1e-6);
    }
}

static void program_light_week1_armor(void)
{
    canopy_hand_total rows[CANOPY_MIX_LINES];
    canopy_conflict conflict;
    const canopy_hand_total *armor;
    double display = 0.0;
    int count = 0;
    int status;

    memset(&conflict, 0, sizeof conflict);
    status = canopy_default_mix(CANOPY_GH_SOURCE_PROGRAM, CANOPY_GH_LIGHT, 1, 11.0, 0, 0,
                                rows, CANOPY_MIX_LINES, &count, &display, &conflict);
    EXPECT_EQ(status, CANOPY_OK);
    armor = find_named(rows, count, "Armor Si");
    EXPECT(armor != NULL);
    if (armor == NULL) {
        return;
    }
    EXPECT_NEAR(armor->ml_per_gal, 2.5, 1e-6);
    EXPECT_NEAR(armor->total_ml, 27.5, 1e-6);
    EXPECT_NEAR(armor->total_ml, 2.5 * 11.0, 1e-6);
    EXPECT_EQ(armor->differs, 1);
    EXPECT(!canopy_rate_present(armor->other_ml_per_gal));
    EXPECT_NEAR(armor->other_ml_per_gal, -1.0, 1e-6);
}

static void metric_display(void)
{
    canopy_hand_total rows[CANOPY_MIX_LINES];
    canopy_conflict conflict;
    const canopy_hand_total *micro;
    double display = 0.0;
    int count = 0;
    int status;

    memset(&conflict, 0, sizeof conflict);
    status = canopy_default_mix(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 1, 11.0, 1, 0,
                                rows, CANOPY_MIX_LINES, &count, &display, &conflict);
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_NEAR(display, 11.0 * 3.785411784, 1e-6);
    micro = find_named(rows, count, "FloraMicro");
    EXPECT(micro != NULL);
    if (micro == NULL) {
        return;
    }
    EXPECT_NEAR(micro->display_rate, micro->ml_per_gal / 3.785411784, 1e-6);
    EXPECT_NEAR(micro->total_ml, 18.7, 1e-6);
    EXPECT_NEAR(micro->total_ml, 1.7 * 11.0, 1e-6);
}

static void yucca_on_flush(void)
{
    canopy_hand_total rows[CANOPY_MIX_LINES];
    canopy_conflict conflict;
    const canopy_hand_total *kleen;
    const canopy_hand_total *yucca;
    double display = 0.0;
    int count = 0;
    int status;

    memset(&conflict, 0, sizeof conflict);
    status = canopy_default_mix(CANOPY_GH_SOURCE_PDF, CANOPY_GH_LIGHT, 13, 11.0, 0,
                                1 << CANOPY_EXTRA_YUCCA,
                                rows, CANOPY_MIX_LINES, &count, &display, &conflict);
    EXPECT_EQ(status, CANOPY_ERR_CONFLICT);
    EXPECT(count > 0);
    EXPECT_EQ(conflict.level, CANOPY_CONFLICT_HARD);
    kleen = find_named(rows, count, "FloraKleen");
    yucca = find_named(rows, count, canopy_extra_name(CANOPY_EXTRA_YUCCA));
    EXPECT(kleen != NULL);
    EXPECT(yucca != NULL);
}

static void order_note(void)
{
    const char *note = canopy_mix_order_note();

    EXPECT(note != NULL && note[0] != '\0');
    if (note == NULL) {
        return;
    }
    EXPECT(strstr(note, "water") != NULL);
    EXPECT(strstr(note, "pH") != NULL);
}

static void medium_is_not_media_scale(void)
{
    canopy_hand_total rows[CANOPY_MIX_LINES];
    canopy_conflict conflict;
    const canopy_gh_week *chart;
    const canopy_hand_total *micro;
    double display = 0.0;
    int count = 0;
    int status;
    const double gallons = 11.0;

    memset(&conflict, 0, sizeof conflict);
    status = canopy_default_mix(CANOPY_GH_SOURCE_PDF, CANOPY_GH_MEDIUM, 1, gallons, 0, 0,
                                rows, CANOPY_MIX_LINES, &count, &display, &conflict);
    EXPECT_EQ(status, CANOPY_OK);
    chart = canopy_gh_lookup(CANOPY_GH_SOURCE_PDF, CANOPY_GH_MEDIUM, 1);
    micro = find_named(rows, count, "FloraMicro");
    EXPECT(chart != NULL);
    EXPECT(micro != NULL);
    if (chart == NULL || micro == NULL) {
        return;
    }
    EXPECT_NEAR(micro->ml_per_gal, chart->ml[CANOPY_GH_MICRO], 1e-6);
    EXPECT_NEAR(micro->total_ml, chart->ml[CANOPY_GH_MICRO] * gallons, 1e-6);
    EXPECT(fabs(micro->ml_per_gal - (1.7 * 0.85)) > 1e-6);
}

int main(void)
{
    hand_totals_unscaled();
    pdf_light_week1();
    program_light_week1_armor();
    metric_display();
    yucca_on_flush();
    order_note();
    medium_is_not_media_scale();
    FINISH();
}
