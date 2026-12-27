#include "parts.h"

enum {
    when_field_mask = 0x1FF,
    when_scroll_shift = 9,
    when_kept_time_shift = 18,
    when_sheet_scroll_shift = 20,
    when_sheet_scroll_mask = 0xFFF,
    when_time_width_min = 84,
    when_time_rows_sheet = 4,
    when_sample_minutes = 540
};

static uint16_t short_of(uint32_t value) {
    return form_when_short(value);
}

void form_when_sync(SdkNode node, WhenMoment value) {
    uint32_t current = form_when_pack(value);
    if (sdk_word(node, form_when_word_last) == current) {
        return;
    }
    (void)sdk_set_word(node, form_when_word_last, current);
    uint32_t keep = sdk_state(node) & (form_when_local_open | form_when_sheet_bit | form_when_in_times);
    sdk_set_state(node, keep);
    form_when_set_time_cursor(node, form_when_time_unset, form_when_time_unset);
}

uint32_t form_when_cursor(SdkNode node, WhenMoment value, WhenMoment least) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    return moved != 0 ? moved : form_when_base_serial(node, value, least);
}

uint32_t form_when_time_cursor(SdkNode node) {
    return sdk_word(node, form_when_word_time) & when_field_mask;
}

uint32_t form_when_time_scroll(SdkNode node) {
    return sdk_word(node, form_when_word_time) >> when_scroll_shift & when_field_mask;
}

void form_when_set_time_cursor(SdkNode node, uint32_t index, uint32_t scroll) {
    uint32_t kept = sdk_word(node, form_when_word_time) >> when_kept_time_shift & when_field_mask;
    uint32_t packed = (index & when_field_mask) | (scroll & when_field_mask) << when_scroll_shift | kept << when_kept_time_shift;
    (void)sdk_set_word(node, form_when_word_time, packed);
}

void form_when_set_time_scroll(SdkNode node, uint32_t scroll) {
    form_when_set_time_cursor(node, form_when_time_cursor(node), scroll);
}

uint32_t form_when_kept_time(SdkNode node) {
    return sdk_word(node, form_when_word_time) >> when_kept_time_shift & when_field_mask;
}

void form_when_set_kept_time(SdkNode node, uint32_t index) {
    uint32_t low = sdk_word(node, form_when_word_time) & ((1u << when_kept_time_shift) - 1);
    (void)sdk_set_word(node, form_when_word_time, low | (index & when_field_mask) << when_kept_time_shift);
}

uint32_t form_when_kept_day(SdkNode node) {
    return sdk_word(node, form_when_word_held) & form_serial_mask;
}

void form_when_set_kept_day(SdkNode node, uint32_t serial) {
    uint32_t high = sdk_word(node, form_when_word_held) & ~(uint32_t)form_serial_mask;
    (void)sdk_set_word(node, form_when_word_held, high | (serial & form_serial_mask));
}

uint32_t form_when_sheet_scroll(SdkNode node) {
    return sdk_word(node, form_when_word_held) >> when_sheet_scroll_shift & when_sheet_scroll_mask;
}

void form_when_set_sheet_scroll(SdkNode node, uint32_t scroll) {
    uint32_t low = sdk_word(node, form_when_word_held) & form_serial_mask;
    (void)sdk_set_word(node, form_when_word_held, low | (scroll & when_sheet_scroll_mask) << when_sheet_scroll_shift);
}

void form_when_set_open(SdkNode node, bool open, WhenMoment value) {
    uint32_t next = open ? 0 : (sdk_state(node) & form_when_sheet_bit);
    if (sdk_writes(node, form_when_input_open) != 0) {
        sdk_write_flag(node, form_when_input_open, open ? 1 : 0);
    } else {
        bool raw = sdk_number(node, form_when_input_open) != 0;
        next |= raw != open ? form_when_local_open : 0;
    }
    sdk_set_state(node, next);
    (void)sdk_set_word(node, form_when_word_last, form_when_pack(value));
    form_when_set_time_cursor(node, form_when_time_unset, form_when_time_unset);
    form_when_set_sheet_scroll(node, 0);
}

uint32_t form_when_field_height(SdkNode node) {
    return form_field_line(node, form_when_input_label) + sdk_token(sdk_token_control_height);
}

static uint32_t time_column_width(SdkNode node) {
    form_when_scratch_time(when_sample_minutes);
    uint32_t text = sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, 0));
    uint32_t edges = sdk_token(sdk_token_control_padding) * form_halves + sdk_scroll_room();
    return form_more(when_time_width_min, text + edges);
}

static void fill_desktop(SdkNode node, SdkSize area, WhenLayout *out) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t width = sdk_width(area);
    SdkSize month = form_month_size(width);
    uint32_t time_width = out->has_time ? form_less(time_column_width(node), width > sdk_width(month) + gap ? width - sdk_width(month) - gap : 0) : 0;
    out->beside = out->has_time && width >= form_when_wide_min;
    out->month_width = short_of(sdk_width(month));
    out->month_height = short_of(sdk_height(month));
    out->panel_top = short_of(out->field_height + gap);
    out->month_top = out->panel_top;
    out->time_width = short_of(out->beside ? time_width : sdk_width(month));
    out->panel_width = short_of(out->beside ? sdk_width(month) + gap + time_width : sdk_width(month));
    out->panel_height = short_of(sdk_height(month));
    out->time_left = short_of(out->beside ? sdk_width(month) + gap : 0);
    out->time_top = out->panel_top;
    out->time_shown = short_of(form_more(sdk_height(month) / out->time_row_height, 1));
    out->time_height = short_of(out->time_shown * out->time_row_height);
    out->content_height = out->panel_height;
}

