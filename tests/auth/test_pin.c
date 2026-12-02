#include "support.h"

#include "canopy/pin_hash.h"
#include "canopy/pin_verify.h"

#include <string.h>

/* PBKDF2-HMAC-SHA256 is 200000 rounds. Hash each PIN explicitly; do not loop. */

static int hash_all_zero(const unsigned char h[32])
{
    int i;

    for (i = 0; i < 32; i++) {
        if (h[i] != 0) {
            return 0;
        }
    }
    return 1;
}

static void test_format(void)
{
    EXPECT_EQ(canopy_pin_format_ok("000000"), 1);
    EXPECT_EQ(canopy_pin_format_ok("123456"), 1);
    EXPECT_EQ(canopy_pin_format_ok(NULL), 0);
    EXPECT_EQ(canopy_pin_format_ok(""), 0);
    EXPECT_EQ(canopy_pin_format_ok("1234"), 0);
    EXPECT_EQ(canopy_pin_format_ok("12345"), 0);
    EXPECT_EQ(canopy_pin_format_ok("1234567"), 0);
    EXPECT_EQ(canopy_pin_format_ok("12345a"), 0);
    EXPECT_EQ(canopy_pin_format_ok("123456 "), 0);
}

static void test_hash_and_verify(void)
{
    unsigned char salt[16];
    unsigned char first[32];
    unsigned char second[32];
    unsigned char other[32];

    memset(salt, 0x11, sizeof salt);
    memset(first, 0, sizeof first);
    memset(second, 0xaa, sizeof second);
    memset(other, 0, sizeof other);

    EXPECT_EQ(canopy_pin_hash("123456", salt, first), CANOPY_OK);
    EXPECT_EQ(hash_all_zero(first), 0);

    EXPECT_EQ(canopy_pin_hash("123456", salt, second), CANOPY_OK);
    EXPECT(memcmp(first, second, 32) == 0);

    EXPECT_EQ(canopy_pin_hash("000000", salt, other), CANOPY_OK);
    EXPECT(memcmp(first, other, 32) != 0);

    EXPECT_EQ(canopy_pin_verify("123456", salt, first), CANOPY_OK);
    EXPECT(canopy_pin_verify("000000", salt, first) != CANOPY_OK);

    EXPECT_EQ(canopy_pin_hash("123456", NULL, first), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_pin_hash("123456", salt, NULL), CANOPY_ERR_ARG);
}

int main(void)
{
    test_format();
    test_hash_and_verify();
    FINISH();
}
