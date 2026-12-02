#ifndef CANOPY_PIN_HASH_H
#define CANOPY_PIN_HASH_H

#include "canopy/status.h"

/* Six digits. PBKDF2-HMAC-SHA256, 200000 iterations, 16-byte salt, 32-byte hash.
 * This is an attribution lock, not protection for a copied database.
 */
#define CANOPY_PIN_DIGITS 6

int canopy_pin_format_ok(const char *pin);
int canopy_pin_hash(const char *pin, const unsigned char salt[16], unsigned char out[32]);

#endif
