#include "tui_priv.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static int pick_enum(tui_app *app, const char *title, const char *const *items, int count, int current, int *out)
{
    int choice;
    if (current < 0 || current >= count) {
        current = 0;
    }
    choice = tui_pick(app, title, items, count);
    if (choice == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (choice < 0) {
        *out = current;
        return TUI_BACK;
    }
    *out = choice;
    return 0;
}

int tui_batch_edit(tui_app *app, canopy_batch *batch)
{
    const char *calendars[3];
    const char *sources[2];
    const char *strengths[3];
    const char *medias[3];
    char name[CANOPY_NAME];
    char date[16];
    char initial[32];
    double number = 0;
    double shown;
    int rc;
    int value;
    int extra;
    if (!tui_need_log(app)) {
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    calendars[0] = "Photoperiod";
    calendars[1] = "Autoflower";
    calendars[2] = "Custom";
    sources[0] = "Printed General Hydroponics chart";
    sources[1] = "Program chart";
    strengths[0] = "Light";
    strengths[1] = "Medium";
    strengths[2] = "Aggressive";
    medias[0] = "Hydro";
    medias[1] = "Coco";
    medias[2] = "Soil";
    snprintf(name, sizeof name, "%s", batch->name);
    rc = tui_ask(app, "Batch name", "Name: ", name, (int)sizeof name, 0, name);
    if (rc != 0) {
        return rc == TUI_PICK_LOCK ? TUI_LOCK : TUI_BACK;
    }
    if (name[0] == '\0') {
        tui_notice(app, "A batch needs a name.");
        return TUI_BACK;
    }
    snprintf(batch->name, sizeof batch->name, "%s", name);
    value = batch->calendar_kind;
    rc = pick_enum(app, "Calendar. General Hydroponics weeks run 1 to 13.", calendars, 3, value, &value);
    if (rc != 0) {
        return rc == TUI_LOCK ? TUI_LOCK : TUI_BACK;
    }
    batch->calendar_kind = value;
    snprintf(initial, sizeof initial, "%d", batch->week_count > 0 ? batch->week_count : 13);
    rc = tui_ask_number(app, "How many weeks in this batch? 1 to 52.", "Weeks: ", &number, 0, initial);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0 || number < 1 || number > 52) {
        tui_notice(app, "Week count is 1 to 52.");
        return TUI_BACK;
    }
    batch->week_count = (int)number;
    snprintf(initial, sizeof initial, "%d", batch->days_per_week > 0 ? batch->days_per_week : 7);
    rc = tui_ask_number(app, "Days in one chart week. 1 to 14.", "Days per week: ", &number, 0, initial);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0 || number < 1 || number > 14) {
        tui_notice(app, "Days per week is 1 to 14.");
        return TUI_BACK;
    }
    batch->days_per_week = (int)number;
    if (batch->start_unix > 0) {
        canopy_api_format_date(batch->start_unix, date, (int)sizeof date);
    } else {
        canopy_api_format_date((int64_t)time(NULL), date, (int)sizeof date);
    }
    rc = tui_ask(app, "Start date", "YYYY-MM-DD: ", date, (int)sizeof date, 0, date);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0 || canopy_api_parse_date(date, &batch->start_unix) != CANOPY_OK) {
        tui_notice(app, "Use a date like 2026-04-01.");
        return TUI_BACK;
    }
    initial[0] = '\0';
    if (batch->has_week_override) {
        snprintf(initial, sizeof initial, "%d", batch->week_override);
    }
    rc = tui_ask_number(app, "Week override. Leave blank to follow the start date.", "Week: ", &number, 1, initial);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc < 0) {
        return TUI_BACK;
    }
    if (rc == 1) {
        batch->has_week_override = 0;
        batch->week_override = 0;
    } else if (number < 1 || number > batch->week_count) {
        tui_notice(app, "The week override has to fall inside the batch.");
        return TUI_BACK;
    } else {
        batch->has_week_override = 1;
        batch->week_override = (int)number;
    }
    value = batch->recipe_source == CANOPY_GH_SOURCE_PROGRAM ? 1 : 0;
    rc = pick_enum(app, "Recipe", sources, 2, value, &value);
    if (rc != 0) {
        return rc == TUI_LOCK ? TUI_LOCK : TUI_BACK;
    }
    batch->recipe_source = value;
    value = batch->strength;
    rc = pick_enum(app, "Strength", strengths, 3, value, &value);
    if (rc != 0) {
        return rc == TUI_LOCK ? TUI_LOCK : TUI_BACK;
    }
    batch->strength = value;
    shown = app->api->unit_metric ? canopy_gal_to_l(batch->reservoir_gal) : batch->reservoir_gal;
    snprintf(initial, sizeof initial, "%.2f", shown);
    rc = tui_ask_number(app, app->api->unit_metric ? "Reservoir in litres. Storage stays gallons."
                                                  : "Reservoir in gallons.",
                        "Volume: ", &number, 0, initial);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0 || number < 0) {
        tui_notice(app, "Reservoir volume cannot be negative.");
        return TUI_BACK;
    }
    batch->reservoir_gal = app->api->unit_metric ? canopy_l_to_gal(number) : number;
    value = batch->media;
    rc = pick_enum(app, "Media", medias, 3, value, &value);
    if (rc != 0) {
        return rc == TUI_LOCK ? TUI_LOCK : TUI_BACK;
    }
    batch->media = value;
    tui_notice(app, canopy_mycorrhizae_note());
    if (app->lock_pending) {
        return TUI_LOCK;
    }
    for (extra = 0; extra < CANOPY_EXTRA_COUNT; extra++) {
        char title[96];
        const char *yn[2];
        int on = (batch->extras_mask & (1 << extra)) != 0;
        yn[0] = "Off";
        yn[1] = "On";
        snprintf(title, sizeof title, "%s", canopy_extra_name(extra));
        rc = pick_enum(app, title, yn, 2, on ? 1 : 0, &on);
        if (rc != 0) {
            return rc == TUI_LOCK ? TUI_LOCK : TUI_BACK;
        }
        if (on) {
            batch->extras_mask |= (1 << extra);
        } else {
            batch->extras_mask &= ~(1 << extra);
        }
    }
    rc = tui_check(app, canopy_api_batch_save(app->api, batch));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0) {
        tui_notice(app, app->api->message);
        return 0;
    }
    return TUI_BACK;
}

