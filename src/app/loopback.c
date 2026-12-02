#include "canopy/protocol.h"

#include <string.h>

int canopy_host_is_loopback(const char *host)
{
    if (host == NULL || host[0] == '\0') {
        return 1;
    }
    return strcmp(host, "localhost") == 0 || strcmp(host, "127.0.0.1") == 0 || strcmp(host, "::1") == 0;
}
