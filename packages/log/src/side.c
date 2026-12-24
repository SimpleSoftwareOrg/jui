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

uint32_t log_side(SdkNode node, const LogLayout *layout) {
    uint32_t side = sdk_mark(node);
    uint32_t widest = side > 0 ? widest_line(node, layout) : 0;
    return side < widest ? side : side_limit(node, widest);
}

uint32_t log_slid(SdkNode node, uint32_t amount, bool back) {
    LogLayout layout = log_layout(node, sdk_height(sdk_child_size(node)));
    uint32_t limit = side_limit(node, widest_line(node, &layout));
    uint32_t side = log_side(node, &layout);
    uint32_t from = side < limit ? side : limit;
    uint32_t room = back ? from : limit - from;
    uint32_t moved = room < amount ? room : amount;
    if (moved > 0) {
        sdk_set_mark(node, back ? from - moved : from + moved);
    }
    return moved;
}
