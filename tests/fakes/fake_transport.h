#ifndef CANOPY_FAKE_TRANSPORT_H
#define CANOPY_FAKE_TRANSPORT_H

#include "canopy/transport.h"

#define FAKE_TRANSPORT_MAX 16

typedef struct fake_transport {
    int calls;
    char method[FAKE_TRANSPORT_MAX][16];
    char path[FAKE_TRANSPORT_MAX][256];
    char body[FAKE_TRANSPORT_MAX][512];
    int script_http[FAKE_TRANSPORT_MAX];
    int script_status[FAKE_TRANSPORT_MAX];
    char script_body[FAKE_TRANSPORT_MAX][1024];
    int script_count;
} fake_transport;

void fake_transport_init(fake_transport *ctx);
void fake_transport_bind(canopy_transport *transport, fake_transport *ctx);
int fake_transport_exchange(void *ctx, const canopy_exchange_req *req, canopy_exchange_resp *resp);

#endif
