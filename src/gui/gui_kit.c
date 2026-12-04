#include "gui_priv.h"

#include <stdio.h>
#include <string.h>

static const char GUI_CSS[] =
    "window, window.background {"
    "  background-color: #121612;"
    "  color: #f4f7f1;"
    "}"
    "headerbar {"
    "  background-color: #1a221c;"
    "  background-image: none;"
    "  color: #f4f7f1;"
    "  min-height: 48px;"
    "}"
    "headerbar label, headerbar button, headerbar button label { color: #f4f7f1; }"
    "label { color: #f4f7f1; }"
    "label.screen-title {"
    "  font-size: 22px;"
    "  font-weight: 700;"
    "  margin: 16px;"
    "}"
    "button.canopy-choice, button.canopy-dialog, button.lock {"
    "  min-height: 48px;"
    "  min-width: 48px;"
    "  font-size: 18px;"
    "  padding: 12px 16px;"
    "  background-color: #243028;"
    "  background-image: none;"
    "  color: #f4f7f1;"
    "  border: 1px solid #8ea392;"
    "  border-radius: 6px;"
    "}"
    "button.canopy-choice label, button.canopy-dialog label, button.lock label {"
    "  color: #f4f7f1;"
    "}"
    "button.canopy-choice:hover, button.canopy-dialog:hover, button.lock:hover,"
    "button.canopy-choice:active, button.canopy-dialog:active, button.lock:active,"
    "button.canopy-choice:focus, button.canopy-dialog:focus, button.lock:focus,"
    "button.canopy-choice:focus-visible, button.canopy-dialog:focus-visible, button.lock:focus-visible {"
    "  background-color: #314338;"
    "  background-image: none;"
    "  color: #f4f7f1;"
    "  outline: 3px solid #e2f08a;"
    "}"
    "button.canopy-bench, button.canopy-bench label { font-size: 22px; }"
    "button.canopy-warn, button.canopy-warn label { color: #ffb0a0; }"
    "button.lock {"
    "  background-color: #3a2a22;"
    "}"
    "entry {"
    "  min-height: 48px;"
    "  font-size: 18px;"
    "  background-color: #1c2620;"
    "  background-image: none;"
    "  color: #f4f7f1;"
    "  caret-color: #f4f7f1;"
    "}";

static void gui_wait(gui_app *app)
{
    app->loop = g_main_loop_new(NULL, FALSE);
    g_main_loop_run(app->loop);
    g_main_loop_unref(app->loop);
    app->loop = NULL;
}

static void gui_note_input(gui_app *app)
{
    app->last_input_ms = canopy_clock_realtime_ms(NULL);
}

static void gui_clear_body(gui_app *app)
{
    GtkWidget *child = gtk_widget_get_first_child(app->body);
    while (child != NULL) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(app->body), child);
        child = next;
    }
}

static void gui_refresh_header(gui_app *app)
{
    char who[CANOPY_NAME + 32];
    const char *room = app->room_name[0] != '\0' ? app->room_name : "Canopy";
    gtk_label_set_text(GTK_LABEL(app->room_label), room);
    if (app->api->token[0] != '\0' && app->api->name[0] != '\0') {
        snprintf(who, sizeof who, "%s, %s", app->api->name, canopy_role_name(app->api->role));
        gtk_label_set_text(GTK_LABEL(app->who_label), who);
        gtk_widget_set_visible(app->lock_button, TRUE);
    } else if (app->held_name[0] != '\0') {
        snprintf(who, sizeof who, "Locked, %s", app->held_name);
        gtk_label_set_text(GTK_LABEL(app->who_label), who);
        gtk_widget_set_visible(app->lock_button, FALSE);
    } else {
        gtk_label_set_text(GTK_LABEL(app->who_label), "");
        gtk_widget_set_visible(app->lock_button, FALSE);
    }
}

static void on_choice(GtkButton *button, gpointer user)
{
    gui_app *app = user;
    gui_note_input(app);
    app->choice = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "idx"));
    if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
        g_main_loop_quit(app->loop);
    }
}

