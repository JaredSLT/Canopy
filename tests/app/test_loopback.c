#include "support.h"

#include "canopy/protocol.h"

int main(void)
{
    EXPECT_EQ(canopy_host_is_loopback(NULL), 1);
    EXPECT_EQ(canopy_host_is_loopback(""), 1);
    EXPECT_EQ(canopy_host_is_loopback("localhost"), 1);
    EXPECT_EQ(canopy_host_is_loopback("127.0.0.1"), 1);
    EXPECT_EQ(canopy_host_is_loopback("::1"), 1);
    EXPECT_EQ(canopy_host_is_loopback("192.168.1.20"), 0);
    EXPECT_EQ(canopy_host_is_loopback("flower-room.local"), 0);
    FINISH();
}
