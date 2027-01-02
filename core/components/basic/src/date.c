#include <string.h>

#include "parts.h"

enum {
    date_year_digits = 4,
    date_pair = 2,
    date_month_at = 5,
    date_dotted_month_at = 3,
    date_dotted_year_at = 6,
    date_day_at = 8,
    date_hour_limit = 24,
    date_minute_limit = 60,
    date_clock_minutes = 3
};

static const char examples[] = "\0" "2026-12-31\0" "14:30\0" "2026-12-31 14:30";
static const char unreals[] = "\0" "No such day\0" "No such time\0" "No such day or time";
static const uint8_t unreal_at[basic_date_shapes] = {0, 1, 13, 26};

uint32_t basic_date_keyboard(SdkNode node) {
    uint32_t shape = basic_date_shape(node);
    if (shape == basic_date_day) {
        return sdk_editor_date;
    }
    return shape == basic_date_clock ? sdk_editor_time : 0;
}

static bool real_clock(const uint8_t *bytes, uint32_t first) {
    return basic_date_number_at(bytes, first, date_pair) < date_hour_limit &&
           basic_date_number_at(bytes, first + date_clock_minutes, date_pair) < date_minute_limit;
}

static bool exists(const uint8_t *bytes, uint32_t shape) {
    if (shape != basic_date_clock && !basic_date_real_day(bytes)) {
        return false;
    }
    return shape == basic_date_day || real_clock(bytes, shape == basic_date_clock ? 0 : basic_date_day_length + 1);
}

static bool outside_bounds(SdkNode node, const uint8_t *bytes, uint32_t shape) {
    uint8_t bound[basic_date_text_cap];
    uint32_t low = basic_date_bound(node, jui_basic_date_min, shape, bound);
    bool outside = low > 0 && memcmp(bytes, bound, low) < 0;
    uint32_t high = basic_date_bound(node, jui_basic_date_max, shape, bound);
    return outside || (high > 0 && memcmp(bytes, bound, high) > 0);
}

uint32_t basic_date_fault(SdkNode node) {
    uint32_t shape = basic_date_shape(node);
    uint8_t bytes[basic_date_text_cap];
    if (shape == 0) {
        return basic_date_fine;
    }
    uint32_t length = basic_date_read(node, jui_basic_date_value, bytes);
    if (length == 0) {
        return basic_date_fine;
    }
    if (!basic_date_well_formed(bytes, length, shape)) {
        return basic_date_unshaped;
    }
    if (!exists(bytes, shape)) {
        return basic_date_unreal;
    }
    return outside_bounds(node, bytes, shape) ? basic_date_outside : basic_date_fine;
}

bool basic_date_judged(SdkNode node) {
    uint32_t shape = basic_date_shape(node);
    return shape != 0 && (sdk_quiet(node, jui_basic_date_value) == 0 || sdk_text_length(node, jui_basic_date_value) >= basic_date_lengths[shape]);
}

static uint32_t shown(uint32_t byte) {
    return byte == 'T' ? ' ' : byte;
}

static bool put_bound(SdkNode node, uint32_t slot, uint32_t shape, const char *before) {
    uint8_t bound[basic_date_text_cap];
    uint32_t length = basic_date_bound(node, slot, shape, bound);
    if (length > 0) {
        basic_put_text(before);
    }
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(shown(bound[i]));
    }
    return length > 0;
}

static void put_range(SdkNode node, uint32_t shape) {
    bool low = put_bound(node, jui_basic_date_min, shape, "From ");
    put_bound(node, jui_basic_date_max, shape, low ? " to " : "Up to ");
}

static bool undotted(const uint8_t *typed, uint32_t length, uint8_t *taken) {
    static const char dotted[] = "DD.MM.YYYY";
    if (length != basic_date_day_length || basic_date_held(typed, length, dotted, basic_date_day_length) != basic_date_day_length) {
        return false;
    }
    memcpy(taken, typed + date_dotted_year_at, date_year_digits);
    memcpy(taken + date_month_at, typed + date_dotted_month_at, date_pair);
    memcpy(taken + date_day_at, typed, date_pair);
    taken[date_month_at - 1] = '-';
    taken[date_day_at - 1] = '-';
    return basic_date_real_day(taken);
}

static uint32_t trim_blanks(const uint8_t *bytes, uint32_t length, uint32_t *start) {
    uint32_t first = 0;
    while (first < length && bytes[first] == ' ') {
        first++;
    }
    while (length > first && bytes[length - 1] == ' ') {
        length--;
    }
    *start = first;
    return length - first;
}

static bool spaced_moment(uint8_t *bytes, uint32_t length) {
    if (length > basic_date_day_length && bytes[basic_date_day_length] == ' ') {
        bytes[basic_date_day_length] = 'T';
        return true;
    }
    return false;
}

static void put_written(SdkNode node, const uint8_t *written, uint32_t length) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(written[i]);
    }
    sdk_write_text(node, jui_basic_date_value, sdk_ref_scratch);
}

void basic_date_from_typed(SdkNode node) {
    uint8_t typed[basic_date_text_cap], taken[basic_date_text_cap];
    SdkTextSpan span = {typed, basic_date_text_cap, 0};
    uint32_t full = sdk_text_copy(node, jui_basic_date_value, &span);
    uint32_t shape = basic_date_shape(node);
    if (shape == 0 || full > basic_date_text_cap) {
        return;
    }
    uint32_t start = 0;
    uint32_t length = trim_blanks(typed, full, &start);
    uint8_t *rest = typed + start;
    bool spaced = spaced_moment(rest, length);
    if (shape == basic_date_day && undotted(rest, length, taken)) {
        sdk_history_step(node);
        put_written(node, taken, length);
    } else if ((spaced || length != full) && basic_date_well_formed(rest, length, shape)) {
        put_written(node, rest, length);
    }
}

bool basic_date_note(SdkNode node, uint32_t fault) {
    uint32_t shape = basic_date_shape(node);
    sdk_scratch_clear();
    if (shape == 0) {
        return false;
    }
    if (fault == basic_date_fine) {
        for (uint32_t i = 0; i < basic_date_lengths[shape]; i++) {
            (void)sdk_scratch_put(shown((uint8_t)basic_date_formats[basic_date_format_at[shape] + i]));
        }
    } else if (fault == basic_date_outside) {
        put_range(node, shape);
    } else if (fault == basic_date_unreal) {
        basic_put_text(unreals + unreal_at[shape]);
    } else {
        basic_put_text("Write it as ");
        basic_put_text(examples + basic_date_format_at[shape]);
    }
    return true;
}

bool basic_date_worded(SdkNode node) {
    uint32_t fault = basic_date_fault(node);
    if (basic_date_shape(node) != basic_date_moment || fault == basic_date_unshaped || fault == basic_date_unreal) {
        return false;
    }
    sdk_scratch_clear();
    uint32_t count = 0;
    for (uint32_t byte = sdk_text_byte(node, jui_basic_date_value, 0); byte != sdk_byte_end; byte = sdk_text_byte(node, jui_basic_date_value, count)) {
        (void)sdk_scratch_put(shown(byte));
        count++;
    }
    return count > 0;
}
