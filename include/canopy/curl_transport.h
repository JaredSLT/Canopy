#ifndef CANOPY_CURL_TRANSPORT_H
#define CANOPY_CURL_TRANSPORT_H

#include "canopy/transport.h"

typedef struct canopy_curl {
    char base_url[256];
    char token[512];
} canopy_curl;

int canopy_curl_exchange(void *ctx, const canopy_exchange_req *req, canopy_exchange_resp *resp);

#endif
