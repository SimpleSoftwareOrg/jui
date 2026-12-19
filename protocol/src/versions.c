#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

typedef uint32_t (*VersionCommit)(Protocol *protocol);

typedef struct {
    const char *name;
    uint32_t major;
    VersionCommit commit;
} VersionEntry;

enum { version_count = 1, version_major_one = 1, major_digits = 4, decimal_base = 10 };

static const VersionEntry versions[version_count] = {
    {"1.0", version_major_one, commit_version_one},
};

static uint32_t major_of(const ProtocolText *text) {
    uint32_t major = 0;
    uint32_t place = 0;
    while (place < text->length && place < major_digits && text->bytes[place] >= '0' && text->bytes[place] <= '9') {
        major = major * decimal_base + (uint32_t)text->bytes[place] - '0';
        place++;
    }
    bool dotted = place > 0 && place < text->length && text->bytes[place] == '.';
    return dotted ? major : RECORDS_NONE;
}

uint32_t version_find(const ProtocolText *text) {
    uint32_t major = major_of(text);
    for (uint32_t i = 0; i < version_count; i++) {
        if (versions[i].major == major && text_is(text, versions[i].name)) {
            return i;
        }
    }
    return RECORDS_NONE;
}

const char *protocol_version_name(const Protocol *protocol) {
    uint32_t entry = protocol->message.version < version_count ? protocol->message.version : 0;
    return versions[entry].name;
}

uint32_t version_dispatch(Protocol *protocol) {
    uint32_t entry = protocol->message.version;
    return entry < version_count ? versions[entry].commit(protocol) : RECORDS_NONE;
}
