#define _POSIX_C_SOURCE 200809L

#include "tui_priv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int canopy_tui_run(canopy_api *api, const canopy_connect *opts)
{
    tui_app app;
    CDKSCREEN *screen;
    int needs = 0;
    int rc;
    if (api == NULL || opts == NULL || opts->argv0 == NULL) {
        return 1;
    }
    setenv("ESCDELAY", "100", 0);
    screen = initCDKScreen(NULL);
    if (screen == NULL) {
        fprintf(stderr, "Cannot open the terminal.\n");
        return 1;
    }
    initCDKColor();
    keypad(stdscr, TRUE);
    cbreak();
    noecho();
    curs_set(1);
    memset(&app, 0, sizeof app);
    app.screen = screen;
    app.api = api;
    app.opts = opts;
    tui_mark_active(&app);
    if (tui_connect_screen(&app, &needs) != 0) {
        endCDK();
        return 1;
    }
    if (needs && tui_fingerprint(&app) != 0) {
        endCDK();
        return 1;
    }
    if (tui_login(&app, 1) != 0) {
        if (api->token[0] != '\0') {
            canopy_api_logout(api);
        }
        endCDK();
        return 0;
    }
    while (!app.quit) {
        rc = tui_rooms(&app);
        if (rc == TUI_LOCK || app.lock_pending) {
            tui_force_lock(&app);
            if (tui_lock_screen(&app) == TUI_QUIT) {
                break;
            }
            continue;
        }
        break;
    }
    if (api->token[0] != '\0') {
        canopy_api_disarm(api);
        canopy_api_logout(api);
    }
    endCDK();
    return 0;
}
