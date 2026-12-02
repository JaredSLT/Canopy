#include "canopy/role.h"

int canopy_role_can_view(int role)
{
    return role == CANOPY_ROLE_VIEWER || role == CANOPY_ROLE_GROWER || role == CANOPY_ROLE_COMMANDER;
}

int canopy_role_can_log(int role)
{
    return role == CANOPY_ROLE_GROWER || role == CANOPY_ROLE_COMMANDER;
}

int canopy_role_can_arm(int role)
{
    return role == CANOPY_ROLE_COMMANDER;
}

const char *canopy_role_name(int role)
{
    switch (role) {
    case CANOPY_ROLE_VIEWER:
        return "viewer";
    case CANOPY_ROLE_GROWER:
        return "grower";
    case CANOPY_ROLE_COMMANDER:
        return "commander";
    default:
        return "";
    }
}
