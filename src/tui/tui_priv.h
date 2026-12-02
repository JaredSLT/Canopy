#ifndef CANOPY_TUI_PRIV_H
#define CANOPY_TUI_PRIV_H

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

#include <cdk.h>

enum { TUI_BACK = 1, TUI_LOCK = 2, TUI_QUIT = 3 };
enum { TUI_PICK_BACK = -1, TUI_PICK_LOCK = -2 };

typedef struct tui_app {
    CDKSCREEN *screen;
    canopy_api *api;
    const canopy_connect *opts;
    int64_t last_input_ms;
    int64_t touch_tried_ms;
    int lock_pending;
    int quit;
    char held_name[CANOPY_NAME];
    int64_t room_id;
    char room_name[CANOPY_NAME];
    int64_t active_batch_id;
    int64_t zone_id;
    char zone_name[CANOPY_NAME];
    int64_t batch_id;
    char batch_name[CANOPY_NAME];
} tui_app;

typedef struct tui_menu_item {
    const char *label;
    int (*fn)(tui_app *app);
} tui_menu_item;

void tui_mark_active(tui_app *app);
void tui_force_lock(tui_app *app);
int tui_pick(tui_app *app, const char *title, const char *const *items, int count);
int tui_ask(tui_app *app, const char *title, const char *label, char *buf, int cap, int hidden, const char *initial);
int tui_notice(tui_app *app, const char *text);
int tui_confirm(tui_app *app, const char *text);
int tui_check(tui_app *app, int status);
int tui_menu(tui_app *app, const char *title, const tui_menu_item *items, int count);
int tui_ask_number(tui_app *app, const char *title, const char *label, double *out, int blank_ok, const char *initial);
int tui_need_log(tui_app *app);
int tui_need_commander(tui_app *app);
int tui_select_zone(tui_app *app);
int tui_select_batch(tui_app *app, int allow_new);

int tui_connect_screen(tui_app *app, int *needs_accept);
int tui_fingerprint(tui_app *app);
int tui_login(tui_app *app, int ask_name);
int tui_lock_screen(tui_app *app);
int tui_rooms(tui_app *app);
int tui_home(tui_app *app);

int tui_climate(tui_app *app);
int tui_alerts(tui_app *app);
int tui_tasks(tui_app *app);
int tui_setup(tui_app *app);
int tui_plants(tui_app *app);
int tui_mix(tui_app *app);
int tui_irrigation(tui_app *app);
int tui_harvest(tui_app *app);
int tui_scout(tui_app *app);
int tui_shelf(tui_app *app);
int tui_cost(tui_app *app);
int tui_people(tui_app *app);
int tui_units(tui_app *app);
int tui_devices(tui_app *app);
int tui_backup(tui_app *app);
int tui_batch_edit(tui_app *app, canopy_batch *batch);

#endif
