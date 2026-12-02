#include "support.h"

#include "canopy/units.h"

int main(void)
{
    EXPECT(canopy_f_to_c(32.0) == 0.0);
    EXPECT(canopy_c_to_f(0.0) == 32.0);
    EXPECT_NEAR(canopy_f_to_c(77.5), (77.5 - 32.0) * 5.0 / 9.0, 1e-12);
    EXPECT_NEAR(canopy_c_to_f(canopy_f_to_c(77.5)), 77.5, 1e-12);

    EXPECT_NEAR(canopy_gal_to_l(1.0), 3.785411784, 1e-12);
    EXPECT_NEAR(canopy_gal_to_l(11.0), 41.639529624, 1e-9);
    EXPECT_NEAR(canopy_l_to_gal(canopy_gal_to_l(1.0)), 1.0, 1e-12);
    EXPECT_NEAR(canopy_l_to_gal(canopy_gal_to_l(11.0)), 11.0, 1e-12);
    EXPECT_NEAR(canopy_gal_to_l(canopy_l_to_gal(41.639529624)), 41.639529624, 1e-9);
    EXPECT_NEAR(canopy_l_to_gal(CANOPY_L_PER_GAL), 1.0, 1e-12);
    EXPECT_NEAR(canopy_l_to_gal(0.0), 0.0, 1e-12);

    EXPECT(canopy_ec_to_ppm(1.2, 500.0) == 600.0);
    EXPECT_NEAR(canopy_lb_to_g(1.0), 453.59237, 1e-12);

    FINISH();
}
