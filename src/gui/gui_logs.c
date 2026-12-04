#include "gui_priv.h"

#include <stdio.h>
#include <string.h>

static int opt_number(gui_app *app, const char *title, const char *label, double *out, int *has)
{
    int rc = gui_ask_number(app, title, label, out, 1, "");
    if (rc == GUI_PICK_LOCK || rc < 0) {
        return rc;
    }
    *has = rc == 0;
    return 0;
}

static int plant_edit(gui_app *app, canopy_plant *plant)
{
    char name[CANOPY_NAME];
    char notes[CANOPY_NOTE];
    char date[16];
    const char *disp[3];
    double number = 0;
    int rc;
    int which;
    if (!gui_need_log(app)) {
        return app->lock_pending ? GUI_LOCK : GUI_BACK;
    }
    rc = gui_ask(app, "Plant code. This is the tag on the plant.", "Code: ", name, CANOPY_CODE, 0, plant->code);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    if (name[0] == '\0') {
        gui_notice(app, "A plant needs a code.");
        return GUI_BACK;
    }
    canopy_copy(plant->code, sizeof plant->code, name);
    rc = gui_ask(app, "Breeder. Leave blank if unknown.", "Breeder: ", name, CANOPY_NAME, 0, plant->breeder);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    canopy_copy(plant->breeder, sizeof plant->breeder, name);
    rc = gui_ask(app, "Cultivar", "Cultivar: ", name, CANOPY_NAME, 0, plant->cultivar);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    canopy_copy(plant->cultivar, sizeof plant->cultivar, name);
    rc = gui_ask(app, "Seed lot", "Seed lot: ", name, CANOPY_NAME, 0, plant->seed_lot);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    canopy_copy(plant->seed_lot, sizeof plant->seed_lot, name);
    rc = gui_ask(app, "Mother plant. Leave blank for seed.", "Mother: ", name, CANOPY_NAME, 0, plant->mother);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    canopy_copy(plant->mother, sizeof plant->mother, name);
    snprintf(name, sizeof name, "%d", plant->clone_generation);
    rc = gui_ask_number(app, "Clone generation. Zero for seed.", "Generation: ", &number, 0, plant->id > 0 ? name : "0");
    if (rc == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (rc != 0 || number < 0) {
        return GUI_BACK;
    }
    plant->clone_generation = (int)number;
    rc = gui_ask(app, "Phenotype", "Phenotype: ", name, CANOPY_NAME, 0, plant->phenotype);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    canopy_copy(plant->phenotype, sizeof plant->phenotype, name);
    disp[0] = "Blank";
    disp[1] = "Keep";
    disp[2] = "Cut";
    which = 0;
    if (strcmp(plant->disposition, "keep") == 0) {
        which = 1;
    } else if (strcmp(plant->disposition, "cut") == 0) {
        which = 2;
    }
    which = gui_pick(app, "Disposition", disp, 3);
    if (which == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (which < 0) {
        return GUI_BACK;
    }
    if (which == 1) {
        snprintf(plant->disposition, sizeof plant->disposition, "keep");
    } else if (which == 2) {
        snprintf(plant->disposition, sizeof plant->disposition, "cut");
    } else {
        plant->disposition[0] = '\0';
    }
    rc = gui_ask(app, "Notes", "Notes: ", notes, CANOPY_NOTE, 0, plant->notes);
    if (rc != 0) {
        return rc == GUI_PICK_LOCK ? GUI_LOCK : GUI_BACK;
    }
    canopy_copy(plant->notes, sizeof plant->notes, notes);
    if (plant->origin_unix > 0) {
        canopy_api_format_date(plant->origin_unix, date, (int)sizeof date);
    } else {
        date[0] = '\0';
    }
    rc = gui_ask(app, "Origin date. Leave blank to use today for a new plant.", "YYYY-MM-DD: ", date, (int)sizeof date, 0,
                 date);
    if (rc == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (rc != 0) {
        return GUI_BACK;
    }
    if (date[0] == '\0') {
        if (plant->id <= 0) {
            plant->origin_unix = 0;
        }
    } else if (canopy_api_parse_date(date, &plant->origin_unix) != CANOPY_OK) {
        gui_notice(app, "Use a date like 2026-04-01.");
        return GUI_BACK;
    }
    rc = gui_check(app, canopy_api_plant_save(app->api, plant));
    if (rc == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (rc == 0) {
        gui_notice(app, app->api->message);
    }
    return GUI_BACK;
}

int gui_plants(gui_app *app)
{
    int rc = gui_select_zone(app);
    if (rc != 0) {
        return rc;
    }
    rc = gui_select_batch(app, 1);
    if (rc != 0) {
        return rc;
    }
    for (;;) {
        canopy_plant rows[64];
        char lines[65][128];
        const char *items[65];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        rc = gui_check(app, canopy_api_plants(app->api, app->batch_id, "", rows, 64, &count));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        for (i = 0; i < count && n < 64; i++) {
            snprintf(lines[n], sizeof lines[n], "%s  %s", rows[i].code, rows[i].cultivar);
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Add a plant";
        }
        items[n++] = "Back";
        choice = gui_pick(app, app->batch_name, items, n);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice == n - 1) {
            return GUI_BACK;
        }
        if (choice >= count) {
            canopy_plant fresh;
            canopy_plant_clear(&fresh);
            fresh.batch_id = app->batch_id;
            if (plant_edit(app, &fresh) == GUI_LOCK) {
                return GUI_LOCK;
            }
            continue;
        }
        if (plant_edit(app, &rows[choice]) == GUI_LOCK) {
            return GUI_LOCK;
        }
    }
}

int gui_mix(gui_app *app)
{
    int rc = gui_select_zone(app);
    canopy_mix_view view;
    char lines[CANOPY_MIX_LINES + 6][CANOPY_NOTE + 8];
    const char *items[CANOPY_MIX_LINES + 6];
    int n = 0;
    int i;
    int choice;
    if (rc != 0) {
        return rc;
    }
    rc = gui_select_batch(app, 0);
    if (rc != 0) {
        return rc;
    }
    rc = canopy_api_mix_preview(app->api, app->batch_id, &view);
    if (gui_check(app, rc) == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (rc != CANOPY_OK && rc != CANOPY_ERR_CONFLICT) {
        return GUI_BACK;
    }
    snprintf(lines[n], sizeof lines[n], "Week %d, %.2f %s", view.week, view.display_volume, canopy_volume_word(view.metric));
    items[n] = lines[n];
    n++;
    if (view.conflict[0] != '\0') {
        snprintf(lines[n], sizeof lines[n], "%s", view.conflict);
        items[n] = lines[n];
        n++;
    }
    for (i = 0; i < view.count && n < CANOPY_MIX_LINES + 2; i++) {
        snprintf(lines[n], sizeof lines[n], "%s  %.1f ml", view.lines[i].name, view.lines[i].total_ml);
        items[n] = lines[n];
        n++;
    }
    if (view.order_note[0] != '\0' && n < CANOPY_MIX_LINES + 4) {
        snprintf(lines[n], sizeof lines[n], "%s", view.order_note);
        items[n] = lines[n];
        n++;
    }
    if (canopy_role_can_log(app->api->role) && rc == CANOPY_OK) {
        items[n++] = "Save this mix";
    }
    items[n++] = "Mix history";
    items[n++] = "Back";
    choice = gui_pick(app, "Mix sheet", items, n);
    if (choice == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (choice < 0 || choice == n - 1) {
        return GUI_BACK;
    }
    if (choice == n - 2) {
        canopy_mix_record past[16];
        char past_lines[17][120];
        const char *past_items[17];
        int count = 0;
        int p = 0;
        int j;
        if (gui_check(app, canopy_api_mixes(app->api, app->batch_id, past, 16, &count)) != 0) {
            return app->lock_pending ? GUI_LOCK : GUI_BACK;
        }
        for (j = 0; j < count && p < 16; j++) {
            char date[16];
            canopy_api_format_date(past[j].unix_time, date, (int)sizeof date);
            {
                double shown = app->api->unit_metric ? canopy_gal_to_l(past[j].gallons) : past[j].gallons;
                const char *word = canopy_volume_word(app->api->unit_metric);
                if (past[j].has_cost && past[j].cost >= 0) {
                    snprintf(past_lines[p], sizeof past_lines[p], "%s  %.2f %s  $%.2f", date, shown, word, past[j].cost);
                } else {
                    snprintf(past_lines[p], sizeof past_lines[p], "%s  %.2f %s", date, shown, word);
                }
            }
            past_items[p] = past_lines[p];
            p++;
        }
        past_items[p++] = "Back";
        if (gui_pick(app, "Saved mixes", past_items, p) == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        return GUI_BACK;
    }
    if (strcmp(items[choice], "Save this mix") == 0) {
        int yes = gui_confirm(app, "Save this mix and draw the bottles on the shelf?");
        if (yes == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (yes == 1) {
            rc = gui_check(app, canopy_api_mix_save(app->api, app->batch_id));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
        }
    }
    return GUI_BACK;
}

int gui_irrigation(gui_app *app)
{
    int rc = gui_select_zone(app);
    if (rc != 0) {
        return rc;
    }
    for (;;) {
        canopy_irrigation_row rows[32];
        char lines[34][120];
        const char *items[34];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        rc = gui_check(app, canopy_api_irrigations(app->api, app->zone_id, rows, 32, &count));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        for (i = 0; i < count && n < 32; i++) {
            char date[16];
            canopy_api_format_date(rows[i].unix_time, date, (int)sizeof date);
            snprintf(lines[n], sizeof lines[n], "%s  %d shots  %.2f %s", date, rows[i].shots, rows[i].vol_in,
                     canopy_volume_word(app->api->unit_metric));
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Log irrigation";
        }
        items[n++] = "Back";
        choice = gui_pick(app, app->zone_name, items, n);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice >= n - 1) {
            return GUI_BACK;
        }
        if (choice >= count) {
            canopy_irrigation_entry entry;
            double shots = 0;
            int has = 0;
            memset(&entry, 0, sizeof entry);
            if (!gui_need_log(app)) {
                return app->lock_pending ? GUI_LOCK : GUI_BACK;
            }
            rc = gui_ask_number(app, "How many shots?", "Shots: ", &shots, 0, "1");
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc != 0 || shots < 0) {
                continue;
            }
            entry.shots = (int)shots;
            rc = gui_ask_number(app, app->api->unit_metric ? "Volume in, litres." : "Volume in, gallons.", "Volume in: ",
                                &entry.vol_in_display, 0, "");
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc != 0) {
                continue;
            }
            rc = opt_number(app, "Volume out. Leave blank to skip.", "Volume out: ", &entry.vol_out_display,
                            &entry.has_vol_out);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Runoff percent. Leave blank to skip.", "Runoff %: ", &entry.runoff_pct, &entry.has_runoff);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Input EC. Leave blank to skip.", "EC in: ", &entry.in_ec, &entry.has_in_ec);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Input pH. Leave blank to skip.", "pH in: ", &entry.in_ph, &entry.has_in_ph);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Output EC. Leave blank to skip.", "EC out: ", &entry.out_ec, &entry.has_out_ec);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Output pH. Leave blank to skip.", "pH out: ", &entry.out_ph, &entry.has_out_ph);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            (void)has;
            rc = gui_check(app, canopy_api_irrigation_save(app->api, app->zone_id, &entry));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
        }
    }
}

int gui_harvest(gui_app *app)
{
    int rc = gui_select_zone(app);
    if (rc != 0) {
        return rc;
    }
    rc = gui_select_batch(app, 0);
    if (rc != 0) {
        return rc;
    }
    for (;;) {
        canopy_harvest rows[32];
        char lines[34][96];
        const char *items[34];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        rc = gui_check(app, canopy_api_harvests(app->api, app->batch_id, rows, 32, &count));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        for (i = 0; i < count && n < 32; i++) {
            char date[16];
            canopy_api_format_date(rows[i].unix_time, date, (int)sizeof date);
            snprintf(lines[n], sizeof lines[n], "%s  wet %s  dry %s", date, rows[i].has_wet ? "yes" : "no",
                     rows[i].has_dry ? "yes" : "no");
            if (rows[i].has_dry) {
                snprintf(lines[n], sizeof lines[n], "%s  dry %.0f g", date, rows[i].dry_g);
            }
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Log a harvest";
        }
        items[n++] = "Back";
        choice = gui_pick(app, app->batch_name, items, n);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice >= n - 1) {
            return GUI_BACK;
        }
        if (choice >= count) {
            double wet = 0;
            double dry = 0;
            double waste = 0;
            int has_wet = 0;
            int has_dry = 0;
            int has_waste = 0;
            if (!gui_need_log(app)) {
                return app->lock_pending ? GUI_LOCK : GUI_BACK;
            }
            rc = opt_number(app, "Wet grams. Leave blank to skip.", "Wet g: ", &wet, &has_wet);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Dry grams. Leave blank to skip.", "Dry g: ", &dry, &has_dry);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = opt_number(app, "Waste grams. Leave blank to skip.", "Waste g: ", &waste, &has_waste);
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc < 0) {
                continue;
            }
            rc = gui_check(app, canopy_api_harvest_save(app->api, app->batch_id, has_wet, wet, has_dry, dry, has_waste,
                                                       waste));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
        }
    }
}

