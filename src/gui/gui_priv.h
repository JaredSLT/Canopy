#ifndef CANOPY_GUI_PRIV_H
#define CANOPY_GUI_PRIV_H

#include "canopy/api.h"
#include "canopy/batch_week.h"
#include "canopy/clock.h"
#include "canopy/extras.h"
#include "canopy/front.h"
#include "canopy/gh_week.h"
#include "canopy/pin_hash.h"
#include "canopy/present.h"
#include "canopy/role.h"
#include "canopy/status.h"
#include "canopy/units.h"

#include <gtk/gtk.h>

enum { GUI_BACK = 1, GUI_LOCK = 2, GUI_QUIT = 3 };
enum { GUI_PICK_BACK = -1, GUI_PICK_LOCK = -2, GUI_PICK_QUIT = -3 };

typedef struct gui_app {
    GtkApplication *application;
    GtkWidget *window;
    GtkWidget *room_label;
    GtkWidget *who_label;
    GtkWidget *lock_button;
    GtkWidget *body;
    GtkWidget *entry;
    GMainLoop *loop;
    guint tick_id;
    int choice;
    int modal_depth;
    int lock_pending;
    int quit;
    int exit_code;
    canopy_api *api;
    const canopy_connect *opts;
    int64_t last_input_ms;
    int64_t touch_tried_ms;
    char held_name[CANOPY_NAME];
    char ask_buf[512];
    int64_t room_id;
    char room_name[CANOPY_NAME];
    int64_t active_batch_id;
    int64_t zone_id;
    char zone_name[CANOPY_NAME];
    int64_t batch_id;
    char batch_name[CANOPY_NAME];
} gui_app;

typedef struct gui_menu_item {
    const char *label;
    int (*fn)(gui_app *app);
} gui_menu_item;

void gui_build_window(gui_app *app);
void gui_mark_active(gui_app *app);
void gui_force_lock(gui_app *app);
int gui_pick(gui_app *app, const char *title, const char *const *items, int count);
int gui_ask(gui_app *app, const char *title, const char *label, char *buf, int cap, int hidden, const char *initial);
int gui_notice(gui_app *app, const char *text);
int gui_confirm(gui_app *app, const char *text);
int gui_check(gui_app *app, int status);
int gui_menu(gui_app *app, const char *title, const gui_menu_item *items, int count);
int gui_ask_number(gui_app *app, const char *title, const char *label, double *out, int blank_ok, const char *initial);
int gui_need_log(gui_app *app);
int gui_need_commander(gui_app *app);
int gui_select_zone(gui_app *app);
int gui_select_batch(gui_app *app, int allow_new);

int gui_connect_screen(gui_app *app, int *needs_accept);
int gui_fingerprint(gui_app *app);
int gui_login(gui_app *app, int ask_name);
int gui_lock_screen(gui_app *app);
int gui_rooms(gui_app *app);
int gui_home(gui_app *app);

int gui_climate(gui_app *app);
int gui_alerts(gui_app *app);
int gui_tasks(gui_app *app);
int gui_setup(gui_app *app);
int gui_plants(gui_app *app);
int gui_mix(gui_app *app);
int gui_irrigation(gui_app *app);
int gui_harvest(gui_app *app);
int gui_scout(gui_app *app);
int gui_shelf(gui_app *app);
int gui_cost(gui_app *app);
int gui_people(gui_app *app);
int gui_units(gui_app *app);
int gui_devices(gui_app *app);
int gui_backup(gui_app *app);
int gui_batch_edit(gui_app *app, canopy_batch *batch);

#endif
