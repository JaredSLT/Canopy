#include "tui_priv.h"

#include <stdio.h>
#include <string.h>

int tui_shelf(tui_app *app)
{
    for (;;) {
        canopy_package rows[64];
        char lines[66][120];
        const char *items[66];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        int rc = tui_check(app, canopy_api_packages(app->api, rows, 64, &count));
        if (rc == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (rc != 0) {
            return TUI_BACK;
        }
        for (i = 0; i < count && n < 64; i++) {
            if (rows[i].has_price) {
                snprintf(lines[n], sizeof lines[n], "%s  %.0f ml left of %.0f  $%.2f", rows[i].product_key,
                         rows[i].remaining_ml, rows[i].size_ml, rows[i].price);
            } else {
                snprintf(lines[n], sizeof lines[n], "%s  %.0f ml left of %.0f  price blank", rows[i].product_key,
                         rows[i].remaining_ml, rows[i].size_ml);
            }
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Add or update a bottle";
        }
        items[n++] = "Back";
        choice = tui_pick(app, "Shelf. A blank price keeps the batch cost blank.", items, n);
        if (choice == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (choice < 0 || choice >= n - 1) {
            return TUI_BACK;
        }
        if (choice >= count) {
            char name[CANOPY_NAME];
            double size = 0;
            double price = 0;
            int has_price = 0;
            if (!tui_need_log(app)) {
                return app->lock_pending ? TUI_LOCK : TUI_BACK;
            }
            rc = tui_ask(app, "Bottle name, matching the mix line.", "Name: ", name, (int)sizeof name, 0, "");
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc != 0 || name[0] == '\0') {
                continue;
            }
            rc = tui_ask_number(app, "Bottle size in millilitres.", "Size ml: ", &size, 0, "");
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc != 0 || size <= 0) {
                tui_notice(app, "A bottle needs a size in millilitres.");
                continue;
            }
            {
                double remaining = size;
                char preset[32];
                int p;
                for (p = 0; p < count; p++) {
                    if (strcmp(rows[p].product_key, name) == 0) {
                        remaining = rows[p].remaining_ml;
                        break;
                    }
                }
                snprintf(preset, sizeof preset, "%.6g", remaining);
                rc = tui_ask_number(app, "Remaining millilitres.", "Remaining ml: ", &remaining, 0, preset);
                if (rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (rc != 0) {
                    continue;
                }
                rc = tui_ask_number(app, "Price. Leave blank if you do not want it in the cost.", "Price: ", &price, 1,
                                    "");
                if (rc == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (rc < 0) {
                    continue;
                }
                has_price = rc == 0;
                rc = tui_check(app, canopy_api_package_save(app->api, name, size, remaining, has_price, price));
            }
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc == 0) {
                tui_notice(app, app->api->message);
            }
        }
    }
}

int tui_people(tui_app *app)
{
    for (;;) {
        canopy_operator rows[32];
        char lines[34][CANOPY_NAME + 24];
        const char *items[34];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        int rc = tui_check(app, canopy_api_operators(app->api, rows, 32, &count));
        if (rc == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (rc != 0) {
            return TUI_BACK;
        }
        for (i = 0; i < count && n < 32; i++) {
            snprintf(lines[n], sizeof lines[n], "%s  %s", rows[i].name, canopy_role_name(rows[i].role));
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_arm(app->api->role)) {
            items[n++] = "Add a person";
        }
        items[n++] = "Back";
        choice = tui_pick(app, "People. There is no delete. The last commander stays.", items, n);
        if (choice == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (choice < 0 || choice >= n - 1) {
            return TUI_BACK;
        }
        if (choice >= count) {
            char name[CANOPY_NAME];
            char pin[8];
            const char *roles[3];
            int role;
            if (!tui_need_commander(app)) {
                return app->lock_pending ? TUI_LOCK : TUI_BACK;
            }
            rc = tui_ask(app, "New person", "Name: ", name, (int)sizeof name, 0, "");
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc != 0 || name[0] == '\0') {
                continue;
            }
            roles[0] = "Viewer";
            roles[1] = "Grower";
            roles[2] = "Commander";
            role = tui_pick(app, "Role", roles, 3);
            memset(pin, 0, sizeof pin);
            if (role == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (role < 0) {
                continue;
            }
            rc = tui_ask(app, "Six-digit PIN", "PIN: ", pin, (int)sizeof pin, 1, "");
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc != 0 || !canopy_pin_format_ok(pin)) {
                memset(pin, 0, sizeof pin);
                tui_notice(app, "PIN is 6 digits.");
                continue;
            }
            rc = tui_check(app, canopy_api_operator_add(app->api, name, pin, role + 1));
            memset(pin, 0, sizeof pin);
            if (rc == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (rc == 0) {
                tui_notice(app, app->api->message);
            }
            continue;
        }
        if (!canopy_role_can_arm(app->api->role)) {
            tui_notice(app, "Only a commander changes people.");
            continue;
        }
        {
            const char *acts[3];
            int act;
            acts[0] = "Change role";
            acts[1] = "Change PIN";
            acts[2] = "Back";
            act = tui_pick(app, rows[choice].name, acts, 3);
            if (act == TUI_PICK_LOCK) {
                return TUI_LOCK;
            }
            if (act == 0) {
                const char *roles[3];
                int role;
                roles[0] = "Viewer";
                roles[1] = "Grower";
                roles[2] = "Commander";
                role = tui_pick(app, "New role", roles, 3);
                if (role == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (role >= 0) {
                    rc = tui_check(app, canopy_api_operator_role(app->api, rows[choice].id, role + 1));
                    if (rc == TUI_PICK_LOCK) {
                        return TUI_LOCK;
                    }
                    if (rc == 0) {
                        tui_notice(app, app->api->message);
                    }
                }
            } else if (act == 1) {
                char pin[8];
                int ask = tui_ask(app, "New six-digit PIN", "PIN: ", pin, (int)sizeof pin, 1, "");
                if (ask == TUI_PICK_LOCK) {
                    return TUI_LOCK;
                }
                if (ask == 0 && canopy_pin_format_ok(pin)) {
                    rc = tui_check(app, canopy_api_operator_pin(app->api, rows[choice].id, pin));
                    memset(pin, 0, sizeof pin);
                    if (rc == TUI_PICK_LOCK) {
                        return TUI_LOCK;
                    }
                    if (rc == 0) {
                        tui_notice(app, app->api->message);
                    }
                } else {
                    memset(pin, 0, sizeof pin);
                }
            }
        }
    }
}

int tui_units(tui_app *app)
{
    const char *items[2];
    char rate_title[160];
    double hourly = 0;
    double kwh = 0;
    int choice;
    int rc;
    int has_hourly;
    int has_kwh;
    items[0] = "Fahrenheit and gallons";
    items[1] = "Celsius and litres";
    choice = tui_pick(app, "Display units. The database stays Fahrenheit and US gallons.", items, 2);
    if (choice == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (choice < 0) {
        return TUI_BACK;
    }
    rc = tui_check(app, canopy_api_units(app->api, choice == 1));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0 && app->api->message[0] != '\0') {
        tui_notice(app, app->api->message);
    }
    snprintf(rate_title, sizeof rate_title, "Hourly labor rate. Leave blank to clear. Current %s.",
             app->api->has_hourly ? "is set" : "is blank");
    rc = tui_ask_number(app, rate_title, "Per hour: ", &hourly, 1, "");
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc < 0) {
        return TUI_BACK;
    }
    has_hourly = rc == 0;
    rc = tui_ask_number(app, "Energy price per kWh. Leave blank to clear.", "Per kWh: ", &kwh, 1, "");
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc < 0) {
        return TUI_BACK;
    }
    has_kwh = rc == 0;
    rc = tui_check(app, canopy_api_rates(app->api, has_hourly, hourly, has_kwh, kwh));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0) {
        tui_notice(app, app->api->message);
    }
    return TUI_BACK;
}

static int send_command(tui_app *app, const canopy_entity *entity)
{
    char pin[8];
    canopy_service_choice choices[4];
    const char *labels[4];
    char value[32];
    char state[256];
    char text[1024];
    int n;
    int i;
    int picked;
    int rc;
    int yes;
    value[0] = '\0';
    if (!entity->writable) {
        tui_notice(app, "This device is mapped as read-only.");
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    if (!tui_need_commander(app)) {
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    rc = tui_ask(app, "Commander PIN. This arms one command.", "PIN: ", pin, (int)sizeof pin, 1, "");
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0) {
        return TUI_BACK;
    }
    rc = tui_check(app, canopy_api_arm(app->api, pin));
    memset(pin, 0, sizeof pin);
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0) {
        return TUI_BACK;
    }
    n = canopy_service_choices(entity->entity_id, choices, 4);
    if (n < 1) {
        canopy_api_disarm(app->api);
        tui_notice(app, "Commands are lights, switches, fans, valves, climate, humidifiers, and numbers.");
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    for (i = 0; i < n; i++) {
        labels[i] = choices[i].label;
    }
    picked = tui_pick(app, entity->entity_id, labels, n);
    if (picked == TUI_PICK_LOCK) {
        canopy_api_disarm(app->api);
        return TUI_LOCK;
    }
    if (picked < 0) {
        canopy_api_disarm(app->api);
        return TUI_BACK;
    }
    if (choices[picked].needs_value) {
        double number = 0;
        rc = tui_ask_number(app, choices[picked].value_label, "Value: ", &number, 0, "");
        if (rc == TUI_PICK_LOCK) {
            canopy_api_disarm(app->api);
            return TUI_LOCK;
        }
        if (rc != 0) {
            canopy_api_disarm(app->api);
            return TUI_BACK;
        }
        snprintf(value, sizeof value, "%.6g", number);
    }
    rc = canopy_api_entity_state(app->api, entity->id, state, (int)sizeof state);
    if (rc != CANOPY_OK) {
        if (tui_check(app, rc) == TUI_PICK_LOCK) {
            canopy_api_disarm(app->api);
            return TUI_LOCK;
        }
        snprintf(state, sizeof state, "no reading");
    }
    snprintf(text, sizeof text, "Operator: %s\nEntity: %s\nState: %s\nMapped as: %s\nPayload: %s.%s %s", app->api->name,
             entity->entity_id, state, canopy_sensor_name(entity->role), choices[picked].domain, choices[picked].service,
             value);
    yes = tui_confirm(app, text);
    if (yes == TUI_PICK_LOCK) {
        canopy_api_disarm(app->api);
        return TUI_LOCK;
    }
    if (yes == 1) {
        rc = tui_check(app, canopy_api_command(app->api, entity->entity_id, choices[picked].domain,
                                              choices[picked].service, value));
        if (rc == 0) {
            tui_notice(app, app->api->message);
        }
    }
    canopy_api_disarm(app->api);
    return app->lock_pending ? TUI_LOCK : TUI_BACK;
}

static int map_pick_room(tui_app *app, int64_t *room_id)
{
    canopy_room rooms[64];
    char lines[64][CANOPY_NAME];
    const char *items[64];
    int count = 0;
    int i;
    int choice;
    int rc;
    if (app->room_id > 0) {
        *room_id = app->room_id;
        return 0;
    }
    rc = tui_check(app, canopy_api_rooms(app->api, rooms, 64, &count));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0) {
        return TUI_BACK;
    }
    if (count <= 0) {
        if (tui_notice(app, "Add a room before mapping a device.") == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        return TUI_BACK;
    }
    for (i = 0; i < count; i++) {
        snprintf(lines[i], sizeof lines[i], "%s", rooms[i].name);
        items[i] = lines[i];
    }
    choice = tui_pick(app, "Which room is this device in?", items, count);
    if (choice == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (choice < 0) {
        return TUI_BACK;
    }
    *room_id = rooms[choice].id;
    return 0;
}

static int map_pick_zone(tui_app *app, int64_t room_id, int64_t *zone_id)
{
    canopy_zone zones[64];
    char lines[64][CANOPY_NAME];
    const char *items[64];
    int count = 0;
    int i;
    int choice;
    int rc = tui_check(app, canopy_api_zones(app->api, room_id, zones, 64, &count));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0) {
        return TUI_BACK;
    }
    if (count <= 0) {
        *zone_id = 0;
        return 0;
    }
    for (i = 0; i < count; i++) {
        snprintf(lines[i], sizeof lines[i], "%s", zones[i].name);
        items[i] = lines[i];
    }
    choice = tui_pick(app, "Which zone is this device in?", items, count);
    if (choice == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (choice < 0) {
        return TUI_BACK;
    }
    *zone_id = zones[choice].id;
    return 0;
}

static int map_device(tui_app *app)
{
    canopy_entity entity;
    const char *roles[9];
    const char *ecs[3];
    const char *yn[2];
    char id[CANOPY_ENTITY];
    int role;
    int writable;
    int ec;
    int rc;
    int i;
    if (!tui_need_commander(app)) {
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    memset(&entity, 0, sizeof entity);
    rc = tui_ask(app, "Home Assistant id, lowercase, like light.flower.", "Entity: ", id, (int)sizeof id, 0, "");
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0 || id[0] == '\0') {
        return TUI_BACK;
    }
    snprintf(entity.entity_id, sizeof entity.entity_id, "%s", id);
    for (i = 0; i < 9; i++) {
        roles[i] = canopy_sensor_name(i + 1);
    }
    role = tui_pick(app, "What is this device for?", roles, 9);
    if (role == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (role < 0) {
        return TUI_BACK;
    }
    entity.role = role + 1;
    yn[0] = "Read only";
    yn[1] = "Commands allowed";
    writable = tui_pick(app, "Can Canopy send commands to it?", yn, 2);
    if (writable == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (writable < 0) {
        return TUI_BACK;
    }
    entity.writable = writable;
    rc = map_pick_room(app, &entity.room_id);
    if (rc != 0) {
        return rc;
    }
    rc = map_pick_zone(app, entity.room_id, &entity.zone_id);
    if (rc != 0) {
        return rc;
    }
    if (entity.role == CANOPY_SENSOR_EC) {
        ecs[0] = "None";
        ecs[1] = "Bulk";
        ecs[2] = "Pore water";
        ec = tui_pick(app, "EC kind", ecs, 3);
        if (ec == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (ec < 0) {
            return TUI_BACK;
        }
        entity.ec_kind = ec;
    }
    rc = tui_check(app, canopy_api_entity_map(app->api, &entity));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0) {
        tui_notice(app, app->api->message);
    }
    return TUI_BACK;
}

int tui_devices(tui_app *app)
{
    for (;;) {
        canopy_entity rows[64];
        char lines[66][160];
        const char *items[66];
        int count = 0;
        int n = 0;
        int shown_ids[64];
        int i;
        int choice;
        int rc = tui_check(app, canopy_api_entities(app->api, rows, 64, &count));
        if (rc == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (rc != 0) {
            canopy_api_disarm(app->api);
            return TUI_BACK;
        }
        for (i = 0; i < count && n < 64; i++) {
            if (app->room_id > 0 && rows[i].room_id != app->room_id) {
                continue;
            }
            snprintf(lines[n], sizeof lines[n], "%s  %s%s", rows[i].entity_id, canopy_sensor_name(rows[i].role),
                     rows[i].writable ? "  writable" : "");
            items[n] = lines[n];
            shown_ids[n] = i;
            n++;
        }
        if (canopy_role_can_arm(app->api->role)) {
            items[n++] = "Map a device";
        }
        items[n++] = "Back";
        choice = tui_pick(app, "Devices. Commands stay armed only on this screen.", items, n);
        if (choice == TUI_PICK_LOCK) {
            canopy_api_disarm(app->api);
            return TUI_LOCK;
        }
        if (choice < 0 || choice == n - 1) {
            canopy_api_disarm(app->api);
            return TUI_BACK;
        }
        if (choice >= n - 1 - (canopy_role_can_arm(app->api->role) ? 1 : 0) &&
            strcmp(items[choice], "Map a device") == 0) {
            if (map_device(app) == TUI_LOCK) {
                return TUI_LOCK;
            }
            continue;
        }
        if (send_command(app, &rows[shown_ids[choice]]) == TUI_LOCK) {
            return TUI_LOCK;
        }
    }
}

int tui_backup(tui_app *app)
{
    char path[512];
    int yes;
    int rc;
    if (!tui_need_commander(app)) {
        return app->lock_pending ? TUI_LOCK : TUI_BACK;
    }
    yes = tui_confirm(app, "Copy the farm database into the backups folder?");
    if (yes == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (yes != 1) {
        return TUI_BACK;
    }
    rc = tui_check(app, canopy_api_backup(app->api, path, (int)sizeof path));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc == 0) {
        char text[576];
        snprintf(text, sizeof text, "Backup saved.\n%s", path);
        tui_notice(app, text);
    }
    return TUI_BACK;
}
