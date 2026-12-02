#ifndef CANOPY_HOST_PRIVATE_H
#define CANOPY_HOST_PRIVATE_H

#include "canopy/protocol.h"

void canopy_host_signal_ready(int fd, int port);

int canopy_host_serve(canopy_store *store, canopy_clock *clock, canopy_transport *transport,
                      canopy_sessions *sessions, const char *listen_host, int port, const char *cert_path,
                      const char *key_path, const char *pid_path, int ready_fd, int poll_seconds);

#endif
