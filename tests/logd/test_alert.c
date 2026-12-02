#include "support.h"

#include "canopy/alert_eval.h"

static void test_null(void)
{
    EXPECT_EQ(canopy_alert_push(NULL, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(NULL, 0, 0), 0);
    EXPECT_EQ(canopy_alert_push(NULL, 1, 1), 0);
}

static void test_three_then_hold(void)
{
    canopy_alert_track track;

    memset(&track, 0, sizeof track);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(track.streak, 1);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(track.streak, 2);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 1);
    EXPECT_EQ(track.streak, 3);
    EXPECT_EQ(track.alerted, 1);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(track.alerted, 1);
    EXPECT_EQ(track.streak, 3);
}

static void test_gap_resets(void)
{
    canopy_alert_track track;

    memset(&track, 0, sizeof track);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 1);

    EXPECT_EQ(canopy_alert_push(&track, 1, 1), 0);
    EXPECT_EQ(track.streak, 0);
    EXPECT_EQ(track.alerted, 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 1);
    EXPECT_EQ(track.alerted, 1);
}

static void test_in_band_resets(void)
{
    canopy_alert_track track;

    memset(&track, 0, sizeof track);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 1);

    EXPECT_EQ(canopy_alert_push(&track, 0, 0), 0);
    EXPECT_EQ(track.streak, 0);
    EXPECT_EQ(track.alerted, 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(track.streak, 1);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 0);
    EXPECT_EQ(canopy_alert_push(&track, 1, 0), 1);
}

int main(void)
{
    test_null();
    test_three_then_hold();
    test_gap_resets();
    test_in_band_resets();
    FINISH();
}
