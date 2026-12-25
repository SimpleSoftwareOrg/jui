#include "format.h"

enum { half_base = jui_number_base / 2 };

int64_t jui_expr_rounded(int64_t mantissa, uint32_t scale) {
    int64_t rounded = mantissa;
    for (uint32_t left = scale; left > 0; left--) {
        int64_t remainder = rounded % jui_number_base;
        rounded /= jui_number_base;
        if (left == 1 && (remainder >= half_base || remainder <= -half_base)) {
            rounded += remainder > 0 ? 1 : -1;
        }
    }
    return rounded;
}
