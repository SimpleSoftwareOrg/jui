#include "packages/shared/shared.h"
#include "parts.h"

enum {
    quarters = 4, base_body = 14, sign_num = 6, sign_den = 7, bar_num = 5,
    min_sign = 12, min_dot = 6, min_bar_w = 14, min_bar_h = 5, min_gap = 2,
    stacked_factor = 4, max_lines = 2, max_shown = 3, keep_more = 2,
    rank_error = 1, rank_warning = 2, rank_other = 3
};

typedef struct {
    uint32_t time_room;
    uint32_t state_room;
    uint32_t text_room;
    uint32_t text_h;
    uint32_t content_h;
    bool stacked;
} NarrowRow;

static uint8_t byte_of(uint32_t value) {
    return form_less(value, UINT8_MAX) & UINT8_MAX;
}

uint32_t form_entry_tone(SdkNode entry) {
    return shared_tone(entry, form_calendar_entry_jui_tone);
}

uint32_t form_entry_icon(SdkNode entry) {
    int32_t listed = sdk_number(entry, form_calendar_entry_icon);
    if (listed > 0 && listed <= form_icon_count) {
        return (uint32_t)listed - 1;
    }
    uint32_t tone = form_entry_tone(entry);
    if (tone == sdk_tone_warning) {
        return form_icon_warning;
    }
    return tone == sdk_tone_error ? form_icon_error : (tone == sdk_tone_success ? form_icon_check : form_icon_count);
}

uint32_t form_entry_tone_colour(uint32_t tone) {
    uint32_t token = tone == sdk_tone_quiet ? sdk_token_color_text_secondary : sdk_token_color_text;
    token = tone == sdk_tone_accent ? sdk_token_color_link : (tone == sdk_tone_success ? sdk_token_color_success_text : token);
    return sdk_token(tone == sdk_tone_warning ? sdk_token_color_warning_text : (tone == sdk_tone_error ? sdk_token_color_error : token));
}

void form_entry_metrics(FormEntriesMetrics *metrics) {
    uint32_t body = sdk_token(sdk_token_font_size_body);
    uint32_t sign = form_more(body * sign_num / sign_den, min_sign);
    metrics->body = byte_of(body);
    metrics->sign = byte_of(sign);
    metrics->dot = byte_of(form_more(sign / form_halves, min_dot));
    metrics->bar_width = byte_of(form_more(body, min_bar_w));
    metrics->bar_height = byte_of(form_more(body * bar_num / base_body, min_bar_h));
    metrics->sign_gap = byte_of(form_more(body / sign_den, min_gap));
    metrics->gap = byte_of(sdk_token(sdk_token_gap));
    metrics->line_body = byte_of(sdk_token(sdk_token_line_height_body));
    metrics->line_caption = byte_of(sdk_token(sdk_token_line_height_caption));
}

static bool has_earlier_main(SdkNode node, uint32_t limit, uint32_t serial) {
    for (uint32_t j = 0; serial != 0 && j < limit; j++) {
        if ((sdk_state(sdk_child(node, j)) & (form_serial_mask | form_entry_main_bit)) == (serial | form_entry_main_bit)) {
            return true;
        }
    }
    return false;
}

static uint32_t serial_of(SdkNode node, SdkNode child) {
    uint32_t len = sdk_text_length(child, form_calendar_entry_day);
    uint32_t serial = len == form_date_bytes ? form_serial_in(child, form_calendar_entry_day) : 0;
    if (len != 0 && serial == 0) {
        sdk_unshown(child);
        sdk_unshown(node);
    }
    return serial;
}

void form_entry_sync(SdkNode node, uint32_t shown, uint32_t days, bool wide) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t serial = serial_of(node, child);
        serial = serial >= shown && serial - shown < days ? serial : 0;
        bool is_main = serial != 0 && sdk_number(child, form_calendar_entry_main) != 0 && !has_earlier_main(node, i, serial);
        uint32_t next = serial | (is_main ? form_entry_main_bit : 0) | (wide && serial != 0 ? form_entry_wide_bit : 0);
        if (sdk_state(child) != next) {
            sdk_set_state(child, next);
        }
    }
}

uint32_t form_entry_day_count(SdkNode node, uint32_t serial) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        total += (sdk_state(sdk_child(node, i)) & form_serial_mask) == serial ? 1 : 0;
    }
    return total;
}

