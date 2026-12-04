#include "tui_priv.h"

#include <stdio.h>
#include <string.h>

static int keep_alive(EObjectType type, void *object, void *client, chtype input)
{
    tui_app *app = client;
    int64_t now = canopy_clock_realtime_ms(NULL);
    (void)type;
    (void)object;
    if (input != KEY_ERROR) {
        app->last_input_ms = now;
        return 1;
    }
    if (app->api->token[0] != '\0' && app->last_input_ms > 0 && now - app->last_input_ms >= CANOPY_IDLE_MS) {
        app->lock_pending = 1;
        return 1;
    }
    if (app->api->token[0] != '\0' && (app->touch_tried_ms == 0 || now - app->touch_tried_ms >= 60000)) {
        int status;
        app->touch_tried_ms = now;
        status = canopy_api_touch(app->api, now);
        if (status != CANOPY_OK && canopy_message_needs_login(app->api->message)) {
            app->api->token[0] = '\0';
            app->lock_pending = 1;
            return 1;
        }
    }
    /* A one-second timeout is not a key. Returning 0 keeps the widget open. */
    return 0;
}

static void arm_wait(void *widget)
{
    WINDOW *win = InputWindowOf(widget);
    if (win != NULL) {
        wtimeout(win, 1000);
    }
}

void tui_mark_active(tui_app *app)
{
    int64_t now = canopy_clock_realtime_ms(NULL);
    app->last_input_ms = now;
    app->touch_tried_ms = now;
    app->lock_pending = 0;
}

void tui_force_lock(tui_app *app)
{
    if (app->api->name[0] != '\0') {
        snprintf(app->held_name, sizeof app->held_name, "%s", app->api->name);
    }
    if (app->api->token[0] != '\0') {
        canopy_api_disarm(app->api);
        canopy_api_logout(app->api);
    }
    app->api->token[0] = '\0';
    app->api->armed = 0;
    app->room_id = 0;
    app->room_name[0] = '\0';
    app->zone_id = 0;
    app->zone_name[0] = '\0';
    app->batch_id = 0;
    app->batch_name[0] = '\0';
    app->active_batch_id = 0;
    app->lock_pending = 0;
    tui_mark_active(app);
}

int tui_pick(tui_app *app, const char *title, const char *const *items, int count)
{
    CDKSCROLL *scroll;
    int choice;
    EExitType exit_type;
    int locked;
    if (count < 1 || items == NULL) {
        return TUI_PICK_BACK;
    }
    eraseCDKScreen(app->screen);
    scroll = newCDKScroll(app->screen, CENTER, CENTER, RIGHT, -2, -2, title == NULL ? "Canopy" : title,
                          (CDK_CSTRING2)items, count, TRUE, A_REVERSE, TRUE, FALSE);
    if (scroll == NULL) {
        return TUI_PICK_BACK;
    }
    setCDKScrollPreProcess(scroll, keep_alive, app);
    arm_wait(scroll);
    choice = activateCDKScroll(scroll, NULL);
    locked = app->lock_pending;
    exit_type = ExitTypeOf(scroll);
    destroyCDKScroll(scroll);
    if (locked || exit_type == vERROR) {
        return TUI_PICK_LOCK;
    }
    if (exit_type != vNORMAL || choice < 0 || choice >= count) {
        return TUI_PICK_BACK;
    }
    return choice;
}

