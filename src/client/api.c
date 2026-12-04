#define _POSIX_C_SOURCE 200809L

#include "canopy/api.h"

#include "canopy/db_open.h"
#include "canopy/host.h"
#include "canopy/protocol.h"
#include "canopy/units.h"
#include "cJSON.h"
#include "api_priv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void canopy_api_init(canopy_api *api)
{
    if (api == NULL) {
        return;
    }
    memset(api, 0, sizeof *api);
}

void canopy_api_close(canopy_api *api)
{
    if (api == NULL) {
        return;
    }
    canopy_link_close(api->link);
    api->link = NULL;
    api->token[0] = '\0';
    api->armed = 0;
}

void canopy_api_say(canopy_api *api, const char *text)
{
    snprintf(api->message, sizeof api->message, "%s", text == NULL ? "" : text);
}

const char *canopy_api_jstr(cJSON *obj, const char *key)
{
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, key));
    return text == NULL ? "" : text;
}

int canopy_api_jhas(cJSON *obj, const char *key, double *out)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (item == NULL || !cJSON_IsNumber(item)) {
        return 0;
    }
    *out = cJSON_GetNumberValue(item);
    return 1;
}

int64_t canopy_api_ji64(cJSON *obj, const char *key)
{
    double value = 0;
    canopy_api_jhas(obj, key, &value);
    return (int64_t)value;
}

int canopy_api_jint(cJSON *obj, const char *key)
{
    return (int)canopy_api_ji64(obj, key);
}

int canopy_api_round(canopy_api *api, cJSON *req, cJSON **out)
{
    char *text;
    char *response;
    cJSON *root;
    double status_num = CANOPY_ERR_IO;
    int transport;
    if (out != NULL) {
        *out = NULL;
    }
    if (api == NULL || api->link == NULL || req == NULL) {
        cJSON_Delete(req);
        if (api != NULL) {
            canopy_api_say(api, "Cannot reach the farm host.");
        }
        return CANOPY_ERR_IO;
    }
    if (api->token[0] != '\0') {
        cJSON_AddStringToObject(req, "token", api->token);
    }
    text = cJSON_PrintUnformatted(req);
    cJSON_Delete(req);
    response = malloc((size_t)CANOPY_FRAME_MAX);
    if (text == NULL || response == NULL) {
        cJSON_free(text);
        free(response);
        canopy_api_say(api, "Could not write the request.");
        return CANOPY_ERR_IO;
    }
    transport = canopy_link_request(api->link, text, response, CANOPY_FRAME_MAX);
    cJSON_free(text);
    if (transport != CANOPY_OK) {
        free(response);
        canopy_api_say(api, "Cannot reach the farm host.");
        return CANOPY_ERR_IO;
    }
    root = cJSON_Parse(response);
    free(response);
    if (root == NULL) {
        canopy_api_say(api, "The host reply was not valid.");
        return CANOPY_ERR_IO;
    }
    canopy_api_say(api, canopy_api_jstr(root, "message"));
    canopy_api_jhas(root, "status", &status_num);
    if (out != NULL) {
        *out = root;
    } else {
        cJSON_Delete(root);
    }
    return (int)status_num;
}

static int fill_rows(cJSON *root, void *base, int stride, int cap, int *count, void (*parse)(cJSON *, void *))
{
    cJSON *rows = cJSON_GetObjectItemCaseSensitive(root, "rows");
    cJSON *item;
    int n = 0;
    if (count != NULL) {
        *count = 0;
    }
    if (!cJSON_IsArray(rows) || base == NULL || stride <= 0 || cap <= 0) {
        return CANOPY_OK;
    }
    cJSON_ArrayForEach(item, rows) {
        if (n >= cap) {
            break;
        }
        parse(item, (char *)base + (n * stride));
        n++;
    }
    if (count != NULL) {
        *count = n;
    }
    return CANOPY_OK;
}

