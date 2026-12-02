#include "canopy/mix_hand.h"

#include "canopy/extras.h"
#include "canopy/gh_week.h"
#include "canopy/recipe_lookup.h"
#include "canopy/status.h"
#include "canopy/units.h"

#include <stdio.h>
#include <string.h>

static void fill_total(canopy_hand_total *row, const char *name, double ml_per_gal,
                       double gallons, int metric)
{
    memset(row, 0, sizeof(*row));
    snprintf(row->name, sizeof row->name, "%s", name);
    row->ml_per_gal = ml_per_gal;
    row->total_ml = ml_per_gal * gallons;
    row->display_rate = metric ? ml_per_gal / CANOPY_L_PER_GAL : ml_per_gal;
    row->other_ml_per_gal = -1.0;
}

int canopy_mix_hand_totals(const canopy_formula_line *lines, int count, double gallons,
                           canopy_hand_total *out, int cap, int *out_count)
{
    int i;
    int n = 0;

    if (out_count == NULL || gallons < 0.0 || (lines == NULL && count > 0) || (out == NULL && cap > 0)) {
        return CANOPY_ERR_ARG;
    }
    for (i = 0; i < count; i++) {
        if (!canopy_rate_present(lines[i].ml_per_gal)) {
            continue;
        }
        if (n >= cap) {
            return CANOPY_ERR_RANGE;
        }
        fill_total(&out[n], lines[i].name, lines[i].ml_per_gal, gallons, 0);
        n++;
    }
    *out_count = n;
    return CANOPY_OK;
}

int canopy_default_mix(int source, int strength, int week, double gallons, int metric,
                       int extras_mask, canopy_hand_total *out, int cap, int *out_count,
                       double *display_volume, canopy_conflict *conflict)
{
    const canopy_gh_week *week_row;
    const canopy_gh_week *other;
    canopy_formula_line lines[CANOPY_MIX_LINES];
    int line_count = 0;
    int product;
    int extra;
    int other_source;
    int n = 0;

    if (out_count == NULL || display_volume == NULL || conflict == NULL || gallons < 0.0) {
        return CANOPY_ERR_ARG;
    }
    week_row = canopy_gh_lookup(source, strength, week);
    if (week_row == NULL) {
        return CANOPY_ERR_RANGE;
    }
    other_source = source == CANOPY_GH_SOURCE_PDF ? CANOPY_GH_SOURCE_PROGRAM : CANOPY_GH_SOURCE_PDF;
    other = canopy_gh_lookup(other_source, strength, week);
    memset(lines, 0, sizeof lines);
    for (product = 0; product < CANOPY_GH_PRODUCTS; product++) {
        if (!canopy_rate_present(week_row->ml[product])) {
            continue;
        }
        if (line_count >= CANOPY_MIX_LINES || n >= cap) {
            return CANOPY_ERR_RANGE;
        }
        snprintf(lines[line_count].name, sizeof lines[line_count].name, "%s",
                 canopy_gh_product_name(product));
        lines[line_count].role = canopy_gh_product_role(product);
        lines[line_count].ml_per_gal = week_row->ml[product];
        fill_total(&out[n], lines[line_count].name, week_row->ml[product], gallons, metric);
        if (other != NULL && canopy_gh_cell_differs(strength, week, product)) {
            out[n].differs = 1;
            out[n].other_ml_per_gal = other->ml[product];
        }
        line_count++;
        n++;
    }
    for (product = 0; product < CANOPY_GH_PRODUCTS; product++) {
        if (other == NULL || !canopy_gh_cell_differs(strength, week, product)) {
            continue;
        }
        if (canopy_rate_present(week_row->ml[product])) {
            continue;
        }
        if (n >= cap) {
            return CANOPY_ERR_RANGE;
        }
        fill_total(&out[n], canopy_gh_product_name(product), 0.0, gallons, metric);
        out[n].ml_per_gal = -1.0;
        out[n].total_ml = 0.0;
        out[n].differs = 1;
        out[n].other_ml_per_gal = other->ml[product];
        n++;
    }
    for (extra = 0; extra < CANOPY_EXTRA_COUNT; extra++) {
        double rate;
        if ((extras_mask & (1 << extra)) == 0) {
            continue;
        }
        rate = canopy_extra_ml_per_gal(extra, strength, week);
        if (!canopy_rate_present(rate)) {
            continue;
        }
        if (line_count >= CANOPY_MIX_LINES || n >= cap) {
            return CANOPY_ERR_RANGE;
        }
        snprintf(lines[line_count].name, sizeof lines[line_count].name, "%s", canopy_extra_name(extra));
        lines[line_count].role = canopy_extra_role(extra);
        lines[line_count].ml_per_gal = rate;
        fill_total(&out[n], lines[line_count].name, rate, gallons, metric);
        line_count++;
        n++;
    }
    *out_count = n;
    *display_volume = metric ? canopy_gal_to_l(gallons) : gallons;
    return canopy_conflict_check(lines, line_count, NULL, conflict);
}

const char *canopy_mix_order_note(void)
{
    return "Mix order: water, Armor Si, FloraMicro, FloraGro, FloraBloom, CALiMAGic, "
           "organics, KoolBloom or Ripen, enzymes and microbes, pH last. "
           "Never mix concentrates together.";
}
