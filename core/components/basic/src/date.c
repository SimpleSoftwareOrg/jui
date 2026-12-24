#include <string.h>

#include "parts.h"

enum {
    date_text_cap = 40,
    date_day_length = 10,
    date_year_digits = 4,
    date_pair = 2,
    date_month_at = 5,
    date_dotted_month_at = 3,
    date_dotted_year_at = 6,
    date_day_at = 8,
    date_months = 12,
    date_february = 2,
    date_february_days = 28,
    date_short_month = 30,
    date_long_from_august = 3,
    date_leap = 4,
    date_century = 100,
    date_era = 400,
    date_hour_limit = 24,
    date_minute_limit = 60,
    date_ten = 10,
    date_clock_minutes = 3
};

typedef struct {
    uint32_t length;
    uint8_t bytes[date_text_cap];
} DateText;

static const char *const date_day = "YYYY-MM-DD";
static const char *const date_clock = "HH:MM";
static const char *const date_moment = "YYYY-MM-DDTHH:MM";
static const char *const date_moment_shown = "YYYY-MM-DD HH:MM";

const char *basic_date_format(SdkNode node) {
    bool date = sdk_number(node, jui_basic_date_enable_date) != 0;
    bool time = sdk_number(node, jui_basic_date_enable_time) != 0;
    if (date && time) {
        return date_moment;
    }
    if (date) {
        return date_day;
    }
    return time ? date_clock : 0;
}

uint32_t basic_date_keyboard(SdkNode node) {
    const char *format = basic_date_format(node);
    if (format == date_day) {
        return sdk_editor_date;
    }
    return format == date_clock ? sdk_editor_time : 0;
}

static uint32_t length_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static void read_text(SdkNode node, uint32_t slot, DateText *text) {
    SdkTextSpan span = {text->bytes, sizeof text->bytes, 0};
    text->length = sdk_text_copy(node, slot, &span);
    while (text->length > 0 && text->length <= sizeof text->bytes && text->bytes[text->length - 1] == ' ') {
        text->length--;
    }
    if (text->length > date_day_length && text->bytes[date_day_length] == ' ') {
        text->bytes[date_day_length] = 'T';
    }
}

static bool digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static uint32_t held(const DateText *text, const char *format, uint32_t length) {
    uint32_t i = 0;
    for (; i < length && i < text->length; i++) {
        bool number = format[i] == 'Y' || format[i] == 'M' || format[i] == 'D' || format[i] == 'H';
        if (number ? !digit(text->bytes[i]) : text->bytes[i] != (uint8_t)format[i]) {
            break;
        }
    }
    return i;
}

static uint32_t number_at(const DateText *text, uint32_t first, uint32_t digits) {
    uint32_t value = 0;
    for (uint32_t i = first; i < first + digits; i++) {
        value = value * date_ten + (uint32_t)(text->bytes[i] - '0');
    }
    return value;
}

static bool real_day(const DateText *text) {
    uint32_t year = number_at(text, 0, date_year_digits);
    uint32_t month = number_at(text, date_month_at, date_pair);
    uint32_t day = number_at(text, date_day_at, date_pair);
    bool leap = year % date_leap == 0 && (year % date_century != 0 || year % date_era == 0);
    uint32_t days = date_short_month + ((month ^ (month >> date_long_from_august)) & 1);
    days = month == date_february ? date_february_days + (leap ? 1 : 0) : days;
    return month > 0 && month <= date_months && day > 0 && day <= days;
}

static bool real_clock(const DateText *text, uint32_t first) {
    return number_at(text, first, date_pair) < date_hour_limit && number_at(text, first + date_clock_minutes, date_pair) < date_minute_limit;
}

static bool zone_tail(const DateText *text, uint32_t place) {
    if (place < text->length && text->bytes[place] != ':' && text->bytes[place] != 'Z' && text->bytes[place] != '+' && text->bytes[place] != '-') {
        return false;
    }
    while (place < text->length && (digit(text->bytes[place]) || strchr(":.Z+-", text->bytes[place]) != 0)) {
        place++;
    }
    return place == text->length;
}

static bool well_formed(const DateText *text, const char *format) {
    uint32_t length = length_of(format);
    if (text->length > sizeof text->bytes || held(text, format, length) != length) {
        return false;
    }
    return format == date_day ? text->length == length : zone_tail(text, length);
}

static bool exists(const DateText *text, const char *format) {
    if (format != date_clock && !real_day(text)) {
        return false;
    }
    return format == date_day || real_clock(text, format == date_clock ? 0 : date_day_length + 1);
}

static uint32_t bound_length(SdkNode node, uint32_t slot, const char *format, DateText *bound) {
    read_text(node, slot, bound);
    uint32_t length = format == date_moment && bound->length == date_day_length ? date_day_length : length_of(format);
    return held(bound, format, length) == length ? length : 0;
}

