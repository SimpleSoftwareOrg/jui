#include "parts.h"

enum { max_shown = 3, keep_more = 2, wide_pad = 2, min_wide_line = 24, sample_day = 28, cramp_pad = 4, pill_pad = 2 };

uint32_t form_entries_line(const FormEntriesMetrics *metrics) {
    return form_more(form_more(metrics->line_caption, metrics->sign) + wide_pad, min_wide_line);
}

bool form_entries_cramped(uint32_t column) {
    return column < sdk_width(sdk_value_size(sample_day, 0, sdk_style_body)) + cramp_pad;
}

uint32_t form_entries_number(uint32_t column) {
    return sdk_height(sdk_value_size(sample_day, 0, form_entries_cramped(column) ? sdk_style_caption : sdk_style_body));
}

uint32_t form_entries_inner(uint32_t width, uint32_t gap) {
    return width > gap * form_halves ? width - gap * form_halves : 0;
}

static void draw_count_cell(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    bool has_main = false;
    uint32_t main_tone = sdk_tone_plain;
    uint32_t worst = form_entry_day_worst(node, cell->serial, &main_tone, &has_main);
    sdk_scratch_clear();
    form_entry_put_decimal(total);
    if (worst == sdk_tone_error || worst == sdk_tone_warning) {
        (void)sdk_scratch_put('!');
    }
    uint32_t tone = cell->box == sdk_box_selection ? sdk_tone_plain : worst;
    uint32_t style = sdk_style_caption | tone << sdk_text_tone_shift | sdk_text_one_line | sdk_text_uncut;
    uint32_t top = sdk_top(cell->point) + metrics->gap / form_halves + form_entries_number(metrics->column);
    uint32_t width = sdk_width(sdk_text_size(node, sdk_ref_scratch, style, 0));
    sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(sdk_left(cell->point) + form_centered(metrics->column, width), top), style);
    if (has_main) {
        uint32_t bar_w = form_less(metrics->bar_width, metrics->column > pill_pad ? metrics->column - pill_pad : metrics->column);
        form_entry_bar(sdk_point(sdk_left(cell->point) + form_centered(metrics->column, bar_w), top + metrics->line_caption),
                       metrics->bar_height, sdk_size(bar_w, metrics->bar_height), form_entry_tone_colour(main_tone));
    }
}

static void place_line(SdkNode entry, const FormDayCell *cell, SdkPoint point, SdkSize size) {
    uint32_t chosen = cell->box == sdk_box_selection ? form_entry_chosen_bit : 0;
    sdk_set_state(entry, (sdk_state(entry) & ~(uint32_t)form_entry_chosen_bit) | chosen);
    sdk_place(entry, point, size);
}

static uint32_t wide_entry_lines(SdkNode entry, uint32_t room, uint32_t free) {
    uint32_t style = sdk_style_caption | ((sdk_state(entry) & form_entry_main_bit) != 0 ? sdk_text_strong : 0);
    uint32_t line = sdk_height(sdk_text_size(entry, form_calendar_entry_text, style, 0));
    uint32_t whole = sdk_height(sdk_text_size(entry, form_calendar_entry_text, style, room));
    uint32_t lines = line > 0 ? (whole + line - 1) / line : free;
    return form_less(form_more(lines, 1), free);
}

static uint32_t wide_room(SdkNode entry, uint32_t inner, const FormEntriesMetrics *metrics) {
    uint32_t shift = form_entry_wide_shift(entry, metrics);
    return inner > shift ? inner - shift : 0;
}

static uint32_t place_wide_entries(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, uint32_t top) {
    uint32_t total = form_entry_day_count(node, cell->serial);
    uint32_t show = total > max_shown ? keep_more : total;
    uint32_t inner = form_entries_inner(metrics->column, metrics->gap);
    uint32_t line_step = form_entries_line(metrics);
    uint32_t left = sdk_left(cell->point) + metrics->gap;
    uint32_t spare = max_shown - show - (total > show ? 1 : 0);
    uint32_t cap = total == 1 ? max_shown : form_halves;
    for (uint32_t i = 0, prev = sdk_node_none; i < show; i++) {
        prev = form_entry_next(node, cell->serial, prev, false);
        SdkNode entry = sdk_child(node, prev);
        uint32_t lines = wide_entry_lines(entry, wide_room(entry, inner, metrics), form_less(cap, spare + 1));
        spare -= lines - 1;
        place_line(entry, cell, sdk_point(left, top), sdk_size(inner, lines * line_step));
        top += lines * line_step;
    }
    return top;
}

