#include "support.h"

#include "canopy/inventory_draw.h"

static void test_partial_draw(void)
{
    canopy_package_view package;
    canopy_draw draw;
    int rc;

    package.size_ml = 100.0;
    package.remaining_ml = 100.0;
    package.has_price = 1;
    package.price = 10.0;

    rc = canopy_inventory_draw(&package, 30.0, &draw);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_NEAR(draw.drawn_ml, 30.0, 1e-9);
    EXPECT_NEAR(draw.remaining_ml, 70.0, 1e-9);
    EXPECT_EQ(draw.shortfall, 0);
    EXPECT_EQ(draw.has_cost, 1);
    EXPECT_NEAR(draw.cost, 3.0, 1e-9);
}

static void test_shortfall(void)
{
    canopy_package_view package;
    canopy_draw draw;
    int rc;

    package.size_ml = 100.0;
    package.remaining_ml = 50.0;
    package.has_price = 1;
    package.price = 10.0;

    rc = canopy_inventory_draw(&package, 80.0, &draw);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_NEAR(draw.drawn_ml, 50.0, 1e-9);
    EXPECT_NEAR(draw.remaining_ml, 0.0, 1e-9);
    EXPECT_EQ(draw.shortfall, 1);
    EXPECT_EQ(draw.has_cost, 1);
    EXPECT_NEAR(draw.cost, 5.0, 1e-9);
}

static void test_blank_price(void)
{
    canopy_package_view package;
    canopy_draw draw;
    int rc;

    package.size_ml = 100.0;
    package.remaining_ml = 100.0;
    package.has_price = 0;
    package.price = 10.0;

    rc = canopy_inventory_draw(&package, 30.0, &draw);
    EXPECT_EQ(rc, CANOPY_OK);
    EXPECT_EQ(draw.has_cost, 0);
    EXPECT_NEAR(draw.cost, 0.0, 1e-9);
}

static void test_bad_args(void)
{
    canopy_package_view package;
    canopy_draw draw;

    package.size_ml = 100.0;
    package.remaining_ml = 100.0;
    package.has_price = 1;
    package.price = 10.0;

    EXPECT_EQ(canopy_inventory_draw(&package, -1.0, &draw), CANOPY_ERR_ARG);

    package.size_ml = 0.0;
    EXPECT_EQ(canopy_inventory_draw(&package, 30.0, &draw), CANOPY_ERR_ARG);

    package.size_ml = -10.0;
    EXPECT_EQ(canopy_inventory_draw(&package, 30.0, &draw), CANOPY_ERR_ARG);

    package.size_ml = 100.0;
    EXPECT_EQ(canopy_inventory_draw(NULL, 30.0, &draw), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_inventory_draw(&package, 30.0, NULL), CANOPY_ERR_ARG);
}

int main(void)
{
    test_partial_draw();
    test_shortfall();
    test_blank_price();
    test_bad_args();
    FINISH();
}
