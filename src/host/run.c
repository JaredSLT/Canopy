#define _POSIX_C_SOURCE 200809L

#include "canopy/host.h"

#include "canopy/cert.h"
#include "canopy/clock.h"
#include "canopy/curl_transport.h"
#include "canopy/db_open.h"
#include "canopy/ha_config.h"
#include "canopy/protocol.h"
#include "canopy/token_file.h"
#include "host_private.h"

#include <stdio.h>
#include <string.h>

static int parent_dir(const char *path, char *dir, int cap)
{
    const char *slash = strrchr(path, '/');
    if (slash == NULL) {
        return snprintf(dir, (size_t)cap, ".") > 0 ? CANOPY_OK : CANOPY_ERR_RANGE;
    }
    if (slash == path) {
        return snprintf(dir, (size_t)cap, "/") > 0 ? CANOPY_OK : CANOPY_ERR_RANGE;
    }
    if ((int)(slash - path) >= cap) {
        return CANOPY_ERR_RANGE;
    }
    memcpy(dir, path, (size_t)(slash - path));
    dir[slash - path] = '\0';
    return CANOPY_OK;
}

int canopy_host_run(const canopy_host_opts *opts)
{
    char default_db[512];
    char default_config[512];
    char dir[512];
    char cert_path[512];
    char key_path[512];
    char pid_path[576];
    char listen_host[64];
    char base[256];
    char token_path[512];
    char token[512];
    const char *db_path;
    const char *config_path;
    int port = CANOPY_PORT;
    int poll_seconds = 60;
    sqlite3 *db = NULL;
    canopy_store store;
    canopy_sessions sessions;
    canopy_clock clock;
    canopy_curl curl_ctx;
    canopy_transport transport;
    canopy_transport *transport_ptr = NULL;
    int opened;
    int status;
    if (opts == NULL) {
        return CANOPY_ERR_ARG;
    }
    db_path = opts->db_path;
    if (db_path == NULL || db_path[0] == '\0') {
        if (canopy_db_default_path(default_db, (int)sizeof default_db) != CANOPY_OK) {
            canopy_host_signal_ready(opts->ready_fd, 0);
            return CANOPY_ERR_IO;
        }
        db_path = default_db;
    }
    config_path = opts->config_path;
    if ((config_path == NULL || config_path[0] == '\0')
        && canopy_config_default_path(default_config, (int)sizeof default_config) == CANOPY_OK) {
        config_path = default_config;
    }
    opened = canopy_db_open(db_path, &db);
    if (opened != CANOPY_OK) {
        canopy_db_report_open(db_path, opened);
        canopy_host_signal_ready(opts->ready_fd, 0);
        return opened;
    }
    if (parent_dir(db_path, dir, (int)sizeof dir) != CANOPY_OK
        || canopy_host_cert_ensure(dir, cert_path, (int)sizeof cert_path, key_path, (int)sizeof key_path) != CANOPY_OK) {
        fprintf(stderr, "Could not prepare the host certificate.\n");
        sqlite3_close(db);
        canopy_host_signal_ready(opts->ready_fd, 0);
        return CANOPY_ERR_IO;
    }
    snprintf(listen_host, sizeof listen_host, "127.0.0.1");
    if (config_path != NULL) {
        canopy_config_listen(config_path, listen_host, (int)sizeof listen_host, &port);
    }
    if (opts->listen_host != NULL && opts->listen_host[0] != '\0') {
        snprintf(listen_host, sizeof listen_host, "%s", opts->listen_host);
    }
    if (opts->port >= 0) {
        port = opts->port;
    }
    memset(&curl_ctx, 0, sizeof curl_ctx);
    if (config_path != NULL && canopy_config_load(config_path, base, (int)sizeof base, token_path, (int)sizeof token_path,
                                                  &poll_seconds) == CANOPY_OK
        && base[0] != '\0' && canopy_token_load(token_path, token, (int)sizeof token) == CANOPY_OK) {
        snprintf(curl_ctx.base_url, sizeof curl_ctx.base_url, "%s", base);
        snprintf(curl_ctx.token, sizeof curl_ctx.token, "%s", token);
        memset(&transport, 0, sizeof transport);
        transport.ctx = &curl_ctx;
        transport.exchange = canopy_curl_exchange;
        transport_ptr = &transport;
        if (poll_seconds < 1) {
            poll_seconds = 60;
        }
    } else {
        poll_seconds = 0;
    }
    snprintf(pid_path, sizeof pid_path, "%s/host.pid", dir);
    memset(&sessions, 0, sizeof sessions);
    snprintf(sessions.db_path, sizeof sessions.db_path, "%s", db_path);
    memset(&store, 0, sizeof store);
    canopy_sqlite_bind(&store, db);
    clock.ctx = NULL;
    clock.now_ms = canopy_clock_realtime_ms;
    status = canopy_host_serve(&store, &clock, transport_ptr, &sessions, listen_host, port, cert_path, key_path, pid_path,
                               opts->ready_fd, poll_seconds);
    sqlite3_close(db);
    return status;
}
