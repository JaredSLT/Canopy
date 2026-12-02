#include "canopy/ui_app.h"

#include <stdio.h>
#include <string.h>

void canopy_ui_init(canopy_ui *ui)
{
    if (ui == NULL) {
        return;
    }
    memset(ui, 0, sizeof(*ui));
    ui->screen = CANOPY_SCREEN_LOGIN;
    canopy_operator_clear(&ui->op);
    snprintf(ui->status, sizeof ui->status, "Name, then PIN.");
}
