#include "canopy/notify_policy.h"

#include <stdio.h>
#include <string.h>

int canopy_notify_policy(canopy_transport *transport, const canopy_notify_target *target,
                         const char *message)
{
    canopy_exchange_req req;
    canopy_exchange_resp resp;
    char path[160];
    char body[512];
    char sink[32];

    if (transport == NULL || target == NULL || transport->exchange == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (!target->enabled || target->domain[0] == '\0' || target->service[0] == '\0') {
        return CANOPY_OK;
    }
    if (snprintf(path, sizeof path, "/api/services/%s/%s", target->domain, target->service) >= (int)sizeof path) {
        return CANOPY_ERR_RANGE;
    }
    if (strncmp(path, "/api/services/", 14) != 0) {
        return CANOPY_ERR_DENIED;
    }
    snprintf(body, sizeof body, "{\"entity_id\":\"%s\",\"message\":\"%s\"}",
             target->entity_id, message == NULL ? "" : message);
    memset(&req, 0, sizeof req);
    req.method = "POST";
    req.path = path;
    req.body = body;
    memset(&resp, 0, sizeof resp);
    resp.body = sink;
    resp.cap = sizeof sink;
    return transport->exchange(transport->ctx, &req, &resp);
}
