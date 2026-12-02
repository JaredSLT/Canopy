#include "support.h"

#include "fake_transport.h"

#include "canopy/command_policy.h"
#include "canopy/role.h"

static void arm_ok(canopy_arm *arm)
{
    memset(arm, 0, sizeof(*arm));
    arm->armed = 1;
    arm->role = CANOPY_ROLE_COMMANDER;
    snprintf(arm->operator_name, sizeof arm->operator_name, "Ada");
}

static void req_ok(canopy_command_request *req)
{
    memset(req, 0, sizeof(*req));
    req->mapped = 1;
    req->known_http_status = 200;
    snprintf(req->entity_id, sizeof req->entity_id, "number.room_temp");
    snprintf(req->state, sizeof req->state, "72");
    snprintf(req->domain, sizeof req->domain, "number");
    snprintf(req->service, sizeof req->service, "set_value");
    snprintf(req->value, sizeof req->value, "70");
}

static void expect_silent(const canopy_arm *arm, const canopy_command_request *req, int want)
{
    fake_transport fake;
    canopy_transport transport;
    canopy_command_result result;

    fake_transport_init(&fake);
    fake_transport_bind(&transport, &fake);
    memset(&result, 0x5a, sizeof result);
    EXPECT_EQ(canopy_command_commit(arm, req, &transport, &result), want);
    EXPECT_EQ(fake.calls, 0);
    EXPECT_EQ(result.called, 0);
}

static void test_refuses(void)
{
    canopy_arm arm;
    canopy_command_request req;

    arm_ok(&arm);
    req_ok(&req);
    expect_silent(NULL, &req, CANOPY_ERR_ARG);

    arm_ok(&arm);
    arm.armed = 0;
    expect_silent(&arm, &req, CANOPY_ERR_DENIED);

    arm_ok(&arm);
    arm.role = CANOPY_ROLE_GROWER;
    expect_silent(&arm, &req, CANOPY_ERR_DENIED);

    arm_ok(&arm);
    arm.role = CANOPY_ROLE_VIEWER;
    expect_silent(&arm, &req, CANOPY_ERR_DENIED);

    arm_ok(&arm);
    req_ok(&req);
    req.mapped = 0;
    expect_silent(&arm, &req, CANOPY_ERR_NOT_FOUND);

    req_ok(&req);
    req.entity_id[0] = '\0';
    expect_silent(&arm, &req, CANOPY_ERR_NOT_FOUND);

    req_ok(&req);
    snprintf(req.state, sizeof req.state, "unavailable");
    expect_silent(&arm, &req, CANOPY_ERR_STATE);

    req_ok(&req);
    snprintf(req.state, sizeof req.state, "UNKNOWN");
    expect_silent(&arm, &req, CANOPY_ERR_STATE);

    req_ok(&req);
    snprintf(req.state, sizeof req.state, "UnAvailable");
    expect_silent(&arm, &req, CANOPY_ERR_STATE);

    req_ok(&req);
    req.known_http_status = 404;
    expect_silent(&arm, &req, CANOPY_ERR_NOT_FOUND);

    req_ok(&req);
    snprintf(req.domain, sizeof req.domain, "climate");
    snprintf(req.service, sizeof req.service, "turn_on");
    expect_silent(&arm, &req, CANOPY_ERR_DENIED);

    req_ok(&req);
    req.value[0] = '\0';
    expect_silent(&arm, &req, CANOPY_ERR_ARG);
}

static void test_live(void)
{
    fake_transport fake;
    canopy_transport transport;
    canopy_arm arm;
    canopy_command_request req;
    canopy_command_result result;

    fake_transport_init(&fake);
    fake.script_count = 1;
    fake.script_http[0] = 200;
    fake.script_status[0] = CANOPY_OK;
    fake_transport_bind(&transport, &fake);
    arm_ok(&arm);
    req_ok(&req);
    EXPECT_EQ(canopy_command_commit(&arm, &req, &transport, &result), CANOPY_OK);
    EXPECT_EQ(result.called, 1);
    EXPECT_EQ(fake.calls, 1);
    EXPECT(strcmp(result.method, "POST") == 0);
    EXPECT(strcmp(fake.method[0], "POST") == 0);
    EXPECT(strcmp(result.path, "/api/services/number/set_value") == 0);
    EXPECT(strcmp(fake.path[0], "/api/services/number/set_value") == 0);
    EXPECT(strstr(result.path, "/api/states") == NULL);
    EXPECT(strstr(fake.path[0], "/api/states") == NULL);
    EXPECT(strstr(result.body, "\"value\":70") != NULL);
    EXPECT(strstr(fake.body[0], "\"value\":70") != NULL);
    EXPECT(strstr(result.body, "Ada") == NULL);
    EXPECT(strstr(fake.body[0], "Ada") == NULL);
}

static void test_exchange_errors(void)
{
    fake_transport fake;
    canopy_transport transport;
    canopy_arm arm;
    canopy_command_request req;
    canopy_command_result result;

    fake_transport_init(&fake);
    fake.script_count = 1;
    fake.script_status[0] = CANOPY_ERR_IO;
    fake_transport_bind(&transport, &fake);
    arm_ok(&arm);
    req_ok(&req);
    EXPECT_EQ(canopy_command_commit(&arm, &req, &transport, &result), CANOPY_ERR_IO);
    EXPECT_EQ(result.called, 1);
    EXPECT_EQ(fake.calls, 1);

    fake_transport_init(&fake);
    fake.script_count = 1;
    fake.script_http[0] = 500;
    fake.script_status[0] = CANOPY_OK;
    fake_transport_bind(&transport, &fake);
    EXPECT_EQ(canopy_command_commit(&arm, &req, &transport, &result), CANOPY_ERR_HTTP);
    EXPECT_EQ(result.called, 1);
    EXPECT_EQ(fake.calls, 1);
    EXPECT_EQ(result.http_status, 500);
}

int main(void)
{
    test_refuses();
    test_live();
    test_exchange_errors();
    FINISH();
}
