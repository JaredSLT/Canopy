#ifndef CANOPY_PROTOCOL_H
#define CANOPY_PROTOCOL_H

#include "canopy/actions.h"

#define CANOPY_PORT 8741
#define CANOPY_FRAME_MAX (256 * 1024)
#define CANOPY_SESSIONS 16

typedef struct canopy_session {
    int used;
    char token[65];
    canopy_operator op;
    int armed;
    int64_t last_ms;
} canopy_session;

typedef struct canopy_sessions {
    canopy_session slot[CANOPY_SESSIONS];
    char db_path[512];
} canopy_sessions;

/* NULL, empty, localhost, 127.0.0.1, and ::1 may start a local host. */
int canopy_host_is_loopback(const char *host);

/* One JSON object in, one JSON object out. No socket and no TLS. */
int canopy_host_dispatch(canopy_store *store, canopy_clock *clock, canopy_transport *transport,
                         canopy_sessions *sessions, const char *request, char *response, int cap);

#endif
