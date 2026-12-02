#include "canopy/pin_verify.h"

#include "canopy/pin_hash.h"

int canopy_pin_verify(const char *pin, const unsigned char salt[16], const unsigned char hash[32])
{
    unsigned char got[32];
    unsigned diff = 0;
    int i;
    int status = canopy_pin_hash(pin, salt, got);
    if (status != CANOPY_OK) {
        return status == CANOPY_ERR_ARG ? CANOPY_ERR_DENIED : status;
    }
    if (hash == NULL) {
        return CANOPY_ERR_DENIED;
    }
    for (i = 0; i < 32; i++) {
        diff |= (unsigned)(got[i] ^ hash[i]);
    }
    return diff == 0 ? CANOPY_OK : CANOPY_ERR_DENIED;
}
