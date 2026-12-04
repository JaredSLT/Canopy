#include "canopy/protocol.h"

#include "canopy/pin_verify.h"
#include "canopy/role.h"
#include "canopy/units.h"
#include "cJSON.h"

#include <openssl/rand.h>
#include <stdio.h>
#include <string.h>

static int finish(char *response, int cap, cJSON *obj)
{
    char *text = cJSON_PrintUnformatted(obj);
    int n;
    cJSON_Delete(obj);
    if (text == NULL) {
        snprintf(response, (size_t)cap, "{\"ok\":false,\"status\":6,\"message\":\"Could not write the reply.\"}");
        return CANOPY_OK;
    }
    n = (int)strlen(text);
    if (n + 1 > cap) {
        cJSON_free(text);
        snprintf(response, (size_t)cap, "{\"ok\":false,\"status\":8,\"message\":\"The reply is too large.\"}");
        return CANOPY_OK;
    }
    memcpy(response, text, (size_t)n + 1);
    cJSON_free(text);
    return CANOPY_OK;
}

static int reply_status(char *response, int cap, int status, const char *message)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddBoolToObject(obj, "ok", status == CANOPY_OK);
    cJSON_AddNumberToObject(obj, "status", status);
    cJSON_AddStringToObject(obj, "message", message == NULL ? "" : message);
    return finish(response, cap, obj);
}

static int reply_id(char *response, int cap, int status, const char *message, int64_t id)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddBoolToObject(obj, "ok", status == CANOPY_OK);
    cJSON_AddNumberToObject(obj, "status", status);
    cJSON_AddStringToObject(obj, "message", message == NULL ? "" : message);
    if (status == CANOPY_OK) {
        cJSON_AddNumberToObject(obj, "id", (double)id);
    }
    return finish(response, cap, obj);
}

static const char *jstr(cJSON *obj, const char *key)
{
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, key));
    return text == NULL ? "" : text;
}

static int jnum(cJSON *obj, const char *key, double *out)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (item == NULL || !cJSON_IsNumber(item)) {
        return 0;
    }
    *out = item->valuedouble;
    return 1;
}

static void add_op(cJSON *obj, const canopy_operator *op)
{
    cJSON_AddNumberToObject(obj, "id", (double)op->id);
    cJSON_AddStringToObject(obj, "name", op->name);
    cJSON_AddNumberToObject(obj, "role", op->role);
    cJSON_AddNumberToObject(obj, "unit_metric", op->unit_metric);
    cJSON_AddNumberToObject(obj, "has_hourly", op->has_hourly);
    cJSON_AddNumberToObject(obj, "hourly_rate", op->hourly_rate);
    cJSON_AddNumberToObject(obj, "has_kwh", op->has_kwh);
    cJSON_AddNumberToObject(obj, "kwh_rate", op->kwh_rate);
}

static int new_token(char *dst)
{
    unsigned char raw[32];
    int i;
    if (RAND_bytes(raw, 32) != 1) {
        return CANOPY_ERR_IO;
    }
    for (i = 0; i < 32; i++) {
        snprintf(dst + (i * 2), 3, "%02x", raw[i]);
    }
    return CANOPY_OK;
}

static canopy_session *session_from(canopy_sessions *sessions, canopy_clock *clock, cJSON *req, char *msg, int cap)
{
    const char *token = jstr(req, "token");
    int64_t now;
    int i;
    if (token[0] == '\0') {
        snprintf(msg, (size_t)cap, "Sign in first.");
        return NULL;
    }
    now = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx);
    for (i = 0; i < CANOPY_SESSIONS; i++) {
        canopy_session *slot = &sessions->slot[i];
        if (!slot->used || strcmp(slot->token, token) != 0) {
            continue;
        }
        if (slot->last_ms > 0 && now > slot->last_ms && now - slot->last_ms > CANOPY_IDLE_MS) {
            memset(slot, 0, sizeof(*slot));
            snprintf(msg, (size_t)cap, "The session timed out. Sign in again.");
            return NULL;
        }
        slot->last_ms = now;
        return slot;
    }
    snprintf(msg, (size_t)cap, "Sign in first.");
    return NULL;
}

static int op_login(canopy_store *store, canopy_clock *clock, canopy_sessions *sessions, cJSON *req, char *response,
                    int cap)
{
    canopy_operator op;
    char msg[CANOPY_ACT_MSG];
    canopy_session *slot = NULL;
    cJSON *obj;
    int i;
    int status = canopy_act_login(store, clock, jstr(req, "name"), jstr(req, "pin"),
                                  cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "pin_again")), &op, msg,
                                  (int)sizeof msg);
    if (status != CANOPY_OK) {
        return reply_status(response, cap, status, msg);
    }
    for (i = 0; i < CANOPY_SESSIONS; i++) {
        if (!sessions->slot[i].used) {
            slot = &sessions->slot[i];
            break;
        }
    }
    if (slot == NULL) {
        return reply_status(response, cap, CANOPY_ERR_STATE, "Too many signed-in terminals.");
    }
    memset(slot, 0, sizeof(*slot));
    slot->used = 1;
    slot->op = op;
    slot->last_ms = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx);
    if (new_token(slot->token) != CANOPY_OK) {
        memset(slot, 0, sizeof(*slot));
        return reply_status(response, cap, CANOPY_ERR_IO, "Could not start the session.");
    }
    obj = cJSON_CreateObject();
    cJSON_AddBoolToObject(obj, "ok", 1);
    cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
    cJSON_AddStringToObject(obj, "message", msg);
    cJSON_AddStringToObject(obj, "token", slot->token);
    add_op(obj, &slot->op);
    return finish(response, cap, obj);
}

