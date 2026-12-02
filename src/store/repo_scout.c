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

int canopy_repo_scout_insert(sqlite3 *db, const canopy_scout *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO scout(zone_id, plant_id, operator_id, unix_time, label, severity, action) "
             "VALUES(?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, in->zone_id);
    sqlite3_bind_int64(stmt, 2, in->plant_id);
    sqlite3_bind_int64(stmt, 3, in->operator_id);
    sqlite3_bind_int64(stmt, 4, in->unix_time);
    sqlite3_bind_text(stmt, 5, in->label, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, in->severity);
    sqlite3_bind_text(stmt, 7, in->action, -1, SQLITE_TRANSIENT);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}
