#include "parts.h"

static uint32_t widest_line(SdkNode node, const LogLayout *layout) {
    uint32_t widest = 0;
    for (uint32_t i = 0; i < layout->rows; i++) {
        uint32_t width = sdk_width(sdk_text_size(node, sdk_log_line(node, layout->top + i), log_font_style(node) | sdk_text_one_line, 0));
        widest = width > widest ? width : widest;
    }
    return widest;
}

static uint32_t side_limit(SdkNode node, uint32_t widest) {
    uint32_t room = log_text_width(node);
    return widest > room ? widest - room : 0;
}

static uint32_t kept_side(SdkNode node) {
    return sdk_mark(node) & log_side_mask;
}

static void keep_side(SdkNode node, uint32_t side) {
    sdk_set_mark(node, (sdk_mark(node) & log_wide) | side);
}

uint32_t log_height(SdkNode node) {
    uint32_t height = sdk_height(sdk_child_size(node));
    uint32_t strip = (sdk_mark(node) & log_wide) != 0 ? sdk_scroll_room() : 0;
    return height > strip ? height - strip : 0;
}

LogLayout log_shown(SdkNode node, uint32_t *widest) {
    LogLayout layout = log_layout(node, log_height(node));
    *widest = widest_line(node, &layout);
    if (sdk_scroll_room() == 0 || side_limit(node, *widest) == 0 || (sdk_mark(node) & log_wide) != 0) {
        return layout;
    }
    sdk_set_mark(node, sdk_mark(node) | log_wide);
    layout = log_layout(node, log_height(node));
    *widest = widest_line(node, &layout);
    return layout;
}

uint32_t log_side(SdkNode node, uint32_t widest) {
    uint32_t side = kept_side(node);
    return side < widest ? side : side_limit(node, widest);
}

static uint32_t limit_now(SdkNode node, uint32_t *side) {
    LogLayout layout = log_layout(node, log_height(node));
    uint32_t widest = widest_line(node, &layout);
    uint32_t limit = side_limit(node, widest);
    uint32_t now = log_side(node, widest);
    *side = now < limit ? now : limit;
    return limit;
}

uint32_t log_slid(SdkNode node, uint32_t amount, bool back) {
    uint32_t side = 0;
    uint32_t limit = limit_now(node, &side);
    uint32_t room = back ? side : limit - side;
    uint32_t moved = room < amount ? room : amount;
    if (moved > 0) {
        keep_side(node, back ? side - moved : side + moved);
    }
    return moved;
}

uint32_t log_side_to(SdkNode node, uint32_t place) {
    uint32_t side = 0;
    uint32_t limit = limit_now(node, &side);
    keep_side(node, place < limit ? place : limit);
    return 1;
}
