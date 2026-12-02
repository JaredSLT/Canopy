#define _POSIX_C_SOURCE 200809L

#include "canopy/client_link.h"

#include "canopy/cert.h"
#include "canopy/frame.h"
#include "canopy/status.h"

#include <openssl/ssl.h>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

struct canopy_link {
    int fd;
    SSL_CTX *ctx;
    SSL *ssl;
    char fingerprint[65];
};

struct ssl_io {
    SSL *ssl;
};

static int hex_equal(const char *left, const char *right)
{
    int i;
    if (left == NULL || right == NULL) {
        return 0;
    }
    for (i = 0; i < 64; i++) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'F') {
            a = (char)(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'F') {
            b = (char)(b - 'A' + 'a');
        }
        if (a == '\0' || a != b) {
            return 0;
        }
    }
    return left[64] == '\0' && right[64] == '\0';
}

static int pinned_ok(const char *pinned)
{
    int i;
    if (pinned == NULL || pinned[0] == '\0') {
        return 1;
    }
    for (i = 0; i < 64; i++) {
        char c = pinned[i];
        int digit = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!digit) {
            return 0;
        }
    }
    return pinned[64] == '\0';
}

static int write_full(void *ctx, const void *buf, int len)
{
    struct ssl_io *io = ctx;
    const unsigned char *bytes = buf;
    int got = 0;
    while (got < len) {
        int n = SSL_write(io->ssl, bytes + got, len - got);
        if (n <= 0) {
            return -1;
        }
        got += n;
    }
    return 0;
}

static int read_full(void *ctx, void *buf, int len)
{
    struct ssl_io *io = ctx;
    unsigned char *bytes = buf;
    int got = 0;
    while (got < len) {
        int n = SSL_read(io->ssl, bytes + got, len - got);
        if (n <= 0) {
            return -1;
        }
        got += n;
    }
    return 0;
}

static int connect_host(const char *host, int port)
{
    char service[16];
    struct addrinfo hints;
    struct addrinfo *list = NULL;
    struct addrinfo *item;
    int fd = -1;
    int status;
    snprintf(service, sizeof service, "%d", port);
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    status = getaddrinfo(host, service, &hints, &list);
    if (status != 0) {
        return -1;
    }
    for (item = list; item != NULL; item = item->ai_next) {
        int flags;
        int rc;
        fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);
        if (fd < 0) {
            continue;
        }
        flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }
        rc = connect(fd, item->ai_addr, item->ai_addrlen);
        if (rc != 0 && errno != EINPROGRESS) {
            close(fd);
            fd = -1;
            continue;
        }
        if (rc != 0) {
            struct pollfd pfd;
            int so_error = 0;
            socklen_t so_len = sizeof so_error;
            pfd.fd = fd;
            pfd.events = POLLOUT;
            if (poll(&pfd, 1, 5000) <= 0 || getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &so_len) != 0
                || so_error != 0) {
                close(fd);
                fd = -1;
                continue;
            }
        }
        flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
        }
        break;
    }
    freeaddrinfo(list);
    return fd;
}

static void link_free(canopy_link *link)
{
    if (link == NULL) {
        return;
    }
    if (link->ssl != NULL) {
        SSL_free(link->ssl);
    }
    if (link->ctx != NULL) {
        SSL_CTX_free(link->ctx);
    }
    if (link->fd >= 0) {
        close(link->fd);
    }
    free(link);
}

int canopy_link_open(canopy_link **out, const char *host, int port, const char *pinned)
{
    canopy_link *link;
    X509 *peer;
    const char *name;
    if (out == NULL || host == NULL || host[0] == '\0' || port < 1 || port > 65535) {
        return CANOPY_ERR_ARG;
    }
    *out = NULL;
    if (!pinned_ok(pinned)) {
        return CANOPY_ERR_DENIED;
    }
    signal(SIGPIPE, SIG_IGN);
    link = calloc(1, sizeof *link);
    if (link == NULL) {
        return CANOPY_ERR_IO;
    }
    link->fd = -1;
    link->fd = connect_host(host, port);
    if (link->fd < 0) {
        link_free(link);
        return CANOPY_ERR_IO;
    }
    link->ctx = SSL_CTX_new(TLS_client_method());
    if (link->ctx == NULL || SSL_CTX_set_min_proto_version(link->ctx, TLS1_2_VERSION) != 1) {
        link_free(link);
        return CANOPY_ERR_IO;
    }
    SSL_CTX_set_verify(link->ctx, SSL_VERIFY_NONE, NULL);
    link->ssl = SSL_new(link->ctx);
    if (link->ssl == NULL || SSL_set_fd(link->ssl, link->fd) != 1) {
        link_free(link);
        return CANOPY_ERR_IO;
    }
    name = strcmp(host, "127.0.0.1") == 0 ? "localhost" : host;
    SSL_set_tlsext_host_name(link->ssl, name);
    if (SSL_connect(link->ssl) != 1) {
        link_free(link);
        return CANOPY_ERR_IO;
    }
    peer = SSL_get1_peer_certificate(link->ssl);
    if (peer == NULL || canopy_x509_fingerprint(peer, link->fingerprint, (int)sizeof link->fingerprint) != CANOPY_OK) {
        X509_free(peer);
        link_free(link);
        return CANOPY_ERR_IO;
    }
    X509_free(peer);
    if (pinned != NULL && pinned[0] != '\0' && !hex_equal(pinned, link->fingerprint)) {
        link_free(link);
        return CANOPY_ERR_DENIED;
    }
    *out = link;
    return CANOPY_OK;
}

int canopy_link_request(canopy_link *link, const char *json, char *response, int cap)
{
    struct ssl_io io;
    int json_len;
    int got = 0;
    if (link == NULL || link->ssl == NULL || json == NULL || response == NULL || cap < 2) {
        return CANOPY_ERR_ARG;
    }
    json_len = (int)strlen(json);
    io.ssl = link->ssl;
    if (canopy_frame_send(write_full, &io, json, json_len) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    if (canopy_frame_recv(read_full, &io, response, cap, &got) != CANOPY_OK) {
        return CANOPY_ERR_IO;
    }
    return CANOPY_OK;
}

void canopy_link_close(canopy_link *link)
{
    if (link != NULL && link->ssl != NULL) {
        SSL_shutdown(link->ssl);
    }
    link_free(link);
}

const char *canopy_link_fingerprint(const canopy_link *link)
{
    return link == NULL ? "" : link->fingerprint;
}
