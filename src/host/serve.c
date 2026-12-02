#define _POSIX_C_SOURCE 200809L

#include "host_private.h"

#include "canopy/frame.h"
#include "canopy/logd_cycle.h"

#include <openssl/ssl.h>

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>

enum { PHASE_HANDSHAKE = 0, PHASE_READ = 1, PHASE_WRITE = 2 };

typedef struct host_conn {
    int used;
    int fd;
    SSL *ssl;
    int phase;
    unsigned char *in;
    int in_got;
    int in_need;
    unsigned char *out;
    int out_len;
    int out_sent;
    char *response;
} host_conn;

static volatile sig_atomic_t g_stop;

static void on_stop(int sig)
{
    (void)sig;
    g_stop = 1;
}

void canopy_host_signal_ready(int fd, int port)
{
    char line[32];
    int n;
    if (fd < 0) {
        return;
    }
    n = snprintf(line, sizeof line, "%d\n", port);
    if (n > 0) {
        ssize_t wrote = write(fd, line, (size_t)n);
        (void)wrote;
    }
    close(fd);
}

static int set_nonblock(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static int ssl_waiting(SSL *ssl, int rc)
{
    int err = SSL_get_error(ssl, rc);
    return err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE;
}

static void conn_close(host_conn *conn)
{
    if (!conn->used) {
        return;
    }
    if (conn->ssl != NULL) {
        SSL_free(conn->ssl);
    }
    if (conn->fd >= 0) {
        close(conn->fd);
    }
    free(conn->in);
    free(conn->out);
    free(conn->response);
    memset(conn, 0, sizeof *conn);
    conn->fd = -1;
}

static int conn_open(host_conn *conn, int fd, SSL *ssl)
{
    memset(conn, 0, sizeof *conn);
    conn->fd = fd;
    conn->ssl = ssl;
    conn->in = calloc(1, (size_t)CANOPY_FRAME_MAX + 5);
    conn->out = calloc(1, (size_t)CANOPY_FRAME_MAX + 4);
    conn->response = calloc(1, (size_t)CANOPY_FRAME_MAX);
    if (conn->in == NULL || conn->out == NULL || conn->response == NULL) {
        conn->used = 1;
        conn_close(conn);
        return -1;
    }
    conn->used = 1;
    return 0;
}

static int conn_drive(host_conn *conn, canopy_store *store, canopy_clock *clock, canopy_transport *transport,
                      canopy_sessions *sessions)
{
    for (;;) {
        if (conn->phase == PHASE_HANDSHAKE) {
            int rc = SSL_accept(conn->ssl);
            if (rc != 1) {
                return ssl_waiting(conn->ssl, rc) ? 0 : -1;
            }
            conn->phase = PHASE_READ;
        }
        if (conn->phase == PHASE_WRITE) {
            int rc = SSL_write(conn->ssl, conn->out + conn->out_sent, conn->out_len - conn->out_sent);
            if (rc <= 0) {
                return ssl_waiting(conn->ssl, rc) ? 0 : -1;
            }
            conn->out_sent += rc;
            if (conn->out_sent >= conn->out_len) {
                conn->phase = PHASE_READ;
                conn->out_len = 0;
                conn->out_sent = 0;
                return 0;
            }
            continue;
        }
        {
            int want = conn->in_need == 0 ? 4 : conn->in_need;
            int space = want - conn->in_got;
            if (space > 0) {
                int rc = SSL_read(conn->ssl, conn->in + conn->in_got, space);
                if (rc <= 0) {
                    return ssl_waiting(conn->ssl, rc) ? 0 : -1;
                }
                conn->in_got += rc;
            }
            if (conn->in_need == 0) {
                int payload = 0;
                if (conn->in_got < 4) {
                    return 0;
                }
                if (canopy_frame_payload_len(conn->in, &payload) != CANOPY_OK) {
                    return -1;
                }
                conn->in_need = 4 + payload;
                continue;
            }
            if (conn->in_got < conn->in_need) {
                continue;
            }
            conn->in[conn->in_need] = '\0';
            if (canopy_host_dispatch(store, clock, transport, sessions, (char *)conn->in + 4, conn->response,
                                     CANOPY_FRAME_MAX) != CANOPY_OK) {
                return -1;
            }
            {
                int packed = 0;
                int json_len = (int)strlen(conn->response);
                if (canopy_frame_pack(conn->response, json_len, conn->out, CANOPY_FRAME_MAX + 4, &packed) != CANOPY_OK) {
                    return -1;
                }
                conn->out_len = packed;
                conn->out_sent = 0;
                conn->phase = PHASE_WRITE;
                conn->in_got = 0;
                conn->in_need = 0;
            }
        }
    }
}

static int listen_on(const char *host, int port, int *bound_port)
{
    char service[16];
    struct addrinfo hints;
    struct addrinfo *list = NULL;
    struct addrinfo *item;
    int fd = -1;
    int one = 1;
    snprintf(service, sizeof service, "%d", port);
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    if (getaddrinfo(host, service, &hints, &list) != 0) {
        return -1;
    }
    for (item = list; item != NULL; item = item->ai_next) {
        fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);
        if (fd < 0) {
            continue;
        }
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        if (bind(fd, item->ai_addr, item->ai_addrlen) == 0 && listen(fd, CANOPY_SESSIONS) == 0) {
            struct sockaddr_storage addr;
            socklen_t len = sizeof addr;
            if (getsockname(fd, (struct sockaddr *)&addr, &len) == 0) {
                if (addr.ss_family == AF_INET) {
                    *bound_port = ntohs(((struct sockaddr_in *)&addr)->sin_port);
                } else if (addr.ss_family == AF_INET6) {
                    *bound_port = ntohs(((struct sockaddr_in6 *)&addr)->sin6_port);
                }
            }
            break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(list);
    if (fd >= 0) {
        set_nonblock(fd);
    }
    return fd;
}

static void write_pid(const char *path)
{
    FILE *file;
    if (path == NULL || path[0] == '\0') {
        return;
    }
    file = fopen(path, "w");
    if (file == NULL) {
        return;
    }
    fprintf(file, "%ld\n", (long)getpid());
    fclose(file);
    chmod(path, 0600);
}

static void accept_clients(int listen_fd, SSL_CTX *ctx, host_conn *clients)
{
    for (;;) {
        int fd;
        int slot;
        int i;
        SSL *ssl;
        fd = accept(listen_fd, NULL, NULL);
        if (fd < 0) {
            return;
        }
        slot = -1;
        for (i = 0; i < CANOPY_SESSIONS; i++) {
            if (!clients[i].used) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            close(fd);
            continue;
        }
        set_nonblock(fd);
        ssl = SSL_new(ctx);
        if (ssl == NULL || SSL_set_fd(ssl, fd) != 1) {
            SSL_free(ssl);
            close(fd);
            continue;
        }
        if (conn_open(&clients[slot], fd, ssl) != 0) {
            continue;
        }
    }
}

int canopy_host_serve(canopy_store *store, canopy_clock *clock, canopy_transport *transport, canopy_sessions *sessions,
                      const char *listen_host, int port, const char *cert_path, const char *key_path,
                      const char *pid_path, int ready_fd, int poll_seconds)
{
    SSL_CTX *ctx = NULL;
    host_conn clients[CANOPY_SESSIONS];
    canopy_alert_track saved[CANOPY_LOGD_SLOTS];
    int64_t track_ids[CANOPY_LOGD_SLOTS];
    int track_count = 0;
    int listen_fd = -1;
    int bound = 0;
    int wrote_pid = 0;
    int64_t next_poll = 0;
    struct sigaction action;
    const char *host = listen_host == NULL || listen_host[0] == '\0' ? "127.0.0.1" : listen_host;
    if (store == NULL || clock == NULL || sessions == NULL || cert_path == NULL || key_path == NULL) {
        canopy_host_signal_ready(ready_fd, 0);
        return CANOPY_ERR_ARG;
    }
    g_stop = 0;
    memset(clients, 0, sizeof clients);
    memset(saved, 0, sizeof saved);
    memset(track_ids, 0, sizeof track_ids);
    signal(SIGPIPE, SIG_IGN);
    memset(&action, 0, sizeof action);
    action.sa_handler = on_stop;
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    ctx = SSL_CTX_new(TLS_server_method());
    if (ctx == NULL || SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION) != 1
        || SSL_CTX_use_certificate_file(ctx, cert_path, SSL_FILETYPE_PEM) != 1
        || SSL_CTX_use_PrivateKey_file(ctx, key_path, SSL_FILETYPE_PEM) != 1 || SSL_CTX_check_private_key(ctx) != 1) {
        fprintf(stderr, "Could not load the host certificate.\n");
        SSL_CTX_free(ctx);
        canopy_host_signal_ready(ready_fd, 0);
        return CANOPY_ERR_IO;
    }
    listen_fd = listen_on(host, port, &bound);
    if (listen_fd < 0 || bound <= 0) {
        fprintf(stderr, "Could not listen on %s port %d.\n", host, port);
        SSL_CTX_free(ctx);
        if (listen_fd >= 0) {
            close(listen_fd);
        }
        canopy_host_signal_ready(ready_fd, 0);
        return CANOPY_ERR_IO;
    }
    write_pid(pid_path);
    wrote_pid = pid_path != NULL && pid_path[0] != '\0';
    canopy_host_signal_ready(ready_fd, bound);
    while (!g_stop) {
        struct pollfd pfds[1 + CANOPY_SESSIONS];
        int nfds = 1;
        int pending = 0;
        int i;
        int timeout_ms = 1000;
        if (poll_seconds > 0 && transport != NULL && clock->now_ms != NULL) {
            int64_t now = clock->now_ms(clock->ctx);
            if (now >= next_poll) {
                canopy_logd_cycle(store, transport, clock, saved, track_ids, &track_count);
                next_poll = now + (int64_t)poll_seconds * 1000;
            }
            if (next_poll > now) {
                int64_t wait = next_poll - now;
                timeout_ms = wait > 1000 ? 1000 : (int)wait;
            } else {
                timeout_ms = 0;
            }
        }
        for (i = 0; i < CANOPY_SESSIONS; i++) {
            if (clients[i].used && SSL_pending(clients[i].ssl) > 0) {
                pending = 1;
                if (conn_drive(&clients[i], store, clock, transport, sessions) != 0) {
                    conn_close(&clients[i]);
                }
            }
        }
        pfds[0].fd = listen_fd;
        pfds[0].events = POLLIN;
        pfds[0].revents = 0;
        for (i = 0; i < CANOPY_SESSIONS; i++) {
            if (!clients[i].used) {
                continue;
            }
            pfds[nfds].fd = clients[i].fd;
            pfds[nfds].events = POLLIN | POLLOUT;
            pfds[nfds].revents = 0;
            nfds++;
        }
        if (pending) {
            timeout_ms = 0;
        }
        if (poll(pfds, (nfds_t)nfds, timeout_ms) < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        nfds = 1;
        for (i = 0; i < CANOPY_SESSIONS; i++) {
            if (!clients[i].used) {
                continue;
            }
            if (pfds[nfds].revents & (POLLIN | POLLOUT | POLLERR | POLLHUP)) {
                if (conn_drive(&clients[i], store, clock, transport, sessions) != 0) {
                    conn_close(&clients[i]);
                }
            }
            nfds++;
        }
        if (pfds[0].revents & POLLIN) {
            accept_clients(listen_fd, ctx, clients);
        }
    }
    {
        int i;
        for (i = 0; i < CANOPY_SESSIONS; i++) {
            conn_close(&clients[i]);
        }
    }
    close(listen_fd);
    SSL_CTX_free(ctx);
    if (wrote_pid) {
        unlink(pid_path);
    }
    return CANOPY_OK;
}
