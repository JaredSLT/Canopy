#ifndef CANOPY_DB_OPEN_H
#define CANOPY_DB_OPEN_H

#include "canopy/store.h"

#include <sqlite3.h>

int canopy_db_default_path(char *buf, int cap);
int canopy_db_open(const char *path, sqlite3 **out);
void canopy_db_report_open(const char *path, int status);
int canopy_db_migrate(sqlite3 *db);
void canopy_sqlite_bind(canopy_store *store, sqlite3 *db);

#endif
