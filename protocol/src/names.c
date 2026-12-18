#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { ascii_limit = 0x80 };

bool text_is(const ProtocolText *text, const char *expected) {
    uint32_t length = text_size(expected);
    return text->length == length && (length == 0 || memcmp(text->bytes, expected, length) == 0);
}

static bool identifier_start(uint8_t byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_' || byte >= ascii_limit;
}

bool text_identifier(const ProtocolText *text) {
    if (text->length == 0 || !identifier_start(text->bytes[0])) {
        return false;
    }
    for (uint32_t i = 1; i < text->length; i++) {
        uint8_t byte = text->bytes[i];
        if (!identifier_start(byte) && !(byte >= '0' && byte <= '9')) {
            return false;
        }
    }
    return true;
}

ProtocolText name_text(const ProtocolName *name) {
    ProtocolText text = {name->text, name->length};
    return text;
}

bool name_set(ProtocolName *name, const ProtocolText *text) {
    if (text->length > protocol_id_cap) {
        return false;
    }
    if (text->length > 0) {
        memcpy(name->text, text->bytes, text->length);
    }
    name->length = text->length;
    name->present = true;
    return true;
}

uint32_t text_size(const char *text) {
    return strlen(text) & UINT32_MAX;
}
