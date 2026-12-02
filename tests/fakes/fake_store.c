#include "fake_store.h"

#include <stdlib.h>
#include <string.h>

static int fit_copy(char *dst, size_t cap, const char *src)
{
    size_t n;
    if (src == NULL) {
        return CANOPY_ERR_ARG;
    }
    n = strlen(src);
    if (n >= cap) {
        return CANOPY_ERR_RANGE;
    }
    memcpy(dst, src, n + 1);
    return CANOPY_OK;
}

static int copy_out(char *dst, int cap, const char *src)
{
    size_t n = strlen(src);
    if (n >= (size_t)cap) {
        memcpy(dst, src, (size_t)cap - 1);
        dst[cap - 1] = '\0';
        return CANOPY_ERR_RANGE;
    }
    memcpy(dst, src, n + 1);
    return CANOPY_OK;
}

static int64_t take_id(fake_store *s)
{
    return s->next_id++;
}

static void norm_operator(canopy_operator *row)
{
    row->hourly_rate = row->has_hourly ? row->hourly_rate : 0;
    row->kwh_rate = row->has_kwh ? row->kwh_rate : 0;
}

static void norm_batch(canopy_batch *row)
{
    row->week_override = row->has_week_override ? row->week_override : 0;
}

static void norm_plant(canopy_plant *row)
{
    row->wet_g = row->has_wet ? row->wet_g : 0;
    row->dry_g = row->has_dry ? row->dry_g : 0;
    row->waste_g = row->has_waste ? row->waste_g : 0;
}

static void norm_mix(canopy_mix_record *row)
{
    row->cost = row->has_cost ? row->cost : 0;
}

static void norm_irrigation(canopy_irrigation *row)
{
    row->shots = row->has_shots ? row->shots : 0;
    row->vol_in_gal = row->has_vol_in ? row->vol_in_gal : 0;
    row->vol_out_gal = row->has_vol_out ? row->vol_out_gal : 0;
    row->runoff_pct = row->has_runoff ? row->runoff_pct : 0;
    row->in_ec = row->has_in_ec ? row->in_ec : 0;
    row->in_ph = row->has_in_ph ? row->in_ph : 0;
    row->out_ec = row->has_out_ec ? row->out_ec : 0;
    row->out_ph = row->has_out_ph ? row->out_ph : 0;
}

static void norm_sample(canopy_sample *row)
{
    row->value = row->has_value ? row->value : 0;
    row->temp_f = row->has_temp ? row->temp_f : 0;
}

static void norm_harvest(canopy_harvest *row)
{
    row->wet_g = row->has_wet ? row->wet_g : 0;
    row->dry_g = row->has_dry ? row->dry_g : 0;
    row->waste_g = row->has_waste ? row->waste_g : 0;
}

static void norm_package(canopy_package *row)
{
    row->price = row->has_price ? row->price : 0;
}

static int plant_code_taken(const fake_store *s, const char *code, int skip)
{
    int i;
    for (i = 0; i < s->plant_n; i++) {
        if (i != skip && strcmp(s->plants[i].code, code) == 0) {
            return 1;
        }
    }
    return 0;
}

static int cmp_i64(int64_t a, int64_t b)
{
    if (a < b) {
        return -1;
    }
    if (a > b) {
        return 1;
    }
    return 0;
}

static int cmp_plant(const void *a, const void *b)
{
    const canopy_plant *pa = a;
    const canopy_plant *pb = b;
    int c = strcmp(pa->code, pb->code);
    return c != 0 ? c : cmp_i64(pa->id, pb->id);
}

static int cmp_task(const void *a, const void *b)
{
    const canopy_task *ta = a;
    const canopy_task *tb = b;
    int c = cmp_i64(ta->due_unix, tb->due_unix);
    return c != 0 ? c : cmp_i64(ta->id, tb->id);
}

static int cmp_alert(const void *a, const void *b)
{
    const canopy_alert *aa = a;
    const canopy_alert *ab = b;
    int c = cmp_i64(aa->unix_ms, ab->unix_ms);
    return c != 0 ? c : cmp_i64(aa->id, ab->id);
}

