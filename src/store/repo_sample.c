#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define SAMPLE_COLS \
    "id, entity_row, room_id, zone_id, unix_ms, role, gap, has_value, value, " \
    "ec_kind, has_temp, temp_f, state_text"

#define LATEST_COLS \
    "entity_row, room_id, zone_id, unix_ms, role, gap, has_value, value, " \
    "ec_kind, has_temp, temp_f, state_text"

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

static int exec_sql(sqlite3 *db, const char *sql)
{
    char *err = NULL;
    int rc = sqlite3_exec(db, sql, NULL, NULL, &err);
    sqlite3_free(err);
    if (rc != SQLITE_OK) {
        return CANOPY_ERR_IO;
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

static void bind_sample(sqlite3_stmt *stmt, const canopy_sample *in)
{
    sqlite3_bind_int64(stmt, 1, in->entity_row);
    sqlite3_bind_int64(stmt, 2, in->room_id);
    sqlite3_bind_int64(stmt, 3, in->zone_id);
    sqlite3_bind_int64(stmt, 4, in->unix_ms);
    sqlite3_bind_int(stmt, 5, in->role);
    sqlite3_bind_int(stmt, 6, in->gap);
    sqlite3_bind_int(stmt, 7, in->has_value ? 1 : 0);
    bind_opt_double(stmt, 8, in->has_value, in->value);
    sqlite3_bind_int(stmt, 9, in->ec_kind);
    sqlite3_bind_int(stmt, 10, in->has_temp ? 1 : 0);
    bind_opt_double(stmt, 11, in->has_temp, in->temp_f);
    sqlite3_bind_text(stmt, 12, in->state_text, -1, SQLITE_TRANSIENT);
}

static void read_sample_body(sqlite3_stmt *stmt, int base, canopy_sample *out)
{
    out->entity_row = sqlite3_column_int64(stmt, base);
    out->room_id = sqlite3_column_int64(stmt, base + 1);
    out->zone_id = sqlite3_column_int64(stmt, base + 2);
    out->unix_ms = sqlite3_column_int64(stmt, base + 3);
    out->role = sqlite3_column_int(stmt, base + 4);
    out->gap = sqlite3_column_int(stmt, base + 5);
    out->has_value = canopy_sql_real(stmt, base + 7, &out->value);
    out->ec_kind = sqlite3_column_int(stmt, base + 8);
    out->has_temp = canopy_sql_real(stmt, base + 10, &out->temp_f);
    canopy_sql_text(out->state_text, sizeof out->state_text, stmt, base + 11);
}

static int insert_row(sqlite3 *db, const canopy_sample *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (prep(db,
             "INSERT INTO sample(entity_row, room_id, zone_id, unix_ms, role, gap, has_value, value, "
             "ec_kind, has_temp, temp_f, state_text) VALUES(?,?,?,?,?,?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_sample(stmt, in);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

static int upsert_latest(sqlite3 *db, const canopy_sample *in)
{
    sqlite3_stmt *stmt = NULL;
    if (prep(db,
             "INSERT INTO latest_sample(entity_row, room_id, zone_id, unix_ms, role, gap, has_value, value, "
             "ec_kind, has_temp, temp_f, state_text) VALUES(?,?,?,?,?,?,?,?,?,?,?,?) "
             "ON CONFLICT(entity_row) DO UPDATE SET "
             "room_id=excluded.room_id, zone_id=excluded.zone_id, unix_ms=excluded.unix_ms, "
             "role=excluded.role, gap=excluded.gap, has_value=excluded.has_value, value=excluded.value, "
             "ec_kind=excluded.ec_kind, has_temp=excluded.has_temp, temp_f=excluded.temp_f, "
             "state_text=excluded.state_text;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_sample(stmt, in);
    return finish_write(stmt);
}

int canopy_repo_sample_insert(sqlite3 *db, const canopy_sample *in, int64_t *id)
{
    int status;
    int64_t new_id = 0;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (exec_sql(db, "SAVEPOINT canopy_sample;") != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    status = insert_row(db, in, &new_id);
    if (status == CANOPY_OK && in->entity_row != 0) {
        status = upsert_latest(db, in);
    }
    if (status != CANOPY_OK) {
        sqlite3_exec(db, "ROLLBACK TO canopy_sample;", NULL, NULL, NULL);
        sqlite3_exec(db, "RELEASE canopy_sample;", NULL, NULL, NULL);
        return status;
    }
    if (exec_sql(db, "RELEASE canopy_sample;") != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    /* Sample id is captured before latest_sample upsert, which replaces last_insert_rowid. */
    *id = new_id;
    return CANOPY_OK;
}

int canopy_repo_sample_latest_room(sqlite3 *db, int64_t room_id, int role, canopy_sample *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT " SAMPLE_COLS " FROM sample WHERE room_id=? AND role=? "
             "ORDER BY unix_ms DESC, id DESC LIMIT 1;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, room_id);
    sqlite3_bind_int(stmt, 2, role);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    read_sample_body(stmt, 1, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_latest_by_entity(sqlite3 *db, int64_t entity_row, canopy_sample *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " LATEST_COLS " FROM latest_sample WHERE entity_row=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, entity_row);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    memset(out, 0, sizeof(*out));
    read_sample_body(stmt, 0, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}
