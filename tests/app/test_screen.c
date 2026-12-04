#include "support.h"

#include "canopy/gh_week.h"
#include "canopy/protocol.h"
#include "canopy/role.h"
#include "cJSON.h"
#include "fake_clock.h"
#include "fake_store.h"

#include <stdio.h>

typedef struct rig {
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    canopy_sessions sessions;
    char token[80];
    int64_t self_id;
} rig;

static int call(rig *r, const char *request, char *response, int cap)
{
    return canopy_host_dispatch(&r->store, &r->clock, NULL, &r->sessions, request, response, cap);
}

static int status_of(const char *response)
{
    cJSON *obj = cJSON_Parse(response);
    cJSON *item;
    int status;
    if (obj == NULL) {
        return -1;
    }
    item = cJSON_GetObjectItemCaseSensitive(obj, "status");
    status = item != NULL && cJSON_IsNumber(item) ? (int)cJSON_GetNumberValue(item) : -1;
    cJSON_Delete(obj);
    return status;
}

static void boot(rig *r)
{
    char response[2048];
    cJSON *obj;
    memset(r, 0, sizeof *r);
    fake_store_init(&r->memory);
    fake_store_bind(&r->memory, &r->store);
    r->clock_ctx.ms = 1700000000000LL;
    fake_clock_bind(&r->clock, &r->clock_ctx);
    EXPECT_EQ(call(r, "{\"op\":\"login\",\"name\":\"Ada\",\"pin\":\"123456\",\"pin_again\":\"123456\"}", response,
                   (int)sizeof response),
              CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    obj = cJSON_Parse(response);
    EXPECT(obj != NULL);
    if (obj != NULL) {
        const char *token = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, "token"));
        cJSON *id = cJSON_GetObjectItemCaseSensitive(obj, "id");
        EXPECT(token != NULL);
        if (token != NULL) {
            snprintf(r->token, sizeof r->token, "%s", token);
        }
        r->self_id = id != NULL && cJSON_IsNumber(id) ? (int64_t)cJSON_GetNumberValue(id) : 0;
        cJSON_Delete(obj);
    }
    EXPECT(r->self_id > 0);
}

static canopy_session *slot_of(rig *r)
{
    int i;
    for (i = 0; i < CANOPY_SESSIONS; i++) {
        if (r->sessions.slot[i].used && strcmp(r->sessions.slot[i].token, r->token) == 0) {
            return &r->sessions.slot[i];
        }
    }
    return NULL;
}

static int row_count(const char *response)
{
    cJSON *obj = cJSON_Parse(response);
    cJSON *rows;
    int n = -1;
    if (obj == NULL) {
        return -1;
    }
    rows = cJSON_GetObjectItemCaseSensitive(obj, "rows");
    if (cJSON_IsArray(rows)) {
        n = cJSON_GetArraySize(rows);
    }
    cJSON_Delete(obj);
    return n;
}

static int json_int(const char *response, const char *key)
{
    cJSON *obj = cJSON_Parse(response);
    cJSON *item;
    int value = -1;
    if (obj == NULL) {
        return -1;
    }
    item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (item != NULL && cJSON_IsNumber(item)) {
        value = (int)cJSON_GetNumberValue(item);
    }
    cJSON_Delete(obj);
    return value;
}

static int rows_have(const char *response, const char *key, const char *text)
{
    cJSON *obj = cJSON_Parse(response);
    cJSON *rows;
    cJSON *item;
    int found = 0;
    if (obj == NULL) {
        return 0;
    }
    rows = cJSON_GetObjectItemCaseSensitive(obj, "rows");
    if (cJSON_IsArray(rows)) {
        cJSON_ArrayForEach(item, rows) {
            const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, key));
            if (value != NULL && strcmp(value, text) == 0) {
                found = 1;
            }
        }
    }
    cJSON_Delete(obj);
    return found;
}

