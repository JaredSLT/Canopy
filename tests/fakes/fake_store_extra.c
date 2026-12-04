#include "fake_store.h"

#include "canopy/role.h"

#include <stdio.h>
#include <string.h>

static int name_ok(char *dst, size_t cap, const char *src)
{
    size_t n;
    if (src == NULL || src[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    n = strlen(src);
    if (n >= cap) {
        return CANOPY_ERR_RANGE;
    }
    memcpy(dst, src, n + 1);
    return CANOPY_OK;
}

static int fake_operator_list(void *ctx, canopy_operator *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    for (i = 0; i < s->operator_n && *count < cap; i++) {
        out[(*count)++] = s->operators[i];
    }
    return CANOPY_OK;
}

static int fake_operator_set_role(void *ctx, int64_t id, int role)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->operator_n; i++) {
        if (s->operators[i].id == id) {
            s->operators[i].role = role;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_operator_set_pin(void *ctx, int64_t id, const unsigned char *salt, const unsigned char *pin_hash)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || salt == NULL || pin_hash == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->operator_n; i++) {
        if (s->operators[i].id == id) {
            memcpy(s->operators[i].salt, salt, 16);
            memcpy(s->operators[i].pin_hash, pin_hash, 32);
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_operator_commander_count(void *ctx, int *out)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->operator_n; i++) {
        if (s->operators[i].role == CANOPY_ROLE_COMMANDER) {
            n++;
        }
    }
    *out = n;
    return CANOPY_OK;
}

static int fake_room_rename(void *ctx, int64_t id, const char *name)
{
    fake_store *s = ctx;
    int i;
    char copied[CANOPY_NAME];
    int status;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    status = name_ok(copied, sizeof copied, name);
    if (status != CANOPY_OK) {
        return status;
    }
    for (i = 0; i < s->room_n; i++) {
        if (s->rooms[i].id != id && strcmp(s->rooms[i].name, copied) == 0) {
            return CANOPY_ERR_EXISTS;
        }
    }
    for (i = 0; i < s->room_n; i++) {
        if (s->rooms[i].id == id) {
            memcpy(s->rooms[i].name, copied, sizeof copied);
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_room_set_volume(void *ctx, int64_t id, double cubic_feet, int has_volume)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->room_n; i++) {
        if (s->rooms[i].id == id) {
            s->rooms[i].has_volume = has_volume;
            s->rooms[i].cubic_feet = has_volume ? cubic_feet : 0;
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_zone_rename(void *ctx, int64_t id, const char *name)
{
    fake_store *s = ctx;
    int i;
    char copied[CANOPY_NAME];
    int status;
    canopy_zone *zone = NULL;
    if (s == NULL) {
        return CANOPY_ERR_ARG;
    }
    status = name_ok(copied, sizeof copied, name);
    if (status != CANOPY_OK) {
        return status;
    }
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].id == id) {
            zone = &s->zones[i];
        }
    }
    if (zone == NULL) {
        return CANOPY_ERR_NOT_FOUND;
    }
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].id != id && s->zones[i].room_id == zone->room_id && strcmp(s->zones[i].name, copied) == 0) {
            return CANOPY_ERR_EXISTS;
        }
    }
    memcpy(zone->name, copied, sizeof copied);
    return CANOPY_OK;
}

static int newer(int64_t time_a, int64_t id_a, int64_t time_b, int64_t id_b)
{
    if (time_a != time_b) {
        return time_a > time_b;
    }
    return id_a > id_b;
}

