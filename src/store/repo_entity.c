#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define ENTITY_COLS "id, entity_id, role, room_id, zone_id, ec_kind, writable"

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

static void read_entity(sqlite3_stmt *stmt, canopy_entity *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    canopy_sql_text(out->entity_id, sizeof out->entity_id, stmt, 1);
    out->role = sqlite3_column_int(stmt, 2);
    out->room_id = sqlite3_column_int64(stmt, 3);
    out->zone_id = sqlite3_column_int64(stmt, 4);
    out->ec_kind = sqlite3_column_int(stmt, 5);
    out->writable = sqlite3_column_int(stmt, 6);
}

int canopy_repo_entity_upsert(sqlite3 *db, const canopy_entity *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO ha_entity(entity_id, role, room_id, zone_id, ec_kind, writable) "
             "VALUES(?,?,?,?,?,?) "
             "ON CONFLICT(entity_id) DO UPDATE SET "
             "role=excluded.role, room_id=excluded.room_id, zone_id=excluded.zone_id, "
             "ec_kind=excluded.ec_kind, writable=excluded.writable "
             "RETURNING id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, in->entity_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, in->role);
    sqlite3_bind_int64(stmt, 3, in->room_id);
    sqlite3_bind_int64(stmt, 4, in->zone_id);
    sqlite3_bind_int(stmt, 5, in->ec_kind);
    sqlite3_bind_int(stmt, 6, in->writable ? 1 : 0);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        *id = sqlite3_column_int64(stmt, 0);
        sqlite3_finalize(stmt);
        return CANOPY_OK;
    }
    sqlite3_finalize(stmt);
    if ((rc & 0xff) == SQLITE_CONSTRAINT) {
        return CANOPY_ERR_EXISTS;
    }
    return CANOPY_ERR_IO;
}

int canopy_repo_entity_by_ha_id(sqlite3 *db, const char *entity_id, canopy_entity *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || entity_id == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " ENTITY_COLS " FROM ha_entity WHERE entity_id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, entity_id, -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_entity(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_entity_list(sqlite3 *db, canopy_entity *out, int cap, int *count)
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
    if (prep(db, "SELECT " ENTITY_COLS " FROM ha_entity ORDER BY id;", &stmt) != CANOPY_OK) {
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
        read_entity(stmt, &out[n]);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}
