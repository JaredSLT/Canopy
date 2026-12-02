#include "canopy/db_open.h"

#include <stdio.h>

static const char *k_schema =
    "CREATE TABLE operator ("
    " id INTEGER PRIMARY KEY,"
    " name TEXT NOT NULL UNIQUE,"
    " salt BLOB NOT NULL,"
    " pin_hash BLOB NOT NULL,"
    " role INTEGER NOT NULL,"
    " unit_metric INTEGER NOT NULL DEFAULT 0,"
    " hourly_rate REAL,"
    " ppm_scale REAL NOT NULL DEFAULT 500,"
    " kwh_rate REAL);"
    "CREATE TABLE room ("
    " id INTEGER PRIMARY KEY,"
    " name TEXT NOT NULL UNIQUE,"
    " cubic_feet REAL,"
    " active_batch_id INTEGER REFERENCES batch(id));"
    "CREATE TABLE zone ("
    " id INTEGER PRIMARY KEY,"
    " room_id INTEGER NOT NULL REFERENCES room(id),"
    " name TEXT NOT NULL,"
    " area_ft2 REAL,"
    " watts REAL,"
    " UNIQUE(room_id, name));"
    "CREATE TABLE batch ("
    " id INTEGER PRIMARY KEY,"
    " zone_id INTEGER NOT NULL REFERENCES zone(id),"
    " name TEXT NOT NULL,"
    " calendar_kind INTEGER NOT NULL,"
    " week_count INTEGER NOT NULL,"
    " days_per_week INTEGER NOT NULL,"
    " start_unix INTEGER NOT NULL,"
    " week_override INTEGER,"
    " recipe_source INTEGER NOT NULL,"
    " strength INTEGER NOT NULL,"
    " reservoir_gal REAL NOT NULL,"
    " extras_mask INTEGER NOT NULL DEFAULT 0,"
    " media INTEGER NOT NULL DEFAULT 0);"
    "CREATE TABLE plant ("
    " id INTEGER PRIMARY KEY,"
    " batch_id INTEGER NOT NULL REFERENCES batch(id),"
    " code TEXT NOT NULL UNIQUE,"
    " origin_unix INTEGER NOT NULL,"
    " breeder TEXT, cultivar TEXT, seed_lot TEXT, mother TEXT,"
    " clone_generation INTEGER NOT NULL DEFAULT 0,"
    " phenotype TEXT, disposition TEXT, notes TEXT,"
    " wet_g REAL, dry_g REAL, waste_g REAL);"
    "CREATE TABLE mix ("
    " id INTEGER PRIMARY KEY,"
    " batch_id INTEGER NOT NULL REFERENCES batch(id),"
    " operator_id INTEGER NOT NULL REFERENCES operator(id),"
    " unix_time INTEGER NOT NULL,"
    " gallons REAL NOT NULL,"
    " method INTEGER NOT NULL,"
    " override_reason TEXT,"
    " cost REAL,"
    " lines_text TEXT);";