static int rename_room(tui_app *app)
{
    char name[CANOPY_NAME];
    int rc;
    if (!tui_need_log(app)) {
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    rc = tui_ask(app, "Rename room", "Name: ", name, (int)sizeof name, 0, app->room_name);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0 || name[0] == '\0') {
        return TUI_BACK;
    }
    rc = tui_check(app, canopy_api_room_rename(app->api, app->room_id, name));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0) {
        snprintf(app->room_name, sizeof app->room_name, "%s", name);
        tui_notice(app, app->api->message);
    }
    return TUI_BACK;
}

static int room_volume(tui_app *app)
{
    double feet = 0;
    int rc;
    if (!tui_need_log(app)) {
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    rc = tui_ask_number(app, "Room volume. Leave blank to clear it.", "Cubic feet: ", &feet, 1, "");
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc < 0) {
        return TUI_BACK;
    }
    rc = tui_check(app, canopy_api_room_volume(app->api, app->room_id, feet, rc == 0 ? 1 : 0));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0) {
        tui_notice(app, app->api->message);
    }
    return TUI_BACK;
}

static int zones_screen(tui_app *app)
{
    for (;;) {
        canopy_zone zones[64];
        char lines[66][96];
        const char *items[66];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        int rc = tui_check(app, canopy_api_zones(app->api, app->room_id, zones, 64, &count));
        if (rc == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (rc != 0) {
            return TUI_BACK;
        }
        for (i = 0; i < count && n < 64; i++) {
            snprintf(lines[n], sizeof lines[n], "%s", zones[i].name);
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Add a zone";
        }
        items[n++] = "Back";
        choice = tui_pick(app, "Zones. A room can have more than one.", items, n);
        if (choice == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (choice < 0 || choice == n - 1) {
            return TUI_BACK;
        }
        if (choice >= count) {
            char name[CANOPY_NAME];
            double area = 0;
            double watts = 0;
            int area_rc;
            int watt_rc;
            int64_t id = 0;
            if (!tui_need_log(app)) {
                if (app->lock_pending) {
                    return TUI_LOCK;
                }
                continue;
            }
            rc = tui_ask(app, "New zone", "Name: ", name, (int)sizeof name, 0, "");
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc != 0 || name[0] == '\0') {
                continue;
            }
            area_rc = tui_ask_number(app, "Canopy area. Leave blank if unknown.", "Square feet: ", &area, 1, "");
            if (area_rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (area_rc < 0) {
                continue;
            }
            watt_rc = tui_ask_number(app, "Light watts. Leave blank if unknown.", "Watts: ", &watts, 1, "");
            if (watt_rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (watt_rc < 0) {
                continue;
            }
            rc = tui_check(app, canopy_api_zone_create(app->api, app->room_id, name, area, area_rc == 0, watts,
                                                      watt_rc == 0, &id));
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc == 0) {
                tui_notice(app, app->api->message);
            }
            continue;
        }
        {
            const char *acts[4];
            int act;
            acts[0] = "Rename";
            acts[1] = "Area and watts";
            acts[2] = "Back";
            act = tui_pick(app, zones[choice].name, acts, 3);
            if (act == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (act == 0) {
                char name[CANOPY_NAME];
                if (!tui_need_log(app)) {
                    if (app->lock_pending) {
                        return TUI_LOCK;
                    }
                    continue;
                }
                rc = tui_ask(app, "Rename zone", "Name: ", name, (int)sizeof name, 0, zones[choice].name);
                if (rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (rc == 0 && name[0] != '\0') {
                    rc = tui_check(app, canopy_api_zone_rename(app->api, zones[choice].id, name));
                    if (rc == TUI_PICK_LOCK) {
                        return TUI_LOCK;
                    }
                    if (rc == 0) {
                        tui_notice(app, app->api->message);
                    }
                }
            } else if (act == 1) {
                double area = zones[choice].has_area ? zones[choice].area_ft2 : 0;
                double watts = zones[choice].has_watts ? zones[choice].watts : 0;
                char initial[32];
                int area_rc;
                int watt_rc;
                if (!tui_need_log(app)) {
                    if (app->lock_pending) {
                        return TUI_LOCK;
                    }
                    continue;
                }
                snprintf(initial, sizeof initial, "%.0f", area);
                area_rc = tui_ask_number(app, "Canopy area. Leave blank to clear.", "Square feet: ", &area, 1,
                                        zones[choice].has_area ? initial : "");
                if (area_rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (area_rc < 0) {
                    continue;
                }
                snprintf(initial, sizeof initial, "%.0f", watts);
                watt_rc = tui_ask_number(app, "Light watts. Leave blank to clear.", "Watts: ", &watts, 1,
                                        zones[choice].has_watts ? initial : "");
                if (watt_rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (watt_rc < 0) {
                    continue;
                }
                rc = tui_check(app, canopy_api_zone_load(app->api, zones[choice].id, area, area_rc == 0, watts,
                                                        watt_rc == 0));
                if (rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (rc == 0) {
                    tui_notice(app, app->api->message);
                }
            }
        }
    }
}

static int batches_screen(tui_app *app)
{
    int zone_rc = tui_select_zone(app);
    canopy_batch rows[64];
    if (zone_rc != 0) {
        return zone_rc;
    }
    for (;;) {
        char lines[65][160];
        const char *items[65];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        int rc = tui_check(app, canopy_api_batches(app->api, app->zone_id, rows, 64, &count));
        if (rc == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (rc != 0) {
            return TUI_BACK;
        }
        for (i = 0; i < count && n < 64; i++) {
            canopy_batch_summary(&rows[i], app->api->unit_metric, lines[n], (int)sizeof lines[n]);
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "New batch";
        }
        items[n++] = "Back";
        choice = tui_pick(app, app->zone_name, items, n);
        if (choice == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (choice < 0 || choice == n - 1) {
            return TUI_BACK;
        }
        if (choice >= count) {
            canopy_batch fresh;
            canopy_batch_clear(&fresh);
            fresh.zone_id = app->zone_id;
            if (tui_batch_edit(app, &fresh) == TUI_LOCK) {
                return TUI_LOCK;
            }
            continue;
        }
        {
            const char *acts[4];
            int act;
            acts[0] = "Edit";
            acts[1] = "Use as the room climate batch";
            acts[2] = "Back";
            act = tui_pick(app, rows[choice].name, acts, 3);
            if (act == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (act == 0) {
                if (tui_batch_edit(app, &rows[choice]) == TUI_LOCK) {
                    return TUI_LOCK;
                }
            } else if (act == 1) {
                if (!tui_need_log(app)) {
                    if (app->lock_pending) {
                        return TUI_LOCK;
                    }
                    continue;
                }
                rc = tui_check(app, canopy_api_room_active(app->api, app->room_id, rows[choice].id));
                if (rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (rc == 0) {
                    app->active_batch_id = rows[choice].id;
                    tui_notice(app, app->api->message);
                }
            }
        }
    }
}

int tui_setup(tui_app *app)
{
    tui_menu_item items[5];
    items[0] = (tui_menu_item){"Rename room", rename_room};
    items[1] = (tui_menu_item){"Room volume", room_volume};
    items[2] = (tui_menu_item){"Zones", zones_screen};
    items[3] = (tui_menu_item){"Batches", batches_screen};
    items[4] = (tui_menu_item){"Back", NULL};
    return tui_menu(app, "Setup", items, 5);
}
