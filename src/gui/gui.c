#include "gui_priv.h"

#include <string.h>

static void gui_finish(gui_app *app)
{
    if (app->api->token[0] != '\0') {
        canopy_api_disarm(app->api);
        canopy_api_logout(app->api);
    }
    if (app->tick_id != 0) {
        g_source_remove(app->tick_id);
        app->tick_id = 0;
    }
    if (app->window != NULL) {
        gtk_window_destroy(GTK_WINDOW(app->window));
        app->window = NULL;
    }
    g_application_quit(G_APPLICATION(app->application));
}

static gboolean gui_session(gpointer user)
{
    gui_app *app = user;
    int needs = 0;
    int rc;
    gui_mark_active(app);
    if (gui_connect_screen(app, &needs) != 0) {
        app->exit_code = 1;
        gui_finish(app);
        return G_SOURCE_REMOVE;
    }
    if (needs && gui_fingerprint(app) != 0) {
        app->exit_code = 1;
        gui_finish(app);
        return G_SOURCE_REMOVE;
    }
    if (gui_login(app, 1) != 0) {
        gui_finish(app);
        return G_SOURCE_REMOVE;
    }
    while (!app->quit) {
        rc = gui_rooms(app);
        if (rc == GUI_LOCK || app->lock_pending) {
            gui_force_lock(app);
            if (gui_lock_screen(app) == GUI_QUIT) {
                break;
            }
            continue;
        }
        break;
    }
    gui_finish(app);
    return G_SOURCE_REMOVE;
}

static void on_activate(GtkApplication *application, gpointer user)
{
    gui_app *app = user;
    app->application = application;
    gui_build_window(app);
    g_idle_add(gui_session, app);
}

int canopy_gui_run(canopy_api *api, const canopy_connect *opts)
{
    gui_app app;
    int status;
    if (api == NULL || opts == NULL || opts->argv0 == NULL) {
        return 1;
    }
    memset(&app, 0, sizeof app);
    app.api = api;
    app.opts = opts;
    app.application = gtk_application_new("app.canopy.Canopy", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app.application, "activate", G_CALLBACK(on_activate), &app);
    status = g_application_run(G_APPLICATION(app.application), 0, NULL);
    g_object_unref(app.application);
    if (status != 0) {
        return 1;
    }
    return app.exit_code == 0 ? 0 : 1;
}
