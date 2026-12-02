#include "support.h"

#include "fake_clock.h"
#include "fake_transport.h"

#include "canopy/poll_once.h"

#define POLL_SAMPLE_CAP 8

typedef struct poll_mem {
    canopy_sample samples[POLL_SAMPLE_CAP];
    int sample_n;
    int alert_n;
    char message[160];
    int64_t alert_ms;
    int numeric_zero;
} poll_mem;

typedef struct poll_rig {
    poll_mem mem;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    fake_transport fake;
    canopy_transport transport;
} poll_rig;

static int mem_sample(void *ctx, const canopy_sample *in, int64_t *id)
{
    poll_mem *mem = ctx;

    if (in == NULL || mem->sample_n >= POLL_SAMPLE_CAP) {
        return CANOPY_ERR_RANGE;
    }
    mem->samples[mem->sample_n++] = *in;
    if (in->has_value && in->value == 0.0) {
        mem->numeric_zero = 1;
    }
    if (id != NULL) {
        *id = mem->sample_n;
    }
    return CANOPY_OK;
}

static int mem_alert(void *ctx, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id)
{
    poll_mem *mem = ctx;

    (void)entity_row;
    mem->alert_n++;
    mem->alert_ms = unix_ms;
    snprintf(mem->message, sizeof mem->message, "%s", message == NULL ? "" : message);
    if (id != NULL) {
        *id = mem->alert_n;
    }
    return CANOPY_OK;
}

static void rig_boot(poll_rig *rig)
{
    memset(rig, 0, sizeof(*rig));
    rig->clock_ctx.ms = 1000;
    fake_clock_bind(&rig->clock, &rig->clock_ctx);
    fake_transport_init(&rig->fake);
    fake_transport_bind(&rig->transport, &rig->fake);
    rig->store.ctx = &rig->mem;
    rig->store.sample_insert = mem_sample;
    rig->store.alert_insert = mem_alert;
}

static void script_one(poll_rig *rig, int http, int status, const char *body)
{
    fake_transport_init(&rig->fake);
    rig->fake.script_count = 1;
    rig->fake.script_http[0] = http;
    rig->fake.script_status[0] = status;
    if (body != NULL) {
        snprintf(rig->fake.script_body[0], sizeof rig->fake.script_body[0], "%s", body);
    }
}

static void fill_target(canopy_poll_target *target, int has_band)
{
    memset(target, 0, sizeof(*target));
    target->entity_row = 7;
    target->room_id = 3;
    target->zone_id = 4;
    target->has_band = has_band;
    target->band_lo = 70.0;
    target->band_hi = 80.0;
    snprintf(target->entity_id, sizeof target->entity_id, "sensor.temp");
}

static const canopy_sample *last_sample(const poll_mem *mem)
{
    if (mem->sample_n <= 0) {
        return NULL;
    }
    return &mem->samples[mem->sample_n - 1];
}

static void expect_get_only(const fake_transport *fake, const char *path)
{
    int i;

    EXPECT(fake->calls > 0);
    for (i = 0; i < fake->calls && i < FAKE_TRANSPORT_MAX; i++) {
        EXPECT(strcmp(fake->method[i], "GET") == 0);
        EXPECT(strcmp(fake->path[i], path) == 0);
        EXPECT(strchr(fake->path[i], '%') == NULL);
        EXPECT(strstr(fake->path[i], "/api/services") == NULL);
    }
}

static void test_unavailable(void)
{
    poll_rig rig;
    canopy_poll_target target;
    const canopy_sample *sample;

    rig_boot(&rig);
    fill_target(&target, 0);
    script_one(&rig, 200, CANOPY_OK, "{\"entity_id\":\"sensor.temp\",\"state\":\"unavailable\"}");
    EXPECT_EQ(canopy_poll_once(&rig.transport, &rig.clock, &rig.store, &target, 1, NULL, NULL), CANOPY_OK);
    EXPECT_EQ(rig.mem.sample_n, 1);
    EXPECT_EQ(rig.mem.alert_n, 0);
    EXPECT_EQ(rig.mem.numeric_zero, 0);
    sample = last_sample(&rig.mem);
    EXPECT(sample != NULL);
    EXPECT_EQ(sample->gap, 1);
    EXPECT_EQ(sample->has_value, 0);
    EXPECT_EQ(sample->unix_ms, 1000);
    EXPECT_EQ(sample->entity_row, 7);
    EXPECT(strcmp(sample->state_text, "unavailable") == 0);
    expect_get_only(&rig.fake, "/api/states/sensor.temp");
}