static void test_rates(void)
{
    rig r;
    char response[2048];
    char request[512];
    canopy_session *slot;
    boot(&r);
    snprintf(request, sizeof request, "{\"op\":\"rates.set\",\"token\":\"%s\",\"hourly_rate\":-1}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_ARG);
    EXPECT_EQ(r.memory.operators[0].has_hourly, 0);
    snprintf(request, sizeof request, "{\"op\":\"rates.set\",\"token\":\"%s\",\"hourly_rate\":30,\"kwh_rate\":0.2}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    slot = slot_of(&r);
    EXPECT(slot != NULL);
    EXPECT_EQ(slot->op.has_hourly, 1);
    EXPECT_NEAR(slot->op.hourly_rate, 30.0, 1e-9);
    EXPECT_EQ(slot->op.has_kwh, 1);
    EXPECT_NEAR(slot->op.kwh_rate, 0.2, 1e-9);
    EXPECT_EQ(r.memory.operators[0].has_hourly, 1);
    EXPECT_NEAR(r.memory.operators[0].kwh_rate, 0.2, 1e-9);
    snprintf(request, sizeof request, "{\"op\":\"rates.set\",\"token\":\"%s\",\"kwh_rate\":0.15}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(r.memory.operators[0].has_hourly, 0);
    EXPECT_NEAR(r.memory.operators[0].hourly_rate, 0.0, 1e-9);
    EXPECT_EQ(r.memory.operators[0].has_kwh, 1);
    EXPECT_NEAR(r.memory.operators[0].kwh_rate, 0.15, 1e-9);
    slot = slot_of(&r);
    EXPECT_EQ(slot->op.has_hourly, 0);
    EXPECT_EQ(slot->op.has_kwh, 1);
    snprintf(request, sizeof request, "{\"op\":\"rates.set\",\"token\":\"%s\",\"hourly_rate\":12}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(r.memory.operators[0].has_hourly, 1);
    EXPECT_NEAR(r.memory.operators[0].hourly_rate, 12.0, 1e-9);
    EXPECT_EQ(r.memory.operators[0].has_kwh, 0);
    EXPECT_NEAR(r.memory.operators[0].kwh_rate, 0.0, 1e-9);
    EXPECT_EQ(slot_of(&r)->op.has_kwh, 0);
}

static void test_pin_and_role(void)
{
    rig r;
    char response[2048];
    char request[640];
    int fails = 0;
    int64_t until = 0;
    boot(&r);
    EXPECT_EQ(r.store.login_guard_set(r.store.ctx, "Ada", 4, 0), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"operators.pin\",\"token\":\"%s\",\"id\":%lld,\"pin\":\"111111\"}", r.token,
             (long long)r.self_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"command.arm\",\"token\":\"%s\",\"pin\":\"123456\"}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_DENIED);
    snprintf(request, sizeof request, "{\"op\":\"command.arm\",\"token\":\"%s\",\"pin\":\"111111\"}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(r.store.login_guard_get(r.store.ctx, "Ada", &fails, &until), CANOPY_OK);
    EXPECT_EQ(fails, 4);
    EXPECT_EQ(until, 0);
    snprintf(request, sizeof request,
             "{\"op\":\"operators.add\",\"token\":\"%s\",\"name\":\"Bea\",\"pin\":\"654321\",\"role\":3}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"operators.role\",\"token\":\"%s\",\"id\":%lld,\"role\":2}", r.token,
             (long long)r.self_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(slot_of(&r)->op.role, CANOPY_ROLE_GROWER);
    EXPECT_EQ(r.memory.operators[0].role, CANOPY_ROLE_GROWER);
    snprintf(request, sizeof request, "{\"op\":\"command.arm\",\"token\":\"%s\",\"pin\":\"111111\"}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_DENIED);
    snprintf(request, sizeof request, "{\"op\":\"operators.list\",\"token\":\"%s\"}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_DENIED);
}

static void test_packages(void)
{
    rig r;
    char response[4096];
    char request[512];
    boot(&r);
    snprintf(request, sizeof request, "{\"op\":\"packages.save\",\"token\":\"%s\",\"name\":\"micro\",\"size_ml\":1000}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_ARG);
    snprintf(request, sizeof request,
             "{\"op\":\"packages.save\",\"token\":\"%s\",\"name\":\"micro\",\"size_ml\":1000,\"remaining_ml\":-1}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_ARG);
    snprintf(request, sizeof request,
             "{\"op\":\"packages.save\",\"token\":\"%s\",\"name\":\"micro\",\"size_ml\":1000,\"remaining_ml\":1001}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_ARG);
    snprintf(request, sizeof request,
             "{\"op\":\"packages.save\",\"token\":\"%s\",\"name\":\"micro\",\"size_ml\":1000,\"remaining_ml\":250}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_NEAR(r.memory.packages[0].remaining_ml, 250.0, 1e-9);
    snprintf(request, sizeof request,
             "{\"op\":\"packages.save\",\"token\":\"%s\",\"name\":\"micro\",\"size_ml\":1000,\"remaining_ml\":80}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(r.memory.package_n, 1);
    EXPECT_NEAR(r.memory.packages[0].remaining_ml, 80.0, 1e-9);
}

static void test_alerts_and_state(void)
{
    rig r;
    char response[8192];
    char request[256];
    canopy_entity entity;
    canopy_sample sample;
    int64_t room_a = 0;
    int64_t room_b = 0;
    int64_t id_a = 0;
    int64_t id_b = 0;
    int64_t id_zero = 0;
    int64_t bare = 0;
    int64_t ignored = 0;
    int i;
    boot(&r);
    EXPECT_EQ(r.store.room_insert(r.store.ctx, "Flower", 0, 0, &room_a), CANOPY_OK);
    EXPECT_EQ(r.store.room_insert(r.store.ctx, "Veg", 0, 0, &room_b), CANOPY_OK);
    memset(&entity, 0, sizeof entity);
    snprintf(entity.entity_id, sizeof entity.entity_id, "sensor.flower");
    entity.room_id = room_a;
    EXPECT_EQ(r.store.entity_upsert(r.store.ctx, &entity, &id_a), CANOPY_OK);
    snprintf(entity.entity_id, sizeof entity.entity_id, "sensor.veg");
    entity.room_id = room_b;
    EXPECT_EQ(r.store.entity_upsert(r.store.ctx, &entity, &id_b), CANOPY_OK);
    snprintf(entity.entity_id, sizeof entity.entity_id, "sensor.loose");
    entity.room_id = 0;
    EXPECT_EQ(r.store.entity_upsert(r.store.ctx, &entity, &id_zero), CANOPY_OK);
    EXPECT_EQ(r.store.alert_insert(r.store.ctx, id_a, 10, "flower-hot", &ignored), CANOPY_OK);
    EXPECT_EQ(r.store.alert_insert(r.store.ctx, id_b, 20, "veg-hot", &ignored), CANOPY_OK);
    EXPECT_EQ(r.store.alert_insert(r.store.ctx, id_zero, 30, "loose-hot", &ignored), CANOPY_OK);
    EXPECT_EQ(r.store.alert_insert(r.store.ctx, 0, 40, "bare-hot", &bare), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"alerts.list\",\"token\":\"%s\"}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(row_count(response), 4);
    EXPECT_EQ(json_int(response, "truncated"), 0);
    snprintf(request, sizeof request, "{\"op\":\"alerts.list\",\"token\":\"%s\",\"room_id\":%lld}", r.token, (long long)room_a);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(row_count(response), 1);
    EXPECT(rows_have(response, "message", "flower-hot"));
    EXPECT(!rows_have(response, "message", "veg-hot"));
    EXPECT(!rows_have(response, "message", "loose-hot"));
    EXPECT(!rows_have(response, "message", "bare-hot"));
    for (i = 0; i < 33; i++) {
        char message[16];
        snprintf(message, sizeof message, "cap-%02d", i);
        EXPECT_EQ(r.store.alert_insert(r.store.ctx, id_a, 1000 + i, message, &ignored), CANOPY_OK);
    }
    snprintf(request, sizeof request, "{\"op\":\"alerts.list\",\"token\":\"%s\",\"room_id\":%lld}", r.token, (long long)room_a);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(row_count(response), 32);
    EXPECT_EQ(json_int(response, "truncated"), 1);
    EXPECT(rows_have(response, "message", "flower-hot"));
    EXPECT(!rows_have(response, "message", "cap-32"));
    (void)bare;

    memset(&sample, 0, sizeof sample);
    sample.entity_row = id_a;
    sample.gap = 1;
    EXPECT_EQ(r.store.sample_insert(r.store.ctx, &sample, &ignored), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"entities.state\",\"token\":\"%s\",\"id\":%lld}", r.token, (long long)id_a);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "\"state\":\"unavailable\"") != NULL);
    sample.entity_row = id_b;
    sample.gap = 0;
    sample.state_text[0] = '\0';
    EXPECT_EQ(r.store.sample_insert(r.store.ctx, &sample, &ignored), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"entities.state\",\"token\":\"%s\",\"id\":%lld}", r.token, (long long)id_b);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "\"state\":\"no reading\"") != NULL);
    snprintf(request, sizeof request, "{\"op\":\"entities.state\",\"token\":\"%s\",\"id\":%lld}", r.token, (long long)id_zero);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "\"state\":\"no reading\"") != NULL);
    sample.entity_row = id_zero;
    snprintf(sample.state_text, sizeof sample.state_text, "on");
    EXPECT_EQ(r.store.sample_insert(r.store.ctx, &sample, &ignored), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"entities.state\",\"token\":\"%s\",\"id\":%lld}", r.token, (long long)id_zero);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "\"state\":\"on\"") != NULL);
}

static void test_scout_and_cost(void)
{
    rig r;
    char response[4096];
    char request[640];
    canopy_batch batch;
    canopy_mix_record mix;
    canopy_task task;
    canopy_scout note;
    int64_t room_id = 0;
    int64_t zone_id = 0;
    int64_t batch_id = 0;
    int64_t ignored = 0;
    boot(&r);
    EXPECT_EQ(r.store.room_insert(r.store.ctx, "Flower", 0, 0, &room_id), CANOPY_OK);
    EXPECT_EQ(r.store.zone_insert(r.store.ctx, room_id, "Main", 10.0, 1, 1000.0, 1, &zone_id), CANOPY_OK);
    memset(&note, 0, sizeof note);
    note.zone_id = zone_id;
    note.plant_id = 0;
    snprintf(note.label, sizeof note.label, "zone-note");
    EXPECT_EQ(r.store.scout_insert(r.store.ctx, &note, &ignored), CANOPY_OK);
    note.plant_id = 9;
    snprintf(note.label, sizeof note.label, "plant-note");
    EXPECT_EQ(r.store.scout_insert(r.store.ctx, &note, &ignored), CANOPY_OK);
    note.zone_id = zone_id + 1;
    note.plant_id = 0;
    snprintf(note.label, sizeof note.label, "other-zone");
    EXPECT_EQ(r.store.scout_insert(r.store.ctx, &note, &ignored), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"scout.list\",\"token\":\"%s\",\"zone_id\":%lld,\"zone_only\":1}", r.token,
             (long long)zone_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(row_count(response), 1);
    EXPECT(rows_have(response, "label", "zone-note"));
    snprintf(request, sizeof request, "{\"op\":\"scout.list\",\"token\":\"%s\",\"zone_id\":%lld,\"plant_id\":9,\"zone_only\":0}",
             r.token, (long long)zone_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(row_count(response), 1);
    EXPECT(rows_have(response, "label", "plant-note"));

    canopy_batch_clear(&batch);
    batch.zone_id = zone_id;
    batch.recipe_source = CANOPY_GH_SOURCE_PDF;
    batch.strength = CANOPY_GH_LIGHT;
    batch.week_count = 13;
    batch.days_per_week = 7;
    batch.start_unix = 1700000000LL - 86400;
    snprintf(batch.name, sizeof batch.name, "Run");
    EXPECT_EQ(r.store.batch_insert(r.store.ctx, &batch, &batch_id), CANOPY_OK);
    memset(&mix, 0, sizeof mix);
    mix.batch_id = batch_id;
    mix.has_cost = 1;
    mix.cost = 4.25;
    EXPECT_EQ(r.store.mix_insert(r.store.ctx, &mix, &ignored), CANOPY_OK);
    memset(&task, 0, sizeof task);
    task.zone_id = zone_id;
    task.minutes = 30;
    task.done = 1;
    snprintf(task.title, sizeof task.title, "Water");
    EXPECT_EQ(r.store.task_insert(r.store.ctx, &task, &ignored), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"rates.set\",\"token\":\"%s\",\"hourly_rate\":30,\"kwh_rate\":0.2}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"cost.read\",\"token\":\"%s\",\"batch_id\":%lld}", r.token, (long long)batch_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT(strstr(response, "Nutrients $4.25") != NULL);
    EXPECT(strstr(response, "Labor $15.00") != NULL);
    EXPECT(strstr(response, "Energy $3.60") != NULL);
    EXPECT(strstr(response, "Cost $22.85.") != NULL);
    snprintf(request, sizeof request, "{\"op\":\"rates.set\",\"token\":\"%s\",\"hourly_rate\":30}", r.token);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"cost.read\",\"token\":\"%s\",\"batch_id\":%lld}", r.token, (long long)batch_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "Nutrients $4.25") != NULL);
    EXPECT(strstr(response, "Labor $15.00") != NULL);
    EXPECT(strstr(response, "Energy ") == NULL);
    EXPECT(strstr(response, "Cost $19.25.") != NULL);
    mix.cost = -1;
    EXPECT_EQ(r.store.mix_insert(r.store.ctx, &mix, &ignored), CANOPY_OK);
    snprintf(request, sizeof request, "{\"op\":\"cost.read\",\"token\":\"%s\",\"batch_id\":%lld}", r.token, (long long)batch_id);
    EXPECT_EQ(call(&r, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "Cost stays blank until every used price is set.") != NULL);
}

int main(void)
{
    test_rates();
    test_pin_and_role();
    test_packages();
    test_alerts_and_state();
    test_scout_and_cost();
    FINISH();
}
