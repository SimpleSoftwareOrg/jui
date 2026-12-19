#include "parts.h"

uint32_t table_row_count(SdkNode grid) {
    (void)grid;
    return 0;
}

void table_draw_cell(SdkNode grid, uint32_t row, SdkNode column, SdkPoint point) {
    (void)grid;
    (void)row;
    (void)column;
    (void)point;
}

void table_report_view(SdkNode grid, uint32_t first, uint32_t count) {
    (void)grid;
    (void)first;
    (void)count;
}

void table_draw_digits(SdkNode node, const uint8_t *digits, uint32_t length, SdkPoint point) {
    (void)node;
    (void)digits;
    (void)length;
    (void)point;
}

void table_write_sort(SdkNode column, uint32_t state) {
    (void)column;
    (void)state;
}