static void draw_wide_cell(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    uint32_t show = total > max_shown ? keep_more : total;
    uint32_t inner = form_entries_inner(metrics->column, metrics->gap);
    uint32_t line_step = form_entries_line(metrics);
    uint32_t left = sdk_left(cell->point) + metrics->gap;
    uint32_t top = sdk_top(cell->point) + metrics->gap / form_halves + form_entries_number(metrics->column) + metrics->sign_gap;
    top = place_wide_entries(node, cell, metrics, top);
    if (total > show) {
        sdk_scratch_clear();
        form_entry_put_more(total - show);
        uint32_t style = sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift | sdk_text_one_line;
        SdkPoint where = sdk_point(left, top + form_centered(line_step, metrics->line_caption));
        sdk_text_draw_width(node, sdk_ref_scratch, where, style | inner << sdk_text_width_shift);
    }
}

static uint32_t signs_width(SdkNode node, uint32_t serial, uint32_t show, const FormEntriesMetrics *metrics) {
    uint32_t width = 0;
    for (uint32_t i = 0, prev = sdk_node_none; i < show; i++) {
        prev = form_entry_next(node, serial, prev, false);
        width += (i > 0 ? metrics->sign_gap : 0) + form_entry_sign_width(sdk_child(node, prev), metrics);
    }
    return width;
}

static uint32_t rest_style(void) {
    return sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift | sdk_text_one_line | sdk_text_uncut;
}

static uint32_t rest_width(SdkNode node, uint32_t rest) {
    if (rest == 0) {
        return 0;
    }
    sdk_scratch_clear();
    (void)sdk_scratch_put('+');
    form_entry_put_decimal(rest);
    return sdk_width(sdk_text_size(node, sdk_ref_scratch, rest_style(), 0));
}

static uint32_t signs_shown(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    uint32_t show = total > max_shown ? keep_more : total;
    uint32_t width = metrics->column + 1;
    while (width > metrics->column && show > 1) {
        uint32_t rest = rest_width(node, total - show);
        width = signs_width(node, cell->serial, show, metrics) + (rest > 0 ? metrics->sign_gap + rest : 0);
        show -= width > metrics->column ? 1 : 0;
    }
    return show;
}

static void draw_sign_cell(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    uint32_t show = signs_shown(node, cell, total, metrics);
    uint32_t rest = rest_width(node, total - show);
    uint32_t width = signs_width(node, cell->serial, show, metrics) + (rest > 0 ? metrics->sign_gap + rest : 0);
    uint32_t left = sdk_left(cell->point) + form_centered(metrics->column, width);
    uint32_t top = sdk_top(cell->point) + metrics->gap / form_halves + form_entries_number(metrics->column) + metrics->sign_gap;
    uint32_t height = form_more(metrics->sign, metrics->line_caption);
    for (uint32_t i = 0, prev = sdk_node_none; i < show; i++) {
        prev = form_entry_next(node, cell->serial, prev, false);
        form_entry_sign(sdk_child(node, prev), sdk_point(left, top), height, metrics);
        left += form_entry_sign_width(sdk_child(node, prev), metrics) + metrics->sign_gap;
    }
    if (rest > 0) {
        sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(left, top + form_centered(height, metrics->line_caption)), rest_style());
    }
}

void form_entries_cell(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics) {
    uint32_t total = form_entry_day_count(node, cell->serial);
    if (total == 0) {
        return;
    }
    if (metrics->wide != 0) {
        draw_wide_cell(node, cell, total, metrics);
    } else if (metrics->counts != 0) {
        draw_count_cell(node, cell, total, metrics);
    } else {
        draw_sign_cell(node, cell, total, metrics);
    }
}