uint32_t form_entry_day_worst(SdkNode node, uint32_t serial, uint32_t *main_tone, bool *has_main) {
    uint32_t worst = sdk_tone_plain;
    if (has_main != 0) {
        *has_main = false;
    }
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if ((sdk_state(child) & form_serial_mask) != serial) {
            continue;
        }
        uint32_t tone = form_entry_tone(child);
        worst = worst == sdk_tone_plain ? sdk_tone_quiet : worst;
        worst = tone == sdk_tone_error ? sdk_tone_error : (tone == sdk_tone_warning && worst != sdk_tone_error ? sdk_tone_warning : worst);
        if (has_main != 0 && (sdk_state(child) & form_entry_main_bit) != 0) {
            *main_tone = tone;
            *has_main = true;
        }
    }
    return worst;
}

static bool alerts(SdkNode entry) {
    uint32_t tone = form_entry_tone(entry);
    return tone == sdk_tone_error || tone == sdk_tone_warning;
}

uint32_t form_entry_sign_width(SdkNode child, const FormEntriesMetrics *metrics) {
    if ((sdk_state(child) & form_entry_main_bit) != 0) {
        return metrics->bar_width + (alerts(child) ? (uint32_t)metrics->sign_gap + metrics->sign : 0);
    }
    return form_entry_icon(child) < form_icon_count ? metrics->sign : metrics->dot;
}

uint32_t form_entry_wide_shift(SdkNode entry, const FormEntriesMetrics *metrics) {
    uint32_t sign = (sdk_state(entry) & form_entry_main_bit) != 0 ? form_entry_sign_width(entry, metrics) : metrics->sign;
    return sign + metrics->sign_gap;
}

static uint32_t rank_of(SdkNode entry) {
    if ((sdk_state(entry) & form_entry_main_bit) != 0) {
        return 0;
    }
    uint32_t tone = form_entry_tone(entry);
    return tone == sdk_tone_error ? rank_error : (tone == sdk_tone_warning ? rank_warning : rank_other);
}

static int32_t compare_time(SdkNode first, SdkNode second, uint32_t first_idx, uint32_t second_idx) {
    bool has_a = sdk_text_length(first, form_calendar_entry_time) > 0;
    bool has_b = sdk_text_length(second, form_calendar_entry_time) > 0;
    if (has_a != has_b) {
        return has_a ? -1 : 1;
    }
    for (uint32_t i = 0;; i++) {
        uint32_t byte_a = sdk_text_byte(first, form_calendar_entry_time, i);
        uint32_t byte_b = sdk_text_byte(second, form_calendar_entry_time, i);
        if (byte_a != byte_b) {
            return byte_a < byte_b ? -1 : 1;
        }
        if (byte_a == sdk_byte_end) {
            return first_idx < second_idx ? -1 : 1;
        }
    }
}

static int32_t compare_entries(SdkNode node, uint32_t first_idx, uint32_t second_idx, bool by_time) {
    if (first_idx == second_idx) {
        return 0;
    }
    SdkNode first = sdk_child(node, first_idx);
    SdkNode second = sdk_child(node, second_idx);
    if (!by_time) {
        uint32_t rank_a = rank_of(first);
        uint32_t rank_b = rank_of(second);
        return rank_a != rank_b ? (rank_a < rank_b ? -1 : 1) : (first_idx < second_idx ? -1 : 1);
    }
    bool main_a = (sdk_state(first) & form_entry_main_bit) != 0;
    bool main_b = (sdk_state(second) & form_entry_main_bit) != 0;
    return main_a != main_b ? (main_a ? -1 : 1) : compare_time(first, second, first_idx, second_idx);
}

uint32_t form_entry_next(SdkNode node, uint32_t serial, uint32_t previous, bool by_time) {
    uint32_t best = sdk_node_none;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if ((sdk_state(sdk_child(node, i)) & form_serial_mask) != serial) {
            continue;
        }
        bool after = previous == sdk_node_none || compare_entries(node, i, previous, by_time) > 0;
        if (after && (best == sdk_node_none || compare_entries(node, i, best, by_time) < 0)) {
            best = i;
        }
    }
    return best;
}

static bool same_state(SdkNode first, SdkNode second) {
    uint32_t len_a = sdk_text_length(first, form_calendar_entry_state);
    if (len_a != sdk_text_length(second, form_calendar_entry_state)) {
        return false;
    }
    if (len_a == 0) {
        return form_entry_tone(first) == form_entry_tone(second);
    }
    for (uint32_t i = 0; i < len_a; i++) {
        if (sdk_text_byte(first, form_calendar_entry_state, i) != sdk_text_byte(second, form_calendar_entry_state, i)) {
            return false;
        }
    }
    return true;
}

