#include "fake_store.h"

#include <string.h>

static int find_operator(fake_store *s, int64_t id)
{
    int i;
    for (i = 0; i < s->operator_n; i++) {
        if (s->operators[i].id == id) {
            return i;
        }
    }
    return -1;
}

static int find_zone(fake_store *s, int64_t id)
{
    int i;
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].id == id) {
            return i;
        }
    }
    return -1;
}

static int fake_operator_set_rates(void *ctx, int64_t id, int has_hourly, double hourly_rate, int has_kwh,
                                   double kwh_rate)
{
    fake_store *s = ctx;
    int found;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    found = find_operator(s, id);
    if (found < 0) {
        return CANOPY_ERR_NOT_FOUND;
    }
    s->operators[found].has_hourly = has_hourly ? 1 : 0;
    s->operators[found].hourly_rate = has_hourly ? hourly_rate : 0.0;
    s->operators[found].has_kwh = has_kwh ? 1 : 0;
    s->operators[found].kwh_rate = has_kwh ? kwh_rate : 0.0;
    return CANOPY_OK;
}

static int fake_zone_set_load(void *ctx, int64_t id, double area_ft2, int has_area, double watts, int has_watts)
{
    fake_store *s = ctx;
    int found;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    found = find_zone(s, id);
    if (found < 0) {
        return CANOPY_ERR_NOT_FOUND;
    }
    s->zones[found].has_area = has_area ? 1 : 0;
    s->zones[found].area_ft2 = has_area ? area_ft2 : 0.0;
    s->zones[found].has_watts = has_watts ? 1 : 0;
    s->zones[found].watts = has_watts ? watts : 0.0;
    return CANOPY_OK;
}

static int fake_mix_for_batch(void *ctx, int64_t batch_id, canopy_mix_record *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (s == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->mix_n && n < cap; i++) {
        if (s->mixes[i].batch_id != batch_id) {
            continue;
        }
        out[n++] = s->mixes[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_task_for_zone(void *ctx, int64_t zone_id, canopy_task *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (s == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->task_n && n < cap; i++) {
        if (s->tasks[i].zone_id != zone_id) {
            continue;
        }
        out[n++] = s->tasks[i];
    }
    *count = n;
    return CANOPY_OK;
}

void fake_store_bind_queries(canopy_store *out)
{
    if (out == NULL) {
        return;
    }
    out->operator_set_rates = fake_operator_set_rates;
    out->zone_set_load = fake_zone_set_load;
    out->mix_for_batch = fake_mix_for_batch;
    out->task_for_zone = fake_task_for_zone;
}
