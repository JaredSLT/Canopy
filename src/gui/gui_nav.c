#include "gui_priv.h"

#include <stdio.h>
#include <string.h>

int gui_connect_screen(gui_app *app, int *needs_accept)
{
    GtkWidget *child;
    GtkWidget *heading;
    int status;
    child = gtk_widget_get_first_child(app->body);
    while (child != NULL) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(app->body), child);
        child = next;
    }
    heading = gtk_label_new("Connecting to the farm host.");
    gtk_label_set_xalign(GTK_LABEL(heading), 0);
    gtk_widget_set_margin_start(heading, 16);
    gtk_widget_set_margin_top(heading, 16);
    gtk_widget_add_css_class(heading, "screen-title");
    gtk_box_append(GTK_BOX(app->body), heading);
    while (g_main_context_pending(NULL)) {
        g_main_context_iteration(NULL, FALSE);
    }
    status = canopy_api_connect(app->api, app->opts, needs_accept);
    if (status != CANOPY_OK) {
        gui_notice(app, app->api->message[0] != '\0' ? app->api->message : "Cannot reach the farm host.");
        return -1;
    }
    gui_mark_active(app);
    return 0;
}

int gui_fingerprint(gui_app *app)
{
    char grouped[160];
    char title[512];
    const char *items[2];
    int choice;
    canopy_format_fingerprint(app->api->fingerprint, grouped, (int)sizeof grouped);
    snprintf(title, sizeof title, "First connection to %s.\nCheck this certificate fingerprint:\n%s\nAccept it only for the host you meant to open.",
             app->api->host, grouped);
    items[0] = "Accept this host";
    items[1] = "Refuse";
    choice = gui_pick(app, title, items, 2);
    if (choice != 0) {
        canopy_api_reject_fingerprint(app->api);
        gui_notice(app, "Connection refused. Nothing was saved.");
        return -1;
    }
    if (canopy_api_accept_fingerprint(app->api) != CANOPY_OK) {
        gui_notice(app, app->api->message[0] != '\0' ? app->api->message : "Could not save the fingerprint.");
        return -1;
    }
    return 0;
}

int gui_login(gui_app *app, int ask_name)
{
    char name[CANOPY_NAME];
    char pin[8];
    char again[8];
    int status;
    name[0] = '\0';
    if (!ask_name) {
        snprintf(name, sizeof name, "%s", app->held_name);
    }
    for (;;) {
        if (ask_name) {
            int rc = gui_ask(app, "Canopy\nThe first person becomes the commander.\nEnter the PIN twice on a new farm.",
                             "Name: ", name, (int)sizeof name, 0, name);
            if (rc == GUI_PICK_LOCK) {
                return GUI_QUIT;
            }
            if (rc != 0) {
                return GUI_QUIT;
            }
            if (name[0] == '\0') {
                gui_notice(app, "Name is required.");
                continue;
            }
        }
        {
            char title[CANOPY_NAME + 48];
            int rc;
            snprintf(title, sizeof title, "PIN for %s\nSix digits.", name);
            rc = gui_ask(app, title, "PIN: ", pin, (int)sizeof pin, 1, "");
            if (rc == GUI_PICK_LOCK) {
                return GUI_QUIT;
            }
            if (rc != 0) {
                if (!ask_name) {
                    return GUI_BACK;
                }
                continue;
            }
        }
        {
            int rc = gui_ask(app, "PIN again. Leave this blank unless this is the first person.", "PIN again: ", again,
                             (int)sizeof again, 1, "");
            if (rc == GUI_PICK_LOCK) {
                return GUI_QUIT;
            }
            if (rc != 0) {
                continue;
            }
        }
        status = canopy_api_login(app->api, name, pin, again[0] == '\0' ? NULL : again);
        memset(pin, 0, sizeof pin);
        memset(again, 0, sizeof again);
        if (status == CANOPY_OK && app->api->token[0] != '\0') {
            gui_mark_active(app);
            if (app->api->message[0] != '\0') {
                gui_notice(app, app->api->message);
            }
            return 0;
        }
        gui_notice(app, app->api->message[0] != '\0' ? app->api->message : "Sign-in failed.");
        if (!ask_name) {
            continue;
        }
    }
}

