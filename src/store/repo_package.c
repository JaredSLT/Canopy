#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define PACKAGE_COLS "id, product_key, size_ml, remaining_ml, price"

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

static void read_package(sqlite3_stmt *stmt, canopy_package *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    canopy_sql_text(out->product_key, sizeof out->product_key, stmt, 1);
    out->size_ml = sqlite3_column_double(stmt, 2);
    out->remaining_ml = sqlite3_column_double(stmt, 3);
    out->has_price = canopy_sql_real(stmt, 4, &out->price);
}

int canopy_repo_package_upsert(sqlite3 *db, const canopy_package *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO package(product_key, size_ml, remaining_ml, price) VALUES(?,?,?,?) "
             "ON CONFLICT(product_key) DO UPDATE SET "
             "size_ml=excluded.size_ml, remaining_ml=excluded.remaining_ml, price=excluded.price "
             "RETURNING id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, in->product_key, -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 2, in->size_ml);
    sqlite3_bind_double(stmt, 3, in->remaining_ml);
    bind_opt_double(stmt, 4, in->has_price, in->price);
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

int canopy_repo_package_by_product(sqlite3 *db, const char *product_key, canopy_package *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || product_key == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " PACKAGE_COLS " FROM package WHERE product_key=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, product_key, -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_package(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_package_set_remaining(sqlite3 *db, int64_t id, double remaining_ml)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE package SET remaining_ml=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_double(stmt, 1, remaining_ml);
    sqlite3_bind_int64(stmt, 2, id);
    return changes_or_missing(db, stmt);
}
