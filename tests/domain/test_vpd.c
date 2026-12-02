#include "support.h"

#include "canopy/units.h"
#include "canopy/vpd_air.h"
#include "canopy/vpd_leaf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Half-up to cents via floor, not nearbyint / bankers' rounding. */
static double round_cent(double value)
{
    return floor(value * 100.0 + 0.5) / 100.0;
}

static int parse_header_temps(char *line, int *temps, int cap)
{
    char *comma;
    char *p;
    char *end;
    int n;

    EXPECT(strncmp(line, "RH", 2) == 0);
    comma = strchr(line, ',');
    EXPECT(comma != NULL);
    if (comma == NULL) {
        return 0;
    }
    p = comma + 1;
    n = 0;
    while (n < cap) {
        long temp = strtol(p, &end, 10);
        if (end == p) {
            break;
        }
        temps[n++] = (int)temp;
        p = end;
        if (*p == ',') {
            p++;
        }
    }
    EXPECT_EQ(n, 86);
    if (n == 86) {
        int i;
        EXPECT_EQ(temps[0], 40);
        EXPECT_EQ(temps[85], 125);
        for (i = 0; i < n; i++) {
            EXPECT_EQ(temps[i], 40 + i);
        }
    }
    return n;
}

static void check_vpd_csv(void)
{
    FILE *fp;
    char line[1024];
    int temps[96];
    int ntemps;
    int rows;
    int matched;

    fp = fopen(CANOPY_VPD_CSV, "r");
    EXPECT(fp != NULL);
    if (fp == NULL) {
        return;
    }
    EXPECT(fgets(line, (int)sizeof line, fp) != NULL);
    EXPECT(strchr(line, '\n') != NULL);
    ntemps = parse_header_temps(line, temps, 96);
    rows = 0;
    matched = 1;
    while (matched && fgets(line, (int)sizeof line, fp) != NULL) {
        char *end;
        char *p;
        long rh;
        int col;

        if (line[0] == '\n' || line[0] == '\r' || line[0] == '\0') {
            continue;
        }
        EXPECT(strchr(line, '\n') != NULL);
        rh = strtol(line, &end, 10);
        EXPECT(end != line);
        if (end == line) {
            matched = 0;
            break;
        }
        rows++;
        p = end;
        if (*p == ',') {
            p++;
        }
        for (col = 0; col < ntemps; col++) {
            double chart = strtod(p, &end);
            double formula;
            double rounded;

            EXPECT(end != p);
            if (end == p) {
                fprintf(stderr, "FAIL %s:%d short row rh=%ld temp=%d\n",
                        __FILE__, __LINE__, rh, temps[col]);
                g_fails++;
                matched = 0;
                break;
            }
            formula = canopy_vpd_air_kpa((double)temps[col], (double)rh);
            rounded = round_cent(canopy_sat_vapor_fao56_kpa(canopy_f_to_c((double)temps[col]))
                                 * (1.0 - (double)rh / 100.0));
            if (fabs(chart - formula) > 0.01 || fabs(chart - rounded) > 1e-9) {
                fprintf(stderr,
                        "FAIL %s:%d rh=%ld temp=%d chart=%.4f formula=%.4f fao_cents=%.4f\n",
                        __FILE__, __LINE__, rh, temps[col], chart, formula, rounded);
                g_fails++;
                matched = 0;
                break;
            }
            p = end;
            if (*p == ',') {
                p++;
            }
        }
    }
    fclose(fp);
    if (matched) {
        EXPECT(rows >= 90);
    }
}

int main(void)
{
    double air;
    double leaf;
    double workbook;
    double fao;
    double denom;

    EXPECT_NEAR(canopy_sat_vapor_fao56_kpa(24.5), 3.075, 0.001);
    EXPECT_NEAR(canopy_sat_vapor_fao56_kpa(15.0), 1.705, 0.001);

    denom = exp(17.27 * 20.0 / (20.0 + 237.3));
    workbook = canopy_sat_vapor_kpa(20.0);
    fao = canopy_sat_vapor_fao56_kpa(20.0);
    EXPECT(workbook != fao);
    EXPECT_NEAR(workbook / denom, 0.61078, 1e-12);
    EXPECT_NEAR(fao / denom, 0.6108, 1e-12);

    EXPECT_NEAR(canopy_vpd_air_kpa(78.0, 55.0), 1.47, 0.01);

    air = canopy_vpd_air_kpa(78.0, 55.0);
    leaf = canopy_vpd_leaf_kpa(78.0, 55.0, 78.0);
    EXPECT_NEAR(leaf, air, 1e-9);
    air = canopy_vpd_air_kpa(70.0, 40.0);
    leaf = canopy_vpd_leaf_kpa(70.0, 40.0, 70.0);
    EXPECT_NEAR(leaf, air, 1e-9);

    check_vpd_csv();
    FINISH();
}
