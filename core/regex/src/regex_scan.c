#include "core/regex/src/internal.h"

enum {
    case_bit = 0x20,
    hex_letter = 10
};

uint32_t regex_peek(const RegexScanner *scanner) {
    uint32_t width = 0;
    return regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
}

uint32_t regex_peek_second(const RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
    return point == regex_none ? regex_none : regex_decode(scanner->bytes, scanner->length, scanner->offset + width, &width);
}

uint32_t regex_next(RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
    scanner->failed = scanner->failed || point == regex_none;
    scanner->offset += width;
    return point;
}

__attribute__((minsize)) void regex_skip(RegexScanner *scanner) {
    (void)regex_next(scanner);
}

bool regex_eat(RegexScanner *scanner, uint32_t point) {
    uint32_t width = 0;
    bool found = regex_decode(scanner->bytes, scanner->length, scanner->offset, &width) == point;
    scanner->offset += found ? width : 0;
    return found;
}

uint32_t regex_letter(const uint8_t *letters, uint32_t point) {
    for (uint32_t i = 0; letters[i] != 0; i++) {
        if (letters[i] == point) {
            return i;
        }
    }
    return regex_none;
}

__attribute__((minsize)) uint32_t regex_next_hex(RegexScanner *scanner) {
    uint32_t point = regex_peek(scanner);
    uint32_t digit = regex_none;
    if (point >= '0' && point <= '9') {
        digit = point - '0';
    } else if ((point | case_bit) >= 'a' && (point | case_bit) <= 'f') {
        digit = (point | case_bit) - 'a' + hex_letter;
    }
    if (digit != regex_none) {
        regex_skip(scanner);
    }
    return digit;
}
