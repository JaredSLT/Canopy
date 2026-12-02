#include "support.h"

#include "canopy/conflict.h"
#include "canopy/extras.h"
#include "canopy/gh_week.h"
#include "canopy/status.h"

static void fill_gh(canopy_formula_line *line, int product)
{
    memset(line, 0, sizeof *line);
    snprintf(line->name, sizeof line->name, "%s", canopy_gh_product_name(product));
    line->role = canopy_gh_product_role(product);
    line->ml_per_gal = 1.0;
}

static void fill_extra(canopy_formula_line *line, int extra)
{
    memset(line, 0, sizeof *line);
    snprintf(line->name, sizeof line->name, "%s", canopy_extra_name(extra));
    line->role = canopy_extra_role(extra);
    line->ml_per_gal = 1.0;
}

static void fill_base(canopy_formula_line *lines, int *count)
{
    fill_gh(&lines[0], CANOPY_GH_MICRO);
    fill_gh(&lines[1], CANOPY_GH_GRO);
    fill_gh(&lines[2], CANOPY_GH_BLOOM);
    *count = 3;
}

static void expect_hard(const canopy_formula_line *lines, int count)
{
    canopy_conflict out;
    int status = canopy_conflict_check(lines, count, NULL, &out);

    EXPECT_EQ(status, CANOPY_ERR_CONFLICT);
    EXPECT_EQ(out.level, CANOPY_CONFLICT_HARD);
    EXPECT_EQ(out.overridden, 0);
    EXPECT(out.text[0] != '\0');
}

static void expect_ok(const canopy_formula_line *lines, int count)
{
    canopy_conflict out;
    int status = canopy_conflict_check(lines, count, NULL, &out);

    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(out.level, CANOPY_CONFLICT_OK);
    EXPECT_EQ(out.overridden, 0);
}

static void expect_advisory(const canopy_formula_line *lines, int count, const char *unique)
{
    canopy_conflict out;
    int status = canopy_conflict_check(lines, count, NULL, &out);

    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(out.level, CANOPY_CONFLICT_ADVISORY);
    EXPECT_EQ(out.overridden, 0);
    EXPECT(out.text[0] != '\0');
    EXPECT(strstr(out.text, "Not combined on the official chart") != NULL);
    EXPECT(strstr(out.text, unique) != NULL);
}

static void base_counts(void)
{
    canopy_formula_line lines[3];
    canopy_formula_line one;
    int count = 0;

    fill_gh(&lines[0], CANOPY_GH_MICRO);
    expect_hard(lines, 1);

    fill_gh(&lines[1], CANOPY_GH_GRO);
    expect_hard(lines, 2);

    fill_base(lines, &count);
    expect_ok(lines, count);

    fill_gh(&one, CANOPY_GH_ARMOR);
    expect_ok(&one, 1);
    expect_ok(NULL, 0);
}

static void duplicates_and_exclusive(void)
{
    canopy_formula_line lines[5];
    int count = 0;

    fill_gh(&lines[0], CANOPY_GH_FLOR);
    fill_gh(&lines[1], CANOPY_GH_FLOR);
    expect_hard(lines, 2);

    fill_gh(&lines[0], CANOPY_GH_KLEEN);
    fill_gh(&lines[1], CANOPY_GH_ARMOR);
    expect_hard(lines, 2);

    fill_gh(&lines[0], CANOPY_GH_KLEEN);
    fill_gh(&lines[1], CANOPY_GH_KLEEN);
    expect_hard(lines, 2);

    fill_base(lines, &count);
    fill_gh(&lines[count], CANOPY_GH_KOOL);
    fill_gh(&lines[count + 1], CANOPY_GH_RIPEN);
    expect_hard(lines, count + 2);

    fill_gh(&lines[0], CANOPY_GH_CAL);
    fill_gh(&lines[1], CANOPY_GH_CAL);
    expect_hard(lines, 2);

    fill_gh(&lines[0], CANOPY_GH_ARMOR);
    fill_gh(&lines[1], CANOPY_GH_ARMOR);
    expect_hard(lines, 2);
}

static void lone_hard_override(void)
{
    canopy_formula_line line;
    canopy_conflict out;
    int status;

    fill_gh(&line, CANOPY_GH_MICRO);
    status = canopy_conflict_check(&line, 1, "", &out);
    EXPECT_EQ(status, CANOPY_ERR_CONFLICT);
    EXPECT_EQ(out.level, CANOPY_CONFLICT_HARD);
    EXPECT_EQ(out.overridden, 0);

    status = canopy_conflict_check(&line, 1, "bench note", &out);
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(out.overridden, 1);
    EXPECT(out.level != CANOPY_CONFLICT_HARD);
}

static void override_keeps_advisory(void)
{
    canopy_formula_line lines[3];
    canopy_conflict out;
    int status;

    fill_gh(&lines[0], CANOPY_GH_MICRO);
    fill_gh(&lines[1], CANOPY_GH_RAPID);
    fill_extra(&lines[2], CANOPY_EXTRA_BIOROOT);
    status = canopy_conflict_check(lines, 3, "two roots on a partial base", &out);
    EXPECT_EQ(status, CANOPY_OK);
    EXPECT_EQ(out.overridden, 1);
    EXPECT_EQ(out.level, CANOPY_CONFLICT_ADVISORY);
    EXPECT(out.text[0] != '\0');
    EXPECT(strstr(out.text, "Not combined on the official chart") != NULL);
    EXPECT(strstr(out.text, "root product") != NULL);
}

static void advisory_pairs(void)
{
    canopy_formula_line lines[5];
    int count = 0;

    fill_base(lines, &count);
    fill_gh(&lines[count], CANOPY_GH_RAPID);
    fill_extra(&lines[count + 1], CANOPY_EXTRA_BIOROOT);
    expect_advisory(lines, count + 2, "root product");

    fill_base(lines, &count);
    fill_gh(&lines[count], CANOPY_GH_FLOR);
    fill_extra(&lines[count + 1], CANOPY_EXTRA_DIAMOND);
    expect_advisory(lines, count + 2, "organic additive");

    fill_base(lines, &count);
    fill_extra(&lines[count], CANOPY_EXTRA_MAMMOTH);
    fill_extra(&lines[count + 1], CANOPY_EXTRA_HYDROGUARD);
    expect_advisory(lines, count + 2, "inoculant");

    fill_base(lines, &count);
    fill_extra(&lines[count], CANOPY_EXTRA_HYGROZYME);
    memset(&lines[count + 1], 0, sizeof lines[count + 1]);
    snprintf(lines[count + 1].name, sizeof lines[count + 1].name, "Second enzyme");
    lines[count + 1].role = CANOPY_LINE_ENZYME;
    lines[count + 1].ml_per_gal = 1.0;
    expect_advisory(lines, count + 2, "enzyme");

    fill_base(lines, &count);
    fill_extra(&lines[count], CANOPY_EXTRA_YUCCA);
    memset(&lines[count + 1], 0, sizeof lines[count + 1]);
    snprintf(lines[count + 1].name, sizeof lines[count + 1].name, "Second surfactant");
    lines[count + 1].role = CANOPY_LINE_SURFACTANT;
    lines[count + 1].ml_per_gal = 1.0;
    expect_advisory(lines, count + 2, "surfactant");
}

int main(void)
{
    base_counts();
    duplicates_and_exclusive();
    lone_hard_override();
    override_keeps_advisory();
    advisory_pairs();
    FINISH();
}
