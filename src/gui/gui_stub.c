#include "canopy/front.h"

#include <stdio.h>

int canopy_gui_run(canopy_api *api, const canopy_connect *opts)
{
    (void)api;
    (void)opts;
    fprintf(stderr, "The window is not in this build yet.\n");
    return 1;
}
