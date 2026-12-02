#include "canopy/logd_cycle.h"

#include "canopy/batch_week.h"
#include "canopy/poll_once.h"
#include "canopy/workbook_climate.h"

#include <stdio.h>
#include <string.h>

static void notify_from_entity(const char *entity_id, canopy_notify_target *notify)
{
    const char *dot;
    size_t domain_len;
    if (entity_id == NULL) {
        return;
    }
    dot = strchr(entity_id, '.');
    if (dot == NULL || dot == entity_id || dot[1] == '\0') {
        return;
    }
    domain_len = (size_t)(dot - entity_id);
    if (domain_len >= sizeof notify->domain) {
        return;
    }
    memcpy(notify->domain, entity_id, domain_len);
    notify->domain[domain_len] = '\0';
    snprintf(notify->service, sizeof notify->service, "%s", dot + 1);
    snprintf(notify->entity_id, sizeof notify->entity_id, "%s", entity_id);
    notify->enabled = 1;
}

static void fill_band(canopy_store *store, canopy_poll_target *target, int64_t now_unix)
{
    canopy_room room;
    canopy_batch batch;
    const canopy_workbook_row *week_row;
    int week;
    if (store->room_by_id == NULL || store->batch_by_id == NULL) {
        return;
    }
    if (store->room_by_id(store->ctx, target->room_id, &room) != CANOPY_OK || !room.has_active_batch) {
        return;
    }
    if (store->batch_by_id(store->ctx, room.active_batch_id, &batch) != CANOPY_OK) {
        return;
    }
    week = canopy_batch_week(now_unix, batch.start_unix, batch.days_per_week, batch.week_count,
                             batch.has_week_override ? batch.week_override : 0);
    week_row = canopy_workbook_week(week);
    if (week_row == NULL) {
        return;
    }
    target->has_band = 1;
    switch (target->role) {
    case CANOPY_SENSOR_AIR_TEMP:
        target->band_lo = week_row->day_lo;
        target->band_hi = week_row->day_hi;
        break;
    case CANOPY_SENSOR_RH:
        target->band_lo = week_row->rh_lo;
        target->band_hi = week_row->rh_hi;
        break;
    case CANOPY_SENSOR_CO2:
        target->band_lo = week_row->co2_lo;
        target->band_hi = week_row->co2_hi;
        break;
    case CANOPY_SENSOR_PPFD:
        if (week_row->co2_ambient) {
            target->band_lo = week_row->ppfd_lo;
            target->band_hi = week_row->ppfd_hi;
        } else {
            target->band_lo = week_row->ppfd_co2_lo;
            target->band_hi = week_row->ppfd_co2_hi;
        }
        break;
    case CANOPY_SENSOR_SUBSTRATE_TEMP:
        target->band_lo = week_row->root_lo;
        target->band_hi = week_row->root_hi;
        break;
    default:
        target->has_band = 0;
        break;
    }
}

static canopy_alert_track *track_slot(int64_t entity_row, int64_t *ids, canopy_alert_track *tracks, int *count)
{
    int i;
    for (i = 0; i < *count; i++) {
        if (ids[i] == entity_row) {
            return &tracks[i];
        }
    }
    if (*count >= CANOPY_LOGD_SLOTS) {
        return NULL;
    }
    ids[*count] = entity_row;
    memset(&tracks[*count], 0, sizeof tracks[*count]);
    return &tracks[(*count)++];
}

int canopy_logd_cycle(canopy_store *store, canopy_transport *transport, canopy_clock *clock, canopy_alert_track *saved,
                      int64_t *track_ids, int *track_count)
{
    canopy_entity entities[CANOPY_LOGD_SLOTS];
    canopy_poll_target targets[CANOPY_LOGD_SLOTS];
    canopy_alert_track poll_tracks[CANOPY_LOGD_SLOTS];
    canopy_notify_target notify;
    int entity_count = 0;
    int target_count = 0;
    int n;
    int64_t now_unix;
    if (store == NULL || clock == NULL || clock->now_ms == NULL || saved == NULL || track_ids == NULL
        || track_count == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (transport == NULL) {
        return CANOPY_OK;
    }
    now_unix = clock->now_ms(clock->ctx) / 1000;
    memset(&notify, 0, sizeof notify);
    if (store->entity_list != NULL
        && store->entity_list(store->ctx, entities, CANOPY_LOGD_SLOTS, &entity_count) == CANOPY_OK) {
        for (n = 0; n < entity_count && target_count < CANOPY_LOGD_SLOTS; n++) {
            canopy_alert_track *slot;
            if (entities[n].role == CANOPY_SENSOR_NOTIFY) {
                notify_from_entity(entities[n].entity_id, &notify);
                continue;
            }
            memset(&targets[target_count], 0, sizeof targets[target_count]);
            targets[target_count].entity_row = entities[n].id;
            targets[target_count].room_id = entities[n].room_id;
            targets[target_count].zone_id = entities[n].zone_id;
            targets[target_count].role = entities[n].role;
            targets[target_count].ec_kind = entities[n].ec_kind;
            snprintf(targets[target_count].entity_id, sizeof targets[target_count].entity_id, "%s",
                     entities[n].entity_id);
            fill_band(store, &targets[target_count], now_unix);
            slot = track_slot(entities[n].id, track_ids, saved, track_count);
            poll_tracks[target_count] = slot == NULL ? (canopy_alert_track){0} : *slot;
            target_count++;
        }
    }
    canopy_poll_once(transport, clock, store, targets, target_count, poll_tracks, &notify);
    for (n = 0; n < target_count; n++) {
        canopy_alert_track *slot = track_slot(targets[n].entity_row, track_ids, saved, track_count);
        if (slot != NULL) {
            *slot = poll_tracks[n];
        }
    }
    return CANOPY_OK;
}
