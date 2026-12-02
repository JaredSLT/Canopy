#define _POSIX_C_SOURCE 200809L

#include "canopy/host.h"

#include "canopy/protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/wait.h>

int canopy_tcp_listening(const char *host, int port)
{
    char service[16];
    struct addrinfo hints;
    struct addrinfo *list = NULL;
    struct addrinfo *item;
    int listening = 0;
    const char *name = host == NULL || host[0] == '\0' ? "127.0.0.1" : host;
    if (port < 1 || port > 65535) {
        return 0;
    }
    snprintf(service, sizeof service, "%d", port);
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(name, service, &hints, &list) != 0) {
        return 0;
    }
    for (item = list; item != NULL && !listening; item = item->ai_next) {
        int fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);
        int flags;
        int rc;
        if (fd < 0) {
            continue;
        }
        flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }
        rc = connect(fd, item->ai_addr, item->ai_addrlen);
        if (rc == 0) {
            listening = 1;
        } else if (errno == EINPROGRESS) {
            struct pollfd pfd;
            int so_error = 0;
            socklen_t so_len = sizeof so_error;
            pfd.fd = fd;
            pfd.events = POLLOUT;
            if (poll(&pfd, 1, 300) > 0 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &so_len) == 0 && so_error == 0) {
                listening = 1;
            }
        }
        close(fd);
    }
    freeaddrinfo(list);
    return listening;
}

static int pid_alive(const char *db_path)
{
    char dir[512];
    char path[576];
    const char *slash;
    FILE *file;
    long pid = 0;
    slash = strrchr(db_path, '/');
    if (slash == NULL) {
        snprintf(path, sizeof path, "host.pid");
    } else if (slash == db_path) {
        snprintf(path, sizeof path, "/host.pid");
    } else {
        if ((size_t)(slash - db_path) >= sizeof dir) {
            return 0;
        }
        memcpy(dir, db_path, (size_t)(slash - db_path));
        dir[slash - db_path] = '\0';
        snprintf(path, sizeof path, "%s/host.pid", dir);
    }
    file = fopen(path, "r");
    if (file == NULL || fscanf(file, "%ld", &pid) != 1) {
        if (file != NULL) {
            fclose(file);
        }
        return 0;
    }
    fclose(file);
    if (pid <= 0) {
        return 0;
    }
    if (kill((pid_t)pid, 0) == 0 || errno == EPERM) {
        return 1;
    }
    return 0;
}

static int wait_for_port(const char *host, int port)
{
    int i;
    for (i = 0; i < 50; i++) {
        struct timespec delay;
        if (canopy_tcp_listening(host, port)) {
            return 1;
        }
        delay.tv_sec = 0;
        delay.tv_nsec = 100000000L;
        nanosleep(&delay, NULL);
    }
    return 0;
}

int canopy_host_ensure(const char *argv0, const char *host, int port, const char *db_path, const char *config_path)
{
    const char *name = host == NULL || host[0] == '\0' ? "127.0.0.1" : host;
    char port_text[16];
    pid_t child;
    int status = 0;
    if (argv0 == NULL || argv0[0] == '\0' || db_path == NULL || db_path[0] == '\0') {
        return CANOPY_ERR_ARG;
    }
    if (!canopy_host_is_loopback(host)) {
        return CANOPY_ERR_DENIED;
    }
    if (port < 1 || port > 65535) {
        return CANOPY_ERR_ARG;
    }
    if (canopy_tcp_listening(name, port)) {
        return CANOPY_OK;
    }
    if (pid_alive(db_path)) {
        return wait_for_port(name, port) ? CANOPY_OK : CANOPY_ERR_IO;
    }
    snprintf(port_text, sizeof port_text, "%d", port);
    child = fork();
    if (child < 0) {
        return CANOPY_ERR_IO;
    }
    if (child == 0) {
        pid_t grand = fork();
        if (grand < 0) {
            _exit(127);
        }
        if (grand > 0) {
            _exit(0);
        }
        setsid();
        if (config_path != NULL && config_path[0] != '\0') {
            execl(argv0, argv0, "--serve", "--db", db_path, "--config", config_path, "--port", port_text, (char *)NULL);
        } else {
            execl(argv0, argv0, "--serve", "--db", db_path, "--port", port_text, (char *)NULL);
        }
        _exit(127);
    }
    if (waitpid(child, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return CANOPY_ERR_IO;
    }
    return wait_for_port(name, port) ? CANOPY_OK : CANOPY_ERR_IO;
}
