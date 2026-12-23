#include "core/regex/src/internal.h"

static uint32_t point_at(const RegexScanner *scanner, uint32_t offset, uint32_t *width) {
    if (offset < scanner->length && scanner->bytes[offset] < regex_tail_mark) {
        *width = 1;
        return scanner->bytes[offset];
    }
    return regex_decode(scanner->bytes, scanner->length, offset, width);
}

uint32_t regex_peek(const RegexScanner *scanner) {
    uint32_t width = 0;
    return point_at(scanner, scanner->offset, &width);
}

uint32_t regex_peek_second(const RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = point_at(scanner, scanner->offset, &width);
    return point == regex_none ? regex_none : point_at(scanner, scanner->offset + width, &width);
}

uint32_t regex_next(RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = point_at(scanner, scanner->offset, &width);
    scanner->failed = scanner->failed || point == regex_none;
    scanner->offset += width;
    return point;
}

void regex_skip(RegexScanner *scanner) {
    (void)regex_next(scanner);
}

bool regex_eat(RegexScanner *scanner, uint32_t point) {
    uint32_t width = 0;
    bool found = point_at(scanner, scanner->offset, &width) == point;
    scanner->offset += found ? width : 0;
    return found;
}
