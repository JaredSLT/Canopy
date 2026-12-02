#ifndef CANOPY_FRONT_H
#define CANOPY_FRONT_H

#include "canopy/api.h"

int canopy_tui_run(canopy_api *api, const canopy_connect *opts);
int canopy_gui_run(canopy_api *api, const canopy_connect *opts);

#endif
