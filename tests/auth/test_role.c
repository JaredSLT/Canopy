#include "support.h"

#include "canopy/role.h"

#include <string.h>

static void test_ids(void)
{
    EXPECT_EQ(CANOPY_ROLE_VIEWER, 1);
    EXPECT_EQ(CANOPY_ROLE_GROWER, 2);
    EXPECT_EQ(CANOPY_ROLE_COMMANDER, 3);
}

static void test_permissions(void)
{
    EXPECT_EQ(canopy_role_can_view(CANOPY_ROLE_VIEWER), 1);
    EXPECT_EQ(canopy_role_can_view(CANOPY_ROLE_GROWER), 1);
    EXPECT_EQ(canopy_role_can_view(CANOPY_ROLE_COMMANDER), 1);
    EXPECT_EQ(canopy_role_can_view(0), 0);
    EXPECT_EQ(canopy_role_can_view(4), 0);

    EXPECT_EQ(canopy_role_can_log(CANOPY_ROLE_VIEWER), 0);
    EXPECT_EQ(canopy_role_can_log(CANOPY_ROLE_GROWER), 1);
    EXPECT_EQ(canopy_role_can_log(CANOPY_ROLE_COMMANDER), 1);

    EXPECT_EQ(canopy_role_can_arm(CANOPY_ROLE_VIEWER), 0);
    EXPECT_EQ(canopy_role_can_arm(CANOPY_ROLE_GROWER), 0);
    EXPECT_EQ(canopy_role_can_arm(CANOPY_ROLE_COMMANDER), 1);
    EXPECT_EQ(canopy_role_can_arm(0), 0);
    EXPECT_EQ(canopy_role_can_arm(4), 0);
}

static void test_names(void)
{
    const char *viewer = canopy_role_name(CANOPY_ROLE_VIEWER);
    const char *grower = canopy_role_name(CANOPY_ROLE_GROWER);
    const char *commander = canopy_role_name(CANOPY_ROLE_COMMANDER);

    EXPECT(viewer != NULL && viewer[0] != '\0');
    EXPECT(grower != NULL && grower[0] != '\0');
    EXPECT(commander != NULL && commander[0] != '\0');
    EXPECT(strcmp(viewer, "viewer") == 0);
    EXPECT(strcmp(grower, "grower") == 0);
    EXPECT(strcmp(commander, "commander") == 0);
    EXPECT(strcmp(viewer, grower) != 0);
    EXPECT(strcmp(viewer, commander) != 0);
    EXPECT(strcmp(grower, commander) != 0);
    EXPECT(strcmp(canopy_role_name(0), "") == 0);
}

int main(void)
{
    test_ids();
    test_permissions();
    test_names();
    FINISH();
}
