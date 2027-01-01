#include "number.h"

#include <string.h>

#include "rt/conv.h"
#include "text/layout/layout.h"

enum {
    number_bytes = 64,
    decimal_digits = 10,
    group_digits = 3,
    sign_space = ' ',
    sign_money = '$',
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
    uint32_t head;
    uint32_t run;
    uint32_t gap;
    uint32_t sign;
    uint32_t group;
} Reading;

static uint8_t number_text[number_bytes];

static uint32_t next_sign(JuiBytes text, uint32_t *offset) {
    uint32_t point = text_decode_raw(text.bytes, text.length, offset);
    if (point - first_money <= last_money - first_money || point - first_currency <= last_currency - first_currency) {
        return sign_money;
    }
    if (point == hard_space || point == thin_space) {
        return sign_space;
    }
    return point == minus_sign ? '-' : point;
}

static bool grouped(const Reading *reading) {
    bool alike = reading->group == 0 || reading->group == reading->sign;
    return alike && reading->run == group_digits && reading->head - 1 < group_digits;
}

static bool separated(Reading *reading, uint32_t sign) {
    if (reading->sign == 0) {
        reading->head = reading->run;
    } else if (!grouped(reading)) {
        return false;
    }
    reading->group = reading->sign;
    reading->sign = sign;
    reading->run = 0;
    return true;
}

static void put(Reading *reading, uint32_t sign) {
    number_text[reading->used] = conv_low_u8(sign);
    reading->used += 1;
    if (sign != '-') {
        reading->run += sign == '0' && reading->run + reading->sign == 0 ? number_bytes : 1;
    }
}

static bool known(uint32_t mark, uint32_t gap, bool digit) {
    if (digit) {
        return mark == sign_space;
    }
    return gap == 0 && (mark == ',' || mark == '.');
}

static bool marked(Reading *reading, uint32_t sign, bool digit) {
    bool kept = digit || (sign == '-' && reading->used == 0);
    uint32_t gap = reading->used > 0 ? reading->gap : 0;
    uint32_t mark = kept ? gap : sign;
    if (mark != 0 && (!known(mark, gap, digit) || !separated(reading, mark))) {
        return false;
    }
    reading->gap = 0;
    if (kept) {
        put(reading, sign);
    }
    return true;
}

static bool taken(Reading *reading, uint32_t sign) {
    if (sign == sign_space || sign == sign_money) {
        reading->gap |= sign;
        return true;
    }
    return marked(reading, sign, sign - '0' < decimal_digits);
}

static bool ended(Reading *reading) {
    bool fits = grouped(reading);
    if (reading->sign == 0) {
        return true;
    }
    if (reading->sign == sign_space || reading->sign == reading->group) {
        return fits;
    }
    uint8_t *point = number_text + reading->used - reading->run;
    memmove(point + 1, point, reading->run);
    *point = '.';
    reading->used += 1;
    return reading->sign != ',' || reading->group != 0 || !fits;
}

JuiBytes number_read(JuiBytes text, bool *money) {
    Reading reading = {0};
    bool good = true;
    for (uint32_t offset = 0; good && offset < text.length;) {
        good = reading.used < number_bytes - 1 && taken(&reading, next_sign(text, &offset));
    }
    good = good && ended(&reading);
    *money = good && (reading.gap & sign_money) != 0;
    return (JuiBytes){good ? number_text : 0, good ? reading.used : 0};
}
