#include "parts.h"

enum {
    speech_base = 10,
    speech_digits = 20,
    utf8_cont_mask = 0xC0u,
    utf8_cont_tag = 0x80u
};

static uint32_t utf8_slot_end(SdkNode node, uint32_t slot, uint32_t limit) {
    uint32_t end = limit;
    while (end > 0 && (sdk_text_byte(node, slot, end) & utf8_cont_mask) == utf8_cont_tag) {
        end--;
    }
    return end;
}

void table_speak_bytes(const char *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (sdk_scratch_put((uint8_t)text[i]) == 0) {
            return;
        }
    }
}

void table_speak_fit(const uint8_t *bytes, uint32_t length, uint32_t *room) {
    if (length > *room) {
        *room = 0;
        return;
    }
    table_speak_bytes((const char *)bytes, length);
    *room -= length;
}

void table_speak_slot(SdkNode node, uint32_t slot, uint32_t *room) {
    uint32_t length = sdk_text_copy(node, slot, 0);
    if (length <= *room) {
        *room -= length;
    } else {
        length = *room == table_text_cap ? utf8_slot_end(node, slot, *room) : 0;
        *room = 0;
    }
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(sdk_text_byte(node, slot, i));
    }
}

void table_speak_number(uint64_t value) {
    uint8_t text[speech_digits];
    uint32_t start = speech_digits;
    uint32_t room = table_text_cap;
    do {
        start--;
        text[start] = ('0' + value % speech_base) & UINT8_MAX;
        value /= speech_base;
    } while (value > 0);
    table_speak_fit(text + start, speech_digits - start, &room);
}

static const char word_no_filter_rows[] = "No rows for this filter";
static const char word_hidden_start[] = "Hidden by the filter: ";
static const char word_hidden_end[] = " chosen";
static const char word_join[] = ", ";
static const char word_stuck[] = "More than 256 rows: not sorted or filtered";
_Static_assert(table_sort_cap == 256, "word_stuck names table_sort_cap");
enum {
    no_rows_length = 7
};

bool table_grid_empty(SdkNode grid) {
    return table_row_count(grid) == 0 && sdk_list_known(grid, table_data_grid_rows) == 1;
}

bool table_filter_empty(SdkNode grid) {
    bool no_own = sdk_list_count(grid, table_data_grid_rows) > 0 || sdk_text_length(grid, table_data_grid_empty_text) == 0;
    return table_grid_empty(grid) && no_own && table_filtered(grid);
}

uint32_t table_text_room(uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    return width > padding * table_halves ? width - padding * table_halves : 0;
}

void table_speak_empty(bool use_filter) {
    sdk_scratch_clear();
    table_speak_bytes(word_no_filter_rows, use_filter ? sizeof word_no_filter_rows - 1 : no_rows_length);
}

static void speak_hidden(uint32_t hidden) {
    table_speak_bytes(word_hidden_start, sizeof word_hidden_start - 1);
    table_speak_number(hidden);
    table_speak_bytes(word_hidden_end, sizeof word_hidden_end - 1);
}

uint32_t table_wrapped_height(SdkNode grid, uint32_t width, uint32_t style, uint32_t line) {
    uint32_t height = sdk_height(sdk_text_size(grid, sdk_ref_scratch, style, table_text_room(width)));
    uint32_t head = table_row_height();
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t pad = table_more(head > line ? head - line : 0, thin * table_halves);
    return table_more(head, height + pad);
}

static bool speak_note(SdkNode grid) {
    sdk_scratch_clear();
    if (table_noted(grid)) {
        table_speak_bytes(word_stuck, sizeof word_stuck - 1);
        return true;
    }
    uint32_t hidden = table_hidden_chosen(grid);
    if (hidden == 0) {
        return false;
    }
    speak_hidden(hidden);
    return true;
}

static uint32_t caption_height(SdkNode grid, uint32_t width) {
    return table_wrapped_height(grid, width, sdk_style_caption, sdk_token(sdk_token_line_height_caption));
}

uint32_t table_note_height(SdkNode grid, uint32_t width) {
    return speak_note(grid) ? caption_height(grid, width) : 0;
}

uint32_t table_hidden_height(SdkNode grid, uint32_t width, uint32_t hidden) {
    if (hidden == 0) {
        return 0;
    }
    sdk_scratch_clear();
    speak_hidden(hidden);
    return caption_height(grid, width);
}

uint32_t table_empty_height(SdkNode grid, uint32_t width) {
    if (!table_filter_empty(grid)) {
        return 0;
    }
    table_speak_empty(true);
    return table_wrapped_height(grid, width, sdk_style_body, sdk_token(sdk_token_line_height_body));
}

void table_draw_note(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t room = table_text_room(sdk_width(size));
    SdkPoint line = sdk_point(sdk_left(point), sdk_top(point) + table_rows_height(grid, size));
    uint32_t height = table_note_height(grid, sdk_width(size));
    uint32_t text_h = sdk_height(sdk_text_size(grid, sdk_ref_scratch, sdk_style_caption, room));
    sdk_rect(line, sdk_size(sdk_width(size), sdk_token(sdk_token_divider_thickness)), sdk_box_divider);
    sdk_text_draw_width(grid, sdk_ref_scratch, sdk_point(sdk_left(line) + padding, sdk_top(line) + table_centered(height, text_h)),
                        sdk_style_caption | room << sdk_text_width_shift);
}

void table_paint_hidden_note(SdkNode grid, SdkPoint point, SdkSize size, uint32_t hidden) {
    table_draw_note(grid, point, size);
    if (table_grid_empty(grid)) {
        table_speak_empty(true);
        table_speak_bytes(word_join, sizeof word_join - 1);
        speak_hidden(hidden);
    }
    sdk_a11y_description(grid, sdk_ref_scratch);
}