int canopy_api_connect(canopy_api *api, const canopy_connect *opts, int *needs_accept)
{
    char path[512];
    char file_host[128];
    char file_fp[80];
    char db_buf[512];
    int file_port = CANOPY_PORT;
    int have_file = 0;
    int port;
    int status;
    const char *host;
    const char *pin = NULL;
    const char *db_path;
    if (needs_accept != NULL) {
        *needs_accept = 0;
    }
    if (api == NULL || opts == NULL || opts->argv0 == NULL) {
        return CANOPY_ERR_ARG;
    }
    file_host[0] = '\0';
    file_fp[0] = '\0';
    if (canopy_client_config_default_path(path, (int)sizeof path) == CANOPY_OK) {
        snprintf(api->client_path, sizeof api->client_path, "%s", path);
        if (canopy_client_config_load(path, file_host, (int)sizeof file_host, &file_port, file_fp, (int)sizeof file_fp)
            == CANOPY_OK) {
            have_file = 1;
        }
    }
    host = opts->host != NULL && opts->host[0] != '\0' ? opts->host : (have_file ? file_host : "127.0.0.1");
    port = opts->port >= 0 ? opts->port : (have_file ? file_port : CANOPY_PORT);
    if (port < 1 || port > 65535) {
        canopy_api_say(api, "The port is not valid.");
        return CANOPY_ERR_ARG;
    }
    snprintf(api->host, sizeof api->host, "%s", host);
    api->port = port;
    if (have_file && strcmp(host, file_host) == 0 && port == file_port && file_fp[0] != '\0') {
        pin = file_fp;
    }
    db_path = opts->db_path;
    if ((db_path == NULL || db_path[0] == '\0') && canopy_db_default_path(db_buf, (int)sizeof db_buf) == CANOPY_OK) {
        db_path = db_buf;
    }
    if (canopy_host_is_loopback(host)) {
        status = canopy_host_ensure(opts->argv0, host, port, db_path, opts->host_config);
        if (status != CANOPY_OK) {
            canopy_api_say(api, "Cannot reach the farm host.");
            return CANOPY_ERR_IO;
        }
    }
    status = canopy_link_open(&api->link, host, port, pin);
    if (status == CANOPY_ERR_DENIED) {
        canopy_api_say(api, "This host presented a different certificate. Refusing the connection.");
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_api_say(api, "Cannot reach the farm host.");
        return CANOPY_ERR_IO;
    }
    snprintf(api->fingerprint, sizeof api->fingerprint, "%s", canopy_link_fingerprint(api->link));
    if (pin == NULL && needs_accept != NULL) {
        *needs_accept = 1;
    }
    canopy_api_say(api, pin == NULL ? "Confirm this host certificate." : "Connected.");
    return CANOPY_OK;
}

int canopy_api_accept_fingerprint(canopy_api *api)
{
    if (api == NULL || api->fingerprint[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    return canopy_client_config_save(api->client_path, api->host, api->port, api->fingerprint);
}

void canopy_api_reject_fingerprint(canopy_api *api)
{
    canopy_api_close(api);
}

int canopy_api_parse_date(const char *text, int64_t *unix_out)
{
    int year = 0;
    int month = 0;
    int day = 0;
    int64_t era;
    int y;
    int yoe;
    int doy;
    int doe;
    if (unix_out == NULL || text == NULL || sscanf(text, "%d-%d-%d", &year, &month, &day) != 3 || month < 1 || month > 12
        || day < 1 || day > 31 || year < 1970) {
        return CANOPY_ERR_ARG;
    }
    y = year - (month <= 2);
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = (int)(y - era * 400);
    doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    *unix_out = (era * 146097 + (int64_t)doe - 719468) * 86400;
    return CANOPY_OK;
}

void canopy_api_format_date(int64_t unix_time, char *buf, int cap)
{
    int64_t z = unix_time / 86400 + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = (int)yoe + (int)era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += m <= 2;
    if (buf == NULL || cap < 11) {
        return;
    }
    snprintf(buf, (size_t)cap, "%04d-%02u-%02u", y, m, d);
}

static void take_self(canopy_api *api, cJSON *root)
{
    double value = 0;
    const char *name = canopy_api_jstr(root, "name");
    if (name[0] != '\0') {
        snprintf(api->name, sizeof api->name, "%s", name);
    }
    if (canopy_api_jhas(root, "id", &value)) {
        api->operator_id = (int64_t)value;
    }
    if (canopy_api_jhas(root, "role", &value)) {
        api->role = (int)value;
    }
    if (canopy_api_jhas(root, "unit_metric", &value)) {
        api->unit_metric = (int)value;
    }
    if (canopy_api_jhas(root, "has_hourly", &value)) {
        api->has_hourly = (int)value;
    }
    if (canopy_api_jhas(root, "hourly_rate", &value)) {
        api->hourly_rate = value;
    }
    if (canopy_api_jhas(root, "has_kwh", &value)) {
        api->has_kwh = (int)value;
    }
    if (canopy_api_jhas(root, "kwh_rate", &value)) {
        api->kwh_rate = value;
    }
}

int canopy_api_login(canopy_api *api, const char *name, const char *pin, const char *pin_again)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    cJSON_AddStringToObject(req, "op", "login");
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    cJSON_AddStringToObject(req, "pin", pin == NULL ? "" : pin);
    if (pin_again != NULL) {
        cJSON_AddStringToObject(req, "pin_again", pin_again);
    }
    api->token[0] = '\0';
    status = canopy_api_round(api, req, &root);
    if (status == CANOPY_OK && root != NULL) {
        snprintf(api->token, sizeof api->token, "%s", canopy_api_jstr(root, "token"));
        take_self(api, root);
        api->armed = 0;
        api->touch_ms = 0;
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_logout(canopy_api *api)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "logout");
    status = canopy_api_round(api, req, NULL);
    api->token[0] = '\0';
    api->armed = 0;
    return status;
}

int canopy_api_touch(canopy_api *api, int64_t now_ms)
{
    cJSON *req;
    int status;
    if (api == NULL || api->token[0] == '\0') {
        return CANOPY_OK;
    }
    if (api->touch_ms > 0 && now_ms >= api->touch_ms && now_ms - api->touch_ms < 60000) {
        return CANOPY_OK;
    }
    req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "session.touch");
    status = canopy_api_round(api, req, NULL);
    if (status == CANOPY_OK) {
        api->touch_ms = now_ms;
    }
    return status;
}