static int with_session(canopy_store *store, canopy_clock *clock, canopy_sessions *sessions, cJSON *req,
                        char *response, int cap, canopy_session **out)
{
    char msg[CANOPY_ACT_MSG];
    (void)store;
    *out = session_from(sessions, clock, req, msg, (int)sizeof msg);
    if (*out == NULL) {
        reply_status(response, cap, CANOPY_ERR_DENIED, msg);
        return CANOPY_ERR_DENIED;
    }
    return CANOPY_OK;
}

static cJSON *room_json(const canopy_room *room)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(obj, "id", (double)room->id);
    cJSON_AddStringToObject(obj, "name", room->name);
    cJSON_AddNumberToObject(obj, "has_volume", room->has_volume);
    cJSON_AddNumberToObject(obj, "cubic_feet", room->cubic_feet);
    cJSON_AddNumberToObject(obj, "has_active_batch", room->has_active_batch);
    cJSON_AddNumberToObject(obj, "active_batch_id", (double)room->active_batch_id);
    return obj;
}

static cJSON *zone_json(const canopy_zone *zone)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(obj, "id", (double)zone->id);
    cJSON_AddNumberToObject(obj, "room_id", (double)zone->room_id);
    cJSON_AddStringToObject(obj, "name", zone->name);
    cJSON_AddNumberToObject(obj, "has_area", zone->has_area);
    cJSON_AddNumberToObject(obj, "area_ft2", zone->area_ft2);
    cJSON_AddNumberToObject(obj, "has_watts", zone->has_watts);
    cJSON_AddNumberToObject(obj, "watts", zone->watts);
    return obj;
}

static cJSON *batch_json(const canopy_batch *batch)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(obj, "id", (double)batch->id);
    cJSON_AddNumberToObject(obj, "zone_id", (double)batch->zone_id);
    cJSON_AddStringToObject(obj, "name", batch->name);
    cJSON_AddNumberToObject(obj, "calendar_kind", batch->calendar_kind);
    cJSON_AddNumberToObject(obj, "week_count", batch->week_count);
    cJSON_AddNumberToObject(obj, "days_per_week", batch->days_per_week);
    cJSON_AddNumberToObject(obj, "start_unix", (double)batch->start_unix);
    cJSON_AddNumberToObject(obj, "has_week_override", batch->has_week_override);
    cJSON_AddNumberToObject(obj, "week_override", batch->week_override);
    cJSON_AddNumberToObject(obj, "recipe_source", batch->recipe_source);
    cJSON_AddNumberToObject(obj, "strength", batch->strength);
    cJSON_AddNumberToObject(obj, "reservoir_gal", batch->reservoir_gal);
    cJSON_AddNumberToObject(obj, "extras_mask", batch->extras_mask);
    cJSON_AddNumberToObject(obj, "media", batch->media);
    return obj;
}

static cJSON *plant_json(const canopy_plant *plant)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(obj, "id", (double)plant->id);
    cJSON_AddNumberToObject(obj, "batch_id", (double)plant->batch_id);
    cJSON_AddStringToObject(obj, "code", plant->code);
    cJSON_AddNumberToObject(obj, "origin_unix", (double)plant->origin_unix);
    cJSON_AddStringToObject(obj, "breeder", plant->breeder);
    cJSON_AddStringToObject(obj, "cultivar", plant->cultivar);
    cJSON_AddStringToObject(obj, "seed_lot", plant->seed_lot);
    cJSON_AddStringToObject(obj, "mother", plant->mother);
    cJSON_AddNumberToObject(obj, "clone_generation", plant->clone_generation);
    cJSON_AddStringToObject(obj, "phenotype", plant->phenotype);
    cJSON_AddStringToObject(obj, "disposition", plant->disposition);
    cJSON_AddStringToObject(obj, "notes", plant->notes);
    return obj;
}

static int list_reply(char *response, int cap, const char *message, cJSON *arr)
{
    cJSON *obj = cJSON_CreateObject();
    cJSON_AddBoolToObject(obj, "ok", 1);
    cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
    cJSON_AddStringToObject(obj, "message", message);
    cJSON_AddItemToObject(obj, "rows", arr);
    return finish(response, cap, obj);
}

static int op_rooms_list(canopy_store *store, char *response, int cap)
{
    cJSON *arr = cJSON_CreateArray();
    int count = 0;
    int i;
    if (store->room_count == NULL || store->room_at == NULL || store->room_count(store->ctx, &count) != CANOPY_OK) {
        cJSON_Delete(arr);
        return reply_status(response, cap, CANOPY_ERR_IO, "Could not list rooms.");
    }
    for (i = 0; i < count; i++) {
        canopy_room room;
        if (store->room_at(store->ctx, i, &room) == CANOPY_OK) {
            cJSON_AddItemToArray(arr, room_json(&room));
        }
    }
    return list_reply(response, cap, "Rooms.", arr);
}

static int op_zones_list(canopy_store *store, cJSON *req, char *response, int cap)
{
    double room_id = 0;
    cJSON *arr = cJSON_CreateArray();
    int count = 0;
    int i;
    if (!jnum(req, "room_id", &room_id) || store->zone_count_for_room == NULL || store->zone_at_for_room == NULL) {
        cJSON_Delete(arr);
        return reply_status(response, cap, CANOPY_ERR_ARG, "Choose a room.");
    }
    if (store->zone_count_for_room(store->ctx, (int64_t)room_id, &count) != CANOPY_OK) {
        cJSON_Delete(arr);
        return reply_status(response, cap, CANOPY_ERR_IO, "Could not list zones.");
    }
    for (i = 0; i < count; i++) {
        canopy_zone zone;
        if (store->zone_at_for_room(store->ctx, (int64_t)room_id, i, &zone) == CANOPY_OK) {
            cJSON_AddItemToArray(arr, zone_json(&zone));
        }
    }
    return list_reply(response, cap, "Zones.", arr);
}

