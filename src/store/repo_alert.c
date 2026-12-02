#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define ALERT_COLS "id, entity_row, unix_ms, message, acked"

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

static int changes_or_missing(sqlite3 *db, sqlite3_stmt *stmt)
{
    int status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    if (sqlite3_changes(db) == 0) {
        return CANOPY_ERR_NOT_FOUND;
    }
    return CANOPY_OK;
}

static void read_alert(sqlite3_stmt *stmt, canopy_alert *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->entity_row = sqlite3_column_int64(stmt, 1);
    out->unix_ms = sqlite3_column_int64(stmt, 2);
    canopy_sql_text(out->message, sizeof out->message, stmt, 3);
    out->acked = sqlite3_column_int(stmt, 4);
}

int canopy_repo_alert_insert(sqlite3 *db, int64_t entity_row, int64_t unix_ms, const char *message, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || message == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "INSERT INTO alert(entity_row, unix_ms, message, acked) VALUES(?,?,?,0);", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, entity_row);
    sqlite3_bind_int64(stmt, 2, unix_ms);
    sqlite3_bind_text(stmt, 3, message, -1, SQLITE_TRANSIENT);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_alert_open(sqlite3 *db, canopy_alert *out, int cap, int *count)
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
    if (prep(db, "SELECT " ALERT_COLS " FROM alert WHERE acked=0 ORDER BY unix_ms, id;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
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
        read_alert(stmt, &out[n]);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}

int canopy_repo_alert_ack(sqlite3 *db, int64_t id)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE alert SET acked=1 WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, id);
    return changes_or_missing(db, stmt);
}
