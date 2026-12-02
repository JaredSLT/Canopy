#ifndef CANOPY_TRANSPORT_H
#define CANOPY_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

typedef struct canopy_exchange_req {
    const char *method;
    const char *path;
    const char *body;
} canopy_exchange_req;

typedef struct canopy_exchange_resp {
    int http_status;
    char *body;
    size_t cap;
    size_t len;
} canopy_exchange_resp;

/* exchange returns CANOPY_OK when an HTTP status was received. */
typedef struct canopy_transport {
    void *ctx;
    int (*exchange)(void *ctx, const canopy_exchange_req *req, canopy_exchange_resp *resp);
} canopy_transport;

#endif
