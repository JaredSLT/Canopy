#include "support.h"

#include "canopy/yield.h"

static void test_full(void)
{
    canopy_yield out;
    int rc;

    rc = canopy_yield_compute(100.0, 4, 1, 10.0, 1, 200.0, &out);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(out.has_per_plant, 1);
    EXPECT_EQ(out.has_per_ft2, 1);
    EXPECT_EQ(out.has_per_watt, 1);
    EXPECT_NEAR(out.g_per_plant, 25.0, 1e-9);
    EXPECT_NEAR(out.g_per_ft2, 10.0, 1e-9);
    EXPECT_NEAR(out.g_per_watt, 0.5, 1e-9);
}

static void test_missing_inputs(void)
{
    canopy_yield out;
    int rc;

    rc = canopy_yield_compute(100.0, 0, 1, 10.0, 1, 200.0, &out);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(out.has_per_plant, 0);
    EXPECT_NEAR(out.g_per_plant, 0.0, 1e-12);
    EXPECT_EQ(out.has_per_ft2, 1);
    EXPECT_EQ(out.has_per_watt, 1);

    rc = canopy_yield_compute(100.0, 4, 0, 10.0, 1, 200.0, &out);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(out.has_per_ft2, 0);
    EXPECT_NEAR(out.g_per_ft2, 0.0, 1e-12);
    EXPECT_EQ(out.has_per_plant, 1);

    rc = canopy_yield_compute(100.0, 4, 1, 0.0, 1, 200.0, &out);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(out.has_per_ft2, 0);

    rc = canopy_yield_compute(100.0, 4, 1, 10.0, 0, 200.0, &out);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(out.has_per_watt, 0);
    EXPECT_NEAR(out.g_per_watt, 0.0, 1e-12);
    EXPECT_EQ(out.has_per_plant, 1);

    rc = canopy_yield_compute(100.0, 4, 1, 10.0, 1, 0.0, &out);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(out.has_per_watt, 0);
}

static void test_null(void)
{
    EXPECT_EQ(canopy_yield_compute(100.0, 4, 1, 10.0, 1, 200.0, NULL), CANOPY_ERR_ARG);
}

int main(void)
{
    test_full();
    test_missing_inputs();
    test_null();
    FINISH();
}