static void on_lock_clicked(GtkButton *button, gpointer user)
{
    gui_app *app = user;
    (void)button;
    app->lock_pending = 1;
    app->choice = GUI_PICK_LOCK;
    if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
        g_main_loop_quit(app->loop);
    }
}

static gboolean on_key(GtkEventControllerKey *controller, guint keyval, guint keycode, GdkModifierType state,
                       gpointer user)
{
    gui_app *app = user;
    (void)controller;
    (void)keycode;
    (void)state;
    gui_note_input(app);
    if (app->modal_depth > 0 || keyval != GDK_KEY_Escape) {
        return FALSE;
    }
    if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
        app->choice = GUI_PICK_BACK;
        g_main_loop_quit(app->loop);
        return TRUE;
    }
    return FALSE;
}

static gboolean on_legacy(GtkEventControllerLegacy *controller, GdkEvent *event, gpointer user)
{
    gui_app *app = user;
    GdkEventType kind = gdk_event_get_event_type(event);
    (void)controller;
    if (kind == GDK_BUTTON_PRESS || kind == GDK_TOUCH_BEGIN || kind == GDK_KEY_PRESS) {
        gui_note_input(app);
    }
    return FALSE;
}

static gboolean on_close_request(GtkWindow *window, gpointer user)
{
    gui_app *app = user;
    (void)window;
    app->quit = 1;
    app->choice = GUI_PICK_BACK;
    if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
        g_main_loop_quit(app->loop);
    }
    return TRUE;
}

static gboolean on_tick(gpointer user)
{
    gui_app *app = user;
    int64_t now = canopy_clock_realtime_ms(NULL);
    int status;
    if (app->lock_pending || app->api->token[0] == '\0') {
        return G_SOURCE_CONTINUE;
    }
    if (app->last_input_ms > 0 && now - app->last_input_ms >= CANOPY_IDLE_MS) {
        app->lock_pending = 1;
        app->choice = GUI_PICK_LOCK;
        if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
            g_main_loop_quit(app->loop);
        }
        return G_SOURCE_CONTINUE;
    }
    if (app->touch_tried_ms == 0 || now - app->touch_tried_ms >= 60000) {
        app->touch_tried_ms = now;
        status = canopy_api_touch(app->api, now);
        if (status != CANOPY_OK && canopy_message_needs_login(app->api->message)) {
            app->api->token[0] = '\0';
            app->lock_pending = 1;
            app->choice = GUI_PICK_LOCK;
            if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
                g_main_loop_quit(app->loop);
            }
        }
    }
    return G_SOURCE_CONTINUE;
}

static void gui_style(gui_app *app)
{
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css, GUI_CSS);
    gtk_style_context_add_provider_for_display(gtk_widget_get_display(app->window), GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
}

void gui_build_window(gui_app *app)
{
    GtkWidget *header;
    GtkWidget *titles;
    GtkWidget *root;
    GtkEventController *keys;
    GtkEventController *legacy;
    app->window = gtk_application_window_new(app->application);
    gtk_window_set_title(GTK_WINDOW(app->window), "Canopy");
    gtk_window_set_default_size(GTK_WINDOW(app->window), 960, 720);
    gtk_widget_add_css_class(app->window, "canopy-app");
    header = gtk_header_bar_new();
    titles = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    app->room_label = gtk_label_new("Canopy");
    app->who_label = gtk_label_new("");
    gtk_widget_set_halign(app->room_label, GTK_ALIGN_START);
    gtk_widget_set_halign(app->who_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(titles), app->room_label);
    gtk_box_append(GTK_BOX(titles), app->who_label);
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), titles);
    app->lock_button = gtk_button_new_with_label("Lock");
    gtk_widget_set_size_request(app->lock_button, 48, 48);
    gtk_widget_add_css_class(app->lock_button, "lock");
    gtk_widget_set_visible(app->lock_button, FALSE);
    g_signal_connect(app->lock_button, "clicked", G_CALLBACK(on_lock_clicked), app);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), app->lock_button);
    gtk_window_set_titlebar(GTK_WINDOW(app->window), header);
    root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    app->body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(app->body, TRUE);
    gtk_box_append(GTK_BOX(root), app->body);
    gtk_window_set_child(GTK_WINDOW(app->window), root);
    keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), app);
    gtk_widget_add_controller(app->window, keys);
    legacy = gtk_event_controller_legacy_new();
    gtk_event_controller_set_propagation_phase(legacy, GTK_PHASE_CAPTURE);
    g_signal_connect(legacy, "event", G_CALLBACK(on_legacy), app);
    gtk_widget_add_controller(app->window, legacy);
    g_signal_connect(app->window, "close-request", G_CALLBACK(on_close_request), app);
    gui_style(app);
    app->tick_id = g_timeout_add(1000, on_tick, app);
    gtk_window_present(GTK_WINDOW(app->window));
}