int canopy_api_disarm(canopy_api *api)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "command.disarm");
    status = canopy_api_round(api, req, NULL);
    api->armed = 0;
    return status;
}

static void parse_room(cJSON *item, void *slot)
{
    canopy_room *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    snprintf(row->name, sizeof row->name, "%s", canopy_api_jstr(item, "name"));
    row->has_volume = canopy_api_jint(item, "has_volume");
    canopy_api_jhas(item, "cubic_feet", &row->cubic_feet);
    row->has_active_batch = canopy_api_jint(item, "has_active_batch");
    row->active_batch_id = canopy_api_ji64(item, "active_batch_id");
}

static void parse_zone(cJSON *item, void *slot)
{
    canopy_zone *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->room_id = canopy_api_ji64(item, "room_id");
    snprintf(row->name, sizeof row->name, "%s", canopy_api_jstr(item, "name"));
    row->has_area = canopy_api_jint(item, "has_area");
    canopy_api_jhas(item, "area_ft2", &row->area_ft2);
    row->has_watts = canopy_api_jint(item, "has_watts");
    canopy_api_jhas(item, "watts", &row->watts);
}

static void parse_batch(cJSON *item, void *slot)
{
    canopy_batch *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->zone_id = canopy_api_ji64(item, "zone_id");
    snprintf(row->name, sizeof row->name, "%s", canopy_api_jstr(item, "name"));
    row->calendar_kind = canopy_api_jint(item, "calendar_kind");
    row->week_count = canopy_api_jint(item, "week_count");
    row->days_per_week = canopy_api_jint(item, "days_per_week");
    row->start_unix = canopy_api_ji64(item, "start_unix");
    row->has_week_override = canopy_api_jint(item, "has_week_override");
    row->week_override = canopy_api_jint(item, "week_override");
    row->recipe_source = canopy_api_jint(item, "recipe_source");
    row->strength = canopy_api_jint(item, "strength");
    canopy_api_jhas(item, "reservoir_gal", &row->reservoir_gal);
    row->extras_mask = canopy_api_jint(item, "extras_mask");
    row->media = canopy_api_jint(item, "media");
}

static void parse_plant(cJSON *item, void *slot)
{
    canopy_plant *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->batch_id = canopy_api_ji64(item, "batch_id");
    snprintf(row->code, sizeof row->code, "%s", canopy_api_jstr(item, "code"));
    row->origin_unix = canopy_api_ji64(item, "origin_unix");
    snprintf(row->breeder, sizeof row->breeder, "%s", canopy_api_jstr(item, "breeder"));
    snprintf(row->cultivar, sizeof row->cultivar, "%s", canopy_api_jstr(item, "cultivar"));
    snprintf(row->seed_lot, sizeof row->seed_lot, "%s", canopy_api_jstr(item, "seed_lot"));
    snprintf(row->mother, sizeof row->mother, "%s", canopy_api_jstr(item, "mother"));
    row->clone_generation = canopy_api_jint(item, "clone_generation");
    snprintf(row->phenotype, sizeof row->phenotype, "%s", canopy_api_jstr(item, "phenotype"));
    snprintf(row->disposition, sizeof row->disposition, "%s", canopy_api_jstr(item, "disposition"));
    snprintf(row->notes, sizeof row->notes, "%s", canopy_api_jstr(item, "notes"));
}

static void parse_task(cJSON *item, void *slot)
{
    canopy_task *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->zone_id = canopy_api_ji64(item, "zone_id");
    snprintf(row->title, sizeof row->title, "%s", canopy_api_jstr(item, "title"));
    row->minutes = canopy_api_jint(item, "minutes");
    row->due_unix = canopy_api_ji64(item, "due_unix");
}