int tui_ask(tui_app *app, const char *title, const char *label, char *buf, int cap, int hidden, const char *initial)
{
    CDKENTRY *entry;
    char *value;
    char copy[512];
    char preset[512];
    EExitType exit_type;
    int locked;
    int width;
    EDisplayType kind = hidden ? vHMIXED : vMIXED;
    if (buf == NULL || cap < 2) {
        return TUI_PICK_BACK;
    }
    /* Callers pass the same buffer for the answer and the initial text. */
    preset[0] = '\0';
    if (initial != NULL && initial[0] != '\0') {
        snprintf(preset, sizeof preset, "%s", initial);
    }
    buf[0] = '\0';
    width = cap - 1 > 32 ? 32 : cap - 1;
    eraseCDKScreen(app->screen);
    entry = newCDKEntry(app->screen, CENTER, CENTER, title == NULL ? "" : title, label == NULL ? "" : label, A_NORMAL,
                        '_', kind, width, 0, cap - 1, TRUE, FALSE);
    if (entry == NULL) {
        entry = newCDKEntry(app->screen, CENTER, CENTER, title == NULL ? "" : title, label == NULL ? "" : label,
                            A_NORMAL, '_', kind, 12, 0, cap - 1, TRUE, FALSE);
    }
    if (entry == NULL) {
        return TUI_PICK_BACK;
    }
    if (preset[0] != '\0') {
        setCDKEntryValue(entry, preset);
    }
    setCDKEntryPreProcess(entry, keep_alive, app);
    arm_wait(entry);
    value = activateCDKEntry(entry, NULL);
    copy[0] = '\0';
    if (value != NULL) {
        snprintf(copy, sizeof copy, "%s", value);
    }
    locked = app->lock_pending;
    exit_type = ExitTypeOf(entry);
    destroyCDKEntry(entry);
    if (locked || exit_type == vERROR) {
        return TUI_PICK_LOCK;
    }
    if (exit_type != vNORMAL) {
        return TUI_PICK_BACK;
    }
    snprintf(buf, (size_t)cap, "%s", copy);
    return 0;
}

int tui_notice(tui_app *app, const char *text)
{
    const char *items[1];
    char title[CANOPY_NOTE + 32];
    int choice;
    items[0] = "Continue";
    snprintf(title, sizeof title, "%s", text == NULL || text[0] == '\0' ? "Done." : text);
    choice = tui_pick(app, title, items, 1);
    return choice == TUI_PICK_LOCK ? TUI_PICK_LOCK : 0;
}

int tui_confirm(tui_app *app, const char *text)
{
    const char *items[2];
    char title[640];
    int choice;
    items[0] = "Cancel";
    items[1] = "Confirm";
    snprintf(title, sizeof title, "%s", text == NULL ? "Confirm?" : text);
    choice = tui_pick(app, title, items, 2);
    if (choice == TUI_PICK_LOCK) {
        return TUI_PICK_LOCK;
    }
    return choice == 1 ? 1 : 0;
}

int tui_check(tui_app *app, int status)
{
    if (app->lock_pending) {
        return TUI_PICK_LOCK;
    }
    if (status == CANOPY_ERR_DENIED && canopy_message_needs_login(app->api->message)) {
        app->api->token[0] = '\0';
        app->lock_pending = 1;
        return TUI_PICK_LOCK;
    }
    if (status != CANOPY_OK && status != CANOPY_ERR_CONFLICT) {
        if (tui_notice(app, app->api->message[0] != '\0' ? app->api->message : "That did not work.") == TUI_PICK_LOCK) {
            return TUI_PICK_LOCK;
        }
        return -1;
    }
    return 0;
}

int tui_menu(tui_app *app, const char *title, const tui_menu_item *items, int count)
{
    const char *labels[32];
    int i;
    int choice;
    int rc;
    if (count < 1 || count > 32) {
        return TUI_BACK;
    }
    for (;;) {
        for (i = 0; i < count; i++) {
            labels[i] = items[i].label;
        }
        choice = tui_pick(app, title, labels, count);
        if (choice == TUI_PICK_LOCK) {
            return TUI_LOCK;
        }
        if (choice < 0) {
            return TUI_BACK;
        }
        if (items[choice].fn == NULL) {
            return TUI_BACK;
        }
        rc = items[choice].fn(app);
        if (rc == TUI_LOCK || rc == TUI_QUIT) {
            return rc;
        }
    }
}

int tui_ask_number(tui_app *app, const char *title, const char *label, double *out, int blank_ok, const char *initial)
{
    char buf[64];
    int rc = tui_ask(app, title, label, buf, (int)sizeof buf, 0, initial);
    if (rc != 0) {
        return rc;
    }
    if (buf[0] == '\0') {
        if (blank_ok) {
            return 1;
        }
        tui_notice(app, "Enter a number. Use a dot for the decimal.");
        return -1;
    }
    if (canopy_parse_double(buf, out) != 0) {
        tui_notice(app, "That is not a number. Use a dot for the decimal.");
        return -1;
    }
    return 0;
}