static int op_batches_list(canopy_store *store, cJSON *req, char *response, int cap)
{
    double zone_id = 0;
    canopy_batch rows[32];
    cJSON *arr = cJSON_CreateArray();
    int count = 0;
    int i;
    if (!jnum(req, "zone_id", &zone_id) || store->batch_for_zone == NULL) {
        cJSON_Delete(arr);
        return reply_status(response, cap, CANOPY_ERR_ARG, "Choose a zone.");
    }
    if (store->batch_for_zone(store->ctx, (int64_t)zone_id, rows, 32, &count) != CANOPY_OK) {
        cJSON_Delete(arr);
        return reply_status(response, cap, CANOPY_ERR_IO, "Could not list batches.");
    }
    for (i = 0; i < count; i++) {
        cJSON_AddItemToArray(arr, batch_json(&rows[i]));
    }
    return list_reply(response, cap, "Batches.", arr);
}

static void overlay_batch(const canopy_operator *op, cJSON *req, canopy_batch *batch)
{
    double number = 0;
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "name"));
    if (name != NULL) {
        canopy_copy(batch->name, sizeof batch->name, name);
    }
    if (jnum(req, "zone_id", &number)) {
        batch->zone_id = (int64_t)number;
    }
    if (jnum(req, "calendar_kind", &number)) {
        batch->calendar_kind = (int)number;
    }
    if (jnum(req, "week_count", &number)) {
        batch->week_count = (int)number;
    }
    if (jnum(req, "days_per_week", &number)) {
        batch->days_per_week = (int)number;
    }
    if (jnum(req, "start_unix", &number)) {
        batch->start_unix = (int64_t)number;
    }
    if (jnum(req, "has_week_override", &number)) {
        batch->has_week_override = (int)number;
    }
    if (jnum(req, "week_override", &number)) {
        batch->week_override = (int)number;
    }
    if (jnum(req, "recipe_source", &number)) {
        batch->recipe_source = (int)number;
    }
    if (jnum(req, "strength", &number)) {
        batch->strength = (int)number;
    }
    if (jnum(req, "reservoir", &number)) {
        batch->reservoir_gal = op->unit_metric ? canopy_l_to_gal(number) : number;
    }
    if (jnum(req, "extras_mask", &number)) {
        batch->extras_mask = (int)number;
    }
    if (jnum(req, "media", &number)) {
        batch->media = (int)number;
    }
}

static int op_batch_save(canopy_store *store, canopy_clock *clock, canopy_session *slot, cJSON *req, char *response,
                         int cap)
{
    canopy_batch batch;
    double id = 0;
    char msg[CANOPY_ACT_MSG];
    int status;
    if (jnum(req, "id", &id) && id > 0) {
        if (store->batch_by_id == NULL || store->batch_by_id(store->ctx, (int64_t)id, &batch) != CANOPY_OK) {
            return reply_status(response, cap, CANOPY_ERR_NOT_FOUND, "That batch was not found.");
        }
    } else {
        canopy_batch_clear(&batch);
        batch.start_unix = clock == NULL || clock->now_ms == NULL ? 0 : clock->now_ms(clock->ctx) / 1000;
    }
    overlay_batch(&slot->op, req, &batch);
    status = canopy_act_batch_save(store, &slot->op, &batch, msg, (int)sizeof msg);
    if (status != CANOPY_OK) {
        return reply_status(response, cap, status, msg);
    }
    {
        cJSON *obj = cJSON_CreateObject();
        cJSON_AddBoolToObject(obj, "ok", 1);
        cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
        cJSON_AddStringToObject(obj, "message", msg);
        cJSON_AddItemToObject(obj, "batch", batch_json(&batch));
        return finish(response, cap, obj);
    }
}

static int op_plants_list(canopy_store *store, cJSON *req, char *response, int cap)
{
    double batch_id = 0;
    canopy_plant rows[64];
    cJSON *arr = cJSON_CreateArray();
    int count = 0;
    int i;
    const char *prefix = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "prefix"));
    if (prefix != NULL && prefix[0] != '\0') {
        if (store->plant_search == NULL || store->plant_search(store->ctx, prefix, rows, 64, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            return reply_status(response, cap, CANOPY_ERR_IO, "Could not search plants.");
        }
    } else {
        if (!jnum(req, "batch_id", &batch_id) || store->plant_list_batch == NULL
            || store->plant_list_batch(store->ctx, (int64_t)batch_id, rows, 64, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            return reply_status(response, cap, CANOPY_ERR_ARG, "Choose a batch.");
        }
    }
    for (i = 0; i < count; i++) {
        cJSON_AddItemToArray(arr, plant_json(&rows[i]));
    }
    return list_reply(response, cap, "Plants.", arr);
}

static void overlay_plant(cJSON *req, canopy_plant *plant)
{
    double number = 0;
    const char *text;
    if (jnum(req, "batch_id", &number)) {
        plant->batch_id = (int64_t)number;
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "code"));
    if (text != NULL) {
        canopy_copy(plant->code, sizeof plant->code, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "breeder"));
    if (text != NULL) {
        canopy_copy(plant->breeder, sizeof plant->breeder, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "cultivar"));
    if (text != NULL) {
        canopy_copy(plant->cultivar, sizeof plant->cultivar, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "seed_lot"));
    if (text != NULL) {
        canopy_copy(plant->seed_lot, sizeof plant->seed_lot, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "mother"));
    if (text != NULL) {
        canopy_copy(plant->mother, sizeof plant->mother, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "phenotype"));
    if (text != NULL) {
        canopy_copy(plant->phenotype, sizeof plant->phenotype, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "disposition"));
    if (text != NULL) {
        canopy_copy(plant->disposition, sizeof plant->disposition, text);
    }
    text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "notes"));
    if (text != NULL) {
        canopy_copy(plant->notes, sizeof plant->notes, text);
    }
    if (jnum(req, "clone_generation", &number)) {
        plant->clone_generation = (int)number;
    }
    if (jnum(req, "origin_unix", &number) && number > 0) {
        plant->origin_unix = (int64_t)number;
    }
}

