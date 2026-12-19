#include "parts.h"

enum {
    decimal_base = 10,
    months = 12,
    february = 2,
    leap_every = 4,
    century = 100,
    era = 400,
    short_month = 30,
    long_month = 31,
    leap_february = 29,
    common_february = 28,
    march = 3,
    first_dash = 4,
    second_dash = 7,
    shift_days = 13,
    shift_scale = 5
};

static const uint8_t long_months[] = {1, 3, 5, 7, 8, 10, 12};

static bool leap(uint32_t year) {
    return (year % leap_every == 0 && year % century != 0) || year % era == 0;
}

uint32_t form_days_in_month(uint32_t year, uint32_t month) {
    if (month == february) {
        return leap(year) ? leap_february : common_february;
    }
    bool longer = false;
    for (uint32_t i = 0; i < sizeof long_months; i++) {
        longer = longer || long_months[i] == month;
    }
    return longer ? long_month : short_month;
}

uint32_t form_weekday(FormDate date) {
    uint32_t month = date.month < march ? date.month + months : date.month;
    uint32_t year = date.month < march ? date.year - 1 : date.year;
    uint32_t sum = date.day + shift_days * (month + 1) / shift_scale + year + year / leap_every - year / century + year / era;
    return (sum + form_week_days - form_halves) % form_week_days;
}

static bool number(const uint8_t *text, uint32_t from, uint32_t end, uint32_t *value) {
    *value = 0;
    for (uint32_t i = from; i < end; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        *value = *value * decimal_base + (uint32_t)(text[i] - '0');
    }
    return true;
}

bool form_date_parse(const uint8_t *text, uint32_t length, FormDate *date) {
    if (length != form_date_bytes || text[first_dash] != '-' || text[second_dash] != '-') {
        return false;
    }
    bool digits = number(text, 0, first_dash, &date->year) && number(text, first_dash + 1, second_dash, &date->month) &&
                  number(text, second_dash + 1, form_date_bytes, &date->day);
    return digits && date->month >= 1 && date->month <= months && date->day >= 1 && date->day <= form_days_in_month(date->year, date->month);
}

static const uint8_t decimal_digits[] = "0123456789";

static void digits_into(uint8_t *out, uint32_t from, uint32_t end, uint32_t value) {
    for (uint32_t place = end; place > from; place--) {
        out[place - 1] = decimal_digits[value % decimal_base];
        value /= decimal_base;
    }
}

uint32_t form_date_format(FormDate date, uint8_t *out) {
    digits_into(out, 0, first_dash, date.year);
    out[first_dash] = '-';
    digits_into(out, first_dash + 1, second_dash, date.month);
    out[second_dash] = '-';
    digits_into(out, second_dash + 1, form_date_bytes, date.day);
    return form_date_bytes;
}

static uint32_t folded(uint8_t byte) {
    return byte >= 'A' && byte <= 'Z' ? (uint32_t)byte - 'A' + 'a' : byte;
}

static bool starts_with(const uint8_t *text, uint32_t length, const uint8_t *query, uint32_t count) {
    bool same = count <= length;
    for (uint32_t i = 0; same && i < count; i++) {
        same = folded(text[i]) == folded(query[i]);
    }
    return same;
}

bool form_prefix_match(const uint8_t *text, uint32_t length, const uint8_t *query, uint32_t count) {
    bool found = count == 0;
    for (uint32_t i = 0; i < length && !found; i++) {
        bool word = i == 0 || text[i - 1] == ' ';
        found = word && starts_with(text + i, length - i, query, count);
    }
    return found;
}