static void parse_mix(cJSON *item, void *slot)
{
    canopy_mix_record *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->unix_time = canopy_api_ji64(item, "unix_time");
    canopy_api_jhas(item, "gallons", &row->gallons);
    row->has_cost = canopy_api_jint(item, "has_cost");
    canopy_api_jhas(item, "cost", &row->cost);
    snprintf(row->lines_text, sizeof row->lines_text, "%s", canopy_api_jstr(item, "lines_text"));
}

static void parse_irr(cJSON *item, void *slot)
{
    canopy_irrigation_row *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->unix_time = canopy_api_ji64(item, "unix_time");
    row->shots = canopy_api_jint(item, "shots");
    canopy_api_jhas(item, "vol_in", &row->vol_in);
    row->has_vol_out = canopy_api_jint(item, "has_vol_out");
    canopy_api_jhas(item, "vol_out", &row->vol_out);
    canopy_api_jhas(item, "runoff_pct", &row->runoff_pct);
    canopy_api_jhas(item, "in_ec", &row->in_ec);
    canopy_api_jhas(item, "in_ph", &row->in_ph);
    canopy_api_jhas(item, "out_ec", &row->out_ec);
    canopy_api_jhas(item, "out_ph", &row->out_ph);
}

static void parse_harvest(cJSON *item, void *slot)
{
    canopy_harvest *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->unix_time = canopy_api_ji64(item, "unix_time");
    row->has_wet = canopy_api_jint(item, "has_wet");
    canopy_api_jhas(item, "wet_g", &row->wet_g);
    row->has_dry = canopy_api_jint(item, "has_dry");
    canopy_api_jhas(item, "dry_g", &row->dry_g);
    row->has_waste = canopy_api_jint(item, "has_waste");
    canopy_api_jhas(item, "waste_g", &row->waste_g);
}

void canopy_api_parse_scout(cJSON *item, void *slot)
{
    canopy_scout *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->unix_time = canopy_api_ji64(item, "unix_time");
    row->severity = canopy_api_jint(item, "severity");
    snprintf(row->label, sizeof row->label, "%s", canopy_api_jstr(item, "label"));
    snprintf(row->action, sizeof row->action, "%s", canopy_api_jstr(item, "action"));
}

static void parse_package(cJSON *item, void *slot)
{
    canopy_package *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    snprintf(row->product_key, sizeof row->product_key, "%s", canopy_api_jstr(item, "name"));
    canopy_api_jhas(item, "size_ml", &row->size_ml);
    canopy_api_jhas(item, "remaining_ml", &row->remaining_ml);
    row->has_price = canopy_api_jint(item, "has_price");
    canopy_api_jhas(item, "price", &row->price);
}

void canopy_api_parse_alert(cJSON *item, void *slot)
{
    canopy_alert *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    row->unix_ms = canopy_api_ji64(item, "unix_ms");
    snprintf(row->message, sizeof row->message, "%s", canopy_api_jstr(item, "message"));
    row->acked = canopy_api_jint(item, "acked");
}

static void parse_entity(cJSON *item, void *slot)
{
    canopy_entity *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    snprintf(row->entity_id, sizeof row->entity_id, "%s", canopy_api_jstr(item, "entity_id"));
    row->role = canopy_api_jint(item, "role");
    row->room_id = canopy_api_ji64(item, "room_id");
    row->zone_id = canopy_api_ji64(item, "zone_id");
    row->writable = canopy_api_jint(item, "writable");
    row->ec_kind = canopy_api_jint(item, "ec_kind");
}

static void parse_operator(cJSON *item, void *slot)
{
    canopy_operator *row = slot;
    memset(row, 0, sizeof *row);
    row->id = canopy_api_ji64(item, "id");
    snprintf(row->name, sizeof row->name, "%s", canopy_api_jstr(item, "name"));
    row->role = canopy_api_jint(item, "role");
    row->unit_metric = canopy_api_jint(item, "unit_metric");
    row->has_hourly = canopy_api_jint(item, "has_hourly");
    canopy_api_jhas(item, "hourly_rate", &row->hourly_rate);
    row->has_kwh = canopy_api_jint(item, "has_kwh");
    canopy_api_jhas(item, "kwh_rate", &row->kwh_rate);
}

