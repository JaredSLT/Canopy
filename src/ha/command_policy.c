#include "canopy/command_policy.h"

#include "canopy/ha_build_service.h"
#include "canopy/role.h"

#include <stdio.h>
#include <string.h>

static int same_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int canopy_command_commit(const canopy_arm *arm, const canopy_command_request *req,
                          canopy_transport *transport, canopy_command_result *out)
{
    canopy_exchange_req exchange;
    canopy_exchange_resp resp;
    char response[64];
    int status;

    if (out == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(out, 0, sizeof(*out));
    if (arm == NULL || req == NULL || transport == NULL || transport->exchange == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (!arm->armed || !canopy_role_can_arm(arm->role)) {
        return CANOPY_ERR_DENIED;
    }
    if (!req->mapped || req->entity_id[0] == '\0') {
        return CANOPY_ERR_NOT_FOUND;
    }
    if (same_ci(req->state, "unavailable") || same_ci(req->state, "unknown")) {
        return CANOPY_ERR_STATE;
    }
    if (req->known_http_status == 404) {
        return CANOPY_ERR_NOT_FOUND;
    }
    if (!canopy_ha_service_allowed(req->domain, req->service)) {
        return CANOPY_ERR_DENIED;
    }
    status = canopy_ha_build_service(req->domain, req->service, req->entity_id, req->value,
                                     out->path, (int)sizeof out->path, out->body, (int)sizeof out->body);
    if (status != CANOPY_OK) {
        return status;
    }
    if (strncmp(out->path, "/api/services/", 14) != 0 || strstr(out->path, "/api/states") != NULL) {
        return CANOPY_ERR_DENIED;
    }
    snprintf(out->method, sizeof out->method, "POST");
    memset(&exchange, 0, sizeof exchange);
    exchange.method = out->method;
    exchange.path = out->path;
    exchange.body = out->body;
    memset(&resp, 0, sizeof resp);
    resp.body = response;
    resp.cap = sizeof response;
    out->called = 1;
    status = transport->exchange(transport->ctx, &exchange, &resp);
    out->http_status = resp.http_status;
    if (status != CANOPY_OK) {
        return status;
    }
    if (resp.http_status >= 400) {
        return CANOPY_ERR_HTTP;
    }
    return CANOPY_OK;
}