static int scout_target(gui_app *app, int64_t *plant_id, int *zone_only)
{
    canopy_batch batches[32];
    canopy_plant plants[64];
    int64_t ids[64];
    char lines[64][CANOPY_CODE];
    const char *items[66];
    int bcount = 0;
    int nplants = 0;
    int n = 0;
    int i;
    int choice;
    int rc;
    *plant_id = 0;
    *zone_only = 1;
    rc = gui_check(app, canopy_api_batches(app->api, app->zone_id, batches, 32, &bcount));
    if (rc == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (rc == GUI_PICK_QUIT) {
        return GUI_QUIT;
    }
    if (rc != 0) {
        return GUI_BACK;
    }
    items[n++] = "Zone only";
    for (i = 0; i < bcount && nplants < 64; i++) {
        int pcount = 0;
        int j;
        if (canopy_api_plants(app->api, batches[i].id, "", plants, 64, &pcount) != CANOPY_OK) {
            if (app->lock_pending || canopy_message_needs_login(app->api->message)) {
                app->lock_pending = 1;
                return GUI_LOCK;
            }
            continue;
        }
        for (j = 0; j < pcount && nplants < 64; j++) {
            snprintf(lines[nplants], sizeof lines[nplants], "%s", plants[j].code);
            ids[nplants] = plants[j].id;
            items[n] = lines[nplants];
            n++;
            nplants++;
        }
    }
    items[n++] = "Back";
    choice = gui_pick(app, "Scout this zone or one plant.", items, n);
    if (choice == GUI_PICK_LOCK) {
        return GUI_LOCK;
    }
    if (choice == GUI_PICK_QUIT) {
        return GUI_QUIT;
    }
    if (choice < 0 || choice >= n - 1) {
        return GUI_BACK;
    }
    if (choice == 0) {
        return 0;
    }
    *zone_only = 0;
    *plant_id = ids[choice - 1];
    return 0;
}

int gui_scout(gui_app *app)
{
    int64_t plant_id = 0;
    int zone_only = 1;
    int rc = gui_select_zone(app);
    if (rc != 0) {
        return rc;
    }
    rc = scout_target(app, &plant_id, &zone_only);
    if (rc != 0) {
        return rc;
    }
    for (;;) {
        canopy_scout rows[32];
        char lines[34][CANOPY_NAME + 24];
        const char *items[34];
        int count = 0;
        int n = 0;
        int i;
        int choice;
        rc = gui_check(app, canopy_api_scouts(app->api, app->zone_id, plant_id, zone_only, rows, 32, &count));
        if (rc == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (rc != 0) {
            return GUI_BACK;
        }
        for (i = 0; i < count && n < 32; i++) {
            snprintf(lines[n], sizeof lines[n], "%s  severity %d", rows[i].label, rows[i].severity);
            items[n] = lines[n];
            n++;
        }
        if (canopy_role_can_log(app->api->role)) {
            items[n++] = "Add a note";
        }
        items[n++] = "Back";
        choice = gui_pick(app, "Scout", items, n);
        if (choice == GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
        if (choice < 0 || choice >= n - 1) {
            return GUI_BACK;
        }
        if (choice >= count) {
            char label[CANOPY_NAME];
            char action[CANOPY_NOTE];
            double severity = 0;
            if (!gui_need_log(app)) {
                return app->lock_pending ? GUI_LOCK : GUI_BACK;
            }
            rc = gui_ask(app, "What did you see?", "Label: ", label, (int)sizeof label, 0, "");
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc != 0 || label[0] == '\0') {
                continue;
            }
            rc = gui_ask_number(app, "Severity from 0 to 5.", "Severity: ", &severity, 0, "1");
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc != 0 || severity < 0 || severity > 5) {
                gui_notice(app, "Severity is 0 to 5.");
                continue;
            }
            rc = gui_ask(app, "What should happen next? Leave blank if nothing.", "Action: ", action, (int)sizeof action,
                         0, "");
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc != 0) {
                continue;
            }
            rc = gui_check(app, canopy_api_scout_save(app->api, app->zone_id, plant_id, label, (int)severity, action));
            if (rc == GUI_PICK_LOCK) {
                return GUI_LOCK;
            }
            if (rc == 0) {
                gui_notice(app, app->api->message);
            }
        } else if (gui_notice(app, rows[choice].action[0] != '\0' ? rows[choice].action : rows[choice].label) ==
                   GUI_PICK_LOCK) {
            return GUI_LOCK;
        }
    }
}