int gui_lock_screen(gui_app *app)
{
    const char *items[3];
    char title[CANOPY_NAME + 64];
    for (;;) {
        int choice;
        snprintf(title, sizeof title, "Locked.\n%s\nEnter the PIN to continue.",
                 app->held_name[0] != '\0' ? app->held_name : "No one is signed in.");
        items[0] = "Unlock with PIN";
        items[1] = "Someone else";
        items[2] = "Quit";
        choice = gui_pick(app, title, items, 3);
        if (choice == GUI_PICK_LOCK) {
            app->lock_pending = 0;
            continue;
        }
        if (choice <= 0) {
            if (app->held_name[0] == '\0') {
                if (gui_login(app, 1) == 0) {
                    return 0;
                }
                continue;
            }
            if (gui_login(app, 0) == 0) {
                return 0;
            }
            continue;
        }
        if (choice == 1) {
            app->held_name[0] = '\0';
            if (gui_login(app, 1) == 0) {
                return 0;
            }
            continue;
        }
        return GUI_QUIT;
    }
}

int gui_rooms(gui_app *app)
{
    for (;;) {
        canopy_room rooms[64];
        char lines[66][CANOPY_NAME + 24];
        const char *items[66];
        int count = 0;
        int shown = 0;
        int i;
        int choice;
        int rc = gui_check(app, canopy_api_rooms(app->api, rooms, 64, &count));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            count = 0;
        }
        snprintf(lines[shown], sizeof lines[shown], "All rooms");
        items[shown++] = lines[0];
        for (i = 0; i < count && shown < 64; i++) {
            canopy_climate_view climate;
            const char *band = "no reading";
            if (canopy_api_climate(app->api, rooms[i].id, &climate) == CANOPY_OK) {
                if (climate.out_of_band) {
                    band = "out of band";
                } else if (climate.has_vpd) {
                    band = "in band";
                }
            }
            snprintf(lines[shown], sizeof lines[shown], "%s \xE2\x80\x94 %s", rooms[i].name, band);
            items[shown] = lines[shown];
            shown++;
        }
        if (canopy_role_can_log(app->api->role) && shown < 65) {
            snprintf(lines[shown], sizeof lines[shown], "Add a room");
            items[shown] = lines[shown];
            shown++;
        }
        snprintf(lines[shown], sizeof lines[shown], "Quit");
        items[shown] = lines[shown];
        shown++;
        choice = gui_pick(app, "Rooms. Nothing is remembered between visits.", items, shown);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice == shown - 1) {
            return GUI_QUIT;
        }
        if (canopy_role_can_log(app->api->role) && choice == shown - 2 && strcmp(items[choice], "Add a room") == 0) {
            char name[CANOPY_NAME];
            double feet = 0;
            int blank;
            int64_t id = 0;
            int ask = gui_ask(app, "New room", "Name: ", name, (int)sizeof name, 0, "");
            if (ask == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (ask != 0 || name[0] == '\0') {
                continue;
            }
            blank = gui_ask_number(app, "Room volume. Leave blank if you do not know it yet.", "Cubic feet: ", &feet, 1,
                                   "");
            if (blank == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (blank < 0) {
                continue;
            }
            rc = gui_check(app, canopy_api_room_create(app->api, name, feet, blank == 0, &id));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
            continue;
        }
        app->zone_id = 0;
        app->batch_id = 0;
        app->zone_name[0] = '\0';
        app->batch_name[0] = '\0';
        if (choice == 0) {
            app->room_id = 0;
            snprintf(app->room_name, sizeof app->room_name, "All rooms");
            app->active_batch_id = 0;
        } else {
            canopy_room *room = &rooms[choice - 1];
            app->room_id = room->id;
            snprintf(app->room_name, sizeof app->room_name, "%s", room->name);
            app->active_batch_id = room->has_active_batch ? room->active_batch_id : 0;
        }
        rc = gui_home(app);
        if (rc == GUI_LOCK || rc == GUI_QUIT) {
            return rc;
        }
    }
}

