#include "fake_store.h"

#include <stdlib.h>
#include <string.h>

static int cmp_i64(int64_t a, int64_t b)
{
    return (a > b) - (a < b);
}

static int cmp_alert(const void *a, const void *b)
{
    const canopy_alert *aa = a;
    const canopy_alert *ab = b;
    int c = cmp_i64(aa->unix_ms, ab->unix_ms);
    return c != 0 ? c : cmp_i64(aa->id, ab->id);
}

static int alert_in_room(const fake_store *s, const canopy_alert *alert, int64_t room_id)
{
    int i;
    if (room_id <= 0) {
        return 1;
    }
    for (i = 0; i < s->entity_n; i++) {
        if (s->entities[i].id == alert->entity_row) {
            return s->entities[i].room_id == room_id;
        }
    }
    return 0;
}

int fake_alert_insert(void *ctx, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id)
{
    fake_store *s = ctx;
    canopy_alert row;
    int status;
    if (s == NULL || message == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->alert_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    memset(&row, 0, sizeof row);
    row.entity_row = entity_row;
    row.unix_ms = unix_ms;
    status = fake_fit_copy(row.message, sizeof row.message, message);
    if (status != CANOPY_OK) {
        return status;
    }
    row.acked = 0;
    row.id = fake_take_id(s);
    s->alerts[s->alert_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

int fake_alert_open(void *ctx, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated)
{
    fake_store *s = ctx;
    canopy_alert tmp[FAKE_STORE_CAP];
    int i;
    int n = 0;
    int keep;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (truncated != NULL) {
        *truncated = 0;
    }
    if (s == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->alert_n; i++) {
        if (s->alerts[i].acked || !alert_in_room(s, &s->alerts[i], room_id)) {
            continue;
        }
        tmp[n++] = s->alerts[i];
    }
    qsort(tmp, (size_t)n, sizeof tmp[0], cmp_alert);
    keep = n > cap ? cap : n;
    if (truncated != NULL) {
        *truncated = n > cap ? 1 : 0;
    }
    for (i = 0; i < keep; i++) {
        out[i] = tmp[i];
    }
    *count = keep;
    return CANOPY_OK;
}

int fake_alert_ack(void *ctx, int64_t id)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->alert_n; i++) {
        if (s->alerts[i].id == id) {
            s->alerts[i].acked = 1;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}