static int op_plant_save(canopy_store *store, canopy_clock *clock, canopy_session *slot, cJSON *req, char *response,
                         int cap)
{
    canopy_plant plant;
    double id = 0;
    char msg[CANOPY_ACT_MSG];
    int status;
    if (jnum(req, "id", &id) && id > 0) {
        canopy_plant rows[64];
        int count = 0;
        int i;
        int found = 0;
        if (store->plant_list_batch == NULL) {
            return reply_status(response, cap, CANOPY_ERR_IO, "Could not load the plant.");
        }
        memset(&plant, 0, sizeof plant);
        if (store->plant_search != NULL && store->plant_search(store->ctx, "", rows, 64, &count) == CANOPY_OK) {
            for (i = 0; i < count; i++) {
                if (rows[i].id == (int64_t)id) {
                    plant = rows[i];
                    found = 1;
                }
            }
        }
        if (!found) {
            return reply_status(response, cap, CANOPY_ERR_NOT_FOUND, "That plant was not found.");
        }
    } else {
        canopy_plant_clear(&plant);
    }
    overlay_plant(req, &plant);
    status = canopy_act_plant_save(store, &slot->op, clock, &plant, msg, (int)sizeof msg);
    if (status != CANOPY_OK) {
        return reply_status(response, cap, status, msg);
    }
    {
        cJSON *obj = cJSON_CreateObject();
        cJSON_AddBoolToObject(obj, "ok", 1);
        cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
        cJSON_AddStringToObject(obj, "message", msg);
        cJSON_AddItemToObject(obj, "plant", plant_json(&plant));
        return finish(response, cap, obj);
    }
}

static int call_msg(char *response, int cap, int status, const char *msg)
{
    return reply_status(response, cap, status, msg);
}

