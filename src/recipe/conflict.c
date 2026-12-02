#include "canopy/conflict.h"

#include "canopy/gh_week.h"
#include "canopy/status.h"

#include <stdio.h>
#include <string.h>

static int same_name(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

static void set_text(canopy_conflict *out, int level, const char *text)
{
    out->level = level;
    snprintf(out->text, sizeof out->text, "%s", text);
}

int canopy_conflict_check(const canopy_formula_line *lines, int count,
                          const char *override_reason, canopy_conflict *out)
{
    int role_count[11];
    int i;
    int j;
    int hard = 0;
    const char *hard_text = "";
    int advisory = 0;
    const char *advisory_text = "";

    if (out == NULL) {
        return CANOPY_ERR_ARG;
    }
    memset(out, 0, sizeof(*out));
    if (lines == NULL && count > 0) {
        return CANOPY_ERR_ARG;
    }
    memset(role_count, 0, sizeof role_count);
    for (i = 0; i < count; i++) {
        for (j = i + 1; j < count; j++) {
            if (lines[i].name[0] != '\0' && same_name(lines[i].name, lines[j].name)) {
                hard = 1;
                hard_text = "Duplicate product.";
            }
        }
        if (lines[i].role >= 0 && lines[i].role <= 10) {
            role_count[lines[i].role]++;
        }
    }
    if (role_count[CANOPY_LINE_FLUSH] > 0 && count > role_count[CANOPY_LINE_FLUSH]) {
        hard = 1;
        hard_text = "FloraKleen excludes every other product.";
    }
    if (role_count[CANOPY_LINE_FLUSH] > 1) {
        hard = 1;
        hard_text = "More than one flush agent.";
    }
    if (role_count[CANOPY_LINE_BASE] > 0 && role_count[CANOPY_LINE_BASE] != 3) {
        hard = 1;
        hard_text = "FloraMicro, FloraGro, and FloraBloom stay together.";
    }
    if (role_count[CANOPY_LINE_PK] > 1) {
        hard = 1;
        hard_text = "Liquid KoolBloom and Ripen are not on the same week.";
    }
    if (role_count[CANOPY_LINE_CALMAG] > 1) {
        hard = 1;
        hard_text = "More than one cal-mag product.";
    }
    if (role_count[CANOPY_LINE_SILICA] > 1) {
        hard = 1;
        hard_text = "More than one silica product.";
    }
    if (role_count[CANOPY_LINE_ROOT] > 1) {
        advisory = 1;
        advisory_text = "More than one root product. Not combined on the official chart.";
    }
    if (role_count[CANOPY_LINE_ORGANIC] > 1) {
        advisory = 1;
        advisory_text = "More than one organic additive. Not combined on the official chart.";
    }
    if (role_count[CANOPY_LINE_INOCULANT] > 1) {
        advisory = 1;
        advisory_text = "More than one inoculant. Not combined on the official chart.";
    }
    if (role_count[CANOPY_LINE_ENZYME] > 1) {
        advisory = 1;
        advisory_text = "More than one enzyme. Not combined on the official chart.";
    }
    if (role_count[CANOPY_LINE_SURFACTANT] > 1) {
        advisory = 1;
        advisory_text = "More than one surfactant. Not combined on the official chart.";
    }
    if (hard) {
        if (override_reason != NULL && override_reason[0] != '\0') {
            out->overridden = 1;
            if (advisory) {
                set_text(out, CANOPY_CONFLICT_ADVISORY, advisory_text);
            } else {
                set_text(out, CANOPY_CONFLICT_OK, "Override recorded.");
            }
            return CANOPY_OK;
        }
        set_text(out, CANOPY_CONFLICT_HARD, hard_text);
        return CANOPY_ERR_CONFLICT;
    }
    if (advisory) {
        set_text(out, CANOPY_CONFLICT_ADVISORY, advisory_text);
        return CANOPY_OK;
    }
    set_text(out, CANOPY_CONFLICT_OK, "");
    return CANOPY_OK;
}
