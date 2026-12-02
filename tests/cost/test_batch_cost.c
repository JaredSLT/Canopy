#include "support.h"

#include "canopy/batch_cost.h"

static void test_sum_empty(void)
{
    canopy_cost_part parts[2];
    canopy_cost_total total;
    canopy_cost_part one;

    one.included = 1;
    one.has_price = 1;
    one.amount = 4.0;

    total = canopy_batch_cost_sum(NULL, 0);
    EXPECT_EQ(total.has_value, 0);
    EXPECT_NEAR(total.amount, 0.0, 1e-12);

    total = canopy_batch_cost_sum(NULL, 2);
    EXPECT_EQ(total.has_value, 0);

    total = canopy_batch_cost_sum(&one, 0);
    EXPECT_EQ(total.has_value, 0);

    parts[0].included = 0;
    parts[0].has_price = 1;
    parts[0].amount = 12.0;
    parts[1].included = 0;
    parts[1].has_price = 1;
    parts[1].amount = 8.0;
    total = canopy_batch_cost_sum(parts, 2);
    EXPECT_EQ(total.has_value, 0);
    EXPECT_NEAR(total.amount, 0.0, 1e-12);
}

static void test_sum_priced(void)
{
    canopy_cost_part parts[3];
    canopy_cost_total total;

    parts[0].included = 1;
    parts[0].has_price = 1;
    parts[0].amount = 4.0;
    parts[1].included = 0;
    parts[1].has_price = 1;
    parts[1].amount = 100.0;
    parts[2].included = 1;
    parts[2].has_price = 1;
    parts[2].amount = 6.5;

    total = canopy_batch_cost_sum(parts, 3);
    EXPECT_EQ(total.has_value, 1);
    EXPECT_NEAR(total.amount, 10.5, 1e-9);
}

static void test_sum_blank_price(void)
{
    canopy_cost_part parts[2];
    canopy_cost_total total;

    parts[0].included = 1;
    parts[0].has_price = 1;
    parts[0].amount = 9.0;
    parts[1].included = 1;
    parts[1].has_price = 0;
    parts[1].amount = 4.0;

    total = canopy_batch_cost_sum(parts, 2);
    EXPECT_EQ(total.has_value, 0);
    EXPECT_NEAR(total.amount, 0.0, 1e-12);
}

static void test_energy(void)
{
    canopy_cost_part part;
    int rc;

    part.included = 7;
    part.has_price = 7;
    part.amount = 99.0;
    rc = canopy_energy_cost(100.0, 18.0, 7.0, 0, 0.15, &part);
    EXPECT_EQ(rc, 0);
    EXPECT_EQ(part.included, 0);
    EXPECT_EQ(part.has_price, 0);
    EXPECT_NEAR(part.amount, 0.0, 1e-12);

    rc = canopy_energy_cost(100.0, 18.0, 7.0, 1, 0.15, &part);
    EXPECT_EQ(rc, 0);
    EXPECT_EQ(part.included, 1);
    EXPECT_EQ(part.has_price, 1);
    EXPECT_NEAR(part.amount, 1.89, 1e-9);

    EXPECT_EQ(canopy_energy_cost(100.0, 18.0, 7.0, 1, 0.15, NULL), 1);
    EXPECT_EQ(canopy_energy_cost(-1.0, 18.0, 7.0, 1, 0.15, &part), 1);
}

static void test_labor(void)
{
    canopy_cost_part part;
    int rc;

    rc = canopy_labor_cost(90, 1, 20.0, &part);
    EXPECT_EQ(rc, 0);
    EXPECT_EQ(part.included, 1);
    EXPECT_EQ(part.has_price, 1);
    EXPECT_NEAR(part.amount, 30.0, 1e-9);

    part.included = 7;
    part.has_price = 7;
    part.amount = 99.0;
    rc = canopy_labor_cost(90, 0, 20.0, &part);
    EXPECT_EQ(rc, 0);
    EXPECT_EQ(part.included, 0);
    EXPECT_EQ(part.has_price, 0);
    EXPECT_NEAR(part.amount, 0.0, 1e-12);

    EXPECT_EQ(canopy_labor_cost(-1, 1, 20.0, &part), 1);
}

int main(void)
{
    test_sum_empty();
    test_sum_priced();
    test_sum_blank_price();
    test_energy();
    test_labor();
    FINISH();
}
