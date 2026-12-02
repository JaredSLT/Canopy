#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define BATCH_COLS \
    "id, zone_id, name, calendar_kind, week_count, days_per_week, start_unix, " \
    "week_override, recipe_source, strength, reservoir_gal, extras_mask, media"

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

static void bind_opt_int(sqlite3_stmt *stmt, int idx, int has, int value)
{
    if (has) {
        sqlite3_bind_int(stmt, idx, value);
    } else {
        sqlite3_bind_null(stmt, idx);
    }
}

static void bind_batch(sqlite3_stmt *stmt, const canopy_batch *in, int with_id)
{
    int i = 1;
    sqlite3_bind_int64(stmt, i++, in->zone_id);
    sqlite3_bind_text(stmt, i++, in->name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, i++, in->calendar_kind);
    sqlite3_bind_int(stmt, i++, in->week_count);
    sqlite3_bind_int(stmt, i++, in->days_per_week);
    sqlite3_bind_int64(stmt, i++, in->start_unix);
    bind_opt_int(stmt, i++, in->has_week_override, in->week_override);
    sqlite3_bind_int(stmt, i++, in->recipe_source);
    sqlite3_bind_int(stmt, i++, in->strength);
    sqlite3_bind_double(stmt, i++, in->reservoir_gal);
    sqlite3_bind_int(stmt, i++, in->extras_mask);
    sqlite3_bind_int(stmt, i++, in->media);
    if (with_id) {
        sqlite3_bind_int64(stmt, i, in->id);
    }
}

static void read_batch(sqlite3_stmt *stmt, canopy_batch *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->zone_id = sqlite3_column_int64(stmt, 1);
    canopy_sql_text(out->name, sizeof out->name, stmt, 2);
    out->calendar_kind = sqlite3_column_int(stmt, 3);
    out->week_count = sqlite3_column_int(stmt, 4);
    out->days_per_week = sqlite3_column_int(stmt, 5);
    out->start_unix = sqlite3_column_int64(stmt, 6);
    if (sqlite3_column_type(stmt, 7) != SQLITE_NULL) {
        out->has_week_override = 1;
        out->week_override = sqlite3_column_int(stmt, 7);
    }
    out->recipe_source = sqlite3_column_int(stmt, 8);
    out->strength = sqlite3_column_int(stmt, 9);
    out->reservoir_gal = sqlite3_column_double(stmt, 10);
    out->extras_mask = sqlite3_column_int(stmt, 11);
    out->media = sqlite3_column_int(stmt, 12);
}

int canopy_repo_batch_insert(sqlite3 *db, const canopy_batch *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO batch(zone_id, name, calendar_kind, week_count, days_per_week, start_unix, "
             "week_override, recipe_source, strength, reservoir_gal, extras_mask, media) "
             "VALUES(?,?,?,?,?,?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_batch(stmt, in, 0);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_batch_by_id(sqlite3 *db, int64_t id, canopy_batch *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " BATCH_COLS " FROM batch WHERE id=?;", &stmt) != CANOPY_OK) {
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
    read_batch(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_batch_for_zone(sqlite3 *db, int64_t zone_id, canopy_batch *out, int cap, int *count)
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
    if (prep(db, "SELECT " BATCH_COLS " FROM batch WHERE zone_id=? ORDER BY id;", &stmt) != CANOPY_OK) {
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
        read_batch(stmt, &out[n]);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}

int canopy_repo_batch_update(sqlite3 *db, const canopy_batch *in)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || in == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "UPDATE batch SET zone_id=?, name=?, calendar_kind=?, week_count=?, days_per_week=?, "
             "start_unix=?, week_override=?, recipe_source=?, strength=?, reservoir_gal=?, "
             "extras_mask=?, media=? WHERE id=?;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_batch(stmt, in, 1);
    return changes_or_missing(db, stmt);
}
