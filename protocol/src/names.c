#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

bool text_is(const ProtocolText *text, const char *expected) {
    uint32_t length = text_size(expected);
    return text->length == length && (length == 0 || memcmp(text->bytes, expected, length) == 0);
}

bool text_identifier(const ProtocolText *text) {
    return xid_identifier(text->bytes, text->length);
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
