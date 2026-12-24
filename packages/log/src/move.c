#include "parts.h"

uint32_t log_line_height(void) {
    return sdk_token(sdk_token_line_height_body);
}

static bool follow_default(SdkNode node) {
    return sdk_text_length(node, log_log_view_follow_tail) != log_false_length;
}

bool log_following(SdkNode node) {
    return follow_default(node) != (sdk_state(node) >> log_toggle_shift != 0);
}

void log_follow(SdkNode node, bool following, uint32_t top) {
    uint32_t toggled = following != follow_default(node) ? 1u << log_toggle_shift : 0;
    sdk_set_state(node, toggled | (top & log_position_mask));
}

static uint32_t stored_index(SdkNode node) {
    uint32_t index = (sdk_state(node) - sdk_log_dropped(node)) & log_position_mask;
    return index > log_half_range ? 0 : index;
}

static uint32_t hidden_lines(SdkNode node, uint32_t kept) {
    int32_t most = sdk_number(node, log_log_view_max_lines);
    return most > 0 && kept > (uint32_t)most ? kept - (uint32_t)most : 0;
}

bool log_overflows(SdkNode node) {
    uint32_t kept = sdk_log_count(node);
    uint32_t low = hidden_lines(node, kept);
    uint32_t notice = low > 0 || sdk_log_dropped(node) > 0 ? 1 : 0;
    return kept - low + notice > log_height(node) / log_line_height();
}

static uint32_t clamped(uint32_t value, uint32_t low, uint32_t high) {
    if (value < low) {
        return low;
    }
    return value > high ? high : value;
}

LogLayout log_layout(SdkNode node, uint32_t height) {
    LogLayout layout = {.kept = sdk_log_count(node)};
    uint32_t dropped = sdk_log_dropped(node);
    uint32_t line = log_line_height();
    uint32_t fit = line > 0 ? height / line : 0;
    layout.low = hidden_lines(node, layout.kept);
    layout.before = dropped > UINT32_MAX - layout.low ? UINT32_MAX : dropped + layout.low;
    layout.notice = layout.before > 0;
    layout.jump = layout.kept > layout.low && !log_following(node);
    uint32_t taken = layout.notice ? 1u : 0u;
    layout.fit = fit > taken ? fit - taken : 0;
    layout.last = layout.kept - log_rows_before(node, layout.low, layout.kept, layout.fit).rows;
    bool stands = layout.jump || sdk_held(node) != 0;
    layout.top = stands ? clamped(stored_index(node), layout.low, layout.last) : layout.last;
    LogFit fit_after = log_rows_after(node, layout.top, layout.kept, layout.fit);
    layout.rows = fit_after.rows;
    layout.more = fit_after.more;
    return layout;
}

static uint32_t moved_to(SdkNode node, uint32_t index) {
    uint32_t before = sdk_state(node);
    bool followed = log_following(node);
    LogLayout layout = log_layout(node, log_height(node));
    log_follow(node, index >= layout.last, sdk_log_dropped(node) + clamped(index, layout.low, layout.last));
    return sdk_state(node) != before && !(followed && log_following(node)) ? 1 : 0;
}

static uint32_t stepped(uint32_t top, uint32_t step, bool back) {
    if (back) {
        return top > step ? top - step : 0;
    }
    return top > UINT32_MAX - step ? UINT32_MAX : top + step;
}

static uint32_t uncovered(uint32_t fit) {
    return fit > 0 ? fit - 1 : 0;
}

static bool page_leaves_a_gap(SdkNode node, const LogLayout *layout, LogBack page) {
    uint32_t room = log_text_most - log_more_bytes(layout->kept - layout->top);
    uint32_t fit = uncovered(layout->fit);
    if (page.rows >= fit) {
        return page.rows > fit;
    }
    return page.used > room &&
           log_rows_after(node, layout->top - page.rows, layout->kept, fit).rows < page.rows;
}

static uint32_t page_back_step(SdkNode node, const LogLayout *layout) {
    LogBack page = log_rows_before(node, layout->low, layout->top, uncovered(layout->fit));
    if (layout->top - page.rows <= layout->low) {
        page.rows = layout->top > layout->low ? layout->top - layout->low : 1;
    } else if (page.rows > 1) {
        page.rows--;
        page.used -= log_row_bytes(node, layout->top - page.rows - 1);
    } else {
        page.rows = 1;
    }
    while (page.rows > 1 && page_leaves_a_gap(node, layout, page)) {
        page.used -= log_row_bytes(node, layout->top - page.rows);
        page.rows--;
    }
    return page.rows;
}

static uint32_t page_step(SdkNode node, const LogLayout *layout, bool back) {
    if (back) {
        return page_back_step(node, layout);
    }
    uint32_t seen = layout->jump && layout->rows == layout->fit ? uncovered(layout->rows) : layout->rows;
    return seen > 1 ? seen - 1 : 1;
}

static uint32_t key_step(uint32_t key, uint32_t page) {
    switch (key) {
    case sdk_key_up:
    case sdk_key_down: return 1;
    case sdk_key_page_up:
    case sdk_key_page_down: return page;
    case sdk_key_home:
    case sdk_key_end: return UINT32_MAX;
    default: return 0;
    }
}

static uint32_t key_moved(SdkNode node, uint32_t key) {
    if (key == sdk_key_left || key == sdk_key_right) {
        return log_slid(node, log_side_step, key == sdk_key_left);
    }
    LogLayout layout = log_layout(node, log_height(node));
    bool back = key == sdk_key_up || key == sdk_key_page_up || key == sdk_key_home;
    uint32_t step = key_step(key, page_step(node, &layout, back));
    return step > 0 ? moved_to(node, stepped(layout.top, step, back)) : 0;
}

static uint32_t scrolled(SdkNode node, uint32_t argument) {
    uint32_t line = log_line_height();
    uint32_t amount = argument & sdk_pack_mask;
    uint32_t steps = line > 0 && amount / line > 1 ? amount / line : 1;
    if ((argument & sdk_scroll_sideways) != 0) {
        return log_slid(node, amount, (argument & sdk_scroll_back) != 0);
    }
    LogLayout layout = log_layout(node, log_height(node));
    return moved_to(node, stepped(layout.top, steps, (argument & sdk_scroll_back) != 0));
}

static uint32_t held(SdkNode node) {
    if (log_following(node)) {
        log_follow(node, true, sdk_log_dropped(node) + log_layout(node, log_height(node)).last);
    }
    return 0;
}

static uint32_t pressed(SdkNode node, SdkPoint point) {
    uint32_t height = sdk_height(sdk_child_size(node));
    if (log_layout(node, height).jump && sdk_top(point) + log_line_height() >= height) {
        log_follow(node, true, 0);
    }
    return 1;
}

uint32_t log_view_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_scroll: return scrolled(node, argument);
    case sdk_event_rows: return moved_to(node, log_layout(node, log_height(node)).low + argument);
    case sdk_event_across: return log_side_to(node, argument);
    case sdk_event_press: return pressed(node, argument);
    case sdk_event_part: return held(node);
    case sdk_event_key: return key_moved(node, argument);
    default: return 0;
    }
}