static const char *k_schema_rest =
    "CREATE TABLE irrigation ("
    " id INTEGER PRIMARY KEY,"
    " zone_id INTEGER NOT NULL REFERENCES zone(id),"
    " operator_id INTEGER NOT NULL REFERENCES operator(id),"
    " unix_time INTEGER NOT NULL,"
    " shots INTEGER, vol_in_gal REAL, vol_out_gal REAL, runoff_pct REAL,"
    " in_ec REAL, in_ph REAL, out_ec REAL, out_ph REAL);"
    "CREATE TABLE sample ("
    " id INTEGER PRIMARY KEY,"
    " entity_row INTEGER NOT NULL DEFAULT 0,"
    " room_id INTEGER NOT NULL DEFAULT 0,"
    " zone_id INTEGER NOT NULL DEFAULT 0,"
    " unix_ms INTEGER NOT NULL,"
    " role INTEGER NOT NULL,"
    " gap INTEGER NOT NULL,"
    " has_value INTEGER NOT NULL DEFAULT 0,"
    " value REAL,"
    " ec_kind INTEGER NOT NULL DEFAULT 0,"
    " has_temp INTEGER NOT NULL DEFAULT 0,"
    " temp_f REAL,"
    " state_text TEXT);"
    "CREATE TABLE latest_sample ("
    " entity_row INTEGER PRIMARY KEY,"
    " room_id INTEGER NOT NULL DEFAULT 0,"
    " zone_id INTEGER NOT NULL DEFAULT 0,"
    " unix_ms INTEGER NOT NULL,"
    " role INTEGER NOT NULL,"
    " gap INTEGER NOT NULL,"
    " has_value INTEGER NOT NULL DEFAULT 0,"
    " value REAL,"
    " ec_kind INTEGER NOT NULL DEFAULT 0,"
    " has_temp INTEGER NOT NULL DEFAULT 0,"
    " temp_f REAL,"
    " state_text TEXT);"
    "CREATE TABLE task ("
    " id INTEGER PRIMARY KEY,"
    " zone_id INTEGER NOT NULL DEFAULT 0,"
    " plant_id INTEGER NOT NULL DEFAULT 0,"
    " assignee_id INTEGER NOT NULL DEFAULT 0,"
    " due_unix INTEGER NOT NULL DEFAULT 0,"
    " minutes INTEGER NOT NULL DEFAULT 0,"
    " title TEXT NOT NULL,"
    " done INTEGER NOT NULL DEFAULT 0);"
    "CREATE TABLE scout ("
    " id INTEGER PRIMARY KEY,"
    " zone_id INTEGER NOT NULL DEFAULT 0,"
    " plant_id INTEGER NOT NULL DEFAULT 0,"
    " operator_id INTEGER NOT NULL REFERENCES operator(id),"
    " unix_time INTEGER NOT NULL,"
    " label TEXT NOT NULL,"
    " severity INTEGER NOT NULL,"
    " action TEXT);"
    "CREATE TABLE harvest ("
    " id INTEGER PRIMARY KEY,"
    " batch_id INTEGER NOT NULL REFERENCES batch(id),"
    " unix_time INTEGER NOT NULL,"
    " wet_g REAL, dry_g REAL, waste_g REAL);"
    "CREATE TABLE alert ("
    " id INTEGER PRIMARY KEY,"
    " entity_row INTEGER NOT NULL DEFAULT 0,"
    " unix_ms INTEGER NOT NULL,"
    " message TEXT NOT NULL,"
    " acked INTEGER NOT NULL DEFAULT 0);"
    "CREATE TABLE ha_entity ("
    " id INTEGER PRIMARY KEY,"
    " entity_id TEXT NOT NULL UNIQUE,"
    " role INTEGER NOT NULL,"
    " room_id INTEGER NOT NULL DEFAULT 0,"
    " zone_id INTEGER NOT NULL DEFAULT 0,"
    " ec_kind INTEGER NOT NULL DEFAULT 0,"
    " writable INTEGER NOT NULL DEFAULT 0);"
    "CREATE TABLE package ("
    " id INTEGER PRIMARY KEY,"
    " product_key TEXT NOT NULL UNIQUE,"
    " size_ml REAL NOT NULL,"
    " remaining_ml REAL NOT NULL,"
    " price REAL);"
    "CREATE TABLE setting ("
    " key TEXT PRIMARY KEY,"
    " value TEXT NOT NULL);"
    "CREATE TABLE command_log ("
    " id INTEGER PRIMARY KEY,"
    " operator_id INTEGER NOT NULL REFERENCES operator(id),"
    " unix_time INTEGER NOT NULL,"
    " entity_id TEXT NOT NULL,"
    " domain TEXT NOT NULL,"
    " service TEXT NOT NULL,"
    " body TEXT NOT NULL,"
    " http_status INTEGER NOT NULL);"
    "CREATE TABLE login_guard ("
    " name TEXT PRIMARY KEY,"
    " fails INTEGER NOT NULL,"
    " locked_until INTEGER NOT NULL);"
    "CREATE INDEX irrigation_zone ON irrigation(zone_id, unix_time);"
    "CREATE INDEX harvest_batch ON harvest(batch_id, unix_time);"
    "CREATE INDEX scout_plant ON scout(plant_id, unix_time);"
    "CREATE INDEX scout_zone ON scout(zone_id, unix_time);"
    "CREATE INDEX mix_batch ON mix(batch_id, unix_time);"
    "CREATE INDEX task_open ON task(done, due_unix);"
    "CREATE INDEX sample_room ON sample(room_id, role, unix_ms);";

static int pragma_int(sqlite3 *db, const char *sql, int *out)
{
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    *out = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_db_migrate(sqlite3 *db)
{
    char *error = NULL;
    int version = 0;
    int tables = 0;
    if (db == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (sqlite3_exec(db, "PRAGMA foreign_keys=ON;", NULL, NULL, &error) != SQLITE_OK) {
        sqlite3_free(error);
        return CANOPY_ERR_IO;
    }
    if (pragma_int(db, "PRAGMA user_version;", &version) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    if (version == 1) {
        sqlite3_exec(db, "PRAGMA journal_mode=WAL;", NULL, NULL, NULL);
        return CANOPY_OK;
    }
    if (version != 0) {
        return CANOPY_ERR_STATE;
    }
    if (pragma_int(db, "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%';",
                   &tables) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    if (tables != 0) {
        return CANOPY_ERR_STATE;
    }
    if (sqlite3_exec(db, k_schema, NULL, NULL, &error) != SQLITE_OK) {
        sqlite3_free(error);
        return CANOPY_ERR_IO;
    }
    if (sqlite3_exec(db, k_schema_rest, NULL, NULL, &error) != SQLITE_OK) {
        sqlite3_free(error);
        return CANOPY_ERR_IO;
    }
    if (sqlite3_exec(db, "PRAGMA user_version=1;", NULL, NULL, &error) != SQLITE_OK) {
        sqlite3_free(error);
        return CANOPY_ERR_IO;
    }
    sqlite3_exec(db, "PRAGMA journal_mode=WAL;", NULL, NULL, NULL);
    return CANOPY_OK;
}
