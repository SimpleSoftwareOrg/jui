#include <string.h>

#include "parts.h"

enum {
    date_year_digits = 4,
    date_pair = 2,
    date_month_at = 5,
    date_day_at = 8,
    date_months = 12,
    date_february = 2,
    date_february_days = 28,
    date_short_month = 30,
    date_long_from_august = 3,
    date_leap = 4,
    date_century = 100,
    date_leap_centuries = 16,
    date_ten = 10
};

const char basic_date_formats[] = "\0" "YYYY-MM-DD\0" "HH:MM\0" "YYYY-MM-DDTHH:MM";
const uint8_t basic_date_format_at[basic_date_shapes] = {0, 1, 12, 18};
const uint8_t basic_date_lengths[basic_date_shapes] = {0, sizeof "YYYY-MM-DD" - 1, sizeof "HH:MM" - 1, sizeof "YYYY-MM-DDTHH:MM" - 1};

static bool digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

uint32_t basic_date_read(SdkNode node, uint32_t slot, uint8_t *bytes) {
    SdkTextSpan span = {bytes, basic_date_text_cap, 0};
    uint32_t length = sdk_text_copy(node, slot, &span);
    if (length > basic_date_day_length && bytes[basic_date_day_length] == ' ') {
        bytes[basic_date_day_length] = 'T';
    }
    return length;
}

uint32_t basic_date_held(const uint8_t *bytes, uint32_t length, const char *format, uint32_t need) {
    uint32_t i = 0;
    for (; i < need && i < length; i++) {
        bool number = format[i] == 'Y' || format[i] == 'M' || format[i] == 'D' || format[i] == 'H';
        if (number ? !digit(bytes[i]) : bytes[i] != (uint8_t)format[i]) {
            break;
        }
    }
    return i;
}

uint32_t basic_date_number_at(const uint8_t *bytes, uint32_t first, uint32_t digits) {
    uint32_t value = 0;
    for (uint32_t i = first; i < first + digits; i++) {
        value = value * date_ten + (uint32_t)(bytes[i] - '0');
    }
    return value;
}

bool basic_date_real_day(const uint8_t *bytes) {
    uint32_t year = basic_date_number_at(bytes, 0, date_year_digits);
    uint32_t month = basic_date_number_at(bytes, date_month_at, date_pair);
    uint32_t day = basic_date_number_at(bytes, date_day_at, date_pair);
    bool leap = year % (year % date_century != 0 ? date_leap : date_leap_centuries) == 0;
    uint32_t days = date_short_month + ((month ^ (month >> date_long_from_august)) & 1);
    days = month == date_february ? date_february_days + (leap ? 1 : 0) : days;
    return month > 0 && month <= date_months && day > 0 && day <= days;
}

static bool zone_tail(const uint8_t *bytes, uint32_t length, uint32_t place) {
    if (place < length && bytes[place] != ':' && bytes[place] != 'Z' && bytes[place] != '+' && bytes[place] != '-') {
        return false;
    }
    while (place < length && (digit(bytes[place]) || strchr(":.Z+-", bytes[place]) != 0)) {
        place++;
    }
    return place == length;
}

__attribute__((minsize)) bool basic_date_well_formed(const uint8_t *bytes, uint32_t length, uint32_t shape) {
    uint32_t need = basic_date_lengths[shape];
    if (length > basic_date_text_cap || basic_date_held(bytes, length, basic_date_formats + basic_date_format_at[shape], need) != need) {
        return false;
    }
    return shape == basic_date_day ? length == need : zone_tail(bytes, length, need);
}

__attribute__((minsize)) uint32_t basic_date_bound(SdkNode node, uint32_t slot, uint32_t shape, uint8_t *bound) {
    uint32_t length = basic_date_read(node, slot, bound);
    uint32_t need = shape == basic_date_moment && length == basic_date_day_length ? basic_date_day_length : basic_date_lengths[shape];
    return basic_date_held(bound, length, basic_date_formats + basic_date_format_at[shape], need) == need ? need : 0;
}
