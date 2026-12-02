#ifndef CANOPY_HOST_H
#define CANOPY_HOST_H

#include "canopy/status.h"

typedef struct canopy_host_opts {
    const char *db_path;
    const char *config_path;
    const char *listen_host;
    int port;     /* <0 config or 8741, 0 ephemeral, >0 that port */
    int ready_fd; /* >=0 writes the bound port and a newline, then closes */
} canopy_host_opts;

int canopy_host_run(const canopy_host_opts *opts);

/* Starts canopy --serve only when host is loopback and nothing is listening.
 * A remote name returns CANOPY_ERR_DENIED and does not create a database.
 */
int canopy_host_ensure(const char *argv0, const char *host, int port, const char *db_path, const char *config_path);

/* 1 when a TCP connect succeeds, 0 otherwise. */
int canopy_tcp_listening(const char *host, int port);

#endif