int canopy_host_dispatch(canopy_store *store, canopy_clock *clock, canopy_transport *transport,
                         canopy_sessions *sessions, const char *request, char *response, int cap)
{
    cJSON *req;
    const char *op;
    canopy_session *slot = NULL;
    char msg[CANOPY_ACT_MSG];
    double number = 0;
    int status;
    if (store == NULL || sessions == NULL || request == NULL || response == NULL || cap < 64) {
        return CANOPY_ERR_ARG;
    }
    req = cJSON_Parse(request);
    if (req == NULL) {
        return reply_status(response, cap, CANOPY_ERR_ARG, "The request was not valid.");
    }
    op = jstr(req, "op");
    if (strcmp(op, "login") == 0) {
        status = op_login(store, clock, sessions, req, response, cap);
        cJSON_Delete(req);
        return status;
    }
    if (with_session(store, clock, sessions, req, response, cap, &slot) != CANOPY_OK) {
        cJSON_Delete(req);
        return CANOPY_OK;
    }
    status = CANOPY_OK;
    msg[0] = '\0';
    if (strcmp(op, "logout") == 0) {
        memset(slot, 0, sizeof(*slot));
        status = reply_status(response, cap, CANOPY_OK, "Signed out.");
    } else if (strcmp(op, "session.touch") == 0) {
        status = reply_status(response, cap, CANOPY_OK, "Session open.");
    } else if (strcmp(op, "command.disarm") == 0) {
        slot->armed = 0;
        status = reply_status(response, cap, CANOPY_OK, "Device commands disarmed.");
    } else if (strcmp(op, "command.arm") == 0) {
        if (canopy_pin_verify(jstr(req, "pin"), slot->op.salt, slot->op.pin_hash) != CANOPY_OK) {
            slot->armed = 0;
            status = reply_status(response, cap, CANOPY_ERR_DENIED, "Commander PIN required to arm.");
        } else if (!canopy_role_can_arm(slot->op.role)) {
            status = reply_status(response, cap, CANOPY_ERR_DENIED, "Only a commander can arm commands.");
        } else {
            slot->armed = 1;
            status = reply_status(response, cap, CANOPY_OK, "Armed. Confirm the device before sending.");
        }
    } else if (strcmp(op, "rooms.list") == 0) {
        status = op_rooms_list(store, response, cap);
    } else if (strcmp(op, "rooms.create") == 0) {
        int64_t id = 0;
        double feet = 0;
        int has = jnum(req, "cubic_feet", &feet);
        status = canopy_act_room_create(store, &slot->op, jstr(req, "name"), feet, has, &id, msg, (int)sizeof msg);
        status = reply_id(response, cap, status, msg, id);
    } else if (strcmp(op, "rooms.rename") == 0 && jnum(req, "id", &number)) {
        status = canopy_act_room_rename(store, &slot->op, (int64_t)number, jstr(req, "name"), msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "rooms.volume") == 0 && jnum(req, "id", &number)) {
        double feet = 0;
        int has = jnum(req, "cubic_feet", &feet);
        status = canopy_act_room_set_volume(store, &slot->op, (int64_t)number, feet, has, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "rooms.active") == 0) {
        double room_id = 0;
        double batch_id = 0;
        if (!jnum(req, "room_id", &room_id) || !jnum(req, "batch_id", &batch_id)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "Choose a room and a batch.");
        } else {
            status = canopy_act_room_set_active(store, &slot->op, (int64_t)room_id, (int64_t)batch_id, msg,
                                                (int)sizeof msg);
            status = call_msg(response, cap, status, msg);
        }
    } else if (strcmp(op, "zones.list") == 0) {
        status = op_zones_list(store, req, response, cap);
    } else if (strcmp(op, "zones.create") == 0) {
        double room_id = 0;
        double area = 0;
        double watts = 0;
        int64_t id = 0;
        int has_area = jnum(req, "area_ft2", &area);
        int has_watts = jnum(req, "watts", &watts);
        if (!jnum(req, "room_id", &room_id)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "Choose a room.");
        } else {
            status = canopy_act_zone_create(store, &slot->op, (int64_t)room_id, jstr(req, "name"), area, has_area, watts,
                                            has_watts, &id, msg, (int)sizeof msg);
            status = reply_id(response, cap, status, msg, id);
        }
    } else if (strcmp(op, "zones.rename") == 0 && jnum(req, "id", &number)) {
        status = canopy_act_zone_rename(store, &slot->op, (int64_t)number, jstr(req, "name"), msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "zones.load") == 0 && jnum(req, "id", &number)) {
        double area = 0;
        double watts = 0;
        canopy_zone zone;
        int has_area = 0;
        int has_watts = 0;
        if (store->zone_by_id != NULL && store->zone_by_id(store->ctx, (int64_t)number, &zone) == CANOPY_OK) {
            has_area = zone.has_area;
            has_watts = zone.has_watts;
            area = zone.area_ft2;
            watts = zone.watts;
        }
        if (jnum(req, "area_ft2", &area)) {
            has_area = 1;
        }
        if (jnum(req, "watts", &watts)) {
            has_watts = 1;
        }
        status = canopy_act_zone_set_load(store, &slot->op, (int64_t)number, area, has_area, watts, has_watts, msg,
                                          (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "batches.list") == 0) {
        status = op_batches_list(store, req, response, cap);
    } else if (strcmp(op, "batches.save") == 0) {
        status = op_batch_save(store, clock, slot, req, response, cap);
    } else if (strcmp(op, "plants.list") == 0) {
        status = op_plants_list(store, req, response, cap);
    } else if (strcmp(op, "plants.save") == 0) {
        status = op_plant_save(store, clock, slot, req, response, cap);
    } else if (strcmp(op, "tasks.list") == 0) {
        canopy_task rows[64];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        double room_id = 0;
        jnum(req, "room_id", &room_id);
        if (store->task_open == NULL || store->task_open(store->ctx, (int64_t)room_id, rows, 64, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list tasks.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddNumberToObject(item, "zone_id", (double)rows[i].zone_id);
                cJSON_AddStringToObject(item, "title", rows[i].title);
                cJSON_AddNumberToObject(item, "minutes", rows[i].minutes);
                cJSON_AddNumberToObject(item, "due_unix", (double)rows[i].due_unix);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Tasks.", arr);
        }
    } else if (strcmp(op, "tasks.add") == 0) {
        double zone_id = 0;
        double plant_id = 0;
        double minutes = 0;
        double due = 0;
        int64_t id = 0;
        jnum(req, "zone_id", &zone_id);
        jnum(req, "plant_id", &plant_id);
        jnum(req, "minutes", &minutes);
        jnum(req, "due_unix", &due);
        status = canopy_act_task_add(store, &slot->op, clock, (int64_t)zone_id, (int64_t)plant_id, jstr(req, "title"),
                                     (int)minutes, (int64_t)due, &id, msg, (int)sizeof msg);
        status = reply_id(response, cap, status, msg, id);
    } else if (strcmp(op, "tasks.complete") == 0 && jnum(req, "id", &number)) {
        status = canopy_act_task_complete(store, &slot->op, (int64_t)number, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "mix.preview") == 0 && jnum(req, "batch_id", &number)) {
        canopy_mix_view view;
        cJSON *obj;
        cJSON *arr;
        int i;
        status = canopy_act_mix_preview(store, &slot->op, clock, (int64_t)number, &view, msg, (int)sizeof msg);
        obj = cJSON_CreateObject();
        arr = cJSON_CreateArray();
        cJSON_AddBoolToObject(obj, "ok", status == CANOPY_OK || status == CANOPY_ERR_CONFLICT);
        cJSON_AddNumberToObject(obj, "status", status);
        cJSON_AddStringToObject(obj, "message", msg);
        cJSON_AddNumberToObject(obj, "week", view.week);
        cJSON_AddNumberToObject(obj, "display_volume", view.display_volume);
        cJSON_AddNumberToObject(obj, "metric", view.metric);
        cJSON_AddStringToObject(obj, "order_note", view.order_note);
        for (i = 0; i < view.count; i++) {
            cJSON *line = cJSON_CreateObject();
            cJSON_AddStringToObject(line, "name", view.lines[i].name);
            cJSON_AddNumberToObject(line, "total_ml", view.lines[i].total_ml);
            cJSON_AddNumberToObject(line, "ml_per_gal", view.lines[i].ml_per_gal);
            cJSON_AddItemToArray(arr, line);
        }
        cJSON_AddItemToObject(obj, "rows", arr);
        status = finish(response, cap, obj);
    } else if (strcmp(op, "mix.save") == 0 && jnum(req, "batch_id", &number)) {
        canopy_mix_view view;
        status = canopy_act_mix_save(store, &slot->op, clock, (int64_t)number, &view, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "mix.list") == 0 && jnum(req, "batch_id", &number)) {
        canopy_mix_record rows[32];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        if (store->mix_for_batch == NULL
            || store->mix_for_batch(store->ctx, (int64_t)number, rows, 32, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list mixes.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddNumberToObject(item, "unix_time", (double)rows[i].unix_time);
                cJSON_AddNumberToObject(item, "gallons", rows[i].gallons);
                cJSON_AddNumberToObject(item, "has_cost", rows[i].has_cost);
                cJSON_AddNumberToObject(item, "cost", rows[i].cost);
                cJSON_AddStringToObject(item, "lines_text", rows[i].lines_text);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Mixes.", arr);
        }
    } else if (strcmp(op, "irrigation.save") == 0) {
        canopy_irrigation_entry entry;
        double zone_id = 0;
        double value = 0;
        memset(&entry, 0, sizeof entry);
        if (!jnum(req, "zone_id", &zone_id)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "Choose a zone.");
        } else {
            if (jnum(req, "shots", &value)) {
                entry.shots = (int)value;
            }
            if (jnum(req, "vol_in", &value)) {
                entry.vol_in_display = value;
            }
            entry.has_vol_out = jnum(req, "vol_out", &entry.vol_out_display);
            entry.has_runoff = jnum(req, "runoff_pct", &entry.runoff_pct);
            entry.has_in_ec = jnum(req, "in_ec", &entry.in_ec);
            entry.has_in_ph = jnum(req, "in_ph", &entry.in_ph);
            entry.has_out_ec = jnum(req, "out_ec", &entry.out_ec);
            entry.has_out_ph = jnum(req, "out_ph", &entry.out_ph);
            status = canopy_act_irrigation_save(store, &slot->op, clock, (int64_t)zone_id, &entry, msg, (int)sizeof msg);
            status = call_msg(response, cap, status, msg);
        }
    } else if (strcmp(op, "irrigation.list") == 0 && jnum(req, "zone_id", &number)) {
        canopy_irrigation rows[32];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        if (store->irrigation_list == NULL
            || store->irrigation_list(store->ctx, (int64_t)number, rows, 32, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list irrigation.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                double in = rows[i].vol_in_gal;
                double out_vol = rows[i].vol_out_gal;
                if (slot->op.unit_metric) {
                    in = canopy_gal_to_l(in);
                    out_vol = canopy_gal_to_l(out_vol);
                }
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddNumberToObject(item, "unix_time", (double)rows[i].unix_time);
                cJSON_AddNumberToObject(item, "shots", rows[i].shots);
                cJSON_AddNumberToObject(item, "vol_in", in);
                cJSON_AddNumberToObject(item, "has_vol_out", rows[i].has_vol_out);
                cJSON_AddNumberToObject(item, "vol_out", out_vol);
                cJSON_AddNumberToObject(item, "runoff_pct", rows[i].runoff_pct);
                cJSON_AddNumberToObject(item, "in_ec", rows[i].in_ec);
                cJSON_AddNumberToObject(item, "in_ph", rows[i].in_ph);
                cJSON_AddNumberToObject(item, "out_ec", rows[i].out_ec);
                cJSON_AddNumberToObject(item, "out_ph", rows[i].out_ph);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Irrigation.", arr);
        }
    } else if (strcmp(op, "harvest.save") == 0 && jnum(req, "batch_id", &number)) {
        double wet = 0;
        double dry = 0;
        double waste = 0;
        int has_wet = jnum(req, "wet_g", &wet);
        int has_dry = jnum(req, "dry_g", &dry);
        int has_waste = jnum(req, "waste_g", &waste);
        status = canopy_act_harvest_save(store, &slot->op, clock, (int64_t)number, has_wet, wet, has_dry, dry, has_waste,
                                         waste, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "harvest.list") == 0 && jnum(req, "batch_id", &number)) {
        canopy_harvest rows[32];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        if (store->harvest_list == NULL
            || store->harvest_list(store->ctx, (int64_t)number, rows, 32, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list harvests.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddNumberToObject(item, "unix_time", (double)rows[i].unix_time);
                cJSON_AddNumberToObject(item, "has_wet", rows[i].has_wet);
                cJSON_AddNumberToObject(item, "wet_g", rows[i].wet_g);
                cJSON_AddNumberToObject(item, "has_dry", rows[i].has_dry);
                cJSON_AddNumberToObject(item, "dry_g", rows[i].dry_g);
                cJSON_AddNumberToObject(item, "has_waste", rows[i].has_waste);
                cJSON_AddNumberToObject(item, "waste_g", rows[i].waste_g);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Harvests.", arr);
        }
    } else if (strcmp(op, "scout.save") == 0) {
        double zone_id = 0;
        double plant_id = 0;
        double severity = 0;
        jnum(req, "zone_id", &zone_id);
        jnum(req, "plant_id", &plant_id);
        jnum(req, "severity", &severity);
        status = canopy_act_scout_save(store, &slot->op, clock, (int64_t)zone_id, (int64_t)plant_id, jstr(req, "label"),
                                       (int)severity, jstr(req, "action"), msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "scout.list") == 0) {
        canopy_scout rows[32];
        cJSON *arr = cJSON_CreateArray();
        double zone_id = 0;
        double plant_id = 0;
        int count = 0;
        int i;
        jnum(req, "zone_id", &zone_id);
        jnum(req, "plant_id", &plant_id);
        {
            double zone_only_num = 0;
            jnum(req, "zone_only", &zone_only_num);
            if (store->scout_list == NULL
                || store->scout_list(store->ctx, (int64_t)zone_id, (int64_t)plant_id, zone_only_num != 0.0 ? 1 : 0, rows,
                                      32, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list scout notes.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddStringToObject(item, "label", rows[i].label);
                cJSON_AddNumberToObject(item, "severity", rows[i].severity);
                cJSON_AddStringToObject(item, "action", rows[i].action);
                cJSON_AddNumberToObject(item, "unix_time", (double)rows[i].unix_time);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Scout notes.", arr);
        }
        }
    } else if (strcmp(op, "climate.log") == 0) {
        double room_id = 0;
        double zone_id = 0;
        double role = 0;
        double value = 0;
        if (!jnum(req, "room_id", &room_id) || !jnum(req, "role", &role) || !jnum(req, "value", &value)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "A room, a reading, and a value are required.");
        } else {
            jnum(req, "zone_id", &zone_id);
            status = canopy_act_climate_log(store, &slot->op, clock, (int64_t)room_id, (int64_t)zone_id, (int)role, value,
                                            msg, (int)sizeof msg);
            status = call_msg(response, cap, status, msg);
        }
    } else if (strcmp(op, "climate.read") == 0 && jnum(req, "room_id", &number)) {
        canopy_climate_view view;
        cJSON *obj;
        status = canopy_act_climate(store, clock, (int64_t)number, slot->op.unit_metric, &view, msg, (int)sizeof msg);
        obj = cJSON_CreateObject();
        cJSON_AddBoolToObject(obj, "ok", status == CANOPY_OK);
        cJSON_AddNumberToObject(obj, "status", status);
        cJSON_AddStringToObject(obj, "message", msg);
        cJSON_AddNumberToObject(obj, "has_temp", view.has_temp);
        cJSON_AddNumberToObject(obj, "temp", view.temp);
        cJSON_AddNumberToObject(obj, "has_rh", view.has_rh);
        cJSON_AddNumberToObject(obj, "rh", view.rh);
        cJSON_AddNumberToObject(obj, "has_leaf", view.has_leaf);
        cJSON_AddNumberToObject(obj, "leaf", view.leaf);
        cJSON_AddNumberToObject(obj, "has_co2", view.has_co2);
        cJSON_AddNumberToObject(obj, "co2", view.co2);
        cJSON_AddNumberToObject(obj, "has_ppfd", view.has_ppfd);
        cJSON_AddNumberToObject(obj, "ppfd", view.ppfd);
        cJSON_AddNumberToObject(obj, "has_vpd", view.has_vpd);
        cJSON_AddNumberToObject(obj, "vpd", view.vpd);
        cJSON_AddNumberToObject(obj, "out_of_band", view.out_of_band);
        cJSON_AddNumberToObject(obj, "week", view.week);
        cJSON_AddNumberToObject(obj, "metric", view.metric);
        cJSON_AddStringToObject(obj, "text", view.text);
        status = finish(response, cap, obj);
    } else if (strcmp(op, "packages.list") == 0) {
        canopy_package rows[64];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        if (store->package_list == NULL || store->package_list(store->ctx, rows, 64, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list bottles.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddStringToObject(item, "name", rows[i].product_key);
                cJSON_AddNumberToObject(item, "size_ml", rows[i].size_ml);
                cJSON_AddNumberToObject(item, "remaining_ml", rows[i].remaining_ml);
                cJSON_AddNumberToObject(item, "has_price", rows[i].has_price);
                cJSON_AddNumberToObject(item, "price", rows[i].price);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Shelf.", arr);
        }
    } else if (strcmp(op, "packages.save") == 0) {
        double size_ml = 0;
        double price = 0;
        double remaining_ml = 0;
        int has_price = jnum(req, "price", &price);
        if (!jnum(req, "size_ml", &size_ml)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "A bottle needs a size in millilitres.");
        } else if (!jnum(req, "remaining_ml", &remaining_ml)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "A bottle needs the remaining millilitres.");
        } else {
            status = canopy_act_package_save(store, &slot->op, jstr(req, "name"), size_ml, remaining_ml, has_price, price,
                                             msg, (int)sizeof msg);
            status = call_msg(response, cap, status, msg);
        }
    } else if (strcmp(op, "cost.read") == 0 && jnum(req, "batch_id", &number)) {
        canopy_cost_view view;
        cJSON *obj;
        status = canopy_act_cost(store, &slot->op, clock, (int64_t)number, &view, msg, (int)sizeof msg);
        obj = cJSON_CreateObject();
        cJSON_AddBoolToObject(obj, "ok", status == CANOPY_OK);
        cJSON_AddNumberToObject(obj, "status", status);
        cJSON_AddStringToObject(obj, "message", msg);
        cJSON_AddStringToObject(obj, "text", view.text);
        cJSON_AddNumberToObject(obj, "has_cost", view.has_cost);
        cJSON_AddNumberToObject(obj, "blank", view.blank);
        cJSON_AddNumberToObject(obj, "amount", view.amount);
        cJSON_AddNumberToObject(obj, "has_dry", view.has_dry);
        cJSON_AddNumberToObject(obj, "dry_g", view.dry_g);
        cJSON_AddNumberToObject(obj, "has_per_plant", view.has_per_plant);
        cJSON_AddNumberToObject(obj, "g_per_plant", view.g_per_plant);
        cJSON_AddNumberToObject(obj, "has_per_ft2", view.has_per_ft2);
        cJSON_AddNumberToObject(obj, "g_per_ft2", view.g_per_ft2);
        cJSON_AddNumberToObject(obj, "has_per_watt", view.has_per_watt);
        cJSON_AddNumberToObject(obj, "g_per_watt", view.g_per_watt);
        cJSON_AddNumberToObject(obj, "week", view.week);
        status = finish(response, cap, obj);
    } else if (strcmp(op, "units.set") == 0 && jnum(req, "unit_metric", &number)) {
        status = canopy_act_units(store, &slot->op, (int)number, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "rates.set") == 0) {
        double hourly = 0;
        double kwh = 0;
        int has_hourly = 0;
        int has_kwh = 0;
        if (jnum(req, "hourly_rate", &hourly)) {
            has_hourly = 1;
        }
        if (jnum(req, "kwh_rate", &kwh)) {
            has_kwh = 1;
        }
        status = canopy_act_rates(store, &slot->op, has_hourly, hourly, has_kwh, kwh, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "operators.list") == 0) {
        canopy_operator rows[32];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        if (!canopy_role_can_arm(slot->op.role)) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_DENIED, "Only a commander can list people.");
        } else if (store->operator_list == NULL || store->operator_list(store->ctx, rows, 32, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list people.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                add_op(item, &rows[i]);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "People.", arr);
        }
    } else if (strcmp(op, "operators.add") == 0 && jnum(req, "role", &number)) {
        status = canopy_act_operator_add(store, &slot->op, jstr(req, "name"), jstr(req, "pin"), (int)number, msg,
                                         (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "operators.role") == 0) {
        double id = 0;
        double role = 0;
        if (!jnum(req, "id", &id) || !jnum(req, "role", &role)) {
            status = reply_status(response, cap, CANOPY_ERR_ARG, "Choose a person and a role.");
        } else {
            status = canopy_act_operator_set_role(store, &slot->op, (int64_t)id, (int)role, msg, (int)sizeof msg);
            if (status == CANOPY_OK && (int64_t)id == slot->op.id) {
                slot->op.role = (int)role;
            }
            status = call_msg(response, cap, status, msg);
        }
    } else if (strcmp(op, "operators.pin") == 0 && jnum(req, "id", &number)) {
        status = canopy_act_operator_set_pin(store, &slot->op, (int64_t)number, jstr(req, "pin"), msg, (int)sizeof msg);
        if (status == CANOPY_OK && (int64_t)number == slot->op.id && store->operator_by_name != NULL) {
            canopy_operator fresh;
            if (store->operator_by_name(store->ctx, slot->op.name, &fresh) == CANOPY_OK) {
                memcpy(slot->op.salt, fresh.salt, sizeof slot->op.salt);
                memcpy(slot->op.pin_hash, fresh.pin_hash, sizeof slot->op.pin_hash);
            }
        }
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "alerts.list") == 0) {
        canopy_alert rows[32];
        cJSON *arr = cJSON_CreateArray();
        cJSON *obj;
        double room_id = 0;
        int count = 0;
        int truncated = 0;
        int i;
        jnum(req, "room_id", &room_id);
        if (store->alert_open == NULL
            || store->alert_open(store->ctx, (int64_t)room_id, rows, 32, &count, &truncated) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list alerts.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddStringToObject(item, "message", rows[i].message);
                cJSON_AddNumberToObject(item, "unix_ms", (double)rows[i].unix_ms);
                cJSON_AddItemToArray(arr, item);
            }
            obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", 1);
            cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
            cJSON_AddStringToObject(obj, "message", "Alerts.");
            cJSON_AddNumberToObject(obj, "truncated", truncated ? 1 : 0);
            cJSON_AddItemToObject(obj, "rows", arr);
            status = finish(response, cap, obj);
        }
    } else if (strcmp(op, "alerts.ack") == 0 && jnum(req, "id", &number)) {
        status = canopy_act_alert_ack(store, &slot->op, (int64_t)number, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "entities.list") == 0) {
        canopy_entity rows[64];
        cJSON *arr = cJSON_CreateArray();
        int count = 0;
        int i;
        if (store->entity_list == NULL || store->entity_list(store->ctx, rows, 64, &count) != CANOPY_OK) {
            cJSON_Delete(arr);
            status = reply_status(response, cap, CANOPY_ERR_IO, "Could not list entities.");
        } else {
            for (i = 0; i < count; i++) {
                cJSON *item = cJSON_CreateObject();
                cJSON_AddNumberToObject(item, "id", (double)rows[i].id);
                cJSON_AddStringToObject(item, "entity_id", rows[i].entity_id);
                cJSON_AddNumberToObject(item, "role", rows[i].role);
                cJSON_AddNumberToObject(item, "room_id", (double)rows[i].room_id);
                cJSON_AddNumberToObject(item, "zone_id", (double)rows[i].zone_id);
                cJSON_AddNumberToObject(item, "writable", rows[i].writable);
                cJSON_AddNumberToObject(item, "ec_kind", rows[i].ec_kind);
                cJSON_AddItemToArray(arr, item);
            }
            status = list_reply(response, cap, "Devices.", arr);
        }
    } else if (strcmp(op, "entities.map") == 0) {
        canopy_entity entity;
        double value = 0;
        memset(&entity, 0, sizeof entity);
        canopy_copy(entity.entity_id, sizeof entity.entity_id, jstr(req, "entity_id"));
        if (jnum(req, "role", &value)) {
            entity.role = (int)value;
        }
        if (jnum(req, "room_id", &value)) {
            entity.room_id = (int64_t)value;
        }
        if (jnum(req, "zone_id", &value)) {
            entity.zone_id = (int64_t)value;
        }
        if (jnum(req, "writable", &value)) {
            entity.writable = (int)value;
        }
        if (jnum(req, "ec_kind", &value)) {
            entity.ec_kind = (int)value;
        }
        status = canopy_act_entity_map(store, &slot->op, &entity, msg, (int)sizeof msg);
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "entities.state") == 0 && jnum(req, "id", &number)) {
        canopy_sample sample;
        const char *state = "no reading";
        cJSON *obj;
        memset(&sample, 0, sizeof sample);
        if (store->latest_by_entity != NULL
            && store->latest_by_entity(store->ctx, (int64_t)number, &sample) == CANOPY_OK) {
            if (sample.gap) {
                state = "unavailable";
            } else if (sample.state_text[0] != '\0') {
                state = sample.state_text;
            }
        }
        obj = cJSON_CreateObject();
        cJSON_AddBoolToObject(obj, "ok", 1);
        cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
        cJSON_AddStringToObject(obj, "message", "State.");
        cJSON_AddStringToObject(obj, "state", state);
        status = finish(response, cap, obj);
    } else if (strcmp(op, "command.commit") == 0) {
        status = canopy_act_command(store, &slot->op, clock, transport, slot->armed, jstr(req, "entity_id"),
                                    jstr(req, "domain"), jstr(req, "service"), jstr(req, "value"), msg, (int)sizeof msg);
        slot->armed = 0;
        status = call_msg(response, cap, status, msg);
    } else if (strcmp(op, "backup.create") == 0) {
        char path[512];
        status = canopy_act_backup(store, &slot->op, sessions->db_path, path, (int)sizeof path, msg, (int)sizeof msg);
        if (status != CANOPY_OK) {
            status = call_msg(response, cap, status, msg);
        } else {
            cJSON *obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", 1);
            cJSON_AddNumberToObject(obj, "status", CANOPY_OK);
            cJSON_AddStringToObject(obj, "message", msg);
            cJSON_AddStringToObject(obj, "path", path);
            status = finish(response, cap, obj);
        }
    } else {
        status = reply_status(response, cap, CANOPY_ERR_ARG, "Unknown request.");
    }
    cJSON_Delete(req);
    return status;
}
