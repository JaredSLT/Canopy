#include "canopy/db_open.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

int canopy_db_default_path(char *buf, int cap)
{
    const char *base = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int n;
    if (buf == NULL || cap < 16) {
        return CANOPY_ERR_ARG;
    }
    if (base != NULL && base[0] != '\0') {
        n = snprintf(buf, (size_t)cap, "%s/canopy/canopy.db", base);
    } else if (home != NULL && home[0] != '\0') {
        n = snprintf(buf, (size_t)cap, "%s/.local/share/canopy/canopy.db", home);
    } else {
        return CANOPY_ERR_IO;
    }
    return n > 0 && n < cap ? CANOPY_OK : CANOPY_ERR_RANGE;
}

static int mkdir_parent(const char *path)
{
    char dir[512];
    char partial[512];
    size_t i;
    size_t n = 0;
    snprintf(dir, sizeof dir, "%s", path);
    for (i = 0; dir[i] != '\0'; i++) {
        if (dir[i] == '/' && i > 0) {
            n = i;
        }
    }
    if (n == 0 || n >= sizeof partial) {
        return CANOPY_ERR_IO;
    }
    memcpy(partial, dir, n);
    partial[n] = '\0';
    /* Create each missing path piece. Existing directories are fine. */
    for (i = 1; i < n; i++) {
        if (partial[i] != '/') {
            continue;
        }
        partial[i] = '\0';
        mkdir(partial, 0700);
        partial[i] = '/';
    }
    if (mkdir(partial, 0700) != 0) {
        struct stat st;
        if (stat(partial, &st) != 0 || !S_ISDIR(st.st_mode)) {
            return CANOPY_ERR_IO;
        }
    }
    chmod(partial, 0700);
    return CANOPY_OK;
}

void canopy_db_report_open(const char *path, int status)
{
    const char *shown = path == NULL || path[0] == '\0' ? "the database" : path;
    if (status == CANOPY_OK) {
        return;
    }
    if (status == CANOPY_ERR_STATE) {
        fprintf(stderr, "%s is not a Canopy database this program can open. Move it aside and start again.\n", shown);
        return;
    }
    fprintf(stderr, "Could not open %s\n", shown);
}

int canopy_db_open(const char *path, sqlite3 **out)
{
    sqlite3 *db = NULL;
    if (path == NULL || out == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (mkdir_parent(path) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    if (sqlite3_open(path, &db) != SQLITE_OK) {
        sqlite3_close(db);
        return CANOPY_ERR_IO;
    }
    sqlite3_busy_timeout(db, 5000);
    {
        int migrated = canopy_db_migrate(db);
        if (migrated != CANOPY_OK) {
            sqlite3_close(db);
            return migrated;
        }
    }
    chmod(path, 0600);
    *out = db;
    return CANOPY_OK;
}
