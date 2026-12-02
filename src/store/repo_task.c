#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define TASK_COLS "id, zone_id, plant_id, assignee_id, due_unix, minutes, title, done"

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

static void read_task(sqlite3_stmt *stmt, canopy_task *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->zone_id = sqlite3_column_int64(stmt, 1);
    out->plant_id = sqlite3_column_int64(stmt, 2);
    out->assignee_id = sqlite3_column_int64(stmt, 3);
    out->due_unix = sqlite3_column_int64(stmt, 4);
    out->minutes = sqlite3_column_int(stmt, 5);
    canopy_sql_text(out->title, sizeof out->title, stmt, 6);
    out->done = sqlite3_column_int(stmt, 7);
}

int canopy_repo_task_insert(sqlite3 *db, const canopy_task *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO task(zone_id, plant_id, assignee_id, due_unix, minutes, title, done) "
             "VALUES(?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, in->zone_id);
    sqlite3_bind_int64(stmt, 2, in->plant_id);
    sqlite3_bind_int64(stmt, 3, in->assignee_id);
    sqlite3_bind_int64(stmt, 4, in->due_unix);
    sqlite3_bind_int(stmt, 5, in->minutes);
    sqlite3_bind_text(stmt, 6, in->title, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 7, in->done ? 1 : 0);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_task_due(sqlite3 *db, int64_t now_unix, canopy_task *out, int cap, int *count)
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
             "SELECT " TASK_COLS " FROM task WHERE done=0 AND due_unix<=? ORDER BY due_unix, id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, now_unix);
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
        read_task(stmt, &out[n]);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}

int canopy_repo_task_complete(sqlite3 *db, int64_t id)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE task SET done=1 WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, id);
    return changes_or_missing(db, stmt);
}

int canopy_repo_task_for_zone(sqlite3 *db, int64_t zone_id, canopy_task *out, int cap, int *count)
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
    if (prep(db, "SELECT " TASK_COLS " FROM task WHERE zone_id=? ORDER BY id;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, zone_id);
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
        read_task(stmt, &out[n]);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}
