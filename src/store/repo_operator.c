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

static void read_operator(sqlite3_stmt *stmt, canopy_operator *out)
{
    const void *blob;
    int n;
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    canopy_sql_text(out->name, sizeof out->name, stmt, 1);
    blob = sqlite3_column_blob(stmt, 2);
    n = sqlite3_column_bytes(stmt, 2);
    if (blob != NULL && n > 0) {
        memcpy(out->salt, blob, (size_t)(n < 16 ? n : 16));
    }
    blob = sqlite3_column_blob(stmt, 3);
    n = sqlite3_column_bytes(stmt, 3);
    if (blob != NULL && n > 0) {
        memcpy(out->pin_hash, blob, (size_t)(n < 32 ? n : 32));
    }
    out->role = sqlite3_column_int(stmt, 4);
    out->unit_metric = sqlite3_column_int(stmt, 5);
    out->has_hourly = canopy_sql_real(stmt, 6, &out->hourly_rate);
    if (!canopy_sql_real(stmt, 7, &out->ppm_scale)) {
        out->ppm_scale = 500.0;
    }
    out->has_kwh = canopy_sql_real(stmt, 8, &out->kwh_rate);
}

int canopy_repo_operator_count(sqlite3 *db, int *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT COUNT(*) FROM operator;", &stmt) != CANOPY_OK) {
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

int canopy_repo_operator_by_name(sqlite3 *db, const char *name, canopy_operator *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || name == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT id, name, salt, pin_hash, role, unit_metric, hourly_rate, ppm_scale, kwh_rate "
             "FROM operator WHERE name=?;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_operator(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_operator_insert(sqlite3 *db, const canopy_operator *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO operator(name, salt, pin_hash, role, unit_metric, hourly_rate, ppm_scale, kwh_rate) "
             "VALUES(?,?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, in->name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt, 2, in->salt, 16, SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt, 3, in->pin_hash, 32, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, in->role);
    sqlite3_bind_int(stmt, 5, in->unit_metric);
    bind_opt_double(stmt, 6, in->has_hourly, in->hourly_rate);
    sqlite3_bind_double(stmt, 7, in->ppm_scale);
    bind_opt_double(stmt, 8, in->has_kwh, in->kwh_rate);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_operator_set_units(sqlite3 *db, int64_t id, int unit_metric)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE operator SET unit_metric=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int(stmt, 1, unit_metric);
    sqlite3_bind_int64(stmt, 2, id);
    return changes_or_missing(db, stmt);
}

int canopy_repo_operator_set_rates(sqlite3 *db, int64_t id, int has_hourly, double hourly_rate, int has_kwh,
                                   double kwh_rate)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE operator SET hourly_rate=?, kwh_rate=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_opt_double(stmt, 1, has_hourly, hourly_rate);
    bind_opt_double(stmt, 2, has_kwh, kwh_rate);
    sqlite3_bind_int64(stmt, 3, id);
    return changes_or_missing(db, stmt);
}
