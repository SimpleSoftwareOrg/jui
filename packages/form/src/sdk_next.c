#include "parts.h"

enum {
    stub_year = 2026,
    stub_month = 1,
    stub_day = 1
};

uint32_t form_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    (void)node;
    (void)slot;
    (void)out;
    (void)capacity;
    return 0;
}

void form_write_text(SdkNode node, uint32_t slot, const uint8_t *text, uint32_t length) {
    (void)node;
    (void)slot;
    (void)text;
    (void)length;
}

void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point) {
    (void)node;
    (void)text;
    (void)length;
    (void)point;
}

void form_choose(SdkNode option) {
    (void)option;
}

bool form_chosen(SdkNode option) {
    (void)option;
    return false;
}

FormDate form_today(void) {
    return (FormDate){stub_year, stub_month, stub_day};
}
