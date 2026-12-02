#ifndef CANOPY_MIX_INJECTOR_H
#define CANOPY_MIX_INJECTOR_H

#define CANOPY_STOCK_G_PER_L 0
#define CANOPY_STOCK_LB_PER_GAL 1

typedef struct canopy_injector_line {
    char tank[48];
    char product[48];
    int strength_kind;
    double strength;
    double ratio;
} canopy_injector_line;

typedef struct canopy_injector_out {
    char tank[48];
    char product[48];
    double stock_litres;
    double delivered_g;
} canopy_injector_out;

/* ratio is the denominator of 1:ratio. Two lines on one tank need a reason.
 * The warning is the stock-tank note: calcium stays out of phosphate or sulfate stock.
 * The function does not try to detect salts inside a product.
 */
int canopy_mix_injector(const canopy_injector_line *lines, int count, double reservoir_gal,
                        const char *same_tank_reason, canopy_injector_out *out, int cap,
                        int *out_count, char *warning, int warning_cap);

#endif
