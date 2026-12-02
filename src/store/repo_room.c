#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define ROOM_COLS "id, name, cubic_feet, active_batch_id"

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

static void bind_opt_double(sqlite3_stmt *stmt, int idx, int has, double value)
{
    if (has) {
        sqlite3_bind_double(stmt, idx, value);
    } else {
        sqlite3_bind_null(stmt, idx);
    }
}

static void read_room(sqlite3_stmt *stmt, canopy_room *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    canopy_sql_text(out->name, sizeof out->name, stmt, 1);
    out->has_volume = canopy_sql_real(stmt, 2, &out->cubic_feet);
    if (sqlite3_column_type(stmt, 3) != SQLITE_NULL) {
        out->has_active_batch = 1;
        out->active_batch_id = sqlite3_column_int64(stmt, 3);
    }
}

int canopy_repo_room_insert(sqlite3 *db, const char *name, double cubic_feet, int has_volume, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || name == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "INSERT INTO room(name, cubic_feet) VALUES(?,?);", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    bind_opt_double(stmt, 2, has_volume, cubic_feet);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_room_count(sqlite3 *db, int *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT COUNT(*) FROM room;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    rc = sqlite3_step(stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    *out = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_room_at(sqlite3 *db, int index, canopy_room *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL || index < 0) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " ROOM_COLS " FROM room ORDER BY id LIMIT 1 OFFSET ?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int(stmt, 1, index);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_room(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_room_by_id(sqlite3 *db, int64_t id, canopy_room *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " ROOM_COLS " FROM room WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, id);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_room(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_room_set_active_batch(sqlite3 *db, int64_t room_id, int64_t batch_id)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE room SET active_batch_id=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, batch_id);
    sqlite3_bind_int64(stmt, 2, room_id);
    return changes_or_missing(db, stmt);
}
