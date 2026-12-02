#include "canopy/pin_hash.h"

#include <openssl/evp.h>
#include <string.h>

int canopy_pin_format_ok(const char *pin)
{
    int i;
    if (pin == NULL) {
        return 0;
    }
    for (i = 0; i < CANOPY_PIN_DIGITS; i++) {
        if (pin[i] < '0' || pin[i] > '9') {
            return 0;
        }
    }
    return pin[CANOPY_PIN_DIGITS] == '\0';
}

int canopy_pin_hash(const char *pin, const unsigned char salt[16], unsigned char out[32])
{
    int rc;
    if (!canopy_pin_format_ok(pin) || salt == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    rc = PKCS5_PBKDF2_HMAC(pin, CANOPY_PIN_DIGITS, salt, 16, 200000, EVP_sha256(), 32, out);
    return rc == 1 ? CANOPY_OK : CANOPY_ERR_IO;
}
