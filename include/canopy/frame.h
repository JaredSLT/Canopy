#ifndef CANOPY_FRAME_H
#define CANOPY_FRAME_H

/* 4-byte big-endian length, then one UTF-8 JSON object. Maximum CANOPY_FRAME_MAX. */

int canopy_frame_payload_len(const unsigned char header[4], int *payload_len);
int canopy_frame_pack(const char *json, int json_len, unsigned char *dst, int dst_cap, int *out_len);

/* write_full and read_full transfer exactly len bytes. Return 0 on success, -1 on failure. */
int canopy_frame_send(int (*write_full)(void *ctx, const void *buf, int len), void *ctx, const char *json,
                      int json_len);
int canopy_frame_recv(int (*read_full)(void *ctx, void *buf, int len), void *ctx, char *json, int json_cap,
                      int *json_len);

#endif