static void place_sheet_month(SdkSize area, SdkSize month, uint32_t pad, WhenLayout *out) {
    uint32_t width = sdk_width(area);
    out->month_left = short_of(form_centered(width, sdk_width(month)));
    out->month_top = short_of(out->panel_top + pad);
    out->month_width = short_of(sdk_width(month));
    out->month_height = short_of(sdk_height(month));
}

static void place_sheet_time(SdkSize month, uint32_t pad, uint32_t inner, WhenLayout *out) {
    out->time_left = short_of(pad);
    out->time_width = short_of(inner);
    out->time_top = short_of(out->month_top + sdk_height(month) + sdk_token(sdk_token_gap));
    out->time_shown = when_time_rows_sheet;
    out->time_height = short_of(out->has_time ? when_time_rows_sheet * out->time_row_height : 0);
}

static void fill_sheet(SdkSize area, WhenLayout *out) {
    uint32_t pad = sdk_token(sdk_token_padding);
    uint32_t width = sdk_width(area);
    uint32_t inner = width > pad * form_halves ? width - pad * form_halves : width;
    SdkSize month = form_month_size(inner);
    uint32_t time_height = out->has_time ? when_time_rows_sheet * out->time_row_height : 0;
    uint32_t total = pad * form_halves + sdk_height(month) + (out->has_time ? sdk_token(sdk_token_gap) + time_height : 0);
    uint32_t room = sdk_height(area) > form_when_scrim_min ? sdk_height(area) - form_when_scrim_min : sdk_height(area);
    out->sheet = true;
    out->panel_width = short_of(width);
    out->content_height = short_of(total);
    out->scrolls = total > room;
    out->panel_height = short_of(out->scrolls ? room : total);
    out->panel_top = short_of(sdk_height(area) - out->panel_height);
    place_sheet_month(area, month, pad, out);
    place_sheet_time(month, pad, inner, out);
}

void form_when_layout(SdkNode node, SdkSize area, bool sheet, WhenLayout *out) {
    *out = (WhenLayout){0};
    out->field_height = short_of(form_when_field_height(node));
    out->has_time = form_when_with_time(node);
    out->time_row_height = short_of(form_more(sdk_token(sdk_token_control_height), form_when_row_min));
    if (sheet) {
        fill_sheet(area, out);
        out->scroll_offset = short_of(out->scrolls ? form_less(form_when_sheet_scroll(node), out->content_height - out->panel_height) : 0);
        return;
    }
    fill_desktop(node, area, out);
}

uint32_t form_when_keep_visible(uint32_t index, uint32_t scroll, uint32_t shown, uint32_t total) {
    uint32_t max_first = total > shown ? total - shown : 0;
    uint32_t next = scroll;
    if (index < next) {
        next = index;
    } else if (index >= next + shown) {
        next = index + 1 - shown;
    }
    return form_less(next, max_first);
}

static uint32_t visible_time_fit(const WhenLayout *layout) {
    if (layout->scrolls && layout->scroll_offset == 0 && layout->time_top < layout->panel_top + layout->panel_height) {
        uint32_t room = layout->panel_top + layout->panel_height - layout->time_top;
        return form_less(layout->time_shown, form_more(room / layout->time_row_height, 1));
    }
    return layout->time_shown;
}

uint32_t form_when_time_first(SdkNode node, const WhenLayout *layout, const WhenRule *rule, WhenMoment value) {
    uint32_t total = form_when_time_count(rule->step, rule->extra);
    uint32_t max_first = total > layout->time_shown ? total - layout->time_shown : 0;
    uint32_t saved = form_when_time_scroll(node);
    if (saved != form_when_time_unset) {
        return form_less(saved, max_first);
    }
    uint32_t target_minutes = form_when_default_minutes;
    if (value.valid && value.has_time) {
        target_minutes = value.minutes;
    } else {
        (void)form_when_pick_minutes(form_when_cursor(node, value, rule->least), form_when_default_minutes, rule, &target_minutes);
    }
    uint32_t target = form_when_time_index(target_minutes, rule->step, rule->extra);
    uint32_t fit = visible_time_fit(layout);
    return form_less(target > fit / form_halves ? target - fit / form_halves : 0, max_first);
}

static bool inside_box(SdkPoint where, FormBox box) {
    uint32_t left = sdk_left(box.point);
    uint32_t top = sdk_top(box.point);
    return sdk_left(where) >= left && sdk_left(where) < left + sdk_width(box.size) && sdk_top(where) >= top && sdk_top(where) < top + sdk_height(box.size);
}

uint32_t form_when_hit(SdkNode node, const FormDayMarks *marks, const WhenLayout *layout, SdkPoint where) {
    if (!layout->sheet && sdk_top(where) < layout->field_height) {
        return form_when_hit_field;
    }
    SdkPoint shifted = sdk_point(sdk_left(where), sdk_top(where) + layout->scroll_offset);
    FormBox month_box = {sdk_point(layout->month_left, layout->month_top), sdk_size(layout->month_width, layout->month_height)};
    if (inside_box(shifted, month_box)) {
        return form_month_hit(marks, sdk_point(sdk_left(where) - layout->month_left, sdk_top(shifted) - layout->month_top));
    }
    FormBox time_box = {sdk_point(layout->time_left, layout->time_top), sdk_size(layout->time_width, layout->time_height)};
    if (layout->has_time && inside_box(shifted, time_box)) {
        WhenMoment value = form_when_read(node, form_when_input_value, false);
        WhenRule rule = form_when_rule(node, value);
        uint32_t first = form_when_time_first(node, layout, &rule, value);
        uint32_t row = first + (sdk_top(shifted) - layout->time_top) / layout->time_row_height;
        return row < form_when_time_count(rule.step, rule.extra) ? form_when_time_hit_base + row : form_hit_none;
    }
    return form_hit_none;
}