static int fake_irrigation_list(void *ctx, int64_t zone_id, canopy_irrigation *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->irrigation_n; i++) {
        int place;
        if (s->irrigations[i].zone_id != zone_id) {
            continue;
        }
        if (n < cap) {
            place = n;
            while (place > 0 && newer(s->irrigations[i].unix_time, s->irrigations[i].id, out[place - 1].unix_time,
                                      out[place - 1].id)) {
                out[place] = out[place - 1];
                place--;
            }
            out[place] = s->irrigations[i];
            n++;
        }
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_harvest_list(void *ctx, int64_t batch_id, canopy_harvest *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->harvest_n; i++) {
        int place;
        if (s->harvests[i].batch_id != batch_id) {
            continue;
        }
        if (n < cap) {
            place = n;
            while (place > 0 && newer(s->harvests[i].unix_time, s->harvests[i].id, out[place - 1].unix_time,
                                      out[place - 1].id)) {
                out[place] = out[place - 1];
                place--;
            }
            out[place] = s->harvests[i];
            n++;
        }
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_scout_list(void *ctx, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                           int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->scout_n; i++) {
        int place;
        if (zone_only) {
            if (s->scouts[i].zone_id != zone_id || s->scouts[i].plant_id != 0) {
                continue;
            }
        } else if ((zone_id != 0 && s->scouts[i].zone_id != zone_id)
                   || (plant_id != 0 && s->scouts[i].plant_id != plant_id)) {
            continue;
        }
        if (n < cap) {
            place = n;
            while (place > 0 && newer(s->scouts[i].unix_time, s->scouts[i].id, out[place - 1].unix_time,
                                      out[place - 1].id)) {
                out[place] = out[place - 1];
                place--;
            }
            out[place] = s->scouts[i];
            n++;
        }
    }
    *count = n;
    return CANOPY_OK;
}

static int zone_in_room(const fake_store *s, int64_t zone_id, int64_t room_id)
{
    int i;
    for (i = 0; i < s->zone_n; i++) {
        if (s->zones[i].id == zone_id && s->zones[i].room_id == room_id) {
            return 1;
        }
    }
    return 0;
}

static int fake_task_open(void *ctx, int64_t room_id, canopy_task *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->task_n; i++) {
        int place;
        if (s->tasks[i].done) {
            continue;
        }
        if (room_id != 0 && !zone_in_room(s, s->tasks[i].zone_id, room_id)) {
            continue;
        }
        if (n < cap) {
            place = n;
            while (place > 0 && (s->tasks[i].due_unix < out[place - 1].due_unix
                                 || (s->tasks[i].due_unix == out[place - 1].due_unix
                                     && s->tasks[i].id < out[place - 1].id))) {
                out[place] = out[place - 1];
                place--;
            }
            out[place] = s->tasks[i];
            n++;
        }
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_package_list(void *ctx, canopy_package *out, int cap, int *count)
{
    fake_store *s = ctx;
    int i;
    int n = 0;
    if (s == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->package_n && n < cap; i++) {
        out[n++] = s->packages[i];
    }
    *count = n;
    return CANOPY_OK;
}

static int fake_login_guard_get(void *ctx, const char *name, int *fails, int64_t *locked_until)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || name == NULL || fails == NULL || locked_until == NULL) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < s->guard_n; i++) {
        if (strcmp(s->guard_name[i], name) == 0) {
            *fails = s->guard_fails[i];
            *locked_until = s->guard_until[i];
            return CANOPY_OK;
        }
    }
    return CANOPY_ERR_NOT_FOUND;
}

static int fake_login_guard_set(void *ctx, const char *name, int fails, int64_t locked_until)
{
    fake_store *s = ctx;
    int i;
    if (s == NULL || name == NULL || name[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (strlen(name) >= CANOPY_NAME) {
        return CANOPY_ERR_RANGE;
    }
    for (i = 0; i < s->guard_n; i++) {
        if (strcmp(s->guard_name[i], name) == 0) {
            s->guard_fails[i] = fails;
            s->guard_until[i] = locked_until;
            return CANOPY_OK;
        }
    }
    if (s->guard_n >= FAKE_STORE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    snprintf(s->guard_name[s->guard_n], CANOPY_NAME, "%s", name);
    s->guard_fails[s->guard_n] = fails;
    s->guard_until[s->guard_n] = locked_until;
    s->guard_n++;
    return CANOPY_OK;
}

static int fake_backup_to(void *ctx, const char *path)
{
    FILE *file;
    if (ctx == NULL || path == NULL || path[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    file = fopen(path, "w");
    if (file == NULL) {
        return CANOPY_ERR_IO;
    }
    fputs("canopy-backup\n", file);
    fclose(file);
    return CANOPY_OK;
}

void fake_store_bind_extra(canopy_store *out)
{
    if (out == NULL) {
        return;
    }
    out->operator_list = fake_operator_list;
    out->operator_set_role = fake_operator_set_role;
    out->operator_set_pin = fake_operator_set_pin;
    out->operator_commander_count = fake_operator_commander_count;
    out->room_rename = fake_room_rename;
    out->room_set_volume = fake_room_set_volume;
    out->zone_rename = fake_zone_rename;
    out->irrigation_list = fake_irrigation_list;
    out->harvest_list = fake_harvest_list;
    out->scout_list = fake_scout_list;
    out->task_open = fake_task_open;
    out->package_list = fake_package_list;
    out->login_guard_get = fake_login_guard_get;
    out->login_guard_set = fake_login_guard_set;
    out->backup_to = fake_backup_to;
}