static uint32_t alert_hits(SdkNode node, uint32_t serial, uint32_t target, uint32_t want_tone) {
    SdkNode chosen = sdk_child(node, target);
    uint32_t hits = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t tone = form_entry_tone(child);
        bool alert = (sdk_state(child) & (form_serial_mask | form_entry_main_bit)) == serial && alerts(child);
        if (!alert || !same_state(child, chosen)) {
            continue;
        }
        if (tone > want_tone || (tone == want_tone && i < target)) {
            return 0;
        }
        hits++;
    }
    return hits;
}

static void put_state(SdkNode entry) {
    if (sdk_text_length(entry, form_calendar_entry_state) > 0) {
        form_scratch_text(entry, form_calendar_entry_state);
    } else {
        form_entry_put_alert(form_entry_tone(entry) == sdk_tone_error);
    }
}

void form_entry_put_trouble(SdkNode entry) {
    if (alerts(entry)) {
        form_entry_put_comma();
        put_state(entry);
    }
}

static void put_alert_row(SdkNode child, uint32_t hits) {
    form_entry_put_comma();
    form_entry_put_decimal(hits);
    (void)sdk_scratch_put(' ');
    put_state(child);
}

uint32_t form_entry_append_alerts(SdkNode node, uint32_t serial, uint32_t want_tone) {
    uint32_t accounted = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        bool match = (sdk_state(child) & (form_serial_mask | form_entry_main_bit)) == serial && form_entry_tone(child) == want_tone;
        uint32_t hits = match ? alert_hits(node, serial, i, want_tone) : 0;
        if (hits > 0) {
            accounted += hits;
            put_alert_row(child, hits);
        }
    }
    return accounted;
}

static void emit_one_a11y(SdkNode child) {
    sdk_scratch_clear();
    if (sdk_text_length(child, form_calendar_entry_time) > 0) {
        form_scratch_text(child, form_calendar_entry_time);
        form_entry_put_comma();
    }
    form_scratch_text(child, form_calendar_entry_text);
    if (alerts(child) || sdk_text_length(child, form_calendar_entry_state) > 0) {
        form_entry_put_comma();
        put_state(child);
    }
    sdk_a11y(child, sdk_acts(child, form_calendar_entry_action, 0) != 0 ? sdk_role_button : sdk_role_text, sdk_ref_scratch);
}

void form_entry_emit_a11y(SdkNode node, uint32_t from, uint32_t end, bool wide) {
    for (uint32_t serial = from; serial < end; serial++) {
        uint32_t total = form_entry_day_count(node, serial);
        uint32_t limit = wide && total > max_shown ? keep_more : total;
        for (uint32_t i = 0, prev = sdk_node_none; i < limit; i++) {
            prev = form_entry_next(node, serial, prev, !wide);
            emit_one_a11y(sdk_child(node, prev));
        }
    }
}

void form_entry_hide_unplaced(SdkNode node, uint32_t from, uint32_t end, bool wide) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t serial = sdk_state(child) & form_serial_mask;
        bool kept = serial >= from && serial < end;
        if (kept && wide && form_entry_day_count(node, serial) > max_shown) {
            uint32_t first = form_entry_next(node, serial, sdk_node_none, false);
            kept = i == first || i == form_entry_next(node, serial, first, false);
        }
        if (!kept) {
            sdk_hide(child);
        }
    }
}

void form_entry_bar(SdkPoint point, uint32_t height, SdkSize bar, uint32_t colour) {
    uint32_t bar_h = sdk_height(bar);
    uint32_t radius = bar_h * form_halves;
    uint32_t center_y = (sdk_top(point) + form_centered(height, bar_h)) * quarters + radius;
    uint32_t start_x = sdk_left(point) * quarters + radius;
    uint32_t end_x = (sdk_left(point) + sdk_width(bar)) * quarters - radius;
    uint32_t first = sdk_path_point(sdk_point(start_x, center_y));
    (void)sdk_path_point(sdk_point(end_x > start_x ? end_x : start_x + 1, center_y));
    sdk_stroke(first, form_halves, colour, (bar_h * quarters) | (uint32_t)sdk_cap_round << sdk_pen_cap_shift);
}

static bool draw_icon(SdkNode entry, SdkPoint point, uint32_t height, uint32_t side) {
    uint32_t icon = form_entry_icon(entry);
    if (icon < form_icon_count) {
        SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + form_centered(height, side));
        sdk_icon(corner, sdk_size(side, side), icon, sdk_style_body | form_entry_tone(entry) << sdk_text_tone_shift);
    }
    return icon < form_icon_count;
}

