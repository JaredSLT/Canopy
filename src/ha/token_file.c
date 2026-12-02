#include "canopy/token_file.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

int canopy_token_load(const char *path, char *buf, int cap)
{
    struct stat st;
    FILE *file;
    size_t n;
    if (path == NULL || buf == NULL || cap < 2) {
        return CANOPY_ERR_ARG;
    }
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        return CANOPY_ERR_IO;
    }
    if ((st.st_mode & 0777) != 0600) {
        return CANOPY_ERR_DENIED;
    }
    file = fopen(path, "r");
    if (file == NULL) {
        return CANOPY_ERR_IO;
    }
    n = fread(buf, 1, (size_t)cap - 1, file);
    fclose(file);
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) {
        buf[--n] = '\0';
    }
    return buf[0] == '\0' ? CANOPY_ERR_IO : CANOPY_OK;
}
