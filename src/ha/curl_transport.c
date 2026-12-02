#include "canopy/curl_transport.h"

#include "canopy/status.h"

#include <curl/curl.h>
#include <stdio.h>
#include <string.h>

typedef struct canopy_curl_buf {
    char *data;
    size_t cap;
    size_t len;
} canopy_curl_buf;

static size_t write_body(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    canopy_curl_buf *buf = userdata;
    size_t bytes = size * nmemb;
    size_t room;
    if (buf->data == NULL || buf->cap == 0) {
        return 0;
    }
    room = buf->cap - 1 - buf->len;
    if (bytes > room) {
        bytes = room;
    }
    memcpy(buf->data + buf->len, ptr, bytes);
    buf->len += bytes;
    buf->data[buf->len] = '\0';
    return size * nmemb;
}

int canopy_curl_exchange(void *ctx, const canopy_exchange_req *req, canopy_exchange_resp *resp)
{
    canopy_curl *curl_ctx = ctx;
    CURL *curl;
    canopy_curl_buf buf;
    struct curl_slist *headers = NULL;
    char url[768];
    char auth[640];
    long code = 0;
    CURLcode rc;

    if (curl_ctx == NULL || req == NULL || resp == NULL || req->method == NULL || req->path == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (strstr(req->path, "/api/states") == req->path && strcmp(req->method, "POST") == 0) {
        return CANOPY_ERR_DENIED;
    }
    if (snprintf(url, sizeof url, "%s%s", curl_ctx->base_url, req->path) >= (int)sizeof url) {
        return CANOPY_ERR_RANGE;
    }
    curl = curl_easy_init();
    if (curl == NULL) {
        return CANOPY_ERR_IO;
    }
    buf.data = resp->body;
    buf.cap = resp->cap;
    buf.len = 0;
    if (resp->body != NULL && resp->cap > 0) {
        resp->body[0] = '\0';
    }
    snprintf(auth, sizeof auth, "Authorization: Bearer %s", curl_ctx->token);
    headers = curl_slist_append(headers, auth);
    headers = curl_slist_append(headers, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    if (strcmp(req->method, "POST") == 0) {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, req->body == NULL ? "" : req->body);
    } else {
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    }
    rc = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    resp->len = buf.len;
    resp->http_status = (int)code;
    return rc == CURLE_OK ? CANOPY_OK : CANOPY_ERR_IO;
}
