#include "canopy/poll_once.h"

#include "canopy/band.h"
#include "canopy/ha_parse_state.h"

#include <stdio.h>
#include <string.h>

static int store_sample(canopy_store *store, const canopy_poll_target *target, int64_t now,
                        const canopy_ha_state *parsed, int gap)
{
    canopy_sample sample;
    int64_t id = 0;
    if (store == NULL || store->sample_insert == NULL) {
        return CANOPY_ERR_ARG;
    }
    canopy_sample_clear(&sample);
    sample.entity_row = target->entity_row;
    sample.room_id = target->room_id;
    sample.zone_id = target->zone_id;
    sample.unix_ms = now;
    sample.role = target->role;
    sample.ec_kind = target->ec_kind;
    sample.gap = gap;
    if (!gap && parsed != NULL && parsed->has_number) {
        sample.has_value = 1;
        sample.value = parsed->number;
        snprintf(sample.state_text, sizeof sample.state_text, "%s", parsed->state);
    } else if (parsed != NULL) {
        snprintf(sample.state_text, sizeof sample.state_text, "%s", parsed->state);
    }
    return store->sample_insert(store->ctx, &sample, &id);
}

int canopy_poll_once(canopy_transport *transport, canopy_clock *clock, canopy_store *store,
                     const canopy_poll_target *targets, int count, canopy_alert_track *tracks,
                     const canopy_notify_target *notify)
{
    int i;
    if (transport == NULL || clock == NULL || store == NULL || clock->now_ms == NULL
        || transport->exchange == NULL || (targets == NULL && count > 0)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < count; i++) {
        canopy_exchange_req req;
        canopy_exchange_resp resp;
        canopy_ha_state parsed;
        char path[192];
        char body[1024];
        int64_t now = clock->now_ms(clock->ctx);
        int gap = 1;
        int out_of_band = 0;
        int status;

        snprintf(path, sizeof path, "/api/states/%s", targets[i].entity_id);
        memset(&req, 0, sizeof req);
        req.method = "GET";
        req.path = path;
        memset(&resp, 0, sizeof resp);
        resp.body = body;
        resp.cap = sizeof body;
        body[0] = '\0';
        status = transport->exchange(transport->ctx, &req, &resp);
        memset(&parsed, 0, sizeof parsed);
        if (status == CANOPY_OK && resp.http_status == 200
            && canopy_ha_parse_state(body, &parsed) == CANOPY_OK && !parsed.gap && parsed.has_number) {
            gap = 0;
            if (targets[i].has_band && !canopy_in_band(parsed.number, targets[i].band_lo, targets[i].band_hi)) {
                out_of_band = 1;
            }
        }
        status = store_sample(store, &targets[i], now, &parsed, gap);
        if (status != CANOPY_OK) {
            return status;
        }
        if (tracks != NULL && canopy_alert_push(&tracks[i], out_of_band, gap)) {
            char message[160];
            snprintf(message, sizeof message, "%s out of band", targets[i].entity_id);
            if (store->alert_insert != NULL) {
                int64_t alert_id = 0;
                store->alert_insert(store->ctx, targets[i].entity_row, now, message, &alert_id);
            }
            if (notify != NULL) {
                canopy_notify_policy(transport, notify, message);
            }
        }
    }
    return CANOPY_OK;
}
