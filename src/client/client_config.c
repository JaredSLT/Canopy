#define _POSIX_C_SOURCE 200809L

#include "canopy/client_link.h"

#include "canopy/protocol.h"
#include "canopy/status.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

int canopy_client_config_default_path(char *buf, int cap)
{
    const char *base = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int n;
    if (buf == NULL || cap < 16) {
        return CANOPY_ERR_ARG;
    }
    if (base != NULL && base[0] != '\0') {
        n = snprintf(buf, (size_t)cap, "%s/canopy/client", base);
    } else if (home != NULL && home[0] != '\0') {
        n = snprintf(buf, (size_t)cap, "%s/.config/canopy/client", home);
    } else {
        return CANOPY_ERR_IO;
    }
    return n > 0 && n < cap ? CANOPY_OK : CANOPY_ERR_RANGE;
}

static void strip_end(char *text)
{
    size_t n;
    if (text == NULL) {
        return;
    }
    n = strlen(text);
    while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r' || text[n - 1] == ' ')) {
        text[--n] = '\0';
    }
}

static int mkdir_parent(const char *path)
{
    char partial[512];
    size_t n = 0;
    size_t i;
    snprintf(partial, sizeof partial, "%s", path);
    for (i = 0; partial[i] != '\0'; i++) {
        if (partial[i] == '/' && i > 0) {
            n = i;
        }
    }
    if (n == 0 || n >= sizeof partial) {
        return CANOPY_ERR_IO;
    }
    partial[n] = '\0';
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
    return CANOPY_OK;
}

int canopy_client_config_load(const char *path, char *host, int host_cap, int *port, char *fingerprint, int fp_cap)
{
    FILE *file;
    char line[512];
    if (host == NULL || port == NULL || fingerprint == NULL || host_cap < 16 || fp_cap < 65) {
        return CANOPY_ERR_ARG;
    }
    snprintf(host, (size_t)host_cap, "127.0.0.1");
    *port = CANOPY_PORT;
    fingerprint[0] = '\0';
    if (path == NULL) {
        return CANOPY_ERR_NOT_FOUND;
    }
    file = fopen(path, "r");
    if (file == NULL) {
        return CANOPY_ERR_NOT_FOUND;
    }
    while (fgets(line, sizeof line, file) != NULL) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || eq == NULL) {
            continue;
        }
        *eq = '\0';
        strip_end(eq + 1);
        if (strcmp(line, "host") == 0 && eq[1] != '\0') {
            snprintf(host, (size_t)host_cap, "%s", eq + 1);
        } else if (strcmp(line, "port") == 0) {
            int value = atoi(eq + 1);
            if (value >= 1 && value <= 65535) {
                *port = value;
            }
        } else if (strcmp(line, "fingerprint") == 0) {
            snprintf(fingerprint, (size_t)fp_cap, "%s", eq + 1);
        }
    }
    fclose(file);
    return CANOPY_OK;
}

int canopy_client_config_save(const char *path, const char *host, int port, const char *fingerprint)
{
    FILE *file;
    if (path == NULL || host == NULL || host[0] == '\0' || port < 1 || port > 65535) {
        return CANOPY_ERR_ARG;
    }
    if (mkdir_parent(path) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    file = fopen(path, "w");
    if (file == NULL) {
        return CANOPY_ERR_IO;
    }
    fprintf(file, "host=%s\nport=%d\nfingerprint=%s\n", host, port, fingerprint == NULL ? "" : fingerprint);
    if (fclose(file) != 0) {
        return CANOPY_ERR_IO;
    }
    chmod(path, 0600);
    return CANOPY_OK;
}