int canopy_api_list(canopy_api *api, cJSON *req, void *base, int stride, int cap, int *count, void (*parse)(cJSON *, void *))
{
    cJSON *root = NULL;
    int status = canopy_api_round(api, req, &root);
    if (status == CANOPY_OK && root != NULL) {
        fill_rows(root, base, stride, cap, count, parse);
    } else if (count != NULL) {
        *count = 0;
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_rooms(canopy_api *api, canopy_room *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "rooms.list");
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_room);
}

int canopy_api_room_create(canopy_api *api, const char *name, double cubic_feet, int has_volume, int64_t *id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    cJSON_AddStringToObject(req, "op", "rooms.create");
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    if (has_volume) {
        cJSON_AddNumberToObject(req, "cubic_feet", cubic_feet);
    }
    status = canopy_api_round(api, req, &root);
    if (id != NULL) {
        *id = status == CANOPY_OK && root != NULL ? canopy_api_ji64(root, "id") : 0;
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_room_rename(canopy_api *api, int64_t id, const char *name)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "rooms.rename");
    cJSON_AddNumberToObject(req, "id", (double)id);
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_room_volume(canopy_api *api, int64_t id, double cubic_feet, int has_volume)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "rooms.volume");
    cJSON_AddNumberToObject(req, "id", (double)id);
    if (has_volume) {
        cJSON_AddNumberToObject(req, "cubic_feet", cubic_feet);
    }
    return canopy_api_round(api, req, NULL);
}

int canopy_api_room_active(canopy_api *api, int64_t room_id, int64_t batch_id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "rooms.active");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_zones(canopy_api *api, int64_t room_id, canopy_zone *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "zones.list");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_zone);
}

int canopy_api_zone_create(canopy_api *api, int64_t room_id, const char *name, double area_ft2, int has_area, double watts,
                           int has_watts, int64_t *id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    cJSON_AddStringToObject(req, "op", "zones.create");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    if (has_area) {
        cJSON_AddNumberToObject(req, "area_ft2", area_ft2);
    }
    if (has_watts) {
        cJSON_AddNumberToObject(req, "watts", watts);
    }
    status = canopy_api_round(api, req, &root);
    if (id != NULL) {
        *id = status == CANOPY_OK && root != NULL ? canopy_api_ji64(root, "id") : 0;
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_zone_rename(canopy_api *api, int64_t id, const char *name)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "zones.rename");
    cJSON_AddNumberToObject(req, "id", (double)id);
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_zone_load(canopy_api *api, int64_t id, double area_ft2, int has_area, double watts, int has_watts)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "zones.load");
    cJSON_AddNumberToObject(req, "id", (double)id);
    if (has_area) {
        cJSON_AddNumberToObject(req, "area_ft2", area_ft2);
    }
    if (has_watts) {
        cJSON_AddNumberToObject(req, "watts", watts);
    }
    return canopy_api_round(api, req, NULL);
}

int canopy_api_batches(canopy_api *api, int64_t zone_id, canopy_batch *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "batches.list");
    cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_batch);
}

int canopy_api_batch_save(canopy_api *api, canopy_batch *batch)
{
    cJSON *req;
    cJSON *root = NULL;
    cJSON *saved;
    double shown;
    int status;
    if (batch == NULL) {
        return CANOPY_ERR_ARG;
    }
    req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "batches.save");
    if (batch->id > 0) {
        cJSON_AddNumberToObject(req, "id", (double)batch->id);
    }
    cJSON_AddNumberToObject(req, "zone_id", (double)batch->zone_id);
    cJSON_AddStringToObject(req, "name", batch->name);
    cJSON_AddNumberToObject(req, "calendar_kind", batch->calendar_kind);
    cJSON_AddNumberToObject(req, "week_count", batch->week_count);
    cJSON_AddNumberToObject(req, "days_per_week", batch->days_per_week);
    cJSON_AddNumberToObject(req, "start_unix", (double)batch->start_unix);
    cJSON_AddNumberToObject(req, "has_week_override", batch->has_week_override);
    cJSON_AddNumberToObject(req, "week_override", batch->week_override);
    cJSON_AddNumberToObject(req, "recipe_source", batch->recipe_source);
    cJSON_AddNumberToObject(req, "strength", batch->strength);
    shown = api->unit_metric ? canopy_gal_to_l(batch->reservoir_gal) : batch->reservoir_gal;
    cJSON_AddNumberToObject(req, "reservoir", shown);
    cJSON_AddNumberToObject(req, "extras_mask", batch->extras_mask);
    cJSON_AddNumberToObject(req, "media", batch->media);
    status = canopy_api_round(api, req, &root);
    saved = root == NULL ? NULL : cJSON_GetObjectItemCaseSensitive(root, "batch");
    if (status == CANOPY_OK && saved != NULL) {
        parse_batch(saved, batch);
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_plants(canopy_api *api, int64_t batch_id, const char *prefix, canopy_plant *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "plants.list");
    if (prefix != NULL && prefix[0] != '\0') {
        cJSON_AddStringToObject(req, "prefix", prefix);
    } else {
        cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    }
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_plant);
}

