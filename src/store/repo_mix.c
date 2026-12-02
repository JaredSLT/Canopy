#include "repo.h"
#include "repo_text.h"

#include <string.h>

static int prep(sqlite3 *db, const char *sql, sqlite3_stmt **out)
{
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    *out = stmt;
    return CANOPY_OK;
}

static int finish_write(sqlite3_stmt *stmt)
{
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc == SQLITE_DONE) {
        return CANOPY_OK;
    }
    if ((rc & 0xff) == SQLITE_CONSTRAINT) {
        return CANOPY_ERR_EXISTS;
    }
    return CANOPY_ERR_IO;
}

static void bind_opt_double(sqlite3_stmt *stmt, int idx, int has, double value)
{
    if (has) {
        sqlite3_bind_double(stmt, idx, value);
    } else {
        sqlite3_bind_null(stmt, idx);
    }
}

int canopy_repo_mix_insert(sqlite3 *db, const canopy_mix_record *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO mix(batch_id, operator_id, unix_time, gallons, method, override_reason, cost, lines_text) "
             "VALUES(?,?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, in->batch_id);
    sqlite3_bind_int64(stmt, 2, in->operator_id);
    sqlite3_bind_int64(stmt, 3, in->unix_time);
    sqlite3_bind_double(stmt, 4, in->gallons);
    sqlite3_bind_int(stmt, 5, in->method);
    sqlite3_bind_text(stmt, 6, in->override_reason, -1, SQLITE_TRANSIENT);
    bind_opt_double(stmt, 7, in->has_cost, in->cost);
    sqlite3_bind_text(stmt, 8, in->lines_text, -1, SQLITE_TRANSIENT);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_mix_for_batch(sqlite3 *db, int64_t batch_id, canopy_mix_record *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (db == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (cap == 0) {
        return CANOPY_OK;
    }
    if (prep(db,
             "SELECT id, batch_id, operator_id, unix_time, gallons, method, override_reason, cost, lines_text "
             "FROM mix WHERE batch_id=? ORDER BY id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, batch_id);
    while (n < cap) {
        int rc = sqlite3_step(stmt);
        if (rc == SQLITE_DONE) {
            break;
        }
        if (rc != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            *count = n;
            return CANOPY_ERR_IO;
        }
        memset(&out[n], 0, sizeof out[n]);
        out[n].id = sqlite3_column_int64(stmt, 0);
        out[n].batch_id = sqlite3_column_int64(stmt, 1);
        out[n].operator_id = sqlite3_column_int64(stmt, 2);
        out[n].unix_time = sqlite3_column_int64(stmt, 3);
        out[n].gallons = sqlite3_column_double(stmt, 4);
        out[n].method = sqlite3_column_int(stmt, 5);
        canopy_sql_text(out[n].override_reason, sizeof out[n].override_reason, stmt, 6);
        out[n].has_cost = canopy_sql_real(stmt, 7, &out[n].cost);
        canopy_sql_text(out[n].lines_text, sizeof out[n].lines_text, stmt, 8);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}
