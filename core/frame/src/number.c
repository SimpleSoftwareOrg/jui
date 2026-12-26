#include "number.h"

#include <string.h>

#include "text/layout/layout.h"

enum {
    number_bytes = 64,
    group_digits = 3,
    hard_space = 0xA0,
    first_money = 0xA2,
    last_money = 0xA5,
    thin_space = 0x202F,
    first_currency = 0x20A0,
    last_currency = 0x20CF,
    minus_sign = 0x2212
};

typedef struct {
    uint32_t used;
    uint32_t start;
    uint32_t head;
    uint32_t run;
    uint32_t gap;
    uint32_t sign;
    uint32_t group;
} Reading;

static uint8_t number_text[number_bytes];

uint32_t number_sign(JuiBytes text, uint32_t *offset) {
    uint32_t point = text_decode_raw(text.bytes, text.length, offset);
    if ((point >= first_money && point <= last_money) || (point >= first_currency && point <= last_currency)) {
        return number_money;
    }
    if (point == hard_space || point == thin_space) {
        return number_space;
    }
    return point == minus_sign ? '-' : point;
}

static bool put(Reading *reading, uint32_t byte) {
    number_text[reading->used] = byte & UINT8_MAX;
    reading->used += 1;
    reading->gap = 0;
    return reading->used < number_bytes;
}

static bool grouped(const Reading *reading) {
    bool short_head = reading->head - 1 < group_digits && number_text[reading->start] != '0';
    return short_head && reading->run == group_digits && (reading->group == 0 || reading->group == reading->sign);
}

static bool joined(Reading *reading) {
    if (!grouped(reading)) {
        return false;
    }
    uint8_t *last = number_text + reading->used - group_digits;
    memmove(last - 1, last, group_digits);
    reading->used -= 1;
    reading->group = reading->sign;
    return true;
}

static bool separated(Reading *reading, uint32_t sign) {
    if (reading->sign == 0) {
        reading->head = reading->run;
    } else if (!joined(reading)) {
        return false;
    }
    reading->sign = sign;
    reading->run = 0;
    return put(reading, '.');
}

static bool counted(Reading *reading, uint32_t digit) {
    bool apart = reading->gap != 0 && reading->used > reading->start;
    if (apart && (reading->gap == number_money || !separated(reading, number_space))) {
        return false;
    }
    reading->run += 1;
    return put(reading, digit);
}

static bool taken(Reading *reading, uint32_t sign) {
    if (sign >= '0' && sign <= '9') {
        return counted(reading, sign);
    }
    if (sign == number_space || sign == number_money) {
        reading->gap = reading->gap == number_money ? number_money : sign;
        return true;
    }
    if (sign == '-') {
        reading->start = 1;
        return reading->used == 0 && put(reading, sign);
    }
    bool apart = reading->gap != 0 && reading->used > reading->start;
    return (sign == ',' || sign == '.') && !apart && separated(reading, sign);
}

static bool ended(Reading *reading) {
    if (reading->head + reading->run == 0) {
        return false;
    }
    if (reading->sign == number_space || (reading->sign != 0 && reading->sign == reading->group)) {
        return joined(reading);
    }
    return reading->sign != ',' || reading->group != 0 || !grouped(reading);
}

NumberRead number_read(JuiBytes text) {
    Reading reading = {0};
    bool good = true;
    for (uint32_t offset = 0; good && offset < text.length;) {
        good = taken(&reading, number_sign(text, &offset));
    }
    good = good && ended(&reading);
    return (NumberRead){{number_text, reading.used}, good};
}