int gui_home(gui_app *app)
{
    gui_menu_item items[18];
    int n = 0;
    if (app->room_id > 0) {
        items[n++] = (gui_menu_item){"Climate", gui_climate};
        items[n++] = (gui_menu_item){"Alerts", gui_alerts};
        items[n++] = (gui_menu_item){"Tasks", gui_tasks};
        items[n++] = (gui_menu_item){"Setup", gui_setup};
        items[n++] = (gui_menu_item){"Plants", gui_plants};
        items[n++] = (gui_menu_item){"Mix", gui_mix};
        items[n++] = (gui_menu_item){"Irrigation", gui_irrigation};
        items[n++] = (gui_menu_item){"Harvest", gui_harvest};
        items[n++] = (gui_menu_item){"Scout", gui_scout};
        items[n++] = (gui_menu_item){"Cost", gui_cost};
    } else {
        items[n++] = (gui_menu_item){"Alerts", gui_alerts};
        items[n++] = (gui_menu_item){"Tasks", gui_tasks};
    }
    items[n++] = (gui_menu_item){"Shelf", gui_shelf};
    items[n++] = (gui_menu_item){"People", gui_people};
    items[n++] = (gui_menu_item){"Units and rates", gui_units};
    items[n++] = (gui_menu_item){"Devices", gui_devices};
    items[n++] = (gui_menu_item){"Backup", gui_backup};
    items[n++] = (gui_menu_item){"Back to rooms", NULL};
    {
        char heading[CANOPY_NAME * 2 + 32];
        snprintf(heading, sizeof heading, "%s\n%s, %s", app->room_name, app->api->name, canopy_role_name(app->api->role));
        return gui_menu(app, heading, items, n);
    }
}

static int reading_line(char *buf, int cap, const char *label, int has, double value, const char *unit)
{
    if (!has) {
        return snprintf(buf, (size_t)cap, "%s: not recorded", label);
    }
    if (unit != NULL && unit[0] != '\0') {
        return snprintf(buf, (size_t)cap, "%s: %.2f %s", label, value, unit);
    }
    return snprintf(buf, (size_t)cap, "%s: %.2f", label, value);
}

