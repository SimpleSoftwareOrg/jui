#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static ProtocolText next_segment(const ProtocolText *text, uint32_t *cursor) {
    uint32_t start = *cursor;
    uint32_t end = start;
    while (end < text->length && text->bytes[end] != '/') {
        end++;
    }
    *cursor = end + 1;
    ProtocolText segment = {text->bytes + start, end - start};
    return segment;
}

static bool all_digits(const ProtocolText *text) {
    for (uint32_t i = 0; i < text->length; i++) {
        if (text->bytes[i] < '0' || text->bytes[i] > '9') {
            return false;
        }
    }
    return text->length > 0;
}

static bool segment_matches(const ProtocolText *wanted, const ProtocolText *found) {
    if (wanted->length == 1 && wanted->bytes[0] == '*') {
        return all_digits(found);
    }
    return wanted->length == found->length && memcmp(wanted->bytes, found->bytes, found->length) == 0;
}

static bool pattern_matches(const ProtocolText *pattern, const ProtocolText *pointer) {
    uint32_t left = 0;
    uint32_t right = 0;
    bool same = true;
    while (same && left <= pattern->length && right <= pointer->length) {
        ProtocolText wanted = next_segment(pattern, &left);
        ProtocolText found = next_segment(pointer, &right);
        same = segment_matches(&wanted, &found);
    }
    return same && left > pattern->length && right > pointer->length;
}

bool location_is_nested(const ProtocolText *pointer) {
    return pointer->length > 0 && memchr(pointer->bytes, '/', pointer->length) != NULL;
}

static ProtocolText location_pattern(const CatalogScope *scope, uint32_t index) {
    return catalog_text(scope->catalog, scope->catalog->locations[scope->entry->locations + index].pattern);
}

uint32_t location_kind(const CatalogScope *scope, const ProtocolText *pointer) {
    for (uint32_t i = 0; i < scope->entry->location_count; i++) {
        ProtocolText pattern = location_pattern(scope, i);
        if (pattern_matches(&pattern, pointer)) {
            return scope->catalog->locations[scope->entry->locations + i].kind;
        }
    }
    return catalog_kind_any;
}

__attribute__((minsize)) bool location_nested(const CatalogScope *scope, uint32_t key) {
    for (uint32_t i = 0; i < scope->entry->location_count; i++) {
        ProtocolText pattern = location_pattern(scope, i);
        if (scope->catalog->locations[scope->entry->locations + i].key == key && location_is_nested(&pattern)) {
            return true;
        }
    }
    return false;
}