void gui_mark_active(gui_app *app)
{
    int64_t now = canopy_clock_realtime_ms(NULL);
    app->last_input_ms = now;
    app->touch_tried_ms = now;
    app->lock_pending = 0;
}

void gui_force_lock(gui_app *app)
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
    gui_mark_active(app);
}

int gui_pick(gui_app *app, const char *title, const char *const *items, int count)
{
    GtkWidget *heading;
    GtkWidget *scroll;
    GtkWidget *box;
    GtkWidget *first = NULL;
    int bench;
    int i;
    if (app->quit) {
        return GUI_PICK_QUIT;
    }
    if (app->lock_pending) {
        return GUI_PICK_LOCK;
    }
    if (count < 1 || items == NULL) {
        return GUI_PICK_BACK;
    }
    gui_clear_body(app);
    gui_refresh_header(app);
    heading = gtk_label_new(title == NULL ? "Canopy" : title);
    gtk_label_set_wrap(GTK_LABEL(heading), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(heading), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(heading), 0);
    gtk_label_set_max_width_chars(GTK_LABEL(heading), 48);
    gtk_widget_set_hexpand(heading, TRUE);
    gtk_widget_add_css_class(heading, "screen-title");
    if (title != NULL && strstr(title, "fingerprint") != NULL) {
        gtk_label_set_selectable(GTK_LABEL(heading), TRUE);
    }
    gtk_box_append(GTK_BOX(app->body), heading);
    scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 8);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_valign(box, GTK_ALIGN_START);
    bench = title != NULL && strstr(title, "Mix") != NULL;
    for (i = 0; i < count; i++) {
        GtkWidget *button = gtk_button_new();
        GtkWidget *text = gtk_label_new(items[i] == NULL ? "" : items[i]);
        gtk_label_set_wrap(GTK_LABEL(text), TRUE);
        gtk_label_set_wrap_mode(GTK_LABEL(text), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_justify(GTK_LABEL(text), GTK_JUSTIFY_CENTER);
        gtk_label_set_max_width_chars(GTK_LABEL(text), 46);
        gtk_label_set_xalign(GTK_LABEL(text), 0.5);
        gtk_button_set_child(GTK_BUTTON(button), text);
        gtk_widget_set_hexpand(button, TRUE);
        gtk_widget_set_size_request(button, -1, 48);
        gtk_widget_add_css_class(button, "canopy-choice");
        if (bench) {
            gtk_widget_add_css_class(button, "canopy-bench");
        }
        if (items[i] != NULL && strstr(items[i], "out of band") != NULL) {
            gtk_widget_add_css_class(button, "canopy-warn");
        }
        g_object_set_data(G_OBJECT(button), "idx", GINT_TO_POINTER(i));
        g_signal_connect(button, "clicked", G_CALLBACK(on_choice), app);
        gtk_box_append(GTK_BOX(box), button);
        if (first == NULL) {
            first = button;
        }
    }
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), box);
    gtk_box_append(GTK_BOX(app->body), scroll);
    if (first != NULL) {
        gtk_widget_grab_focus(first);
    }
    app->choice = GUI_PICK_BACK;
    gui_wait(app);
    if (app->quit) {
        return GUI_PICK_QUIT;
    }
    if (app->lock_pending || app->choice == GUI_PICK_LOCK) {
        return GUI_PICK_LOCK;
    }
    if (app->choice < 0 || app->choice >= count) {
        return GUI_PICK_BACK;
    }
    return app->choice;
}

