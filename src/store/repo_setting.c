#include "repo.h"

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

int canopy_repo_setting_get(sqlite3 *db, const char *key, char *buf, int cap)
{
    sqlite3_stmt *stmt = NULL;
    const unsigned char *text;
    size_t n;
    int rc;
    if (db == NULL || key == NULL || buf == NULL || cap <= 0) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db, "SELECT value FROM setting WHERE key=?;", &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_NOT_FOUND;
    }
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return CANOPY_ERR_IO;
    }
    text = sqlite3_column_text(stmt, 0);
    if (text == NULL) {
        buf[0] = '\0';
        sqlite3_finalize(stmt);
        return CANOPY_OK;
    }
    n = strlen((const char *)text);
    if (n >= (size_t)cap) {
        memcpy(buf, text, (size_t)cap - 1);
        buf[cap - 1] = '\0';
        sqlite3_finalize(stmt);
        return CANOPY_ERR_RANGE;
    }
    memcpy(buf, text, n + 1);
    sqlite3_finalize(stmt);
    return CANOPY_OK;
}

int canopy_repo_setting_set(sqlite3 *db, const char *key, const char *value)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || key == NULL || value == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO setting(key, value) VALUES(?,?) "
             "ON CONFLICT(key) DO UPDATE SET value=excluded.value;",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, value, -1, SQLITE_TRANSIENT);
    return finish_write(stmt);
}

int canopy_repo_command_log_insert(sqlite3 *db, int64_t operator_id, int64_t unix_time, const char *entity_id,
                                   const char *domain, const char *service, const char *body, int http_status)
{
    sqlite3_stmt *stmt = NULL;
    if (db == NULL || entity_id == NULL || domain == NULL || service == NULL || body == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (prep(db,
             "INSERT INTO command_log(operator_id, unix_time, entity_id, domain, service, body, http_status) "
             "VALUES(?,?,?,?,?,?,?);",
             &stmt) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    sqlite3_bind_int64(stmt, 1, operator_id);
    sqlite3_bind_int64(stmt, 2, unix_time);
    sqlite3_bind_text(stmt, 3, entity_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, domain, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, service, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, body, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 7, http_status);
    return finish_write(stmt);
}
