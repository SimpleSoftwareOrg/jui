#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

typedef uint32_t (*VersionCommit)(Protocol *protocol);

typedef struct {
    const char *name;
    uint32_t major;
    VersionCommit commit;
} VersionEntry;

enum { version_count = 1, version_major_one = 1 };

static const VersionEntry versions[version_count] = {
    {"1.0", version_major_one, commit_version_one},
};

uint32_t version_find(const ProtocolText *text) {
    for (uint32_t i = 0; i < version_count; i++) {
        if (text_is(text, versions[i].name)) {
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