static bool outside_bounds(SdkNode node, const DateText *value, const char *format) {
    DateText bound;
    uint32_t low = bound_length(node, jui_basic_date_min, format, &bound);
    bool outside = low > 0 && memcmp(value->bytes, bound.bytes, low) < 0;
    uint32_t high = bound_length(node, jui_basic_date_max, format, &bound);
    return outside || (high > 0 && memcmp(value->bytes, bound.bytes, high) > 0);
}

uint32_t basic_date_fault(SdkNode node) {
    const char *format = basic_date_format(node);
    DateText value;
    if (format == 0) {
        return basic_date_fine;
    }
    read_text(node, jui_basic_date_value, &value);
    if (value.length == 0) {
        return basic_date_fine;
    }
    if (!well_formed(&value, format)) {
        return basic_date_unshaped;
    }
    if (!exists(&value, format)) {
        return basic_date_unreal;
    }
    return outside_bounds(node, &value, format) ? basic_date_outside : basic_date_fine;
}

bool basic_date_judged(SdkNode node) {
    const char *format = basic_date_format(node);
    return format != 0 && (sdk_quiet(node, jui_basic_date_value) == 0 || sdk_text_length(node, jui_basic_date_value) >= length_of(format));
}

void basic_put_text(const char *text) {
    for (uint32_t i = 0; text[i] != '\0'; i++) {
        sdk_scratch_put((uint8_t)text[i]);
    }
}

static uint32_t shown(uint32_t byte) {
    return byte == 'T' ? ' ' : byte;
}

static bool put_bound(SdkNode node, uint32_t slot, const char *format, const char *before) {
    DateText bound;
    uint32_t length = bound_length(node, slot, format, &bound);
    if (length > 0) {
        basic_put_text(before);
    }
    for (uint32_t i = 0; i < length; i++) {
        sdk_scratch_put(shown(bound.bytes[i]));
    }
    return length > 0;
}

static void put_range(SdkNode node, const char *format) {
    bool low = put_bound(node, jui_basic_date_min, format, "From ");
    put_bound(node, jui_basic_date_max, format, low ? " to " : "Up to ");
}

static const char *example_of(const char *format) {
    if (format == date_day) {
        return "2026-12-31";
    }
    return format == date_clock ? "14:30" : "2026-12-31 14:30";
}

static bool undotted(const DateText *typed, DateText *taken) {
    static const char dotted[] = "DD.MM.YYYY";
    if (typed->length != date_day_length || held(typed, dotted, date_day_length) != date_day_length) {
        return false;
    }
    taken->length = date_day_length;
    memcpy(taken->bytes, typed->bytes + date_dotted_year_at, date_year_digits);
    memcpy(taken->bytes + date_month_at, typed->bytes + date_dotted_month_at, date_pair);
    memcpy(taken->bytes + date_day_at, typed->bytes, date_pair);
    taken->bytes[date_month_at - 1] = '-';
    taken->bytes[date_day_at - 1] = '-';
    return real_day(taken);
}

static bool respelled(SdkNode node, const DateText *typed, const char *format) {
    uint32_t slot = jui_basic_date_value;
    bool spaced = sdk_text_byte(node, slot, date_day_length) == ' ' || sdk_text_length(node, slot) != typed->length;
    return format != 0 && spaced && well_formed(typed, format);
}

static void write_value(SdkNode node, const DateText *taken) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < taken->length; i++) {
        sdk_scratch_put(taken->bytes[i]);
    }
    sdk_write_text(node, jui_basic_date_value, sdk_ref_scratch);
}

void basic_date_from_typed(SdkNode node) {
    DateText typed;
    DateText taken;
    read_text(node, jui_basic_date_value, &typed);
    const char *format = basic_date_format(node);
    if (format == date_day && undotted(&typed, &taken)) {
        sdk_history_step(node);
        write_value(node, &taken);
    } else if (respelled(node, &typed, format)) {
        write_value(node, &typed);
    }
}

static const char *unreal_of(const char *format) {
    if (format == date_day) {
        return "No such day";
    }
    return format == date_clock ? "No such time" : "No such day or time";
}

bool basic_date_note(SdkNode node, uint32_t fault) {
    const char *format = basic_date_format(node);
    sdk_scratch_clear();
    if (format == 0) {
        return false;
    }
    if (fault == basic_date_fine) {
        basic_put_text(format == date_moment ? date_moment_shown : format);
    } else if (fault == basic_date_outside) {
        put_range(node, format);
    } else if (fault == basic_date_unreal) {
        basic_put_text(unreal_of(format));
    } else {
        basic_put_text("Write it as ");
        basic_put_text(example_of(format));
    }
    return true;
}

bool basic_date_worded(SdkNode node) {
    uint32_t fault = basic_date_fault(node);
    if (basic_date_format(node) != date_moment || (fault != basic_date_fine && fault != basic_date_outside)) {
        return false;
    }
    sdk_scratch_clear();
    uint32_t count = 0;
    for (uint32_t byte = sdk_text_byte(node, jui_basic_date_value, 0); byte != sdk_byte_end; byte = sdk_text_byte(node, jui_basic_date_value, count)) {
        sdk_scratch_put(shown(byte));
        count++;
    }
    return count > 0;
}
