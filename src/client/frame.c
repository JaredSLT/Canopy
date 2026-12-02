#include "canopy/frame.h"

#include "canopy/protocol.h"
#include "canopy/status.h"

#include <string.h>

int canopy_frame_payload_len(const unsigned char header[4], int *payload_len)
{
    unsigned int n;
    if (header == NULL || payload_len == NULL) {
        return CANOPY_ERR_ARG;
    }
    n = ((unsigned int)header[0] << 24) | ((unsigned int)header[1] << 16) | ((unsigned int)header[2] << 8) | header[3];
    if (n == 0 || n > (unsigned int)CANOPY_FRAME_MAX) {
        return CANOPY_ERR_RANGE;
    }
    *payload_len = (int)n;
    return CANOPY_OK;
}

int canopy_frame_pack(const char *json, int json_len, unsigned char *dst, int dst_cap, int *out_len)
{
    if (json == NULL || dst == NULL || out_len == NULL || json_len < 0) {
        return CANOPY_ERR_ARG;
    }
    if (json_len == 0 || json_len > CANOPY_FRAME_MAX || dst_cap < json_len + 4) {
        return CANOPY_ERR_RANGE;
    }
    dst[0] = (unsigned char)(((unsigned int)json_len >> 24) & 0xffu);
    dst[1] = (unsigned char)(((unsigned int)json_len >> 16) & 0xffu);
    dst[2] = (unsigned char)(((unsigned int)json_len >> 8) & 0xffu);
    dst[3] = (unsigned char)((unsigned int)json_len & 0xffu);
    memcpy(dst + 4, json, (size_t)json_len);
    *out_len = json_len + 4;
    return CANOPY_OK;
}

int canopy_frame_send(int (*write_full)(void *ctx, const void *buf, int len), void *ctx, const char *json, int json_len)
{
    unsigned char header[4];
    if (write_full == NULL || json == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (json_len <= 0 || json_len > CANOPY_FRAME_MAX) {
        return CANOPY_ERR_RANGE;
    }
    header[0] = (unsigned char)(((unsigned int)json_len >> 24) & 0xffu);
    header[1] = (unsigned char)(((unsigned int)json_len >> 16) & 0xffu);
    header[2] = (unsigned char)(((unsigned int)json_len >> 8) & 0xffu);
    header[3] = (unsigned char)((unsigned int)json_len & 0xffu);
    if (write_full(ctx, header, 4) != 0 || write_full(ctx, json, json_len) != 0) {
        return CANOPY_ERR_IO;
    }
    return CANOPY_OK;
}

int canopy_frame_recv(int (*read_full)(void *ctx, void *buf, int len), void *ctx, char *json, int json_cap, int *json_len)
{
    unsigned char header[4];
    int payload = 0;
    int status;
    if (read_full == NULL || json == NULL || json_len == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (read_full(ctx, header, 4) != 0) {
        return CANOPY_ERR_IO;
    }
    status = canopy_frame_payload_len(header, &payload);
    if (status != CANOPY_OK) {
        return status;
    }
    if (payload + 1 > json_cap) {
        return CANOPY_ERR_RANGE;
    }
    if (read_full(ctx, json, payload) != 0) {
        return CANOPY_ERR_IO;
    }
    json[payload] = '\0';
    *json_len = payload;
    return CANOPY_OK;
}