int tui_need_log(tui_app *app)
{
    if (canopy_role_can_log(app->api->role)) {
        return 1;
    }
    if (tui_notice(app, "Your role can look, not change records.") == TUI_PICK_LOCK) {
        app->lock_pending = 1;
    }
    return 0;
}

int tui_need_commander(tui_app *app)
{
    if (canopy_role_can_arm(app->api->role)) {
        return 1;
    }
    if (tui_notice(app, "Only a commander can do that.") == TUI_PICK_LOCK) {
        app->lock_pending = 1;
    }
    return 0;
}

static int bubble(int rc)
{
    if (rc == TUI_PICK_LOCK || rc == TUI_LOCK) {
        return TUI_LOCK;
    }
    return TUI_BACK;
}

int tui_select_zone(tui_app *app)
{
    canopy_zone zones[64];
    char lines[64][CANOPY_NAME + 48];
    const char *items[64];
    int count = 0;
    int i;
    int choice;
    int rc;
    if (app->room_id <= 0) {
        return bubble(tui_notice(app, "Pick a room before choosing a zone."));
    }
    rc = tui_check(app, canopy_api_zones(app->api, app->room_id, zones, 64, &count));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0) {
        return TUI_BACK;
    }
    if (count <= 0) {
        return bubble(tui_notice(app, "This room has no zone yet. Add one in Setup."));
    }
    for (i = 0; i < count; i++) {
        if (zones[i].has_area) {
            snprintf(lines[i], sizeof lines[i], "%s  %.0f ft2", zones[i].name, zones[i].area_ft2);
        } else {
            snprintf(lines[i], sizeof lines[i], "%s", zones[i].name);
        }
        items[i] = lines[i];
    }
    choice = tui_pick(app, "Zone", items, count);
    if (choice < 0) {
        return choice == TUI_PICK_LOCK ? TUI_LOCK : TUI_BACK;
    }
    app->zone_id = zones[choice].id;
    snprintf(app->zone_name, sizeof app->zone_name, "%s", zones[choice].name);
    return 0;
}

int tui_select_batch(tui_app *app, int allow_new)
{
    canopy_batch rows[64];
    char lines[65][160];
    const char *items[65];
    int count = 0;
    int shown;
    int i;
    int choice;
    int rc;
    if (app->zone_id <= 0) {
        return TUI_BACK;
    }
    rc = tui_check(app, canopy_api_batches(app->api, app->zone_id, rows, 64, &count));
    if (rc == TUI_PICK_LOCK) {
        return TUI_LOCK;
    }
    if (rc != 0) {
        return TUI_BACK;
    }
    shown = count;
    for (i = 0; i < count; i++) {
        canopy_batch_summary(&rows[i], app->api->unit_metric, lines[i], (int)sizeof lines[i]);
        items[i] = lines[i];
    }
    if (allow_new && canopy_role_can_log(app->api->role) && shown < 65) {
        snprintf(lines[shown], sizeof lines[shown], "New batch");
        items[shown] = lines[shown];
        shown++;
    }
    if (shown == 0) {
        return bubble(tui_notice(app, "This zone has no batch yet."));
    }
    choice = tui_pick(app, app->zone_name[0] != '\0' ? app->zone_name : "Batch", items, shown);
    if (choice < 0) {
        return choice == TUI_PICK_LOCK ? TUI_LOCK : TUI_BACK;
    }
    if (choice >= count) {
        canopy_batch fresh;
        int edit;
        canopy_batch_clear(&fresh);
        fresh.zone_id = app->zone_id;
        edit = tui_batch_edit(app, &fresh);
        if (edit == TUI_LOCK) {
            return TUI_LOCK;
        }
        if (fresh.id <= 0) {
            return TUI_BACK;
        }
        app->batch_id = fresh.id;
        snprintf(app->batch_name, sizeof app->batch_name, "%s", fresh.name);
        return 0;
    }
    app->batch_id = rows[choice].id;
    snprintf(app->batch_name, sizeof app->batch_name, "%s", rows[choice].name);
    return 0;
}
