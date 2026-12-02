#include "repo.h"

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

int canopy_repo_harvest_insert(sqlite3 *db, const canopy_harvest *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "INSERT INTO harvest(batch_id, unix_time, wet_g, dry_g, waste_g) VALUES(?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, in->batch_id);
    sqlite3_bind_int64(stmt, 2, in->unix_time);
    bind_opt_double(stmt, 3, in->has_wet, in->wet_g);
    bind_opt_double(stmt, 4, in->has_dry, in->dry_g);
    bind_opt_double(stmt, 5, in->has_waste, in->waste_g);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_harvest_dry_total(sqlite3 *db, int64_t batch_id, double *grams, int *has)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || grams == NULL || has == NULL) {
        return CANOPY_ERR_ARG;
    }
    *grams = 0;
    *has = 0;
    if (prep(db, "SELECT SUM(dry_g) FROM harvest WHERE batch_id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, batch_id);
    rc = sqlite3_step(stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    if (sqlite3_column_type(stmt, 0) != SQLITE_NULL) {
        *grams = sqlite3_column_double(stmt, 0);
        *has = 1;
    }
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}