int canopy_api_plant_save(canopy_api *api, canopy_plant *plant)
{
    cJSON *req;
    cJSON *root = NULL;
    cJSON *saved;
    int status;
    if (plant == NULL) {
        return CANOPY_ERR_ARG;
    }
    req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "plants.save");
    if (plant->id > 0) {
        cJSON_AddNumberToObject(req, "id", (double)plant->id);
    }
    cJSON_AddNumberToObject(req, "batch_id", (double)plant->batch_id);
    cJSON_AddStringToObject(req, "code", plant->code);
    cJSON_AddStringToObject(req, "breeder", plant->breeder);
    cJSON_AddStringToObject(req, "cultivar", plant->cultivar);
    cJSON_AddStringToObject(req, "seed_lot", plant->seed_lot);
    cJSON_AddStringToObject(req, "mother", plant->mother);
    cJSON_AddStringToObject(req, "phenotype", plant->phenotype);
    cJSON_AddStringToObject(req, "disposition", plant->disposition);
    cJSON_AddStringToObject(req, "notes", plant->notes);
    cJSON_AddNumberToObject(req, "clone_generation", plant->clone_generation);
    if (plant->origin_unix > 0) {
        cJSON_AddNumberToObject(req, "origin_unix", (double)plant->origin_unix);
    }
    status = canopy_api_round(api, req, &root);
    saved = root == NULL ? NULL : cJSON_GetObjectItemCaseSensitive(root, "plant");
    if (status == CANOPY_OK && saved != NULL) {
        parse_plant(saved, plant);
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_tasks(canopy_api *api, int64_t room_id, canopy_task *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "tasks.list");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_task);
}

int canopy_api_task_add(canopy_api *api, int64_t zone_id, const char *title, int minutes, int64_t due_unix, int64_t *id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    cJSON_AddStringToObject(req, "op", "tasks.add");
    cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    cJSON_AddStringToObject(req, "title", title == NULL ? "" : title);
    cJSON_AddNumberToObject(req, "minutes", minutes);
    if (due_unix > 0) {
        cJSON_AddNumberToObject(req, "due_unix", (double)due_unix);
    }
    status = canopy_api_round(api, req, &root);
    if (id != NULL) {
        *id = status == CANOPY_OK && root != NULL ? canopy_api_ji64(root, "id") : 0;
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_task_complete(canopy_api *api, int64_t id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "tasks.complete");
    cJSON_AddNumberToObject(req, "id", (double)id);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_mix_preview(canopy_api *api, int64_t batch_id, canopy_mix_view *view)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    cJSON *rows;
    cJSON *item;
    int status;
    int i = 0;
    if (view == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(view, 0, sizeof *view);
    cJSON_AddStringToObject(req, "op", "mix.preview");
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    status = canopy_api_round(api, req, &root);
    if (root != NULL) {
        view->week = canopy_api_jint(root, "week");
        canopy_api_jhas(root, "display_volume", &view->display_volume);
        view->metric = canopy_api_jint(root, "metric");
        snprintf(view->order_note, sizeof view->order_note, "%s", canopy_api_jstr(root, "order_note"));
        snprintf(view->conflict, sizeof view->conflict, "%s", api->message);
        rows = cJSON_GetObjectItemCaseSensitive(root, "rows");
        if (cJSON_IsArray(rows)) {
            cJSON_ArrayForEach(item, rows) {
                if (i >= CANOPY_MIX_LINES) {
                    break;
                }
                snprintf(view->lines[i].name, sizeof view->lines[i].name, "%s", canopy_api_jstr(item, "name"));
                canopy_api_jhas(item, "total_ml", &view->lines[i].total_ml);
                canopy_api_jhas(item, "ml_per_gal", &view->lines[i].ml_per_gal);
                i++;
            }
        }
        view->count = i;
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_mix_save(canopy_api *api, int64_t batch_id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "mix.save");
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_mixes(canopy_api *api, int64_t batch_id, canopy_mix_record *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "mix.list");
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_mix);
}

int canopy_api_irrigation_save(canopy_api *api, int64_t zone_id, const canopy_irrigation_entry *entry)
{
    cJSON *req;
    if (entry == NULL) {
        return CANOPY_ERR_ARG;
    }
    req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "irrigation.save");
    cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    cJSON_AddNumberToObject(req, "shots", entry->shots);
    cJSON_AddNumberToObject(req, "vol_in", entry->vol_in_display);
    if (entry->has_vol_out) {
        cJSON_AddNumberToObject(req, "vol_out", entry->vol_out_display);
    }
    if (entry->has_runoff) {
        cJSON_AddNumberToObject(req, "runoff_pct", entry->runoff_pct);
    }
    if (entry->has_in_ec) {
        cJSON_AddNumberToObject(req, "in_ec", entry->in_ec);
    }
    if (entry->has_in_ph) {
        cJSON_AddNumberToObject(req, "in_ph", entry->in_ph);
    }
    if (entry->has_out_ec) {
        cJSON_AddNumberToObject(req, "out_ec", entry->out_ec);
    }
    if (entry->has_out_ph) {
        cJSON_AddNumberToObject(req, "out_ph", entry->out_ph);
    }
    return canopy_api_round(api, req, NULL);
}

int canopy_api_irrigations(canopy_api *api, int64_t zone_id, canopy_irrigation_row *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "irrigation.list");
    cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_irr);
}

