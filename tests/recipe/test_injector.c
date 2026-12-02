#include "support.h"

#include "canopy/mix_injector.h"
#include "canopy/status.h"
#include "canopy/units.h"

static void set_line(canopy_injector_line *line, const char *tank, const char *product,
                     int kind, double strength, double ratio)
{
    memset(line, 0, sizeof *line);
    snprintf(line->tank, sizeof line->tank, "%s", tank);
    snprintf(line->product, sizeof line->product, "%s", product);
    line->strength_kind = kind;
    line->strength = strength;
    line->ratio = ratio;
}

static void grams_per_litre(void)
{
    canopy_injector_line line;
    canopy_injector_out out;
    char warning[160];
    double stock;
    int count = -1;
    int status;
    const double reservoir = 11.0;
    const double ratio = 100.0;
    const double strength = 2.0;

    set_line(&line, "A", "Calcium nitrate", CANOPY_STOCK_G_PER_L, strength, ratio);
    status = canopy_mix_injector(&line, 1, reservoir, NULL, &out, 1, &count, warning, (int)sizeof warning);
    stock = canopy_gal_to_l(reservoir) / ratio;
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(count, 1);
    if (status != CANOPY_OK || count != 1) {
        return;
    }
    EXPECT_NEAR(out.stock_litres, stock, 1e-6);
    EXPECT_NEAR(out.delivered_g, stock * strength, 1e-6);
}

static void pounds_per_gallon(void)
{
    canopy_injector_line line;
    canopy_injector_out out;
    char warning[160];
    int count = -1;
    int status;
    const double reservoir = 11.0;
    const double ratio = 100.0;
    const double strength = 2.0;
    double stock;
    double delivered;

    set_line(&line, "B", "Magnesium sulfate", CANOPY_STOCK_LB_PER_GAL, strength, ratio);
    status = canopy_mix_injector(&line, 1, reservoir, NULL, &out, 1, &count, warning, (int)sizeof warning);
    stock = canopy_gal_to_l(reservoir) / ratio;
    delivered = canopy_lb_to_g((reservoir / ratio) * strength);
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(count, 1);
    if (status != CANOPY_OK || count != 1) {
        return;
    }
    EXPECT_NEAR(out.stock_litres, stock, 1e-6);
    EXPECT_NEAR(out.delivered_g, delivered, 1e-6);
    EXPECT(fabs(out.delivered_g - (stock * strength)) > 1e-3);
}

static void same_tank_blocked(const char *reason)
{
    canopy_injector_line lines[2];
    canopy_injector_out out[2];
    char warning[160];
    int count = 99;
    int status;

    set_line(&lines[0], "Ca", "Calcium nitrate", CANOPY_STOCK_G_PER_L, 2.0, 100.0);
    set_line(&lines[1], "Ca", "Monopotassium phosphate", CANOPY_STOCK_G_PER_L, 1.0, 100.0);
    status = canopy_mix_injector(lines, 2, 11.0, reason, out, 2, &count, warning, (int)sizeof warning);
    EXPECT_EQ(status, CANOPY_ERR_CONFLICT);
    EXPECT_EQ(count, 0);
}

static void same_tank_with_reason(void)
{
    canopy_injector_line lines[2];
    canopy_injector_out out[2];
    char warning[160];
    int count = 0;
    int status;
    const char *sentence = "Keep calcium stock out of the phosphate or sulfate tank.";

    set_line(&lines[0], "Ca", "Calcium nitrate", CANOPY_STOCK_G_PER_L, 2.0, 100.0);
    set_line(&lines[1], "Ca", "Monopotassium phosphate", CANOPY_STOCK_LB_PER_GAL, 0.5, 50.0);
    status = canopy_mix_injector(lines, 2, 11.0, "operator split accepted", out, 2, &count,
                                warning, (int)sizeof warning);
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(count, 2);
    if (count == 2) {
        EXPECT(strcmp(out[0].tank, "Ca") == 0);
        EXPECT(strcmp(out[1].tank, "Ca") == 0);
        EXPECT(strcmp(out[0].product, "Calcium nitrate") == 0);
        EXPECT(strcmp(out[1].product, "Monopotassium phosphate") == 0);
    }
    EXPECT(strstr(warning, sentence) != NULL);
}

static void bad_ratio(double ratio)
{
    canopy_injector_line line;
    canopy_injector_out out;
    char warning[64];
    int count = 7;
    int status;

    set_line(&line, "A", "Part A", CANOPY_STOCK_G_PER_L, 2.0, ratio);
    status = canopy_mix_injector(&line, 1, 11.0, NULL, &out, 1, &count, warning, (int)sizeof warning);
    EXPECT_EQ(status, CANOPY_ERR_ARG);
}

int main(void)
{
    grams_per_litre();
    pounds_per_gallon();
    same_tank_blocked(NULL);
    same_tank_blocked("");
    same_tank_with_reason();
    bad_ratio(0.0);
    bad_ratio(-1.0);
    FINISH();
}
