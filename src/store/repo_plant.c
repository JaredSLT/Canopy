#include "repo.h"
#include "repo_text.h"

#include <string.h>

#define PLANT_COLS \
    "id, batch_id, code, origin_unix, breeder, cultivar, seed_lot, mother, " \
    "clone_generation, phenotype, disposition, notes, wet_g, dry_g, waste_g"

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

static void bind_plant(sqlite3_stmt *stmt, const canopy_plant *in, int with_id)
{
    int i = 1;
    sqlite3_bind_int64(stmt, i++, in->batch_id);
    sqlite3_bind_text(stmt, i++, in->code, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, i++, in->origin_unix);
    sqlite3_bind_text(stmt, i++, in->breeder, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, i++, in->cultivar, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, i++, in->seed_lot, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, i++, in->mother, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, i++, in->clone_generation);
    sqlite3_bind_text(stmt, i++, in->phenotype, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, i++, in->disposition, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, i++, in->notes, -1, SQLITE_TRANSIENT);
    bind_opt_double(stmt, i++, in->has_wet, in->wet_g);
    bind_opt_double(stmt, i++, in->has_dry, in->dry_g);
    bind_opt_double(stmt, i++, in->has_waste, in->waste_g);
    if (with_id) {
        sqlite3_bind_int64(stmt, i, in->id);
    }
}

static void read_plant(sqlite3_stmt *stmt, canopy_plant *out)
{
    memset(out, 0, sizeof(*out));
    out->id = sqlite3_column_int64(stmt, 0);
    out->batch_id = sqlite3_column_int64(stmt, 1);
    canopy_sql_text(out->code, sizeof out->code, stmt, 2);
    out->origin_unix = sqlite3_column_int64(stmt, 3);
    canopy_sql_text(out->breeder, sizeof out->breeder, stmt, 4);
    canopy_sql_text(out->cultivar, sizeof out->cultivar, stmt, 5);
    canopy_sql_text(out->seed_lot, sizeof out->seed_lot, stmt, 6);
    canopy_sql_text(out->mother, sizeof out->mother, stmt, 7);
    out->clone_generation = sqlite3_column_int(stmt, 8);
    canopy_sql_text(out->phenotype, sizeof out->phenotype, stmt, 9);
    canopy_sql_text(out->disposition, sizeof out->disposition, stmt, 10);
    canopy_sql_text(out->notes, sizeof out->notes, stmt, 11);
    out->has_wet = canopy_sql_real(stmt, 12, &out->wet_g);
    out->has_dry = canopy_sql_real(stmt, 13, &out->dry_g);
    out->has_waste = canopy_sql_real(stmt, 14, &out->waste_g);
}

static int query_plants(sqlite3 *db, const char *sql, int bind_kind, int64_t batch_id, const char *prefix,
                        canopy_plant *out, int cap, int *count)
{
    sqlite3_stmt *stmt = NULL;
    int n = 0;
    *count = 0;
    if (cap == 0) {
        return CANOPY_OK;
    }
    if (prep(db, sql, &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    if (bind_kind == 1) {
        sqlite3_bind_text(stmt, 1, prefix, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, prefix, -1, SQLITE_TRANSIENT);
    } else {
        sqlite3_bind_int64(stmt, 1, batch_id);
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
        read_plant(stmt, &out[n]);
        n++;
    }
    sqlite3_finalize(stmt);
    *count = n;
    return CANOPY_OK;
}

int canopy_repo_plant_insert(sqlite3 *db, const canopy_plant *in, int64_t *id)
{
    sqlite3_stmt *stmt = NULL;
    int status;
    if (db == NULL || in == NULL || id == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO plant(batch_id, code, origin_unix, breeder, cultivar, seed_lot, mother, "
             "clone_generation, phenotype, disposition, notes, wet_g, dry_g, waste_g) "
             "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_plant(stmt, in, 0);
    status = finish_write(stmt);
    if (status != CANOPY_OK) {
        return status;
    }
    *id = sqlite3_last_insert_rowid(db);
    return CANOPY_OK;
}

int canopy_repo_plant_by_code(sqlite3 *db, const char *code, canopy_plant *out)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (db == NULL || code == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT " PLANT_COLS " FROM plant WHERE code=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, code, -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    read_plant(stmt, out);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_plant_search(sqlite3 *db, const char *prefix, canopy_plant *out, int cap, int *count)
{
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (db == NULL || prefix == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    return query_plants(db,
                        "SELECT " PLANT_COLS " FROM plant "
                        "WHERE substr(code, 1, length(?))=? ORDER BY code, id;",
                        1, 0, prefix, out, cap, count);
}

int canopy_repo_plant_update(sqlite3 *db, const canopy_plant *in)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || in == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "UPDATE plant SET batch_id=?, code=?, origin_unix=?, breeder=?, cultivar=?, seed_lot=?, "
             "mother=?, clone_generation=?, phenotype=?, disposition=?, notes=?, wet_g=?, dry_g=?, "
             "waste_g=? WHERE id=?;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    bind_plant(stmt, in, 1);
    return changes_or_missing(db, stmt);
}

int canopy_repo_plant_list_batch(sqlite3 *db, int64_t batch_id, canopy_plant *out, int cap, int *count)
{
    if (count == NULL) {
        return CANOPY_ERR_ARG;
    }
    *count = 0;
    if (db == NULL || cap < 0 || (cap > 0 && out == NULL)) {
        return CANOPY_ERR_ARG;
    }
    return query_plants(db, "SELECT " PLANT_COLS " FROM plant WHERE batch_id=? ORDER BY id;", 0, batch_id,
                        NULL, out, cap, count);
}
