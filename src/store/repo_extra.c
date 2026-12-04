#include "repo.h"
#include "repo_text.h"

#include "canopy/role.h"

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

int canopy_repo_operator_list(sqlite3 *db, canopy_operator *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    int rc;
    if (db == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT id, name, salt, pin_hash, role, unit_metric, hourly_rate, ppm_scale, kwh_rate "
             "FROM operator ORDER BY name, id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (n < cap) {
            read_operator(stmt, &out[n]);
            n++;
        }
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    *count = n;
    return CANOPY_OK;
}

int canopy_repo_operator_set_role(sqlite3 *db, int64_t id, int role)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE operator SET role=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int(stmt, 1, role);
    sqlite3_bind_int64(stmt, 2, id);
    return changes_or_missing(db, stmt);
}

int canopy_repo_operator_set_pin(sqlite3 *db, int64_t id, const unsigned char *salt, const unsigned char *pin_hash)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || salt == NULL || pin_hash == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE operator SET salt=?, pin_hash=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_blob(stmt, 1, salt, 16, SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt, 2, pin_hash, 32, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, id);
    return changes_or_missing(db, stmt);
}

int canopy_repo_operator_commander_count(sqlite3 *db, int *out)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT COUNT(*) FROM operator WHERE role=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int(stmt, 1, CANOPY_ROLE_COMMANDER);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    *out = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_room_rename(sqlite3 *db, int64_t id, const char *name)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || name == NULL || name[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE room SET name=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, id);
    return changes_or_missing(db, stmt);
}

int canopy_repo_room_set_volume(sqlite3 *db, int64_t id, double cubic_feet, int has_volume)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE room SET cubic_feet=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_opt_double(stmt, 1, has_volume, cubic_feet);
    sqlite3_bind_int64(stmt, 2, id);
    return changes_or_missing(db, stmt);
}

int canopy_repo_zone_rename(sqlite3 *db, int64_t id, const char *name)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || name == NULL || name[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "UPDATE zone SET name=? WHERE id=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, id);
    return changes_or_missing(db, stmt);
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

int canopy_repo_irrigation_list(sqlite3 *db, int64_t zone_id, canopy_irrigation *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    int rc;
    if (db == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT id, zone_id, operator_id, unix_time, shots, vol_in_gal, vol_out_gal, runoff_pct, "
             "in_ec, in_ph, out_ec, out_ph FROM irrigation WHERE zone_id=? "
             "ORDER BY unix_time DESC, id DESC;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, zone_id);
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (n < cap) {
            read_irrigation(stmt, &out[n]);
            n++;
        }
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    *count = n;
    return CANOPY_OK;
}

static void read_harvest(sqlite3_stmt *stmt, canopy_harvest *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->batch_id = sqlite3_column_int64(stmt, 1);
    out->unix_time = sqlite3_column_int64(stmt, 2);
    out->has_wet = canopy_sql_real(stmt, 3, &out->wet_g);
    out->has_dry = canopy_sql_real(stmt, 4, &out->dry_g);
    out->has_waste = canopy_sql_real(stmt, 5, &out->waste_g);
}

int canopy_repo_harvest_list(sqlite3 *db, int64_t batch_id, canopy_harvest *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    int rc;
    if (db == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT id, batch_id, unix_time, wet_g, dry_g, waste_g FROM harvest WHERE batch_id=? "
             "ORDER BY unix_time DESC, id DESC;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, batch_id);
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (n < cap) {
            read_harvest(stmt, &out[n]);
            n++;
        }
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    *count = n;
    return CANOPY_OK;
}

static void read_scout(sqlite3_stmt *stmt, canopy_scout *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->zone_id = sqlite3_column_int64(stmt, 1);
    out->plant_id = sqlite3_column_int64(stmt, 2);
    out->operator_id = sqlite3_column_int64(stmt, 3);
    out->unix_time = sqlite3_column_int64(stmt, 4);
    canopy_sql_text(out->label, sizeof out->label, stmt, 5);
    out->severity = sqlite3_column_int(stmt, 6);
    canopy_sql_text(out->action, sizeof out->action, stmt, 7);
}

int canopy_repo_scout_list(sqlite3 *db, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                           int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    int rc;
    const char *sql = zone_only
        ? "SELECT id, zone_id, plant_id, operator_id, unix_time, label, severity, action FROM scout "
          "WHERE zone_id=? AND plant_id=0 ORDER BY unix_time DESC, id DESC;"
        : "SELECT id, zone_id, plant_id, operator_id, unix_time, label, severity, action FROM scout "
          "WHERE (?=0 OR zone_id=?) AND (?=0 OR plant_id=?) ORDER BY unix_time DESC, id DESC;";
    if (db == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, sql, &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    if (zone_only) {
        sqlite3_bind_int64(stmt, 1, zone_id);
    } else {
        sqlite3_bind_int64(stmt, 1, zone_id);
        sqlite3_bind_int64(stmt, 2, zone_id);
        sqlite3_bind_int64(stmt, 3, plant_id);
        sqlite3_bind_int64(stmt, 4, plant_id);
    }
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (n < cap) {
            read_scout(stmt, &out[n]);
            n++;
        }
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    *count = n;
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

int canopy_repo_task_open(sqlite3 *db, int64_t room_id, canopy_task *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    int rc;
    if (db == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "SELECT t.id, t.zone_id, t.plant_id, t.assignee_id, t.due_unix, t.minutes, t.title, t.done "
             "FROM task t LEFT JOIN zone z ON z.id=t.zone_id "
             "WHERE t.done=0 AND (?=0 OR z.room_id=?) ORDER BY t.due_unix, t.id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, room_id);
    sqlite3_bind_int64(stmt, 2, room_id);
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (n < cap) {
            read_task(stmt, &out[n]);
            n++;
        }
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    *count = n;
    return CANOPY_OK;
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

int canopy_repo_package_list(sqlite3 *db, canopy_package *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    int rc;
    if (db == NULL || count == NULL || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT id, product_key, size_ml, remaining_ml, price FROM package ORDER BY product_key, id;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (n < cap) {
            read_package(stmt, &out[n]);
            n++;
        }
    }
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    *count = n;
    return CANOPY_OK;
}

int canopy_repo_login_guard_get(sqlite3 *db, const char *name, int *fails, int64_t *locked_until)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || name == NULL || fails == NULL || locked_until == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT fails, locked_until FROM login_guard WHERE name=?;", &stmt) != CANOPY_OK) {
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
    *fails = sqlite3_column_int(stmt, 0);
    *locked_until = sqlite3_column_int64(stmt, 1);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_login_guard_set(sqlite3 *db, const char *name, int fails, int64_t locked_until)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || name == NULL || name[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "INSERT INTO login_guard(name, fails, locked_until) VALUES(?,?,?) "
                 "ON CONFLICT(name) DO UPDATE SET fails=excluded.fails, locked_until=excluded.locked_until;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, fails);
    sqlite3_bind_int64(stmt, 3, locked_until);
    return finish_write(stmt);
}
