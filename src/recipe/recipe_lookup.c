#include "canopy/recipe_lookup.h"

#include "canopy/gh_pdf_aggressive.h"
#include "canopy/gh_pdf_light.h"
#include "canopy/gh_pdf_medium.h"
#include "canopy/gh_program_aggressive.h"
#include "canopy/gh_program_light.h"
#include "canopy/gh_program_medium.h"

static const canopy_gh_week *table_for(int source, int strength)
{
    if (source == CANOPY_GH_SOURCE_PDF) {
        if (strength == CANOPY_GH_LIGHT) {
            return canopy_gh_pdf_light_table();
        }
        if (strength == CANOPY_GH_MEDIUM) {
            return canopy_gh_pdf_medium_table();
        }
        if (strength == CANOPY_GH_AGGRESSIVE) {
            return canopy_gh_pdf_aggressive_table();
        }
    }
    if (source == CANOPY_GH_SOURCE_PROGRAM) {
        if (strength == CANOPY_GH_LIGHT) {
            return canopy_gh_program_light_table();
        }
        if (strength == CANOPY_GH_MEDIUM) {
            return canopy_gh_program_medium_table();
        }
        if (strength == CANOPY_GH_AGGRESSIVE) {
            return canopy_gh_program_aggressive_table();
        }
    }
    return NULL;
}

const canopy_gh_week *canopy_gh_lookup(int source, int strength, int week)
{
    const canopy_gh_week *table = table_for(source, strength);
    if (table == NULL || week < 1 || week > CANOPY_GH_WEEKS) {
        return NULL;
    }
    return &table[week - 1];
}

int canopy_gh_cell_differs(int strength, int week, int product)
{
    const canopy_gh_week *pdf = canopy_gh_lookup(CANOPY_GH_SOURCE_PDF, strength, week);
    const canopy_gh_week *program = canopy_gh_lookup(CANOPY_GH_SOURCE_PROGRAM, strength, week);
    double left;
    double right;

    if (pdf == NULL || program == NULL || product < 0 || product >= CANOPY_GH_PRODUCTS) {
        return 0;
    }
    left = pdf->ml[product];
    right = program->ml[product];
    if (!canopy_rate_present(left) && !canopy_rate_present(right)) {
        return 0;
    }
    if (!canopy_rate_present(left) || !canopy_rate_present(right)) {
        return 1;
    }
    return left != right;
}
