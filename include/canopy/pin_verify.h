#ifndef CANOPY_PIN_VERIFY_H
#define CANOPY_PIN_VERIFY_H

#include "canopy/status.h"

int canopy_pin_verify(const char *pin, const unsigned char salt[16], const unsigned char hash[32]);

#endif
