#ifndef CANOPY_ROLE_H
#define CANOPY_ROLE_H

enum {
    CANOPY_ROLE_VIEWER = 1,
    CANOPY_ROLE_GROWER = 2,
    CANOPY_ROLE_COMMANDER = 3
};

int canopy_role_can_view(int role);
int canopy_role_can_log(int role);
int canopy_role_can_arm(int role);
const char *canopy_role_name(int role);

#endif
