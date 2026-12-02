#include "fake_transport.h"

#include "canopy/status.h"

#include <stdio.h>
#include <string.h>

void fake_transport_init(fake_transport *ctx)
{
    int i;
    if (ctx == NULL) {
        return;
    }
    memset(ctx, 0, sizeof(*ctx));
    for (i = 0; i < FAKE_TRANSPORT_MAX; i++) {
        ctx->script_http[i] = 200;
        ctx->script_status[i] = CANOPY_OK;
    }
}

int fake_transport_exchange(void *ctx, const canopy_exchange_req *req, canopy_exchange_resp *resp)
{
    fake_transport *fake = ctx;
    int slot;
    int script;
    if (fake == NULL || req == NULL || resp == NULL) {
        return CANOPY_ERR_ARG;
    }
    slot = fake->calls < FAKE_TRANSPORT_MAX ? fake->calls : FAKE_TRANSPORT_MAX - 1;
    fake->calls++;
    snprintf(fake->method[slot], sizeof fake->method[slot], "%s", req->method == NULL ? "" : req->method);
    snprintf(fake->path[slot], sizeof fake->path[slot], "%s", req->path == NULL ? "" : req->path);
    snprintf(fake->body[slot], sizeof fake->body[slot], "%s", req->body == NULL ? "" : req->body);
    script = slot < fake->script_count ? slot : fake->script_count - 1;
    if (script < 0) {
        resp->http_status = 200;
        resp->len = 0;
        if (resp->body != NULL && resp->cap > 0) {
            resp->body[0] = '\0';
        }
        return CANOPY_OK;
    }
    resp->http_status = fake->script_http[script];
    if (resp->body != NULL && resp->cap > 0) {
        snprintf(resp->body, resp->cap, "%s", fake->script_body[script]);
        resp->len = strlen(resp->body);
    }
    return fake->script_status[script];
}

void fake_transport_bind(canopy_transport *transport, fake_transport *ctx)
{
    if (transport == NULL) {
        return;
    }
    transport->ctx = ctx;
    transport->exchange = fake_transport_exchange;
}