static void test_real_zero(void)
{
    poll_rig rig;
    canopy_poll_target target;
    const canopy_sample *sample;

    rig_boot(&rig);
    fill_target(&target, 0);
    script_one(&rig, 200, CANOPY_OK, "{\"state\":\"0\"}");
    EXPECT_EQ(canopy_poll_once(&rig.transport, &rig.clock, &rig.store, &target, 1, NULL, NULL), CANOPY_OK);
    sample = last_sample(&rig.mem);
    EXPECT(sample != NULL);
    EXPECT_EQ(sample->gap, 0);
    EXPECT_EQ(sample->has_value, 1);
    EXPECT_NEAR(sample->value, 0.0, 1e-12);
    EXPECT_EQ(rig.mem.numeric_zero, 1);
    EXPECT_EQ(rig.mem.alert_n, 0);
    expect_get_only(&rig.fake, "/api/states/sensor.temp");
}

static void test_out_of_band(void)
{
    poll_rig rig;
    canopy_poll_target target;
    canopy_alert_track track;
    canopy_notify_target note;
    const canopy_sample *sample;
    int i;
    int posts = 0;

    rig_boot(&rig);
    fill_target(&target, 1);
    memset(&track, 0, sizeof track);
    memset(&note, 0, sizeof note);
    note.enabled = 1;
    snprintf(note.domain, sizeof note.domain, "notify");
    snprintf(note.service, sizeof note.service, "mobile_app_phone");
    snprintf(note.entity_id, sizeof note.entity_id, "notify.mobile_app_phone");
    script_one(&rig, 200, CANOPY_OK, "{\"state\":\"10\"}");

    for (i = 0; i < 3; i++) {
        EXPECT_EQ(canopy_poll_once(&rig.transport, &rig.clock, &rig.store, &target, 1, &track, &note), CANOPY_OK);
    }

    EXPECT_EQ(rig.mem.sample_n, 3);
    EXPECT_EQ(rig.mem.alert_n, 1);
    EXPECT(strcmp(rig.mem.message, "sensor.temp out of band") == 0);
    EXPECT_EQ(rig.mem.alert_ms, 1000);
    EXPECT_EQ(rig.fake.calls, 4);
    sample = last_sample(&rig.mem);
    EXPECT(sample != NULL);
    EXPECT_EQ(sample->gap, 0);
    EXPECT_EQ(sample->has_value, 1);
    EXPECT_NEAR(sample->value, 10.0, 1e-9);
    EXPECT_EQ(sample->unix_ms, 1000);

    for (i = 0; i < rig.fake.calls; i++) {
        if (strcmp(rig.fake.method[i], "POST") == 0) {
            posts++;
            EXPECT(strcmp(rig.fake.path[i], "/api/services/notify/mobile_app_phone") == 0);
            EXPECT(strstr(rig.fake.path[i], "/api/states") == NULL);
            EXPECT(strstr(rig.fake.body[i], "notify.mobile_app_phone") != NULL);
            EXPECT(strstr(rig.fake.body[i], "sensor.temp out of band") != NULL);
        } else {
            EXPECT(strcmp(rig.fake.method[i], "GET") == 0);
            EXPECT(strcmp(rig.fake.path[i], "/api/states/sensor.temp") == 0);
            EXPECT(strchr(rig.fake.path[i], '%') == NULL);
        }
    }
    EXPECT_EQ(posts, 1);
}

static void test_http_gap(void)
{
    poll_rig rig;
    canopy_poll_target target;
    const canopy_sample *sample;

    rig_boot(&rig);
    fill_target(&target, 1);
    script_one(&rig, 404, CANOPY_OK, "{\"state\":\"0\"}");
    EXPECT_EQ(canopy_poll_once(&rig.transport, &rig.clock, &rig.store, &target, 1, NULL, NULL), CANOPY_OK);
    sample = last_sample(&rig.mem);
    EXPECT(sample != NULL);
    EXPECT_EQ(sample->gap, 1);
    EXPECT_EQ(sample->has_value, 0);
    EXPECT_EQ(rig.mem.numeric_zero, 0);
    EXPECT_EQ(rig.mem.alert_n, 0);
    expect_get_only(&rig.fake, "/api/states/sensor.temp");

    rig_boot(&rig);
    fill_target(&target, 1);
    script_one(&rig, 0, CANOPY_ERR_IO, "{\"state\":\"0\"}");
    EXPECT_EQ(canopy_poll_once(&rig.transport, &rig.clock, &rig.store, &target, 1, NULL, NULL), CANOPY_OK);
    sample = last_sample(&rig.mem);
    EXPECT(sample != NULL);
    EXPECT_EQ(sample->gap, 1);
    EXPECT_EQ(sample->has_value, 0);
    EXPECT_EQ(rig.mem.numeric_zero, 0);
    EXPECT_EQ(rig.mem.alert_n, 0);
    expect_get_only(&rig.fake, "/api/states/sensor.temp");
}

int main(void)
{
    test_unavailable();
    test_real_zero();
    test_out_of_band();
    test_http_gap();
    FINISH();
}
