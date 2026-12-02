#include "support.h"

#include "canopy/protocol.h"
#include "canopy/role.h"
#include "cJSON.h"
#include "fake_clock.h"
#include "fake_store.h"

static int call(canopy_store *store, canopy_clock *clock, canopy_sessions *sessions, const char *request, char *response,
                int cap)
{
    return canopy_host_dispatch(store, clock, NULL, sessions, request, response, cap);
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

static void copy_token(const char *response, char *token, int cap)
{
    cJSON *obj = cJSON_Parse(response);
    const char *text = NULL;
    token[0] = '\0';
    if (obj != NULL) {
        text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, "token"));
        if (text != NULL) {
            snprintf(token, (size_t)cap, "%s", text);
        }
        cJSON_Delete(obj);
    }
}

static void test_login_write_deny_and_idle(void)
{
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    canopy_sessions sessions;
    char response[2048];
    char token[80];
    char request[512];
    fake_store_init(&memory);
    fake_store_bind(&memory, &store);
    clock_ctx.ms = 1700000000000LL;
    fake_clock_bind(&clock, &clock_ctx);
    memset(&sessions, 0, sizeof sessions);
    EXPECT_EQ(call(NULL, &clock, &sessions, "{}", response, (int)sizeof response), CANOPY_ERR_ARG);
    EXPECT_EQ(call(&store, &clock, &sessions, "{", response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_ARG);
    EXPECT_EQ(call(&store, &clock, &sessions,
                   "{\"op\":\"login\",\"name\":\"Ada\",\"pin\":\"123456\",\"pin_again\":\"123456\"}", response,
                   (int)sizeof response),
              CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    copy_token(response, token, (int)sizeof token);
    EXPECT(strlen(token) == 64);
    snprintf(request, sizeof request, "{\"op\":\"rooms.create\",\"token\":\"%s\",\"name\":\"Flower\"}", token);
    EXPECT_EQ(call(&store, &clock, &sessions, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT(strstr(response, "Flower") != NULL);
    snprintf(request, sizeof request, "{\"op\":\"rooms.list\",\"token\":\"%s\"}", token);
    EXPECT_EQ(call(&store, &clock, &sessions, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT(strstr(response, "Flower") != NULL);
    snprintf(request, sizeof request,
             "{\"op\":\"operators.add\",\"token\":\"%s\",\"name\":\"Bea\",\"pin\":\"654321\",\"role\":1}", token);
    EXPECT_EQ(call(&store, &clock, &sessions, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_OK);
    EXPECT_EQ(call(&store, &clock, &sessions, "{\"op\":\"login\",\"name\":\"Bea\",\"pin\":\"654321\"}", response,
                   (int)sizeof response),
              CANOPY_OK);
    copy_token(response, token, (int)sizeof token);
    snprintf(request, sizeof request, "{\"op\":\"rooms.create\",\"token\":\"%s\",\"name\":\"Veg\"}", token);
    EXPECT_EQ(call(&store, &clock, &sessions, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_DENIED);
    clock_ctx.ms += CANOPY_IDLE_MS + 1;
    snprintf(request, sizeof request, "{\"op\":\"rooms.list\",\"token\":\"%s\"}", token);
    EXPECT_EQ(call(&store, &clock, &sessions, request, response, (int)sizeof response), CANOPY_OK);
    EXPECT_EQ(status_of(response), CANOPY_ERR_DENIED);
    EXPECT(strstr(response, "timed out") != NULL);
}

int main(void)
{
    test_login_write_deny_and_idle();
    FINISH();
}
