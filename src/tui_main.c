#include "canopy/front.h"
#include "canopy/host.h"
#include "canopy/status.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void)
{
    fprintf(stderr, "canopy [--serve] [--gui] [--db path] [--config path] [--host name] [--port n]\n");
}

int main(int argc, char **argv)
{
    const char *db_path = NULL;
    const char *config_path = NULL;
    const char *host_name = NULL;
    canopy_api api;
    canopy_connect opts;
    int port = -1;
    int serve = 0;
    int gui = 0;
    int i;
    int status;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--db") == 0 && i + 1 < argc) {
            db_path = argv[++i];
        } else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config_path = argv[++i];
        } else if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host_name = argv[++i];
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            char *end = NULL;
            long value = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || value < 0 || value > 65535) {
                usage();
                return 2;
            }
            port = (int)value;
        } else if (strcmp(argv[i], "--serve") == 0) {
            serve = 1;
        } else if (strcmp(argv[i], "--gui") == 0) {
            gui = 1;
        } else if (strcmp(argv[i], "--help") == 0) {
            usage();
            return 0;
        } else {
            usage();
            return 2;
        }
    }
    if (serve && gui) {
        usage();
        return 2;
    }
    if (serve) {
        canopy_host_opts host_opts;
        memset(&host_opts, 0, sizeof host_opts);
        host_opts.db_path = db_path;
        host_opts.config_path = config_path;
        host_opts.listen_host = host_name;
        host_opts.port = port;
        host_opts.ready_fd = -1;
        status = canopy_host_run(&host_opts);
        return status == CANOPY_OK ? 0 : 1;
    }
    canopy_api_init(&api);
    memset(&opts, 0, sizeof opts);
    opts.argv0 = argv[0];
    opts.db_path = db_path;
    opts.host_config = config_path;
    opts.host = host_name;
    opts.port = port;
    status = gui ? canopy_gui_run(&api, &opts) : canopy_tui_run(&api, &opts);
    canopy_api_close(&api);
    return status == 0 ? 0 : 1;
}