void form_entry_sign(SdkNode entry, SdkPoint point, uint32_t height, const FormEntriesMetrics *metrics) {
    uint32_t tone = form_entry_tone(entry);
    if ((sdk_state(entry) & form_entry_main_bit) != 0) {
        form_entry_bar(point, height, sdk_size(metrics->bar_width, metrics->bar_height), form_entry_tone_colour(tone));
        if (alerts(entry)) {
            (void)draw_icon(entry, sdk_point(sdk_left(point) + metrics->bar_width + metrics->sign_gap, sdk_top(point)), height, metrics->sign);
        }
    } else if (!draw_icon(entry, point, height, metrics->sign)) {
        form_entry_bar(point, height, sdk_size(metrics->dot, metrics->dot), form_entry_tone_colour(tone == sdk_tone_plain ? sdk_tone_quiet : tone));
    }
}

static uint32_t state_style(SdkNode entry) {
    uint32_t tone = form_entry_tone(entry);
    return sdk_style_caption | (tone == sdk_tone_plain ? sdk_tone_quiet : tone) << sdk_text_tone_shift;
}

static uint32_t state_room_of(SdkNode entry, const FormEntriesMetrics *metrics) {
    uint32_t icon = form_entry_icon(entry) < form_icon_count ? metrics->sign : 0;
    if (sdk_text_length(entry, form_calendar_entry_state) == 0) {
        return icon;
    }
    return icon + (icon > 0 ? metrics->sign_gap : 0) + sdk_width(sdk_text_size(entry, form_calendar_entry_state, state_style(entry), 0));
}

static uint32_t text_height(SdkNode entry, const NarrowRow *row, uint32_t line) {
    uint32_t style = sdk_style_body | ((sdk_state(entry) & form_entry_main_bit) != 0 ? sdk_text_strong : 0);
    uint32_t whole = sdk_height(sdk_text_size(entry, form_calendar_entry_text, style, row->text_room));
    return form_more(row->stacked ? whole : form_less(whole, line * max_lines), line);
}

static bool time_cut(SdkNode entry, const FormEntriesMetrics *metrics) {
    bool has_time = sdk_text_length(entry, form_calendar_entry_time) > 0;
    return has_time && sdk_width(sdk_text_size(entry, form_calendar_entry_time, sdk_style_caption, 0)) > metrics->time_column;
}

static void measure_narrow(SdkNode entry, uint32_t width, NarrowRow *row, const FormEntriesMetrics *metrics) {
    uint32_t inner = form_entries_inner(width, metrics->gap);
    row->time_room = metrics->time_column > 0 ? (uint32_t)metrics->time_column + metrics->gap : 0;
    row->state_room = form_less(state_room_of(entry, metrics), inner > row->time_room ? inner - row->time_room : 0);
    uint32_t taken = row->time_room + row->state_room + (row->state_room > 0 ? metrics->gap : 0);
    row->text_room = inner > taken ? inner - taken : 0;
    bool crowded = row->text_room < (uint32_t)metrics->body * stacked_factor && (row->time_room > 0 || row->state_room > 0);
    row->stacked = crowded || time_cut(entry, metrics);
    row->text_room = row->stacked ? inner : row->text_room;
    row->text_h = text_height(entry, row, metrics->line_body);
    row->content_h = row->text_h + (row->stacked ? (uint32_t)metrics->line_caption + metrics->sign_gap : 0);
}

uint32_t form_entry_row_height(SdkNode entry, uint32_t width, const FormEntriesMetrics *metrics) {
    NarrowRow row;
    measure_narrow(entry, width, &row, metrics);
    uint32_t height = row.content_h + (metrics->gap / form_halves) * form_halves;
    return sdk_acts(entry, form_calendar_entry_action, 0) != 0 ? form_more(height, sdk_token(sdk_token_control_height)) : height;
}

SdkSize form_entry_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return 0;
}

static void paint_interaction(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_acts(node, form_calendar_entry_action, 0) == 0) {
        return;
    }
    sdk_hover_takes(node, 1);
    sdk_focus(node, point, size);
    uint32_t states = form_states(node);
    if (states != 0) {
        sdk_rect(point, size, sdk_box_button_borderless | states << sdk_variant_shift);
    }
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
}