static void on_accept(GtkButton *button, gpointer user)
{
    gui_app *app = user;
    const char *text;
    (void)button;
    gui_note_input(app);
    text = app->entry == NULL ? "" : gtk_editable_get_text(GTK_EDITABLE(app->entry));
    snprintf(app->ask_buf, sizeof app->ask_buf, "%s", text == NULL ? "" : text);
    app->choice = 0;
    if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
        g_main_loop_quit(app->loop);
    }
}

static void on_cancel(GtkButton *button, gpointer user)
{
    gui_app *app = user;
    (void)button;
    gui_note_input(app);
    app->ask_buf[0] = '\0';
    app->choice = GUI_PICK_BACK;
    if (app->loop != NULL && g_main_loop_is_running(app->loop)) {
        g_main_loop_quit(app->loop);
    }
}

static gboolean on_dialog_key(GtkEventControllerKey *controller, guint keyval, guint keycode, GdkModifierType state,
                              gpointer user)
{
    gui_app *app = user;
    (void)controller;
    (void)keycode;
    (void)state;
    gui_note_input(app);
    if (keyval != GDK_KEY_Escape) {
        return FALSE;
    }
    on_cancel(NULL, app);
    return TRUE;
}

int gui_ask(gui_app *app, const char *title, const char *label, char *buf, int cap, int hidden, const char *initial)
{
    GtkWidget *dialog;
    GtkWidget *box;
    GtkWidget *heading;
    GtkWidget *field;
    GtkWidget *entry;
    GtkWidget *row;
    GtkWidget *cancel;
    GtkWidget *accept;
    GtkEventController *keys;
    char preset[512];
    int length;
    if (buf == NULL || cap < 2) {
        return GUI_PICK_BACK;
    }
    /* Callers pass the same buffer for the answer and the initial text. */
    preset[0] = '\0';
    if (initial != NULL && initial[0] != '\0') {
        snprintf(preset, sizeof preset, "%s", initial);
    }
    buf[0] = '\0';
    if (app->quit) {
        return GUI_PICK_QUIT;
    }
    if (app->lock_pending) {
        return GUI_PICK_LOCK;
    }
    dialog = gtk_window_new();
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_title(GTK_WINDOW(dialog), "Canopy");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 520, 280);
    gtk_widget_add_css_class(dialog, "canopy-app");
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    heading = gtk_label_new(title == NULL ? "" : title);
    gtk_label_set_wrap(GTK_LABEL(heading), TRUE);
    gtk_label_set_xalign(GTK_LABEL(heading), 0);
    gtk_widget_add_css_class(heading, "screen-title");
    field = gtk_label_new(label == NULL ? "" : label);
    gtk_label_set_xalign(GTK_LABEL(field), 0);
    entry = gtk_entry_new();
    length = cap - 1;
    if (length > 256) {
        length = 256;
    }
    gtk_widget_set_size_request(entry, -1, 48);
    gtk_entry_set_max_length(GTK_ENTRY(entry), length);
    if (hidden) {
        gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);
        gtk_entry_set_input_purpose(GTK_ENTRY(entry), GTK_INPUT_PURPOSE_PIN);
    }
    if (preset[0] != '\0') {
        gtk_editable_set_text(GTK_EDITABLE(entry), preset);
        gtk_editable_set_position(GTK_EDITABLE(entry), -1);
    }
    gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
    cancel = gtk_button_new_with_label("Cancel");
    accept = gtk_button_new_with_label("Accept");
    gtk_widget_set_size_request(cancel, 48, 48);
    gtk_widget_set_size_request(accept, 48, 48);
    gtk_widget_add_css_class(cancel, "canopy-dialog");
    gtk_widget_add_css_class(accept, "canopy-dialog");
    gtk_widget_set_name(entry, "canopy-entry");
    gtk_widget_set_name(accept, "canopy-accept");
    gtk_widget_set_name(cancel, "canopy-cancel");
    g_signal_connect(cancel, "clicked", G_CALLBACK(on_cancel), app);
    g_signal_connect(accept, "clicked", G_CALLBACK(on_accept), app);
    gtk_box_append(GTK_BOX(row), cancel);
    gtk_box_append(GTK_BOX(row), accept);
    gtk_box_append(GTK_BOX(box), heading);
    gtk_box_append(GTK_BOX(box), field);
    gtk_box_append(GTK_BOX(box), entry);
    gtk_box_append(GTK_BOX(box), row);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    gtk_window_set_default_widget(GTK_WINDOW(dialog), accept);
    keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_dialog_key), app);
    gtk_widget_add_controller(dialog, keys);
    app->entry = entry;
    app->ask_buf[0] = '\0';
    app->choice = GUI_PICK_BACK;
    app->modal_depth++;
    gtk_window_present(GTK_WINDOW(dialog));
    gtk_widget_grab_focus(entry);
    gui_wait(app);
    app->modal_depth--;
    app->entry = NULL;
    gtk_window_destroy(GTK_WINDOW(dialog));
    if (app->quit) {
        memset(app->ask_buf, 0, sizeof app->ask_buf);
        return GUI_PICK_QUIT;
    }
    if (app->lock_pending || app->choice == GUI_PICK_LOCK) {
        memset(app->ask_buf, 0, sizeof app->ask_buf);
        return GUI_PICK_LOCK;
    }
    if (app->choice != 0) {
        memset(app->ask_buf, 0, sizeof app->ask_buf);
        return GUI_PICK_BACK;
    }
    snprintf(buf, (size_t)cap, "%s", app->ask_buf);
    memset(app->ask_buf, 0, sizeof app->ask_buf);
    return 0;
}

