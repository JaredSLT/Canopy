#ifndef CANOPY_UI_PRIVATE_H
#define CANOPY_UI_PRIVATE_H

#include "canopy/gh_week.h"
#include "canopy/role.h"
#include "canopy/ui_app.h"
#include "canopy/units.h"

#include <stdio.h>

void canopy_ui_add_line(canopy_ui *ui, const char *text);
void canopy_ui_clear_lines(canopy_ui *ui);
int canopy_ui_login_enter(canopy_ui *ui, canopy_store *store);
int canopy_ui_worklist_enter(canopy_ui *ui, canopy_store *store);
int canopy_ui_tasks_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_rooms_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_plant_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_mix_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_stock_enter(canopy_ui *ui, canopy_store *store);
void canopy_ui_batch_facts(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_irrigate_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_harvest_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock);
int canopy_ui_settings_enter(canopy_ui *ui, canopy_store *store);
int canopy_ui_command_enter(canopy_ui *ui, canopy_store *store, canopy_clock *clock, canopy_transport *transport);
void canopy_ui_refresh(canopy_ui *ui, canopy_store *store, canopy_clock *clock);

#endif