static void paint_wide_text(SdkNode node, SdkPoint point, SdkSize size, const FormEntriesMetrics *metrics) {
    bool is_main = (sdk_state(node) & form_entry_main_bit) != 0;
    uint32_t line_step = form_entries_line(metrics);
    form_entry_sign(node, point, line_step, metrics);
    uint32_t shift = form_entry_wide_shift(node, metrics);
    uint32_t room = sdk_width(size) > shift ? sdk_width(size) - shift : 0;
    uint32_t tone = (sdk_state(node) & form_entry_chosen_bit) != 0 ? sdk_tone_plain : form_entry_tone(node);
    uint32_t base = sdk_style_caption | tone << sdk_text_tone_shift;
    uint32_t lines = sdk_height(size) / line_step;
    if (lines > 1) {
        sdk_place(node, point, sdk_size(sdk_width(size), lines * metrics->line_caption));
    }
    if (sdk_height(size) <= line_step) {
        base |= sdk_text_one_line;
    }
    SdkPoint where = sdk_point(sdk_left(point) + shift, sdk_top(point) + form_centered(line_step, metrics->line_caption));
    sdk_text_draw_width(node, form_calendar_entry_text, where, base | (is_main ? sdk_text_strong : 0) | room << sdk_text_width_shift);
    if (lines > 1) {
        sdk_place(node, point, size);
    }
}

static void paint_state_meta(SdkNode node, SdkPoint right_point, uint32_t room, const FormEntriesMetrics *metrics) {
    uint32_t icon = draw_icon(node, right_point, metrics->line_caption, metrics->sign) ? (uint32_t)metrics->sign + metrics->sign_gap : 0;
    if (room > icon) {
        sdk_text_draw_width(node, form_calendar_entry_state, sdk_point(sdk_left(right_point) + icon, sdk_top(right_point)),
                            state_style(node) | sdk_text_one_line | (room - icon) << sdk_text_width_shift);
    }
}

static uint32_t time_width(const NarrowRow *row, SdkSize size, const FormEntriesMetrics *metrics) {
    uint32_t taken = metrics->gap * form_halves + row->state_room + (row->state_room > 0 ? metrics->gap : 0);
    return row->stacked && sdk_width(size) > taken + metrics->time_column ? sdk_width(size) - taken : metrics->time_column;
}

static void paint_narrow_text(SdkNode node, SdkPoint point, SdkSize size, FormEntriesMetrics *metrics) {
    metrics->time_column = (sdk_state(node) >> form_entry_time_shift) & UINT16_MAX;
    NarrowRow row;
    measure_narrow(node, sdk_width(size), &row, metrics);
    uint32_t top = sdk_top(point) + form_centered(sdk_height(size), row.content_h), left = sdk_left(point) + metrics->gap;
    uint32_t meta_top = top + (row.stacked ? 0 : form_centered(metrics->line_body, metrics->line_caption));
    if (sdk_text_length(node, form_calendar_entry_time) > 0) {
        uint32_t room = time_width(&row, size, metrics) << sdk_text_width_shift;
        sdk_text_draw_width(node, form_calendar_entry_time, sdk_point(left, meta_top),
                            sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift | sdk_text_one_line | room);
    }
    if (row.state_room > 0) {
        paint_state_meta(node, sdk_point(sdk_left(point) + sdk_width(size) - metrics->gap - row.state_room, meta_top), row.state_room, metrics);
    }
    SdkPoint text_at = sdk_point(left + (row.stacked ? 0 : row.time_room), top + (row.stacked ? metrics->line_caption + metrics->sign_gap : 0));
    uint32_t text_style = sdk_style_body | ((sdk_state(node) & form_entry_main_bit) != 0 ? sdk_text_strong : 0) | row.text_room << sdk_text_width_shift;
    sdk_text_draw_width(node, form_calendar_entry_text, text_at, text_style);
}

void form_entry_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t state = sdk_state(node);
    if ((state & form_serial_mask) == 0) {
        return;
    }
    FormEntriesMetrics metrics;
    form_entry_metrics(&metrics);
    paint_interaction(node, point, size);
    if ((state & form_entry_wide_bit) != 0) {
        paint_wide_text(node, point, size, &metrics);
    } else {
        paint_narrow_text(node, point, size, &metrics);
    }
}

uint32_t form_entry_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (sdk_acts(node, form_calendar_entry_action, 0) == 0) {
        return 0;
    }
    if (form_activates(kind, argument)) {
        (void)sdk_action(node, form_calendar_entry_action);
        return 1;
    }
    return form_held(kind);
}
