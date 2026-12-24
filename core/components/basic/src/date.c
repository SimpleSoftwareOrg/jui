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

static uint32_t shown(uint8_t byte) {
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

static bool lettered(char mark) {
    return mark == 'Y' || mark == 'M' || mark == 'D' || mark == 'H';
}

static uint32_t run_of(const char *format) {
    uint32_t length = 1;
    while (format[length] == format[0]) {
        length++;
    }
    return length;
}

static bool take_number(const DateText *typed, uint32_t *place, DateText *taken, uint32_t least, uint32_t width) {
    uint32_t count = 0;
    while (count < width && *place + count < typed->length && digit(typed->bytes[*place + count])) {
        count++;
    }
    if (count < least) {
        return false;
    }
    for (uint32_t i = count; i < width; i++) {
        taken->bytes[taken->length++] = '0';
    }
    memcpy(taken->bytes + taken->length, typed->bytes + *place, count);
    taken->length += count;
    *place += count;
    return true;
}

static bool take_mark(const DateText *typed, uint32_t *place, DateText *taken, char mark) {
    if (*place >= typed->length) {
        return false;
    }
    uint8_t byte = typed->bytes[*place];
    bool same = byte == (uint8_t)mark || (mark == 'T' && byte == ' ');
    taken->bytes[taken->length++] = (uint8_t)mark;
    (*place)++;
    return same;
}

static uint32_t trimmed(DateText *typed) {
    uint32_t place = 0;
    while (typed->length > 0 && typed->bytes[typed->length - 1] == ' ') {
        typed->length--;
    }
    while (place < typed->length && typed->bytes[place] == ' ') {
        place++;
    }
    return place;
}

static bool spelled(DateText typed, const char *format, DateText *taken) {
    uint32_t place = trimmed(&typed);
    uint32_t step = 1;
    bool fine = typed.length <= sizeof typed.bytes;
    taken->length = 0;
    for (uint32_t i = 0; fine && format[i] != '\0'; i += step) {
        step = lettered(format[i]) ? run_of(format + i) : 1;
        bool full = format[i] == 'Y' || (i > 0 && format[i - 1] == ':');
        fine = lettered(format[i]) ? take_number(&typed, &place, taken, full ? step : 1, step) : take_mark(&typed, &place, taken, format[i]);
    }
    return fine && place == typed.length && exists(taken, format);
}

static bool finished(const DateText *typed, const char *format) {
    if (format != date_day || typed->bytes[typed->length - 1] == ' ') {
        return true;
    }
    bool pair = typed->length > 1 && digit(typed->bytes[typed->length - 2]);
    return pair || typed->bytes[typed->length - 1] > '3';
}

static void rewrite(SdkNode node, const DateText *taken) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < taken->length; i++) {
        sdk_scratch_put(taken->bytes[i]);
    }
    sdk_history_step(node);
    sdk_write_text(node, jui_basic_date_value, sdk_ref_scratch);
    sdk_text_edit(node, jui_basic_date_value, sdk_edit_caret_to, taken->length);
}

void basic_date_take(SdkNode node, bool left) {
    const char *format = basic_date_format(node);
    DateText typed;
    DateText taken;
    read_text(node, jui_basic_date_value, &typed);
    if (format == 0 || typed.length == 0 || typed.length > sizeof typed.bytes) {
        return;
    }
    bool read = spelled(typed, format, &taken) || (format == date_day && undotted(&typed, &taken));
    bool same = taken.length == typed.length && memcmp(taken.bytes, typed.bytes, typed.length) == 0;
    if (read && !same && (left || finished(&typed, format))) {
        rewrite(node, &taken);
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
    DateText value;
    if (basic_date_format(node) != date_moment || basic_date_fault(node) != basic_date_fine) {
        return false;
    }
    read_text(node, jui_basic_date_value, &value);
    sdk_scratch_clear();
    for (uint32_t i = 0; i < value.length; i++) {
        sdk_scratch_put(shown(value.bytes[i]));
    }
    return value.length > 0;
}
