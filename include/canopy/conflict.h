#ifndef CANOPY_CONFLICT_H
#define CANOPY_CONFLICT_H

#define CANOPY_CONFLICT_OK 0
#define CANOPY_CONFLICT_HARD 1
#define CANOPY_CONFLICT_ADVISORY 2

typedef struct canopy_formula_line {
    char name[48];
    int role;
    double ml_per_gal;
} canopy_formula_line;

typedef struct canopy_conflict {
    int level;
    int overridden;
    char text[192];
} canopy_conflict;

/* A non-empty override_reason records a hard-block exception.
 * Advisory matches still ask for a confirm. They are not a lab claim.
 */
int canopy_conflict_check(const canopy_formula_line *lines, int count,
                          const char *override_reason, canopy_conflict *out);

#endif
