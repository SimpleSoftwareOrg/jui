#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

uint32_t version_find(const ProtocolText *text) {
    return text_is(text, "1.0") ? 0 : RECORDS_NONE;
}

uint32_t version_dispatch(Protocol *protocol) {
    return protocol->message.version == 0 ? commit_version_one(protocol) : RECORDS_NONE;
}
