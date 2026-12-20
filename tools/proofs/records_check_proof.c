#include <string.h>

#include "records/records.h"
#include "tools/proofs/proof.h"

enum {
    record_capacity = 64,
    record_words = record_capacity / sizeof(uint64_t)
};

static uint64_t storage[record_words];

static bool span_inside(const RecordsHeader *header, RecordsSpan span) {
    const uint8_t *start = (const uint8_t *)header;
    const uint8_t *bytes = records_span_bytes(header, span);
    return span.length == 0 || (bytes >= start && span.offset + span.length <= header->length);
}

static void check_spans(const uint8_t *bytes, const RecordsHeader *header) {
    const RecordsLayout *layout = &records_layouts[header->kind];
    for (uint32_t field = 0; field < layout->span_count; field++) {
        RecordsSpan span = {0, 0};
        memcpy(&span, bytes + layout->spans[field], sizeof span);
        __CPROVER_assert(span_inside(header, span), "every span of an accepted record lies inside it");
    }
}

static void check_child(const void *view) {
    const RecordsChildren *children = view;
    uint32_t component = 0;
    if (records_child(children, proof_any_word(), &component)) {
        __CPROVER_assert(component < records_cap_component, "a child is a component slot");
    }
}

int main(void) {
    uint8_t *bytes = (uint8_t *)storage;
    uint32_t available = proof_bytes(bytes, record_capacity);
    uint32_t length = records_check(bytes, available);
    __CPROVER_assert(length <= available, "an accepted record fits the bytes given");
    if (length == 0) {
        return 0;
    }
    const RecordsHeader *header = (const RecordsHeader *)storage;
    __CPROVER_assert(header->kind > 0 && header->kind < records_kind_count, "an accepted record has a known kind");
    check_spans(bytes, header);
    if (header->kind == records_kind_children) {
        check_child(storage);
    }
    return 0;
}
