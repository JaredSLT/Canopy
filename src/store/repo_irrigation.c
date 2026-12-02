#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define IRR_COLS \
    "id, zone_id, operator_id, unix_time, shots, vol_in_gal, vol_out_gal, runoff_pct, " \
    "in_ec, in_ph, out_ec, out_ph"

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

static void bind_opt_double(sqlite3_stmt *stmt, int idx, int has, double value)
{
    if (has) {
        sqlite3_bind_double(stmt, idx, value);
    } else {
        sqlite3_bind_null(stmt, idx);
    }
}

static void bind_opt_int(sqlite3_stmt *stmt, int idx, int has, int value)
{
    if (has) {
        sqlite3_bind_int(stmt, idx, value);
    } else {
        sqlite3_bind_null(stmt, idx);
    }
}

static void read_irrigation(sqlite3_stmt *stmt, canopy_irrigation *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->zone_id = sqlite3_column_int64(stmt, 1);
    out->operator_id = sqlite3_column_int64(stmt, 2);
    out->unix_time = sqlite3_column_int64(stmt, 3);
    if (sqlite3_column_type(stmt, 4) != SQLITE_NULL) {
        out->has_shots = 1;
        out->shots = sqlite3_column_int(stmt, 4);
    }
    out->has_vol_in = canopy_sql_real(stmt, 5, &out->vol_in_gal);
    out->has_vol_out = canopy_sql_real(stmt, 6, &out->vol_out_gal);
    out->has_runoff = canopy_sql_real(stmt, 7, &out->runoff_pct);
    out->has_in_ec = canopy_sql_real(stmt, 8, &out->in_ec);
    out->has_in_ph = canopy_sql_real(stmt, 9, &out->in_ph);
    out->has_out_ec = canopy_sql_real(stmt, 10, &out->out_ec);
    out->has_out_ph = canopy_sql_real(stmt, 11, &out->out_ph);
}

int canopy_repo_irrigation_insert(sqlite3 *db, const canopy_irrigation *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO irrigation(zone_id, operator_id, unix_time, shots, vol_in_gal, vol_out_gal, "
             "runoff_pct, in_ec, in_ph, out_ec, out_ph) VALUES(?,?,?,?,?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, in->zone_id);
    sqlite3_bind_int64(stmt, 2, in->operator_id);
    sqlite3_bind_int64(stmt, 3, in->unix_time);
    bind_opt_int(stmt, 4, in->has_shots, in->shots);
    bind_opt_double(stmt, 5, in->has_vol_in, in->vol_in_gal);
    bind_opt_double(stmt, 6, in->has_vol_out, in->vol_out_gal);
    bind_opt_double(stmt, 7, in->has_runoff, in->runoff_pct);
    bind_opt_double(stmt, 8, in->has_in_ec, in->in_ec);
    bind_opt_double(stmt, 9, in->has_in_ph, in->in_ph);
    bind_opt_double(stmt, 10, in->has_out_ec, in->out_ec);
    bind_opt_double(stmt, 11, in->has_out_ph, in->out_ph);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_irrigation_last(sqlite3 *db, int64_t zone_id, canopy_irrigation *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT " IRR_COLS " FROM irrigation WHERE zone_id=? ORDER BY unix_time DESC, id DESC LIMIT 1;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, zone_id);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_irrigation(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}
