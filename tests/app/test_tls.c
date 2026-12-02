#define _POSIX_C_SOURCE 200809L

#include "support.h"

#include "canopy/cert.h"
#include "canopy/client_link.h"
#include "canopy/frame.h"
#include "canopy/ha_config.h"
#include "canopy/host.h"
#include "canopy/protocol.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static pid_t g_child;

static void stop_child(void)
{
    int status = 0;
    if (g_child <= 0) {
        return;
    }
    kill(g_child, SIGTERM);
    waitpid(g_child, &status, 0);
    g_child = 0;
}

static void on_alarm(int sig)
{
    (void)sig;
    stop_child();
    _exit(1);
}

static int read_port(int fd)
{
    char buf[32];
    int got = 0;
    while (got < (int)sizeof buf - 1) {
        char ch = 0;
        ssize_t n = read(fd, &ch, 1);
        if (n <= 0) {
            break;
        }
        buf[got++] = ch;
        if (ch == '\n') {
            break;
        }
    }
    buf[got] = '\0';
    return atoi(buf);
}

static int start_host(const char *db_path, int *port)
{
    int fds[2];
    canopy_host_opts opts;
    pid_t pid;
    if (pipe(fds) != 0) {
        return -1;
    }
    pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return -1;
    }
    if (pid == 0) {
        int status;
        close(fds[0]);
        memset(&opts, 0, sizeof opts);
        opts.db_path = db_path;
        opts.listen_host = "127.0.0.1";
        opts.port = 0;
        opts.ready_fd = fds[1];
        status = canopy_host_run(&opts);
        _exit(status == CANOPY_OK ? 0 : 1);
    }
    close(fds[1]);
    g_child = pid;
    *port = read_port(fds[0]);
    close(fds[0]);
    return *port > 0 ? 0 : -1;
}

static void test_frame_and_remote(void)
{
    unsigned char packed[64];
    char host[64];
    char fingerprint[80];
    int port = 0;
    int n = 0;
    int payload = 0;
    FILE *file;
    char path[] = "/tmp/canopy_cfg_XXXXXX";
    int fd;
    EXPECT_EQ(canopy_frame_pack("{\"op\":\"login\"}", 15, packed, (int)sizeof packed, &n), CANOPY_OK);
    EXPECT_EQ(n, 19);
    EXPECT_EQ(canopy_frame_payload_len(packed, &payload), CANOPY_OK);
    EXPECT_EQ(payload, 15);
    EXPECT(memcmp(packed + 4, "{\"op\":\"login\"}", 15) == 0);
    packed[0] = 0x01;
    EXPECT_EQ(canopy_frame_payload_len(packed, &payload), CANOPY_ERR_RANGE);
    EXPECT_EQ(canopy_host_ensure("/bin/false", "flower-room.local", 8741, "/tmp/canopy-no-such-db.sqlite", NULL),
              CANOPY_ERR_DENIED);
    EXPECT(access("/tmp/canopy-no-such-db.sqlite", F_OK) != 0);
    fd = mkstemp(path);
    EXPECT(fd >= 0);
    if (fd >= 0) {
        close(fd);
    }
    file = fopen(path, "w");
    EXPECT(file != NULL);
    if (file != NULL) {
        fputs("listen=127.0.0.1\nport=9000\n", file);
        fclose(file);
    }
    EXPECT_EQ(canopy_config_listen(path, host, (int)sizeof host, &port), CANOPY_OK);
    EXPECT(strcmp(host, "127.0.0.1") == 0);
    EXPECT_EQ(port, 9000);
    EXPECT_EQ(canopy_config_listen(NULL, host, (int)sizeof host, &port), CANOPY_OK);
    EXPECT_EQ(port, CANOPY_PORT);
    unlink(path);
    EXPECT_EQ(canopy_client_config_save("/tmp/canopy-client-test/client", "127.0.0.1", 8741, "abc"), CANOPY_OK);
    fingerprint[0] = 'x';
    EXPECT_EQ(canopy_client_config_load("/tmp/canopy-client-test/client", host, (int)sizeof host, &port, fingerprint,
                                        (int)sizeof fingerprint),
              CANOPY_OK);
    EXPECT(strcmp(host, "127.0.0.1") == 0);
    EXPECT_EQ(port, 8741);
    EXPECT(strcmp(fingerprint, "abc") == 0);
    unlink("/tmp/canopy-client-test/client");
    rmdir("/tmp/canopy-client-test");
}

static int login_ok(canopy_link *link)
{
    char response[4096];
    int status = canopy_link_request(
        link, "{\"op\":\"login\",\"name\":\"Ada\",\"pin\":\"123456\",\"pin_again\":\"123456\"}", response,
        (int)sizeof response);
    return status == CANOPY_OK && strstr(response, "\"ok\":true") != NULL && strstr(response, "\"token\"") != NULL;
}

static void test_pin_and_refuse(void)
{
    char dir[] = "/tmp/canopy_tls_XXXXXX";
    char db[512];
    char cert[512];
    char pinned[80];
    char second[80];
    int port = 0;
    canopy_link *link = NULL;
    EXPECT(mkdtemp(dir) != NULL);
    snprintf(db, sizeof db, "%s/canopy.db", dir);
    snprintf(cert, sizeof cert, "%s/host.crt", dir);
    signal(SIGALRM, on_alarm);
    alarm(20);
    EXPECT(start_host(db, &port) == 0);
    EXPECT(canopy_tcp_listening("127.0.0.1", port) == 1);
    EXPECT_EQ(canopy_cert_fingerprint(cert, pinned, (int)sizeof pinned), CANOPY_OK);
    EXPECT((int)strlen(pinned) == 64);
    EXPECT_EQ(canopy_link_open(&link, "127.0.0.1", port, pinned), CANOPY_OK);
    EXPECT(login_ok(link));
    canopy_link_close(link);
    link = NULL;
    EXPECT_EQ(canopy_link_open(&link, "127.0.0.1", port,
                               "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"),
              CANOPY_ERR_DENIED);
    EXPECT(link == NULL);
    stop_child();
    unlink(cert);
    snprintf(cert, sizeof cert, "%s/host.key", dir);
    unlink(cert);
    snprintf(cert, sizeof cert, "%s/host.crt", dir);
    EXPECT(start_host(db, &port) == 0);
    EXPECT_EQ(canopy_cert_fingerprint(cert, second, (int)sizeof second), CANOPY_OK);
    EXPECT(strcmp(pinned, second) != 0);
    EXPECT_EQ(canopy_link_open(&link, "127.0.0.1", port, pinned), CANOPY_ERR_DENIED);
    EXPECT_EQ(canopy_link_open(&link, "127.0.0.1", port, second), CANOPY_OK);
    EXPECT(login_ok(link));
    canopy_link_close(link);
    stop_child();
    alarm(0);
    unlink(db);
    unlink(cert);
    snprintf(cert, sizeof cert, "%s/host.key", dir);
    unlink(cert);
    snprintf(cert, sizeof cert, "%s/host.pid", dir);
    unlink(cert);
    snprintf(cert, sizeof cert, "%s/canopy.db-wal", dir);
    unlink(cert);
    snprintf(cert, sizeof cert, "%s/canopy.db-shm", dir);
    unlink(cert);
    rmdir(dir);
}

int main(void)
{
    test_frame_and_remote();
    test_pin_and_refuse();
    FINISH();
}
