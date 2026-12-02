#ifndef CANOPY_REPO_TEXT_H
#define CANOPY_REPO_TEXT_H

#include <stdio.h>
#include <sqlite3.h>

static inline void canopy_sql_text(char *dst, size_t cap, sqlite3_stmt *stmt, int col)
{
    const unsigned char *text = sqlite3_column_text(stmt, col);
    if (dst == NULL || cap == 0) {
        return;
    }
    if (text == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", (const char *)text);
}

static inline int canopy_sql_real(sqlite3_stmt *stmt, int col, double *out)
{
    if (sqlite3_column_type(stmt, col) == SQLITE_NULL) {
        return 0;
    }
    *out = sqlite3_column_double(stmt, col);
    return 1;
}

#endif
