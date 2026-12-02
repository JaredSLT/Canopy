#include "canopy/ui_app.h"

#include <string.h>

static int field_len(const canopy_ui *ui)
{
    return (int)strlen(ui->field);
}

int canopy_ui_field_key(canopy_ui *ui, int key)
{
    int n;
    if (ui == NULL) {
        return 0;
    }
    if (key == CANOPY_KEY_BACKSPACE) {
        n = field_len(ui);
        if (n > 0) {
            ui->field[n - 1] = '\0';
        }
        return 1;
    }
    if (key == CANOPY_KEY_ESC) {
        ui->field[0] = '\0';
        ui->confirm_dialog = 0;
        return 1;
    }
    if (key >= 32 && key < 127) {
        n = field_len(ui);
        if (n + 1 < (int)sizeof ui->field) {
            ui->field[n] = (char)key;
            ui->field[n + 1] = '\0';
        }
        return 1;
    }
    return 0;
}
