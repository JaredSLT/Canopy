#ifndef CANOPY_UI_APP_H
#define CANOPY_UI_APP_H

#include "canopy/clock.h"
#include "canopy/mix_hand.h"
#include "canopy/mix_injector.h"
#include "canopy/model.h"
#include "canopy/store.h"
#include "canopy/transport.h"

#define CANOPY_UI_LINES 24
#define CANOPY_UI_COLS 96

enum {
    CANOPY_SCREEN_LOGIN = 0,
    CANOPY_SCREEN_WORKLIST = 1,
    CANOPY_SCREEN_TASKS = 2,
    CANOPY_SCREEN_ROOMS = 3,
    CANOPY_SCREEN_PLANT = 4,
    CANOPY_SCREEN_MIX = 5,
    CANOPY_SCREEN_IRRIGATE = 6,
    CANOPY_SCREEN_HARVEST = 7,
    CANOPY_SCREEN_SETTINGS = 8,
    CANOPY_SCREEN_COMMAND = 9
};

enum {
    CANOPY_KEY_ENTER = 1001,
    CANOPY_KEY_ESC = 1002,
    CANOPY_KEY_BACKSPACE = 1003,
    CANOPY_KEY_F1 = 1011,
    CANOPY_KEY_F2 = 1012,
    CANOPY_KEY_F3 = 1013,
    CANOPY_KEY_F4 = 1014,
    CANOPY_KEY_F5 = 1015,
    CANOPY_KEY_F6 = 1016,
    CANOPY_KEY_F7 = 1017,
    CANOPY_KEY_F8 = 1018,
    CANOPY_KEY_F9 = 1019,
    CANOPY_KEY_UP = 1020,
    CANOPY_KEY_DOWN = 1021
};

typedef struct canopy_ui {
    int screen;
    int authed;
    int step;
    int armed;
    int confirm_dialog;
    int cursor;
    canopy_operator op;
    char pin_hold[8];
    char field[128];
    char status[192];
    char cmd_entity[CANOPY_ENTITY];
    char cmd_domain[32];
    char cmd_service[64];
    char cmd_value[64];
    char cmd_state[64];
    int64_t list_ids[CANOPY_UI_LINES];
    int list_count;
    int64_t room_id;
    int64_t zone_id;
    int64_t batch_id;
    int64_t plant_id;
    int zone_count;
    char zone_name[CANOPY_NAME];
    int ask_zone;
    char plant_code[CANOPY_CODE];
    int has_last_shot;
    int last_shots;
    double last_vol_in;
    canopy_hand_total mix[CANOPY_MIX_LINES];
    int mix_count;
    double mix_display_volume;
    int mix_metric;
    canopy_injector_line stock[8];
    canopy_injector_out stock_out[8];
    int stock_count;
    char stock_reason[CANOPY_NOTE];
    char stock_warning[160];
    char lines[CANOPY_UI_LINES][CANOPY_UI_COLS];
    int line_count;
} canopy_ui;

void canopy_ui_init(canopy_ui *ui);
int canopy_ui_field_key(canopy_ui *ui, int key);
int canopy_ui_handle_key(canopy_ui *ui, canopy_store *store, canopy_clock *clock,
                         canopy_transport *transport, int key);
void canopy_ui_refresh(canopy_ui *ui, canopy_store *store, canopy_clock *clock);

#endif