int gui_climate(gui_app *app)
{
    for (;;) {
        canopy_climate_view view;
        char lines[10][CANOPY_ACT_MSG + 8];
        const char *items[10];
        int n = 0;
        int choice;
        int rc = gui_check(app, canopy_api_climate(app->api, app->room_id, &view));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        reading_line(lines[n], (int)sizeof lines[n], "Air", view.has_temp, view.temp, canopy_temp_word(view.metric));
        items[n] = lines[n];
        n++;
        reading_line(lines[n], (int)sizeof lines[n], "Humidity", view.has_rh, view.rh, "%");
        items[n] = lines[n];
        n++;
        reading_line(lines[n], (int)sizeof lines[n], "Leaf", view.has_leaf, view.leaf, canopy_temp_word(view.metric));
        items[n] = lines[n];
        n++;
        reading_line(lines[n], (int)sizeof lines[n], "CO2", view.has_co2, view.co2, "ppm");
        items[n] = lines[n];
        n++;
        reading_line(lines[n], (int)sizeof lines[n], "PPFD", view.has_ppfd, view.ppfd, "");
        items[n] = lines[n];
        n++;
        snprintf(lines[n], sizeof lines[n], "%s", view.text);
        items[n] = lines[n];
        n++;
        if (view.week > 0) {
            snprintf(lines[n], sizeof lines[n], "Chart week %d%s", view.week, view.out_of_band ? ", out of band" : "");
            items[n] = lines[n];
            n++;
        }
        items[n] = "Log a reading";
        n++;
        items[n] = "Back";
        n++;
        choice = gui_pick(app, "Climate. Manual readings work without Home Assistant.", items, n);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice == n - 1) {
            return GUI_BACK;
        }
        if (choice == n - 2) {
            const char *kinds[5];
            int roles[5];
            int picked;
            double value = 0;
            char prompt[64];
            int num;
            if (!gui_need_log(app)) {
                if (app->lock_pending) {
                    return GUI_LOCK;
                }
                continue;
            }
            kinds[0] = "Air temperature";
            roles[0] = CANOPY_SENSOR_AIR_TEMP;
            kinds[1] = "Humidity";
            roles[1] = CANOPY_SENSOR_RH;
            kinds[2] = "Leaf temperature";
            roles[2] = CANOPY_SENSOR_LEAF_TEMP;
            kinds[3] = "CO2";
            roles[3] = CANOPY_SENSOR_CO2;
            kinds[4] = "PPFD";
            roles[4] = CANOPY_SENSOR_PPFD;
            picked = gui_pick(app, "Which reading?", kinds, 5);
            if (picked == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (picked < 0) {
                continue;
            }
            snprintf(prompt, sizeof prompt, "Value (%s)",
                     (roles[picked] == CANOPY_SENSOR_AIR_TEMP || roles[picked] == CANOPY_SENSOR_LEAF_TEMP)
                         ? canopy_temp_word(app->api->unit_metric)
                         : (roles[picked] == CANOPY_SENSOR_RH ? "%" : "number"));
            num = gui_ask_number(app, "Stored as F and gallons. The screen uses your units.", prompt, &value, 0, "");
            if (num == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (num != 0) {
                continue;
            }
            rc = gui_check(app, canopy_api_climate_log(app->api, app->room_id, 0, roles[picked], value));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
        }
    }
}

int gui_alerts(gui_app *app)
{
    for (;;) {
        canopy_alert rows[32];
        char lines[34][CANOPY_NOTE + 32];
        const char *items[34];
        int count = 0;
        int truncated = 0;
        int n = 0;
        int i;
        int choice;
        int rc = gui_check(app, canopy_api_alerts(app->api, app->room_id, rows, 32, &count, &truncated));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        for (i = 0; i < count && n < 32; i++) {
            char date[16];
            canopy_api_format_date(rows[i].unix_ms / 1000, date, (int)sizeof date);
            snprintf(lines[n], sizeof lines[n], "%s  %s", date, rows[i].message);
            items[n] = lines[n];
            n++;
        }
        if (n == 0) {
            items[n++] = "No open alerts.";
        } else if (truncated) {
            items[n++] = "32 alerts shown. Older open alerts are not listed.";
        }
        items[n++] = "Back";
        choice = gui_pick(app, "Alerts", items, n);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice >= count) {
            return GUI_BACK;
        }
        if (!gui_need_log(app)) {
            if (app->lock_pending) {
                return GUI_LOCK;
            }
            continue;
        }
        {
            char text[CANOPY_NOTE + 48];
            int yes;
            snprintf(text, sizeof text, "Acknowledge this alert?\n%s", rows[choice].message);
            yes = gui_confirm(app, text);
            if (yes == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (yes != 1) {
                continue;
            }
        }
        rc = gui_check(app, canopy_api_alert_ack(app->api, rows[choice].id));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc == 0) {
            gui_notice(app, app->api->message);
        }
    }
}

