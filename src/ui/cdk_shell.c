#include "canopy/clock.h"
#include "canopy/ui_app.h"

#include <cdk.h>

#include <stdio.h>
#include <string.h>

static int map_key(int ch)
{
    if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        return CANOPY_KEY_ENTER;
    }
    if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
        return CANOPY_KEY_BACKSPACE;
    }
    if (ch == 27) {
        return CANOPY_KEY_ESC;
    }
    if (ch == KEY_UP) {
        return CANOPY_KEY_UP;
    }
    if (ch == KEY_DOWN) {
        return CANOPY_KEY_DOWN;
    }
    if (ch >= KEY_F(1) && ch <= KEY_F(9)) {
        return CANOPY_KEY_F1 + (ch - KEY_F(1));
    }
    return ch;
}

static const char *help_line(void)
{
    return "F1 work  F2 tasks  F3 rooms  F4 plant  F5 mix  F6 irrigate  F7 harvest  F8 units  F9 command";
}

int canopy_tui_run(canopy_store *store, canopy_transport *transport)
{
    CDKSCREEN *screen;
    canopy_ui ui;
    canopy_clock clock;
    char *items[CANOPY_UI_LINES];
    const char *buttons[2];
    int running = 1;

    if (store == NULL) {
        return 1;
    }
    screen = initCDKScreen(NULL);
    if (screen == NULL) {
        return 1;
    }
    initCDKColor();
    keypad(stdscr, TRUE);
    cbreak();
    noecho();
    canopy_ui_init(&ui);
    clock.ctx = NULL;
    clock.now_ms = canopy_clock_realtime_ms;
    canopy_ui_refresh(&ui, store, &clock);
    buttons[0] = "Send";
    buttons[1] = "Cancel";
    while (running) {
        CDKLABEL *label;
        CDKSCROLL *scroll;
        CDKENTRY *entry;
        CDKITEMLIST *units = NULL;
        CDKMATRIX *matrix = NULL;
        CDKMENU *menu = NULL;
        const char *label_msg[2];
        const char *unit_items[2];
        const char *menu_list[MAX_MENU_ITEMS][MAX_SUB_ITEMS];
        int subsize[1];
        int menuloc[1];
        int i;
        int key;
        int rows = ui.line_count > 0 ? ui.line_count : 1;

        label_msg[0] = help_line();
        label_msg[1] = ui.status;
        label = newCDKLabel(screen, LEFT, TOP, (CDK_CSTRING2)label_msg, 2, TRUE, FALSE);
        for (i = 0; i < rows; i++) {
            items[i] = ui.line_count == 0 ? "Canopy" : ui.lines[i];
        }
        scroll = newCDKScroll(screen, LEFT, 3, RIGHT, 12, 0, "Canopy", (CDK_CSTRING2)items, rows,
                              FALSE, A_REVERSE, TRUE, FALSE);
        entry = newCDKEntry(screen, LEFT, BOTTOM, ui.status, "Input: ", A_NORMAL, '_', vMIXED,
                            40, 0, 120, TRUE, FALSE);
        if (entry != NULL) {
            setCDKEntryValue(entry, ui.field);
            drawCDKEntry(entry, FALSE);
        }
        unit_items[0] = "F / gal";
        unit_items[1] = "C / L";
        if (ui.screen == CANOPY_SCREEN_SETTINGS) {
            units = newCDKItemlist(screen, RIGHT, 3, "Units", "Display ", (CDK_CSTRING2)unit_items, 2,
                                   ui.op.unit_metric ? 1 : 0, TRUE, FALSE);
            if (units != NULL) {
                drawCDKItemlist(units, FALSE);
            }
        }
        if (ui.screen == CANOPY_SCREEN_MIX && ui.mix_count > 0) {
            const char *coltitle[3];
            const char *rowtitle[CANOPY_MIX_LINES + 1];
            int widths[3];
            int types[3];
            int shown = ui.mix_count > 8 ? 8 : ui.mix_count;
            coltitle[0] = NULL;
            coltitle[1] = "ml";
            coltitle[2] = "rate";
            rowtitle[0] = NULL;
            widths[0] = 0;
            widths[1] = 8;
            widths[2] = 8;
            types[0] = vMIXED;
            types[1] = vMIXED;
            types[2] = vMIXED;
            for (i = 1; i <= shown; i++) {
                rowtitle[i] = ui.mix[i - 1].name;
            }
            matrix = newCDKMatrix(screen, RIGHT, 8, shown, 2, shown, 2, "Mix",
                                  (CDK_CSTRING2)rowtitle, (CDK_CSTRING2)coltitle, widths, types,
                                  1, 1, '.', COL, TRUE, TRUE, FALSE);
            if (matrix != NULL) {
                char cell[32];
                for (i = 1; i <= shown; i++) {
                    snprintf(cell, sizeof cell, "%.1f", ui.mix[i - 1].total_ml);
                    setCDKMatrixCell(matrix, i, 1, cell);
                }
                drawCDKMatrix(matrix, FALSE);
            }
        }
        memset(menu_list, 0, sizeof menu_list);
        menu_list[0][0] = "Go";
        menu_list[0][1] = "F1 work list";
        subsize[0] = 2;
        menuloc[0] = LEFT;
        menu = newCDKMenu(screen, menu_list, 1, subsize, menuloc, TOP, A_BOLD, A_REVERSE);
        if (menu != NULL) {
            drawCDKMenu(menu, FALSE);
        }
        if (label != NULL) {
            drawCDKLabel(label, FALSE);
        }
        if (scroll != NULL) {
            drawCDKScroll(scroll, FALSE);
        }
        refreshCDKScreen(screen);
        if (ui.confirm_dialog) {
            const char *message[1];
            CDKDIALOG *dialog;
            message[0] = ui.status;
            dialog = newCDKDialog(screen, CENTER, CENTER, (CDK_CSTRING2)message, 1, (CDK_CSTRING2)buttons,
                                  2, A_REVERSE, TRUE, TRUE, FALSE);
            key = dialog != NULL && activateCDKDialog(dialog, NULL) == 0 ? CANOPY_KEY_ENTER : CANOPY_KEY_ESC;
            if (dialog != NULL) {
                destroyCDKDialog(dialog);
            }
        } else {
            key = map_key(getch());
        }
        if (key == 'q' && ui.field[0] == '\0' && ui.authed) {
            running = 0;
        } else {
            canopy_ui_handle_key(&ui, store, &clock, transport, key);
        }
        if (menu != NULL) {
            destroyCDKMenu(menu);
        }
        if (matrix != NULL) {
            destroyCDKMatrix(matrix);
        }
        if (units != NULL) {
            destroyCDKItemlist(units);
        }
        if (entry != NULL) {
            destroyCDKEntry(entry);
        }
        if (scroll != NULL) {
            destroyCDKScroll(scroll);
        }
        if (label != NULL) {
            destroyCDKLabel(label);
        }
    }
    destroyCDKScreen(screen);
    endCDK();
    return 0;
}