int canopy_api_harvest_save(canopy_api *api, int64_t batch_id, int has_wet, double wet_g, int has_dry, double dry_g,
                            int has_waste, double waste_g)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "harvest.save");
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    if (has_wet) {
        cJSON_AddNumberToObject(req, "wet_g", wet_g);
    }
    if (has_dry) {
        cJSON_AddNumberToObject(req, "dry_g", dry_g);
    }
    if (has_waste) {
        cJSON_AddNumberToObject(req, "waste_g", waste_g);
    }
    return canopy_api_round(api, req, NULL);
}

int canopy_api_harvests(canopy_api *api, int64_t batch_id, canopy_harvest *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "harvest.list");
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_harvest);
}

int canopy_api_scout_save(canopy_api *api, int64_t zone_id, int64_t plant_id, const char *label, int severity,
                          const char *action)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "scout.save");
    if (zone_id > 0) {
        cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    }
    if (plant_id > 0) {
        cJSON_AddNumberToObject(req, "plant_id", (double)plant_id);
    }
    cJSON_AddStringToObject(req, "label", label == NULL ? "" : label);
    cJSON_AddNumberToObject(req, "severity", severity);
    cJSON_AddStringToObject(req, "action", action == NULL ? "" : action);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_climate(canopy_api *api, int64_t room_id, canopy_climate_view *view)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    if (view == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(view, 0, sizeof *view);
    cJSON_AddStringToObject(req, "op", "climate.read");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    status = canopy_api_round(api, req, &root);
    if (root != NULL) {
        view->has_temp = canopy_api_jint(root, "has_temp");
        canopy_api_jhas(root, "temp", &view->temp);
        view->has_rh = canopy_api_jint(root, "has_rh");
        canopy_api_jhas(root, "rh", &view->rh);
        view->has_leaf = canopy_api_jint(root, "has_leaf");
        canopy_api_jhas(root, "leaf", &view->leaf);
        view->has_co2 = canopy_api_jint(root, "has_co2");
        canopy_api_jhas(root, "co2", &view->co2);
        view->has_ppfd = canopy_api_jint(root, "has_ppfd");
        canopy_api_jhas(root, "ppfd", &view->ppfd);
        view->has_vpd = canopy_api_jint(root, "has_vpd");
        canopy_api_jhas(root, "vpd", &view->vpd);
        view->out_of_band = canopy_api_jint(root, "out_of_band");
        view->week = canopy_api_jint(root, "week");
        view->metric = canopy_api_jint(root, "metric");
        snprintf(view->text, sizeof view->text, "%s", canopy_api_jstr(root, "text"));
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_climate_log(canopy_api *api, int64_t room_id, int64_t zone_id, int role, double display_value)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "climate.log");
    cJSON_AddNumberToObject(req, "room_id", (double)room_id);
    if (zone_id > 0) {
        cJSON_AddNumberToObject(req, "zone_id", (double)zone_id);
    }
    cJSON_AddNumberToObject(req, "role", role);
    cJSON_AddNumberToObject(req, "value", display_value);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_packages(canopy_api *api, canopy_package *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "packages.list");
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_package);
}

