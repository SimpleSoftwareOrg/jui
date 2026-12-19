#include "parts.h"

void table_report_view(SdkNode grid, uint32_t first, uint32_t count) {
    (void)grid;
    (void)first;
    (void)count;
}

bool table_shift_held(void) {
    return false;
}

bool table_selected(SdkNode grid, uint32_t row) {
    (void)grid;
    (void)row;
    return false;
}

void table_select(SdkNode grid, uint32_t row, bool toggles) {
    (void)grid;
    (void)row;
    (void)toggles;
}
