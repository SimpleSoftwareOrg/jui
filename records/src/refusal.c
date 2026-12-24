#include <string.h>

#include "records/refusal.h"

enum {
    refusal_surface_offset = 16,
    refusal_component_offset = 20,
    refusal_text_bytes = 64,
    refusal_protocol = 1,
    refusal_surface_kinds = 1u << records_kind_surface_create | 1u << records_kind_surface_delete | 1u << records_kind_component |
                            1u << records_kind_property | 1u << records_kind_children | 1u << records_kind_data_write |
                            1u << records_kind_data_delete | 1u << records_kind_function_call | 1u << records_kind_surface_metadata |
                            1u << records_kind_log_append,
    refusal_component_kinds = 1u << records_kind_component | 1u << records_kind_property | 1u << records_kind_children |
                              1u << records_kind_log_append
};

static const char refusal_head[] = "The renderer refused a ";
static const char refusal_tail[] = " record";

enum { refusal_head_bytes = sizeof refusal_head - 1, refusal_tail_bytes = sizeof refusal_tail - 1, refusal_name_cap = 32 };

static const char *const refusal_kinds[records_kind_count] = {
    [records_kind_commit] = "commit",
    [records_kind_catalog] = "catalog",
    [records_kind_surface_create] = "surface_create",
    [records_kind_surface_delete] = "surface_delete",
    [records_kind_component] = "component",
    [records_kind_property] = "property",
    [records_kind_children] = "children",
    [records_kind_data_write] = "data_write",
    [records_kind_data_delete] = "data_delete",
    [records_kind_function_call] = "function_call",
    [records_kind_surface_metadata] = "surface_metadata",
    [records_kind_log_append] = "log_append",
};

static uint32_t word_or_none(const uint8_t *record, uint32_t length, uint32_t offset, bool present) {
    uint32_t value = RECORDS_NONE;
    if (present && length >= offset + sizeof value) {
        memcpy(&value, record + offset, sizeof value);
    }
    return value;
}

static bool from_protocol(uint32_t kind) {
    return kind > 0 && kind < records_kind_count && records_layouts[kind].direction == refusal_protocol && refusal_kinds[kind] != NULL;
}

static uint32_t refusal_text(uint32_t kind, char *text) {
    const char *name = refusal_kinds[kind];
    uint32_t length = strlen(name) & UINT32_MAX;
    uint32_t middle = length < refusal_name_cap ? length : refusal_name_cap;
    memcpy(text, refusal_head, refusal_head_bytes);
    memcpy(text + refusal_head_bytes, name, middle);
    memcpy(text + refusal_head_bytes + middle, refusal_tail, refusal_tail_bytes);
    return refusal_head_bytes + middle + refusal_tail_bytes;
}

uint32_t records_refusal(RecordsWriter *writer, const uint8_t *record, uint32_t length, uint32_t code) {
    RecordsHeader header = {0, 0, 0, 0};
    if (length >= sizeof header) {
        memcpy(&header, record, sizeof header);
    }
    if (!from_protocol(header.kind)) {
        return 0;
    }
    RecordsError *error = records_writer_start(writer, records_kind_error, header.sequence);
    if (error == NULL) {
        return 0;
    }
    error->code = code;
    error->surface = word_or_none(record, length, refusal_surface_offset, (refusal_surface_kinds >> header.kind & 1u) != 0);
    error->component = word_or_none(record, length, refusal_component_offset, (refusal_component_kinds >> header.kind & 1u) != 0);
    char text[refusal_text_bytes];
    error->message = records_writer_tail(writer, text, refusal_text(header.kind, text));
    return records_writer_finish(writer);
}