int canopy_api_cost(canopy_api *api, int64_t batch_id, canopy_cost_view *view)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    if (view == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(view, 0, sizeof *view);
    cJSON_AddStringToObject(req, "op", "cost.read");
    cJSON_AddNumberToObject(req, "batch_id", (double)batch_id);
    status = canopy_api_round(api, req, &root);
    if (root != NULL) {
        snprintf(view->text, sizeof view->text, "%s", canopy_api_jstr(root, "text"));
        view->has_cost = canopy_api_jint(root, "has_cost");
        view->blank = canopy_api_jint(root, "blank");
        canopy_api_jhas(root, "amount", &view->amount);
        view->has_dry = canopy_api_jint(root, "has_dry");
        canopy_api_jhas(root, "dry_g", &view->dry_g);
        view->has_per_plant = canopy_api_jint(root, "has_per_plant");
        canopy_api_jhas(root, "g_per_plant", &view->g_per_plant);
        view->has_per_ft2 = canopy_api_jint(root, "has_per_ft2");
        canopy_api_jhas(root, "g_per_ft2", &view->g_per_ft2);
        view->has_per_watt = canopy_api_jint(root, "has_per_watt");
        canopy_api_jhas(root, "g_per_watt", &view->g_per_watt);
        view->week = canopy_api_jint(root, "week");
    }
    cJSON_Delete(root);
    return status;
}

int canopy_api_units(canopy_api *api, int unit_metric)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "units.set");
    cJSON_AddNumberToObject(req, "unit_metric", unit_metric);
    status = canopy_api_round(api, req, NULL);
    if (status == CANOPY_OK) {
        api->unit_metric = unit_metric ? 1 : 0;
    }
    return status;
}

int canopy_api_operators(canopy_api *api, canopy_operator *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "operators.list");
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_operator);
}

int canopy_api_operator_add(canopy_api *api, const char *name, const char *pin, int role)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "operators.add");
    cJSON_AddStringToObject(req, "name", name == NULL ? "" : name);
    cJSON_AddStringToObject(req, "pin", pin == NULL ? "" : pin);
    cJSON_AddNumberToObject(req, "role", role);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_operator_pin(canopy_api *api, int64_t id, const char *pin)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "operators.pin");
    cJSON_AddNumberToObject(req, "id", (double)id);
    cJSON_AddStringToObject(req, "pin", pin == NULL ? "" : pin);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_alert_ack(canopy_api *api, int64_t id)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "alerts.ack");
    cJSON_AddNumberToObject(req, "id", (double)id);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_entities(canopy_api *api, canopy_entity *out, int cap, int *count)
{
    cJSON *req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "entities.list");
    return canopy_api_list(api, req, out, (int)sizeof *out, cap, count, parse_entity);
}

int canopy_api_entity_map(canopy_api *api, const canopy_entity *entity)
{
    cJSON *req;
    if (entity == NULL) {
        return CANOPY_ERR_ARG;
    }
    req = cJSON_CreateObject();
    cJSON_AddStringToObject(req, "op", "entities.map");
    cJSON_AddStringToObject(req, "entity_id", entity->entity_id);
    cJSON_AddNumberToObject(req, "role", entity->role);
    cJSON_AddNumberToObject(req, "room_id", (double)entity->room_id);
    cJSON_AddNumberToObject(req, "zone_id", (double)entity->zone_id);
    cJSON_AddNumberToObject(req, "writable", entity->writable);
    cJSON_AddNumberToObject(req, "ec_kind", entity->ec_kind);
    return canopy_api_round(api, req, NULL);
}

int canopy_api_arm(canopy_api *api, const char *pin)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "command.arm");
    cJSON_AddStringToObject(req, "pin", pin == NULL ? "" : pin);
    status = canopy_api_round(api, req, NULL);
    api->armed = status == CANOPY_OK;
    return status;
}

int canopy_api_command(canopy_api *api, const char *entity_id, const char *domain, const char *service, const char *value)
{
    cJSON *req = cJSON_CreateObject();
    int status;
    cJSON_AddStringToObject(req, "op", "command.commit");
    cJSON_AddStringToObject(req, "entity_id", entity_id == NULL ? "" : entity_id);
    cJSON_AddStringToObject(req, "domain", domain == NULL ? "" : domain);
    cJSON_AddStringToObject(req, "service", service == NULL ? "" : service);
    cJSON_AddStringToObject(req, "value", value == NULL ? "" : value);
    status = canopy_api_round(api, req, NULL);
    api->armed = 0;
    return status;
}

int canopy_api_backup(canopy_api *api, char *path, int cap)
{
    cJSON *req = cJSON_CreateObject();
    cJSON *root = NULL;
    int status;
    cJSON_AddStringToObject(req, "op", "backup.create");
    status = canopy_api_round(api, req, &root);
    if (path != NULL && cap > 0) {
        path[0] = '\0';
        if (status == CANOPY_OK && root != NULL) {
            snprintf(path, (size_t)cap, "%s", canopy_api_jstr(root, "path"));
        }
    }
    cJSON_Delete(root);
    return status;
}