int gui_tasks(gui_app *app)
{
    for (;;) {
        canopy_task rows[64];
        char lines[66][CANOPY_NAME + 32];
        const char *items[66];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        int rc = gui_check(app, canopy_api_tasks(app->api, app->room_id, rows, 64, &count));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        for (i = 0; i < count && n < 64; i++) {
            char date[16];
            canopy_api_format_date(rows[i].due_unix, date, (int)sizeof date);
            snprintf(lines[n], sizeof lines[n], "%s  %d min  due %s", rows[i].title, rows[i].minutes, date);
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Add a task";
        }
        items[n++] = "Back";
        choice = gui_pick(app, app->room_id == 0 ? "Tasks with no zone, and every open task." : "Tasks in this room.",
                          items, n == 0 ? 1 : n);
        if (n == 0) {
            return GUI_BACK;
        }
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice == n - 1) {
            return GUI_BACK;
        }
        if (choice >= count) {
            char title[CANOPY_NAME];
            double minutes = 0;
            char due_text[16];
            int64_t due = 0;
            int64_t zone_id = 0;
            int ask;
            if (app->room_id > 0) {
                int zone_rc = gui_select_zone(app);
                if (zone_rc == GUI_LOCK) {
                    return GUI_LOCK;
                }
                if (zone_rc != 0) {
                    continue;
                }
                zone_id = app->zone_id;
            }
            ask = gui_ask(app, "New task", "Title: ", title, (int)sizeof title, 0, "");
            if (ask == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (ask != 0 || title[0] == '\0') {
                continue;
            }
            ask = gui_ask_number(app, "How long should it take? Zero is allowed.", "Minutes: ", &minutes, 0, "0");
            if (ask == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (ask != 0 || minutes < 0) {
                continue;
            }
            ask = gui_ask(app, "Due date. Leave blank for today.", "YYYY-MM-DD: ", due_text, (int)sizeof due_text, 0, "");
            if (ask == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (ask != 0) {
                continue;
            }
            if (due_text[0] != '\0' && canopy_api_parse_date(due_text, &due) != CANOPY_OK) {
                gui_notice(app, "Use a date like 2026-04-01.");
                continue;
            }
            rc = gui_check(app, canopy_api_task_add(app->api, zone_id, title, (int)minutes, due, NULL));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
            continue;
        }
        if (!gui_need_log(app)) {
            if (app->lock_pending) {
                return GUI_LOCK;
            }
            continue;
        }
        {
            char text[CANOPY_NAME + 32];
            int yes;
            snprintf(text, sizeof text, "Mark this task done?\n%s", rows[choice].title);
            yes = gui_confirm(app, text);
            if (yes == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (yes != 1) {
                continue;
            }
        }
        rc = gui_check(app, canopy_api_task_complete(app->api, rows[choice].id));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc == 0) {
            gui_notice(app, app->api->message);
        }
    }
}

static int push_cost_line(char lines[][CANOPY_ACT_MSG], const char **items, int n, const char *text)
{
    const char *cursor = text == NULL ? "" : text;
    if (cursor[0] == '\0' || n >= 8) {
        return n;
    }
    for (;;) {
        const char *nl = strchr(cursor, '\n');
        size_t len = nl != NULL ? (size_t)(nl - cursor) : strlen(cursor);
        if (len >= CANOPY_ACT_MSG) {
            len = CANOPY_ACT_MSG - 1;
        }
        memcpy(lines[n], cursor, len);
        lines[n][len] = '\0';
        items[n] = lines[n];
        n++;
        if (nl == NULL || cursor[len] == '\0' || n >= 8) {
            break;
        }
        cursor = nl + 1;
        if (cursor[0] == '\0') {
            break;
        }
    }
    return n;
}

int gui_cost(gui_app *app)
{
    canopy_cost_view view;
    char lines[12][CANOPY_ACT_MSG];
    const char *items[12];
    int n = 0;
    int zone_rc;
    int rc;
    zone_rc = gui_select_zone(app);
    if (zone_rc != 0) {
        return zone_rc;
    }
    zone_rc = gui_select_batch(app, 0);
    if (zone_rc != 0) {
        return zone_rc;
    }
    rc = gui_check(app, canopy_api_cost(app->api, app->batch_id, &view));
    if (rc == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (rc != 0) {
        return GUI_BACK;
    }
    n = push_cost_line(lines, items, n, view.text);
    if (view.has_dry) {
        snprintf(lines[n], sizeof lines[n], "Dry weight %.0f g", view.dry_g);
        items[n] = lines[n];
        n++;
    }
    if (view.has_per_plant) {
        snprintf(lines[n], sizeof lines[n], "%.1f g per plant", view.g_per_plant);
        items[n] = lines[n];
        n++;
    }
    if (view.has_per_ft2) {
        snprintf(lines[n], sizeof lines[n], "%.2f g per ft2", view.g_per_ft2);
        items[n] = lines[n];
        n++;
    }
    if (view.has_per_watt) {
        snprintf(lines[n], sizeof lines[n], "%.3f g per watt", view.g_per_watt);
        items[n] = lines[n];
        n++;
    }
    items[n++] = "Back";
    if (gui_pick(app, app->batch_name, items, n) == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    return GUI_BACK;
}
