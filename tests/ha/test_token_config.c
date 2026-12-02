#define _POSIX_C_SOURCE 200809L

#include "support.h"

#include "canopy/ha_config.h"
#include "canopy/token_file.h"

#include <sys/stat.h>
#include <unistd.h>

static int write_temp(char *path, const char *text, mode_t mode)
{
    int fd;
    size_t len;
    ssize_t n;

    fd = mkstemp(path);
    if (fd < 0) {
        return -1;
    }
    if (fchmod(fd, mode) != 0) {
        close(fd);
        unlink(path);
        return -1;
    }
    len = text == NULL ? 0 : strlen(text);
    if (len > 0) {
        n = write(fd, text, len);
        if (n < 0 || (size_t)n != len) {
            close(fd);
            unlink(path);
            return -1;
        }
    }
    if (close(fd) != 0) {
        unlink(path);
        return -1;
    }
    return 0;
}

static void test_token_mode(void)
{
    char path[] = "/tmp/canopy_tok_XXXXXX";
    char buf[64];

    memset(buf, 'X', sizeof buf);
    EXPECT(write_temp(path, "sekret\n", 0644) == 0);
    EXPECT_EQ(canopy_token_load(path, buf, (int)sizeof buf), CANOPY_ERR_DENIED);
    unlink(path);
}

static void test_token_loads(void)
{
    char path[] = "/tmp/canopy_tok_XXXXXX";
    char buf[64];

    EXPECT(write_temp(path, "sekret\n", 0600) == 0);
    memset(buf, 0, sizeof buf);
    EXPECT_EQ(canopy_token_load(path, buf, (int)sizeof buf), CANOPY_OK);
    EXPECT(strcmp(buf, "sekret") == 0);
    EXPECT(strchr(buf, '\n') == NULL);
    unlink(path);
}

static void test_token_empty(void)
{
    char empty_path[] = "/tmp/canopy_tok_XXXXXX";
    char nl_path[] = "/tmp/canopy_tok_XXXXXX";
    char buf[64];

    EXPECT(write_temp(empty_path, "", 0600) == 0);
    EXPECT_EQ(canopy_token_load(empty_path, buf, (int)sizeof buf), CANOPY_ERR_IO);
    unlink(empty_path);

    EXPECT(write_temp(nl_path, "\n", 0600) == 0);
    EXPECT_EQ(canopy_token_load(nl_path, buf, (int)sizeof buf), CANOPY_ERR_IO);
    unlink(nl_path);
}

static void test_config_missing(void)
{
    char base[128];
    char token[128];
    int poll = 0;
    const char *path = "/tmp/canopy_ha_config_missing_8f3a1c";

    unlink(path);
    EXPECT_EQ(canopy_config_load(path, base, (int)sizeof base, token, (int)sizeof token, &poll),
              CANOPY_ERR_NOT_FOUND);
}

static void test_config_file(void)
{
    char path[] = "/tmp/canopy_cfg_XXXXXX";
    char base[128];
    char token[128];
    int poll = -1;
    const char *text =
        "# comment\n"
        "\n"
        "base_url=http://ha:8123\n"
        "#base_url=http://evil\n"
        "\n"
        "token_file=/tmp/x\n"
        "#poll_seconds=1\n"
        "poll_seconds=15\n";

    EXPECT(write_temp(path, text, 0600) == 0);
    EXPECT_EQ(canopy_config_load(path, base, (int)sizeof base, token, (int)sizeof token, &poll), CANOPY_OK);
    EXPECT(strcmp(base, "http://ha:8123") == 0);
    EXPECT(strcmp(token, "/tmp/x") == 0);
    EXPECT_EQ(poll, 15);

    base[0] = '\0';
    token[0] = '\0';
    EXPECT_EQ(canopy_config_load(path, base, (int)sizeof base, token, (int)sizeof token, NULL), CANOPY_OK);
    EXPECT(strcmp(base, "http://ha:8123") == 0);
    EXPECT(strcmp(token, "/tmp/x") == 0);
    unlink(path);
}

int main(void)
{
    test_token_mode();
    test_token_loads();
    test_token_empty();
    test_config_missing();
    test_config_file();
    FINISH();
}
