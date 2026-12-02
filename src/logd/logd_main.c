#include "canopy/curl_transport.h"
#include "canopy/db_open.h"
#include "canopy/ha_config.h"
#include "canopy/logd_cycle.h"
#include "canopy/token_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void usage(void)
{
    fprintf(stderr, "canopy-logd [--db path] [--config path] [--interval seconds] [--once]\n");
}

int main(int argc, char **argv)
{
    const char *db_path = NULL;
    const char *config_path = NULL;
    char default_db[512];
    char default_config[512];
    char base[256];
    char token_path[512];
    char token[512];
    int interval = 60;
    int interval_cli = 0;
    int once = 0;
    int i;
    int opened;
    sqlite3 *db = NULL;
    canopy_store store;
    canopy_curl curl_ctx;
    canopy_transport transport;
    canopy_clock clock;
    canopy_alert_track saved[CANOPY_LOGD_SLOTS];
    int64_t track_ids[CANOPY_LOGD_SLOTS];
    int track_count = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--db") == 0 && i + 1 < argc) {
            db_path = argv[++i];
        } else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config_path = argv[++i];
        } else if (strcmp(argv[i], "--interval") == 0 && i + 1 < argc) {
            interval = atoi(argv[++i]);
            interval_cli = 1;
        } else if (strcmp(argv[i], "--once") == 0) {
            once = 1;
        } else {
            usage();
            return 2;
        }
    }
    if (interval < 1) {
        interval = 60;
    }
    if (db_path == NULL) {
        if (canopy_db_default_path(default_db, (int)sizeof default_db) != CANOPY_OK) {
            return 1;
        }
        db_path = default_db;
    }
    if (config_path == NULL && canopy_config_default_path(default_config, (int)sizeof default_config) == CANOPY_OK) {
        config_path = default_config;
    }
    memset(&curl_ctx, 0, sizeof curl_ctx);
    memset(saved, 0, sizeof saved);
    memset(track_ids, 0, sizeof track_ids);
    if (config_path == NULL || canopy_config_load(config_path, base, (int)sizeof base, token_path,
                                                  (int)sizeof token_path, interval_cli ? NULL : &interval) != CANOPY_OK
        || canopy_token_load(token_path, token, (int)sizeof token) != CANOPY_OK) {
        fprintf(stderr, "Logger needs a config with base_url and a mode 0600 token file.\n");
        return 1;
    }
    if (interval < 1) {
        interval = 60;
    }
    snprintf(curl_ctx.base_url, sizeof curl_ctx.base_url, "%s", base);
    snprintf(curl_ctx.token, sizeof curl_ctx.token, "%s", token);
    opened = canopy_db_open(db_path, &db);
    if (opened != CANOPY_OK) {
        canopy_db_report_open(db_path, opened);
        return 1;
    }
    memset(&store, 0, sizeof store);
    canopy_sqlite_bind(&store, db);
    memset(&transport, 0, sizeof transport);
    transport.ctx = &curl_ctx;
    transport.exchange = canopy_curl_exchange;
    clock.ctx = NULL;
    clock.now_ms = canopy_clock_realtime_ms;
    do {
        canopy_logd_cycle(&store, &transport, &clock, saved, track_ids, &track_count);
        if (!once) {
            sleep((unsigned)interval);
        }
    } while (!once);
    sqlite3_close(db);
    return 0;
}
