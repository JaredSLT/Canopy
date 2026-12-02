#ifndef CANOPY_HA_CONFIG_H
#define CANOPY_HA_CONFIG_H

#include "canopy/status.h"

/* key=value file. Missing file is manual mode, which returns CANOPY_ERR_NOT_FOUND. */
int canopy_config_load(const char *path, char *base_url, int base_cap, char *token_path, int token_cap,
                       int *poll_seconds);

/* Missing file or missing keys stay 127.0.0.1 and port 8741. */
int canopy_config_listen(const char *path, char *host, int host_cap, int *port);

int canopy_config_default_path(char *buf, int cap);

#endif
