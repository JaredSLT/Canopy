#include "support.h"

#include "fake_transport.h"

#include "canopy/notify_policy.h"

static void target_ok(canopy_notify_target *target)
{
    memset(target, 0, sizeof(*target));
    target->enabled = 1;
    snprintf(target->domain, sizeof target->domain, "notify");
    snprintf(target->service, sizeof target->service, "mobile_app_phone");
    snprintf(target->entity_id, sizeof target->entity_id, "notify.mobile_app_phone");
}

static void expect_quiet(const canopy_notify_target *target)
{
    fake_transport fake;
    canopy_transport transport;

    fake_transport_init(&fake);
    fake_transport_bind(&transport, &fake);
    EXPECT_EQ(canopy_notify_policy(&transport, target, "sensor.temp out of band"), CANOPY_OK);
    EXPECT_EQ(fake.calls, 0);
}

static void test_quiet(void)
{
    canopy_notify_target target;

    target_ok(&target);
    target.enabled = 0;
    expect_quiet(&target);

    target_ok(&target);
    target.domain[0] = '\0';
    expect_quiet(&target);

    target_ok(&target);
    target.service[0] = '\0';
    expect_quiet(&target);
}

static void test_send(void)
{
    fake_transport fake;
    canopy_transport transport;
    canopy_notify_target target;
    const char *message = "sensor.temp out of band";

    fake_transport_init(&fake);
    fake_transport_bind(&transport, &fake);
    target_ok(&target);
    EXPECT_EQ(canopy_notify_policy(&transport, &target, message), CANOPY_OK);
    EXPECT_EQ(fake.calls, 1);
    EXPECT(strcmp(fake.method[0], "POST") == 0);
    EXPECT(strcmp(fake.path[0], "/api/services/notify/mobile_app_phone") == 0);
    EXPECT(strstr(fake.body[0], "notify.mobile_app_phone") != NULL);
    EXPECT(strstr(fake.body[0], message) != NULL);
}

static void test_null_transport(void)
{
    canopy_notify_target target;

    target_ok(&target);
    EXPECT_EQ(canopy_notify_policy(NULL, &target, "sensor.temp out of band"), CANOPY_ERR_ARG);
}

int main(void)
{
    test_quiet();
    test_send();
    test_null_transport();
    FINISH();
}
