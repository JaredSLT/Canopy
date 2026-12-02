#include "canopy/ui_app.h"

#include <stdio.h>
#include <string.h>

void canopy_ui_clear_lines(canopy_ui *ui)
{
    ui->line_count = 0;
}

void canopy_ui_add_line(canopy_ui *ui, const char *text)
{
    if (ui->line_count >= CANOPY_UI_LINES) {
        return;
    }
    snprintf(ui->lines[ui->line_count], CANOPY_UI_COLS, "%s", text == NULL ? "" : text);
    ui->line_count++;
}
