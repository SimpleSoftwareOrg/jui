#include "parts.h"

enum {
    default_side = 160,
    quiet_modules = 4,
    level_count = 4,
    paper = -1,
    channel_bits = 8,
    channel_mask = 255,
    channel_count = 3,
    half_white = 128,
    quarters = 4
};

static DisplayQr symbol;
static uint8_t payload[display_qr_text_cap];

SdkSize display_qr_measure(SdkNode node, SdkSize max) {
    int32_t side = sdk_number(node, display_qrcode_size);
    uint32_t wanted = side > 0 ? (uint32_t)side : default_side;
    (void)max;
    return sdk_size(wanted, wanted);
}

static bool light(uint32_t colour) {
    uint32_t sum = 0;
    for (uint32_t i = 1; i <= channel_count; i++) {
        sum += colour >> i * channel_bits & channel_mask;
    }
    return sum > half_white * channel_count;
}

static uint32_t ink_box(void) {
    return light(sdk_token(sdk_token_color_text)) ? sdk_box_surface : sdk_box_caret;
}

static void paint_paper(SdkPoint point, SdkSize size) {
    uint32_t side = display_less(sdk_width(size), sdk_height(size));
    uint32_t left = sdk_left(point) + display_centered(sdk_width(size), side);
    uint32_t top = sdk_top(point) + display_centered(sdk_height(size), side);
    uint32_t first = sdk_path_point(sdk_point(left * quarters, top * quarters));
    sdk_path_point(sdk_point((left + side) * quarters, (top + side) * quarters));
    sdk_fill(first, display_halves, (uint32_t)paper);
}

static void paint_row(uint32_t row, SdkPoint origin, uint32_t unit) {
    uint32_t start = 0;
    for (uint32_t column = 0; column <= symbol.side; column++) {
        bool dark = display_qr_module(&symbol, column, row);
        bool before = column > 0 && display_qr_module(&symbol, column - 1, row);
        start = dark && !before ? column : start;
        if (!dark && before) {
            sdk_rect(sdk_point(sdk_left(origin) + start * unit, sdk_top(origin) + row * unit), sdk_size((column - start) * unit, unit), ink_box());
        }
    }
}

void display_qr_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t length = display_read_text(node, display_qrcode_value, payload, display_qr_text_cap);
    uint32_t level = display_choice(node, display_qrcode_level, level_count);
    uint32_t level_or_m = sdk_number(node, display_qrcode_level) > 0 ? level : display_qr_level_m;
    paint_paper(point, size);
    if (display_qr_encode(payload, length, level_or_m, &symbol)) {
        uint32_t span = symbol.side + quiet_modules * display_halves;
        uint32_t unit = display_more(display_less(sdk_width(size), sdk_height(size)) / span, 1);
        uint32_t inset = display_centered(sdk_width(size), symbol.side * unit);
        SdkPoint origin = sdk_point(sdk_left(point) + inset, sdk_top(point) + display_centered(sdk_height(size), symbol.side * unit));
        for (uint32_t row = 0; row < symbol.side; row++) {
            paint_row(row, origin, unit);
        }
    }
    sdk_a11y(node, sdk_role_image, display_qrcode_label);
}
