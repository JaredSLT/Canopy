#include "canopy/ha_config.h"

#include "canopy/protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int canopy_config_default_path(char *buf, int cap)
{
    const char *base = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int n;
    if (buf == NULL || cap < 16) {
        return CANOPY_ERR_ARG;
    }
    if (base != NULL && base[0] != '\0') {
        n = snprintf(buf, (size_t)cap, "%s/canopy/config", base);
    } else if (home != NULL && home[0] != '\0') {
        n = snprintf(buf, (size_t)cap, "%s/.config/canopy/config", home);
    } else {
        return CANOPY_ERR_IO;
    }
    return n > 0 && n < cap ? CANOPY_OK : CANOPY_ERR_RANGE;
}

int canopy_config_load(const char *path, char *base_url, int base_cap, char *token_path, int token_cap,
                       int *poll_seconds)
{
    FILE *file;
    char line[512];
    if (path == NULL || base_url == NULL || token_path == NULL) {
        return CANOPY_ERR_ARG;
    }
    base_url[0] = '\0';
    token_path[0] = '\0';
    if (poll_seconds != NULL) {
        *poll_seconds = 60;
    }
    file = fopen(path, "r");
    if (file == NULL) {
        return CANOPY_ERR_NOT_FOUND;
    }
    while (fgets(line, sizeof line, file) != NULL) {
        char *eq = strchr(line, '=');
        char *end;
        if (line[0] == '#' || eq == NULL) {
            continue;
        }
        *eq = '\0';
        end = eq + 1 + strlen(eq + 1);
        while (end > eq + 1 && (end[-1] == '\n' || end[-1] == '\r')) {
            *--end = '\0';
        }
        if (strcmp(line, "base_url") == 0) {
            snprintf(base_url, (size_t)base_cap, "%s", eq + 1);
        } else if (strcmp(line, "token_file") == 0) {
            snprintf(token_path, (size_t)token_cap, "%s", eq + 1);
        } else if (strcmp(line, "poll_seconds") == 0 && poll_seconds != NULL) {
            *poll_seconds = atoi(eq + 1);
        }
    }
    fclose(file);
    return CANOPY_OK;
}

int canopy_config_listen(const char *path, char *host, int host_cap, int *port)
{
    FILE *file;
    char line[512];
    if (host == NULL || port == NULL || host_cap < 16) {
        return CANOPY_ERR_ARG;
    }
    snprintf(host, (size_t)host_cap, "127.0.0.1");
    *port = CANOPY_PORT;
    if (path == NULL) {
        return CANOPY_OK;
    }
    file = fopen(path, "r");
    if (file == NULL) {
        return CANOPY_OK;
    }
    while (fgets(line, sizeof line, file) != NULL) {
        char *eq = strchr(line, '=');
        char *end;
        if (line[0] == '#' || eq == NULL) {
            continue;
        }
        *eq = '\0';
        end = eq + 1 + strlen(eq + 1);
        while (end > eq + 1 && (end[-1] == '\n' || end[-1] == '\r')) {
            *--end = '\0';
        }
        if (strcmp(line, "listen") == 0 && eq[1] != '\0' && (int)strlen(eq + 1) < host_cap) {
            snprintf(host, (size_t)host_cap, "%s", eq + 1);
        } else if (strcmp(line, "port") == 0) {
            int value = atoi(eq + 1);
            if (value >= 1 && value <= 65535) {
                *port = value;
            }
        }
    }
    fclose(file);
    return CANOPY_OK;
}