int gui_notice(gui_app *app, const char *text)
{
    const char *items[1];
    char title[CANOPY_NOTE + 32];
    int choice;
    items[0] = "Continue";
    snprintf(title, sizeof title, "%s", text == NULL || text[0] == '\0' ? "Done." : text);
    choice = gui_pick(app, title, items, 1);
    if (choice == GUI_PICK_QUIT) {
        return GUI_PICK_QUIT;
    }
    return choice == GUI_PICK_LOCK ? GUI_PICK_LOCK : 0;
}

int gui_confirm(gui_app *app, const char *text)
{
    const char *items[2];
    char title[640];
    int choice;
    items[0] = "Cancel";
    items[1] = "Confirm";
    snprintf(title, sizeof title, "%s", text == NULL ? "Confirm?" : text);
    choice = gui_pick(app, title, items, 2);
    if (choice == GUI_PICK_LOCK || choice == GUI_PICK_QUIT) {
        return choice;
    }
    return choice == 1 ? 1 : 0;
}

int gui_check(gui_app *app, int status)
{
    if (app->quit) {
        return GUI_PICK_QUIT;
    }
    if (app->lock_pending) {
        return GUI_PICK_LOCK;
    }
    if (status == CANOPY_ERR_DENIED && canopy_message_needs_login(app->api->message)) {
        app->api->token[0] = '\0';
        app->lock_pending = 1;
        return GUI_PICK_LOCK;
    }
    if (status != CANOPY_OK && status != CANOPY_ERR_CONFLICT) {
        int notice = gui_notice(app, app->api->message[0] != '\0' ? app->api->message : "That did not work.");
        if (notice == GUI_PICK_LOCK || notice == GUI_PICK_QUIT) {
            return notice;
        }
        return -1;
    }
    return 0;
}

int gui_menu(gui_app *app, const char *title, const gui_menu_item *items, int count)
{
    const char *labels[32];
    int i;
    int choice;
    int rc;
    if (count < 1 || count > 32) {
        return GUI_BACK;
    }
    for (;;) {
        if (app->quit) {
            return GUI_QUIT;
        }
        for (i = 0; i < count; i++) {
            labels[i] = items[i].label;
        }
        choice = gui_pick(app, title, labels, count);
        if (choice == GUI_PICK_QUIT) {
            return GUI_QUIT;
        }
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0) {
            return GUI_BACK;
        }
        if (items[choice].fn == NULL) {
            return GUI_BACK;
        }
        rc = items[choice].fn(app);
        if (rc == GUI_LOCK || rc == GUI_QUIT) {
            return rc;
        }
    }
}

