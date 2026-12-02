#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define ZONE_COLS "id, room_id, name, area_ft2, watts"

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

static void read_zone(sqlite3_stmt *stmt, canopy_zone *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->room_id = sqlite3_column_int64(stmt, 1);
    canopy_sql_text(out->name, sizeof out->name, stmt, 2);
    out->has_area = canopy_sql_real(stmt, 3, &out->area_ft2);
    out->has_watts = canopy_sql_real(stmt, 4, &out->watts);
}

int canopy_repo_zone_insert(sqlite3 *db, int64_t room_id, const char *name, double area_ft2, int has_area,
                            double watts, int has_watts, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || name == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "INSERT INTO zone(room_id, name, area_ft2, watts) VALUES(?,?,?,?);", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, room_id);
    sqlite3_bind_text(stmt, 2, name, -1, SQLITE_TRANSIENT);
    bind_opt_double(stmt, 3, has_area, area_ft2);
    bind_opt_double(stmt, 4, has_watts, watts);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_zone_count_for_room(sqlite3 *db, int64_t room_id, int *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT COUNT(*) FROM zone WHERE room_id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, room_id);
    rc = sqlite3_step(stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    *out = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_zone_at_for_room(sqlite3 *db, int64_t room_id, int index, canopy_zone *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL || index < 0) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT " ZONE_COLS " FROM zone WHERE room_id=? ORDER BY id LIMIT 1 OFFSET ?;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, room_id);
    sqlite3_bind_int(stmt, 2, index);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_zone(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_zone_by_id(sqlite3 *db, int64_t id, canopy_zone *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " ZONE_COLS " FROM zone WHERE id=?;", &stmt) != CANOPY_OK) {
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
    read_zone(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_zone_set_load(sqlite3 *db, int64_t id, double area_ft2, int has_area, double watts, int has_watts)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE zone SET area_ft2=?, watts=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_opt_double(stmt, 1, has_area, area_ft2);
    bind_opt_double(stmt, 2, has_watts, watts);
    sqlite3_bind_int64(stmt, 3, id);
    return changes_or_missing(db, stmt);
}
