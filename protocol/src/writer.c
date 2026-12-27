#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum {
    control_limit = 0x20,
    ascii_limit = 0x80,
    nibble_bits = 4,
    nibble_mask = 0x0F,
    decimal_base = 10,
    digits_room = 24,
    hex_room = 16,
    utf8_room = 4,
    utf8_low_bits = 0x3F,
    continuation_mask = 0xC0,
    continuation_mark = 0x80
};

static const uint8_t hex_digits[] = "0123456789abcdef";
static const uint32_t escape_short = 2;
static const uint8_t replacement[] = "\\ufffd";
static const uint8_t lead_floor[utf8_room] = {0, 0xC2, 0xE0, 0xF0};
static const uint8_t lead_ceiling[utf8_room] = {0, 0xDF, 0xEF, 0xF4};
static const uint32_t code_floor[utf8_room] = {0, 0x80, 0x800, 0x10000};
static const uint32_t code_ceiling[utf8_room] = {0, 0x7FF, 0xFFFF, 0x10FFFF};
static const uint8_t lead_bits[utf8_room] = {0, 0x1F, 0x0F, 0x07};
static const uint32_t utf8_shift = 6;
static const uint32_t surrogate_first = 0xD800;
static const uint32_t surrogate_last = 0xDFFF;

void writer_raw(ProtocolWriter *writer, const void *bytes, uint32_t length) {
    if (writer->failed || length > writer->capacity - writer->used) {
        writer->failed = true;
        return;
    }
    if (length > 0) {
        memcpy(writer->bytes + writer->used, bytes, length);
    }
    writer->used += length;
}

__attribute__((minsize)) void writer_text(ProtocolWriter *writer, const char *text) {
    writer_raw(writer, text, text_size(text));
}

__attribute__((minsize)) void writer_unsigned(ProtocolWriter *writer, uint64_t value, uint32_t width) {
    uint8_t digits[digits_room];
    uint32_t count = 0;
    uint64_t rest = value;
    do {
        digits[digits_room - 1 - count] = hex_digits[rest % decimal_base];
        rest /= decimal_base;
        count++;
    } while ((rest > 0 || count < width) && count < digits_room);
    writer_raw(writer, digits + digits_room - count, count);
}

__attribute__((minsize)) void writer_hex(ProtocolWriter *writer, uint64_t value) {
    uint8_t digits[hex_room];
    for (uint32_t i = 0; i < hex_room; i++) {
        digits[i] = hex_digits[(value >> ((hex_room - 1 - i) * nibble_bits)) & nibble_mask];
    }
    writer_raw(writer, digits, hex_room);
}

static uint8_t short_escape(uint8_t byte) {
    static const uint8_t plain[] = "\"\\\b\f\n\r\t";
    static const uint8_t letters[] = "\"\\bfnrt";
    for (uint32_t i = 0; i + 1 < sizeof plain; i++) {
        if (plain[i] == byte) {
            return letters[i];
        }
    }
    return 0;
}

__attribute__((minsize)) static void write_escape(ProtocolWriter *writer, uint8_t byte) {
    uint8_t escaped[sizeof "\\u0000" - 1] = {'\\', 'u', '0', '0', hex_digits[byte >> nibble_bits], hex_digits[byte & nibble_mask]};
    uint8_t letter = short_escape(byte);
    if (letter != 0) {
        escaped[1] = letter;
        writer_raw(writer, escaped, escape_short);
        return;
    }
    writer_raw(writer, escaped, sizeof escaped);
}

static uint32_t sequence_length(uint8_t lead) {
    for (uint32_t count = 1; count < utf8_room; count++) {
        if (lead >= lead_floor[count] && lead <= lead_ceiling[count]) {
            return count + 1;
        }
    }
    return 0;
}

static uint32_t valid_sequence(const uint8_t *text, uint32_t length) {
    uint32_t count = sequence_length(text[0]);
    if (count == 0 || count > length) {
        return 0;
    }
    uint32_t code = text[0] & lead_bits[count - 1];
    for (uint32_t i = 1; i < count; i++) {
        if ((text[i] & continuation_mask) != continuation_mark) {
            return 0;
        }
        code = (code << utf8_shift) | (text[i] & utf8_low_bits);
    }
    bool surrogate = code >= surrogate_first && code <= surrogate_last;
    return code < code_floor[count - 1] || code > code_ceiling[count - 1] || surrogate ? 0 : count;
}

__attribute__((minsize)) static uint32_t write_unit(ProtocolWriter *writer, const uint8_t *text, uint32_t length) {
    uint8_t byte = text[0];
    if (byte < control_limit || byte == '"' || byte == '\\') {
        write_escape(writer, byte);
        return 1;
    }
    if (byte < ascii_limit) {
        writer_raw(writer, text, 1);
        return 1;
    }
    uint32_t count = valid_sequence(text, length);
    if (count == 0) {
        writer_raw(writer, replacement, sizeof replacement - 1);
        return 1;
    }
    writer_raw(writer, text, count);
    return count;
}

__attribute__((minsize)) void writer_string(ProtocolWriter *writer, const uint8_t *text, uint32_t length) {
    writer_raw(writer, "\"", 1);
    for (uint32_t i = 0; i < length && !writer->failed;) {
        i += write_unit(writer, text + i, length - i);
    }
    writer_raw(writer, "\"", 1);
}

__attribute__((minsize)) void writer_member(ProtocolWriter *writer, const char *name, bool first) {
    if (!first) {
        writer_raw(writer, ",", 1);
    }
    writer_string(writer, (const uint8_t *)name, text_size(name));
    writer_raw(writer, ":", 1);
}