int gui_ask_number(gui_app *app, const char *title, const char *label, double *out, int blank_ok, const char *initial)
{
    char buf[64];
    int rc = gui_ask(app, title, label, buf, (int)sizeof buf, 0, initial);
    if (rc != 0) {
        return rc;
    }
    if (buf[0] == '\0') {
        if (blank_ok) {
            return 1;
        }
        gui_notice(app, "Enter a number. Use a dot for the decimal.");
        return -1;
    }
    if (canopy_parse_double(buf, out) != 0) {
        gui_notice(app, "That is not a number. Use a dot for the decimal.");
        return -1;
    }
    return 0;
}

int gui_need_log(gui_app *app)
{
    if (canopy_role_can_log(app->api->role)) {
        return 1;
    }
    if (gui_notice(app, "Your role can look, not change records.") == GUI_PICK_LOCK) {
        app->lock_pending = 1;
    }
    return 0;
}

int gui_need_commander(gui_app *app)
{
    if (canopy_role_can_arm(app->api->role)) {
        return 1;
    }
    if (gui_notice(app, "Only a commander can do that.") == GUI_PICK_LOCK) {
        app->lock_pending = 1;
    }
    return 0;
}

static int bubble(int rc)
{
    if (rc == GUI_PICK_QUIT || rc == GUI_QUIT) {
        return GUI_QUIT;
    }
    if (rc == GUI_PICK_LOCK || rc == GUI_LOCK) {
        return GUI_LOCK;
    }
    return GUI_BACK;
}

int gui_select_zone(gui_app *app)
{
    canopy_zone zones[64];
    char lines[64][CANOPY_NAME + 48];
    const char *items[64];
    int count = 0;
    int i;
    int choice;
    int rc;
    if (app->room_id <= 0) {
        return bubble(gui_notice(app, "Pick a room before choosing a zone."));
    }
    rc = gui_check(app, canopy_api_zones(app->api, app->room_id, zones, 64, &count));
    if (rc == GUI_PICK_LOCK || rc == GUI_PICK_QUIT) {
        return rc == GUI_PICK_QUIT ? GUI_QUIT : GUI_LOCK;
    }
    if (rc != 0) {
        return GUI_BACK;
    }
    if (count <= 0) {
        return bubble(gui_notice(app, "This room has no zone yet. Add one in Setup."));
    }
    for (i = 0; i < count; i++) {
        if (zones[i].has_area) {
            snprintf(lines[i], sizeof lines[i], "%s  %.0f ft2", zones[i].name, zones[i].area_ft2);
        } else {
            snprintf(lines[i], sizeof lines[i], "%s", zones[i].name);
        }
        items[i] = lines[i];
    }
    choice = gui_pick(app, "Zone", items, count);
    if (choice < 0) {
        return bubble(choice);
    }
    app->zone_id = zones[choice].id;
    snprintf(app->zone_name, sizeof app->zone_name, "%s", zones[choice].name);
    return 0;
}

int gui_select_batch(gui_app *app, int allow_new)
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
        return GUI_BACK;
    }
    rc = gui_check(app, canopy_api_batches(app->api, app->zone_id, rows, 64, &count));
    if (rc == GUI_PICK_LOCK || rc == GUI_PICK_QUIT) {
        return rc == GUI_PICK_QUIT ? GUI_QUIT : GUI_LOCK;
    }
    if (rc != 0) {
        return GUI_BACK;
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
        return bubble(gui_notice(app, "This zone has no batch yet."));
    }
    choice = gui_pick(app, app->zone_name[0] != '\0' ? app->zone_name : "Batch", items, shown);
    if (choice < 0) {
        return bubble(choice);
    }
    if (choice >= count) {
        canopy_batch fresh;
        int edit;
        canopy_batch_clear(&fresh);
        fresh.zone_id = app->zone_id;
        edit = gui_batch_edit(app, &fresh);
        if (edit == GUI_LOCK || edit == GUI_QUIT) {
            return edit;
        }
        if (fresh.id <= 0) {
            return GUI_BACK;
        }
        app->batch_id = fresh.id;
        snprintf(app->batch_name, sizeof app->batch_name, "%s", fresh.name);
        return 0;
    }
    app->batch_id = rows[choice].id;
    snprintf(app->batch_name, sizeof app->batch_name, "%s", rows[choice].name);
    return 0;
}
