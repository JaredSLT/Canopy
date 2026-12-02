#include "support.h"

#include "canopy/curl_transport.h"
#include "canopy/status.h"

static void fill(canopy_curl *ctx, canopy_exchange_req *req, canopy_exchange_resp *resp, char *body, int cap)
{
    memset(ctx, 0, sizeof(*ctx));
    snprintf(ctx->base_url, sizeof ctx->base_url, "http://127.0.0.1:9");
    snprintf(ctx->token, sizeof ctx->token, "t");
    memset(req, 0, sizeof(*req));
    req->method = "POST";
    req->path = "/api/states/sensor.x";
    req->body = "{}";
    memset(resp, 0, sizeof(*resp));
    resp->body = body;
    resp->cap = (size_t)cap;
}

static void test_post_states_denied(void)
{
    canopy_curl ctx;
    canopy_exchange_req req;
    canopy_exchange_resp resp;
    char body[32];

    fill(&ctx, &req, &resp, body, (int)sizeof body);
    EXPECT_EQ(canopy_curl_exchange(&ctx, &req, &resp), CANOPY_ERR_DENIED);
}

static void test_null_args(void)
{
    canopy_curl ctx;
    canopy_exchange_req req;
    canopy_exchange_resp resp;
    char body[32];

    fill(&ctx, &req, &resp, body, (int)sizeof body);
    EXPECT_EQ(canopy_curl_exchange(NULL, &req, &resp), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_curl_exchange(&ctx, NULL, &resp), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_curl_exchange(&ctx, &req, NULL), CANOPY_ERR_ARG);

    req.method = NULL;
    EXPECT_EQ(canopy_curl_exchange(&ctx, &req, &resp), CANOPY_ERR_ARG);

    fill(&ctx, &req, &resp, body, (int)sizeof body);
    req.path = NULL;
    EXPECT_EQ(canopy_curl_exchange(&ctx, &req, &resp), CANOPY_ERR_ARG);
}

int main(void)
{
    test_post_states_denied();
    test_null_args();
    FINISH();
}