void fake_store_init(fake_store *s)
{
    if (s == NULL) {
        return;
    }
    memset(s, 0, sizeof(*s));
    s->next_id = 1;
}

static int fake_operator_count(void *ctx, int *out)
{
    fake_store *s = ctx;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    *out = s->operator_n;
    return CANOPY_OK;
}

static int fake_operator_by_name(void *ctx, const char *name, canopy_operator *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || name == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->operator_n; i++) {
        if (strcmp(s->operators[i].name, name) == 0) {
            *out = s->operators[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_operator_insert(void *ctx, const canopy_operator *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_operator row;
    int i;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    row = *in;
    row.name[sizeof(row.name) - 1] = '\0';
    norm_operator(&row);
    for (i = 0; i < s->operator_n; i++) {
        if (strcmp(s->operators[i].name, row.name) == 0) {
            return CANOPY_ERR_EXISTS;
        }
    }
    if (s->operator_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row.id = take_id(s);
    s->operators[s->operator_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_operator_set_units(void *ctx, int64_t id, int unit_metric)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->operator_n; i++) {
        if (s->operators[i].id == id) {
            s->operators[i].unit_metric = unit_metric;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_room_insert(void *ctx, const char *name, double cubic_feet, int has_volume, int64_t *id)
{
    fake_store *s = ctx;
    canopy_room row;
    int i;
    int status;
    if (s == NULL || name == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(&row, 0, sizeof row);
    status = fit_copy(row.name, sizeof row.name, name);
    if (status != CANOPY_OK) {
        return status;
    }
    row.has_volume = has_volume ? 1 : 0;
    if (row.has_volume) {
        row.cubic_feet = cubic_feet;
    }
    for (i = 0; i < s->room_n; i++) {
        if (strcmp(s->rooms[i].name, row.name) == 0) {
            return CANOPY_ERR_EXISTS;
        }
    }
    if (s->room_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row.id = take_id(s);
    s->rooms[s->room_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_room_count(void *ctx, int *out)
{
    fake_store *s = ctx;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    *out = s->room_n;
    return CANOPY_OK;
}

static int fake_room_at(void *ctx, int index, canopy_room *out)
{
    fake_store *s = ctx;
    if (s == NULL || out == NULL || index < 0) {
        return CANOPY_ERR_ARG;
    }
    if (index >= s->room_n) {
        return CANOPY_ERR_NOT_FOUND;
    }
    *out = s->rooms[index];
    return CANOPY_OK;
}

static int fake_room_by_id(void *ctx, int64_t id, canopy_room *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->room_n; i++) {
        if (s->rooms[i].id == id) {
            *out = s->rooms[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_room_set_active_batch(void *ctx, int64_t room_id, int64_t batch_id)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->room_n; i++) {
        if (s->rooms[i].id == room_id) {
            s->rooms[i].has_active_batch = 1;
            s->rooms[i].active_batch_id = batch_id;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_zone_insert(void *ctx, int64_t room_id, const char *name, double area_ft2, int has_area,
                            double watts, int has_watts, int64_t *id)
{
    fake_store *s = ctx;
    canopy_zone row;
    int i;
    int status;
    if (s == NULL || name == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(&row, 0, sizeof row);
    row.room_id = room_id;
    status = fit_copy(row.name, sizeof row.name, name);
    if (status != CANOPY_OK) {
        return status;
    }
    row.has_area = has_area ? 1 : 0;
    if (row.has_area) {
        row.area_ft2 = area_ft2;
    }
    row.has_watts = has_watts ? 1 : 0;
    if (row.has_watts) {
        row.watts = watts;
    }
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].room_id == room_id && strcmp(s->zones[i].name, row.name) == 0) {
            return CANOPY_ERR_EXISTS;
        }
    }
    if (s->zone_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row.id = take_id(s);
    s->zones[s->zone_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_zone_count_for_room(void *ctx, int64_t room_id, int *out)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].room_id == room_id) {
            n++;
        }
    }
    *out = n;
    return CANOPY_OK;
}

static int fake_zone_at_for_room(void *ctx, int64_t room_id, int index, canopy_zone *out)
{
    fake_store *s = ctx;
    int i;
    int seen = 0;
    if (s == NULL || out == NULL || index < 0) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].room_id != room_id) {
            continue;
        }
        if (seen == index) {
            *out = s->zones[i];
            return CANOPY_OK;
        }
        seen++;
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_zone_by_id(void *ctx, int64_t id, canopy_zone *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].id == id) {
            *out = s->zones[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_batch_insert(void *ctx, const canopy_batch *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_batch row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->batch_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    row.name[sizeof(row.name) - 1] = '\0';
    norm_batch(&row);
    row.id = take_id(s);
    s->batches[s->batch_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_batch_by_id(void *ctx, int64_t id, canopy_batch *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->batch_n; i++) {
        if (s->batches[i].id == id) {
            *out = s->batches[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_batch_for_zone(void *ctx, int64_t zone_id, canopy_batch *out, int cap, int *count)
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
    for (i = 0; i < s->batch_n && n < cap; i++) {
        if (s->batches[i].zone_id != zone_id) {
            continue;
        }
        out[n++] = s->batches[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_batch_update(void *ctx, const canopy_batch *in)
{
    fake_store *s = ctx;
    canopy_batch row;
    int i;
    if (s == NULL || in == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->batch_n; i++) {
        if (s->batches[i].id != in->id) {
            continue;
        }
        row = *in;
        row.name[sizeof(row.name) - 1] = '\0';
        norm_batch(&row);
        row.id = s->batches[i].id;
        s->batches[i] = row;
        return CANOPY_OK;
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_plant_insert(void *ctx, const canopy_plant *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_plant row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    row = *in;
    row.code[sizeof(row.code) - 1] = '\0';
    norm_plant(&row);
    if (plant_code_taken(s, row.code, -1)) {
        return CANOPY_ERR_EXISTS;
    }
    if (s->plant_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row.id = take_id(s);
    s->plants[s->plant_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_plant_by_code(void *ctx, const char *code, canopy_plant *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || code == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->plant_n; i++) {
        if (strcmp(s->plants[i].code, code) == 0) {
            *out = s->plants[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_plant_search(void *ctx, const char *prefix, canopy_plant *out, int cap, int *count)
{
    fake_store *s = ctx;
    canopy_plant tmp[FAKE_STORE_CAP];
    int i;
    int n = 0;
    size_t plen;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (s == NULL || prefix == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    plen = strlen(prefix);
    for (i = 0; i < s->plant_n; i++) {
        if (strncmp(s->plants[i].code, prefix, plen) == 0) {
            tmp[n++] = s->plants[i];
        }
    }
    qsort(tmp, (size_t)n, sizeof tmp[0], cmp_plant);
    if (n > cap) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        out[i] = tmp[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_plant_update(void *ctx, const canopy_plant *in)
{
    fake_store *s = ctx;
    canopy_plant row;
    int i;
    int found = -1;
    if (s == NULL || in == NULL) {
        return CANOPY_ERR_ARG;
    }
    row = *in;
    row.code[sizeof(row.code) - 1] = '\0';
    norm_plant(&row);
    for (i = 0; i < s->plant_n; i++) {
        if (s->plants[i].id == in->id) {
            found = i;
            break;
        }
    }
    if (found < 0) {
        return CANOPY_ERR_NOT_FOUND;
    }
    if (plant_code_taken(s, row.code, found)) {
        return CANOPY_ERR_EXISTS;
    }
    row.id = s->plants[found].id;
    s->plants[found] = row;
    return CANOPY_OK;
}

static int fake_plant_list_batch(void *ctx, int64_t batch_id, canopy_plant *out, int cap, int *count)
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
    for (i = 0; i < s->plant_n && n < cap; i++) {
        if (s->plants[i].batch_id != batch_id) {
            continue;
        }
        out[n++] = s->plants[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_mix_insert(void *ctx, const canopy_mix_record *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_mix_record row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->mix_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    row.override_reason[sizeof(row.override_reason) - 1] = '\0';
    row.lines_text[sizeof(row.lines_text) - 1] = '\0';
    norm_mix(&row);
    row.id = take_id(s);
    s->mixes[s->mix_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_irrigation_insert(void *ctx, const canopy_irrigation *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_irrigation row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->irrigation_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    norm_irrigation(&row);
    row.id = take_id(s);
    s->irrigations[s->irrigation_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_irrigation_last(void *ctx, int64_t zone_id, canopy_irrigation *out)
{
    fake_store *s = ctx;
    int i;
    int best = -1;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->irrigation_n; i++) {
        if (s->irrigations[i].zone_id != zone_id) {
            continue;
        }
        if (best < 0 || s->irrigations[i].unix_time > s->irrigations[best].unix_time
            || (s->irrigations[i].unix_time == s->irrigations[best].unix_time
                && s->irrigations[i].id > s->irrigations[best].id)) {
            best = i;
        }
    }
    if (best < 0) {
        return CANOPY_ERR_NOT_FOUND;
    }
    *out = s->irrigations[best];
    return CANOPY_OK;
}

static int fake_sample_insert(void *ctx, const canopy_sample *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_sample row;
    int i;
    int slot = -1;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (in->entity_row != 0) {
        for (i = 0; i < s->latest_n; i++) {
            if (s->latest[i].entity_row == in->entity_row) {
                slot = i;
                break;
            }
        }
        if (slot < 0 && s->latest_n >= FAKE_STORE_CAP) {
            return CANOPY_ERR_RANGE;
        }
    }
    if (s->sample_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    row.state_text[sizeof(row.state_text) - 1] = '\0';
    norm_sample(&row);
    row.id = take_id(s);
    s->samples[s->sample_n++] = row;
    if (in->entity_row != 0) {
        if (slot < 0) {
            s->latest[s->latest_n++] = row;
        } else {
            s->latest[slot] = row;
        }
    }
    *id = row.id;
    return CANOPY_OK;
}

static int fake_sample_latest_room(void *ctx, int64_t room_id, int role, canopy_sample *out)
{
    fake_store *s = ctx;
    int i;
    int best = -1;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->sample_n; i++) {
        if (s->samples[i].room_id != room_id || s->samples[i].role != role) {
            continue;
        }
        if (best < 0 || s->samples[i].unix_ms > s->samples[best].unix_ms
            || (s->samples[i].unix_ms == s->samples[best].unix_ms && s->samples[i].id > s->samples[best].id)) {
            best = i;
        }
    }
    if (best < 0) {
        return CANOPY_ERR_NOT_FOUND;
    }
    *out = s->samples[best];
    return CANOPY_OK;
}

static int fake_latest_by_entity(void *ctx, int64_t entity_row, canopy_sample *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->latest_n; i++) {
        if (s->latest[i].entity_row == entity_row) {
            *out = s->latest[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_task_insert(void *ctx, const canopy_task *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_task row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->task_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    row.title[sizeof(row.title) - 1] = '\0';
    row.done = row.done ? 1 : 0;
    row.id = take_id(s);
    s->tasks[s->task_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_task_due(void *ctx, int64_t now_unix, canopy_task *out, int cap, int *count)
{
    fake_store *s = ctx;
    canopy_task tmp[FAKE_STORE_CAP];
    int i;
    int n = 0;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (s == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->task_n; i++) {
        if (s->tasks[i].done || s->tasks[i].due_unix > now_unix) {
            continue;
        }
        tmp[n++] = s->tasks[i];
    }
    qsort(tmp, (size_t)n, sizeof tmp[0], cmp_task);
    if (n > cap) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        out[i] = tmp[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_task_complete(void *ctx, int64_t id)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->task_n; i++) {
        if (s->tasks[i].id == id) {
            s->tasks[i].done = 1;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_scout_insert(void *ctx, const canopy_scout *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_scout row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->scout_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    row.label[sizeof(row.label) - 1] = '\0';
    row.action[sizeof(row.action) - 1] = '\0';
    row.id = take_id(s);
    s->scouts[s->scout_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_harvest_insert(void *ctx, const canopy_harvest *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_harvest row;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->harvest_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row = *in;
    norm_harvest(&row);
    row.id = take_id(s);
    s->harvests[s->harvest_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_harvest_dry_total(void *ctx, int64_t batch_id, double *grams, int *has)
{
    fake_store *s = ctx;
    double sum = 0;
    int any = 0;
    int i;
    if (s == NULL || grams == NULL || has == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->harvest_n; i++) {
        if (s->harvests[i].batch_id == batch_id && s->harvests[i].has_dry) {
            sum += s->harvests[i].dry_g;
            any = 1;
        }
    }
    *grams = sum;
    *has = any;
    return CANOPY_OK;
}

static int fake_alert_insert(void *ctx, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id)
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
    status = fit_copy(row.message, sizeof row.message, message);
    if (status != CANOPY_OK) {
        return status;
    }
    row.acked = 0;
    row.id = take_id(s);
    s->alerts[s->alert_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_alert_open(void *ctx, canopy_alert *out, int cap, int *count)
{
    fake_store *s = ctx;
    canopy_alert tmp[FAKE_STORE_CAP];
    int i;
    int n = 0;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (s == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->alert_n; i++) {
        if (s->alerts[i].acked) {
            continue;
        }
        tmp[n++] = s->alerts[i];
    }
    qsort(tmp, (size_t)n, sizeof tmp[0], cmp_alert);
    if (n > cap) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        out[i] = tmp[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_alert_ack(void *ctx, int64_t id)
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

static int fake_entity_upsert(void *ctx, const canopy_entity *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_entity row;
    int i;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    row = *in;
    row.entity_id[sizeof(row.entity_id) - 1] = '\0';
    row.writable = row.writable ? 1 : 0;
    for (i = 0; i < s->entity_n; i++) {
        if (strcmp(s->entities[i].entity_id, row.entity_id) == 0) {
            row.id = s->entities[i].id;
            s->entities[i] = row;
            *id = row.id;
            return CANOPY_OK;
        }
    }
    if (s->entity_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row.id = take_id(s);
    s->entities[s->entity_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_entity_by_ha_id(void *ctx, const char *entity_id, canopy_entity *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || entity_id == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->entity_n; i++) {
        if (strcmp(s->entities[i].entity_id, entity_id) == 0) {
            *out = s->entities[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_entity_list(void *ctx, canopy_entity *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (s == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    n = s->entity_n;
    if (n > cap) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        out[i] = s->entities[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_package_upsert(void *ctx, const canopy_package *in, int64_t *id)
{
    fake_store *s = ctx;
    canopy_package row;
    int i;
    if (s == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    row = *in;
    row.product_key[sizeof(row.product_key) - 1] = '\0';
    norm_package(&row);
    for (i = 0; i < s->package_n; i++) {
        if (strcmp(s->packages[i].product_key, row.product_key) == 0) {
            row.id = s->packages[i].id;
            s->packages[i] = row;
            *id = row.id;
            return CANOPY_OK;
        }
    }
    if (s->package_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    row.id = take_id(s);
    s->packages[s->package_n++] = row;
    *id = row.id;
    return CANOPY_OK;
}

static int fake_package_by_product(void *ctx, const char *product_key, canopy_package *out)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || product_key == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->package_n; i++) {
        if (strcmp(s->packages[i].product_key, product_key) == 0) {
            *out = s->packages[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_package_set_remaining(void *ctx, int64_t id, double remaining_ml)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->package_n; i++) {
        if (s->packages[i].id == id) {
            s->packages[i].remaining_ml = remaining_ml;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_setting_get(void *ctx, const char *key, char *buf, int cap)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || key == NULL || buf == NULL || cap <= 0) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->setting_n; i++) {
        if (strcmp(s->settings[i].key, key) == 0) {
            return copy_out(buf, cap, s->settings[i].value);
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_setting_set(void *ctx, const char *key, const char *value)
{
    fake_store *s = ctx;
    fake_setting row;
    int i;
    int status;
    if (s == NULL || key == NULL || value == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(&row, 0, sizeof row);
    status = fit_copy(row.key, sizeof row.key, key);
    if (status != CANOPY_OK) {
        return status;
    }
    status = fit_copy(row.value, sizeof row.value, value);
    if (status != CANOPY_OK) {
        return status;
    }
    for (i = 0; i < s->setting_n; i++) {
        if (strcmp(s->settings[i].key, row.key) == 0) {
            memcpy(s->settings[i].value, row.value, sizeof row.value);
            return CANOPY_OK;
        }
    }
    if (s->setting_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    s->settings[s->setting_n++] = row;
    return CANOPY_OK;
}

static int fake_command_log_insert(void *ctx, int64_t operator_id, int64_t unix_time, const char *entity_id,
                                   const char *domain, const char *service, const char *body, int http_status)
{
    fake_store *s = ctx;
    fake_command row;
    int status;
    if (s == NULL || entity_id == NULL || domain == NULL || service == NULL || body == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (s->command_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    memset(&row, 0, sizeof row);
    row.operator_id = operator_id;
    row.unix_time = unix_time;
    row.http_status = http_status;
    status = fit_copy(row.entity_id, sizeof row.entity_id, entity_id);
    if (status != CANOPY_OK) {
        return status;
    }
    status = fit_copy(row.domain, sizeof row.domain, domain);
    if (status != CANOPY_OK) {
        return status;
    }
    status = fit_copy(row.service, sizeof row.service, service);
    if (status != CANOPY_OK) {
        return status;
    }
    status = fit_copy(row.body, sizeof row.body, body);
    if (status != CANOPY_OK) {
        return status;
    }
    s->commands[s->command_n++] = row;
    return CANOPY_OK;
}

void fake_store_bind(fake_store *s, canopy_store *out)
{
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->ctx = s;
    out->operator_count = fake_operator_count;
    out->operator_by_name = fake_operator_by_name;
    out->operator_insert = fake_operator_insert;
    out->operator_set_units = fake_operator_set_units;
    out->room_insert = fake_room_insert;
    out->room_count = fake_room_count;
    out->room_at = fake_room_at;
    out->room_by_id = fake_room_by_id;
    out->room_set_active_batch = fake_room_set_active_batch;
    out->zone_insert = fake_zone_insert;
    out->zone_count_for_room = fake_zone_count_for_room;
    out->zone_at_for_room = fake_zone_at_for_room;
    out->zone_by_id = fake_zone_by_id;
    out->batch_insert = fake_batch_insert;
    out->batch_by_id = fake_batch_by_id;
    out->batch_for_zone = fake_batch_for_zone;
    out->batch_update = fake_batch_update;
    out->plant_insert = fake_plant_insert;
    out->plant_by_code = fake_plant_by_code;
    out->plant_search = fake_plant_search;
    out->plant_update = fake_plant_update;
    out->plant_list_batch = fake_plant_list_batch;
    out->mix_insert = fake_mix_insert;
    out->irrigation_insert = fake_irrigation_insert;
    out->irrigation_last = fake_irrigation_last;
    out->sample_insert = fake_sample_insert;
    out->sample_latest_room = fake_sample_latest_room;
    out->latest_by_entity = fake_latest_by_entity;
    out->task_insert = fake_task_insert;
    out->task_due = fake_task_due;
    out->task_complete = fake_task_complete;
    out->scout_insert = fake_scout_insert;
    out->harvest_insert = fake_harvest_insert;
    out->harvest_dry_total = fake_harvest_dry_total;
    out->alert_insert = fake_alert_insert;
    out->alert_open = fake_alert_open;
    out->alert_ack = fake_alert_ack;
    out->entity_upsert = fake_entity_upsert;
    out->entity_by_ha_id = fake_entity_by_ha_id;
    out->entity_list = fake_entity_list;
    out->package_upsert = fake_package_upsert;
    out->package_by_product = fake_package_by_product;
    out->package_set_remaining = fake_package_set_remaining;
    out->setting_get = fake_setting_get;
    out->setting_set = fake_setting_set;
    out->command_log_insert = fake_command_log_insert;
    fake_store_bind_queries(out);
    fake_store_bind_extra(out);
}
