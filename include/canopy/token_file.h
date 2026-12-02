#ifndef CANOPY_TOKEN_FILE_H
#define CANOPY_TOKEN_FILE_H

#include "canopy/status.h"

/* Rejects any mode other than 0600. Does not create the file. */
int canopy_token_load(const char *path, char *buf, int cap);

#endif
