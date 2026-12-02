#ifndef CANOPY_STATUS_H
#define CANOPY_STATUS_H

#include <stddef.h>

enum {
    CANOPY_OK = 0,
    CANOPY_ERR_ARG = 1,
    CANOPY_ERR_NOT_FOUND = 2,
    CANOPY_ERR_DENIED = 3,
    CANOPY_ERR_CONFLICT = 4,
    CANOPY_ERR_STATE = 5,
    CANOPY_ERR_IO = 6,
    CANOPY_ERR_EXISTS = 7,
    CANOPY_ERR_RANGE = 8,
    CANOPY_ERR_HTTP = 9
};

const char *canopy_status_text(int status);

#endif
