#include "repo.h"

#include <sys/stat.h>

int canopy_repo_backup(sqlite3 *db, const char *path)
{
    sqlite3 *dest = NULL;
    sqlite3_backup *backup;
    int rc;
    if (db == NULL || path == NULL || path[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (sqlite3_open(path, &dest) != SQLITE_OK) {
        sqlite3_close(dest);
        return CANOPY_ERR_IO;
    }
    backup = sqlite3_backup_init(dest, "main", db, "main");
    if (backup == NULL) {
        sqlite3_close(dest);
        return CANOPY_ERR_IO;
    }
    rc = sqlite3_backup_step(backup, -1);
    sqlite3_backup_finish(backup);
    sqlite3_close(dest);
    if (rc != SQLITE_DONE) {
        return CANOPY_ERR_IO;
    }
    chmod(path, 0600);
    return CANOPY_OK;
}
