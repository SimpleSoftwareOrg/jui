#include "platform/linux/transport/tools/describe.h"

#include <stdio.h>
#include <string.h>

#include "records/records.h"

enum { number_room = 32 };

static const char *const kind_names[records_kind_count] = {"?",        "hello",   "commit",  "catalog", "create", "delete", "component",
                                                           "property", "children", "write",  "remove",  "action", "error",  "pointer",
                                                           "key",      "text",    "viewport", "frame",  "preferences", "a11y",
                                                           "call",     "result",  "metadata", "agent",    "route",
                                                           "log",      "link",    "answered"};

static void put_bytes(DescribeLine *line, const void *bytes, uint32_t length) {
    uint32_t room = describe_line_bytes - 1 - line->length;
    uint32_t taken = length < room ? length : room;
    memcpy(line->text + line->length, bytes, taken);
    line->length += taken;
    line->text[line->length] = 0;
}

static void put(DescribeLine *line, const char *text) {
    put_bytes(line, text, (uint32_t)strlen(text));
}

static void put_number(DescribeLine *line, double value) {
    char text[number_room];
    if (snprintf(text, sizeof text, " %.17g", value) > 0) {
        put(line, text);
    }
}

static void put_slot(DescribeLine *line, uint32_t value) {
    char text[number_room];
    if (snprintf(text, sizeof text, value == RECORDS_NONE ? " -" : " %u", value) > 0) {
        put(line, text);
    }
}

static void put_span(DescribeLine *line, const RecordsHeader *header, RecordsSpan span) {
    put(line, " '");
    put_bytes(line, records_span_bytes(header, span), span.length);
    put(line, "'");
}

typedef struct {
    uint32_t value;
    double number;
    RecordsSpan text;
} DescribeValue;

static void put_value(DescribeLine *line, const RecordsHeader *header, DescribeValue value) {
    static const char *const names[] = {" null", " boolean", " number", " string", " object", " array", " program"};
    if (value.value == records_value_string) {
        put_span(line, header, value.text);
    } else if (value.value == records_value_number) {
        put_number(line, value.number);
    } else if (value.value == records_value_boolean) {
        put(line, value.number != 0 ? " true" : " false");
    } else {
        put(line, value.value <= records_value_program ? names[value.value] : " ?");
    }
}

static void put_surface_records(DescribeLine *line, const RecordsHeader *header) {
    const void *view = header;
    if (header->kind == records_kind_surface_create) {
        const RecordsSurfaceCreate *create = view;
        put_slot(line, create->surface);
        put_span(line, header, create->surface_id);
        put_span(line, header, create->catalog_id);
    } else if (header->kind == records_kind_surface_delete) {
        const RecordsSurfaceDelete *remove = view;
        put_slot(line, remove->surface);
    } else if (header->kind == records_kind_catalog) {
        const RecordsCatalog *catalog = view;
        put_slot(line, catalog->catalog);
        put_span(line, header, catalog->catalog_id);
    } else if (header->kind == records_kind_commit) {
        const RecordsCommit *commit = view;
        put_slot(line, commit->message);
    }
}

static void put_component_records(DescribeLine *line, const RecordsHeader *header) {
    const void *view = header;
    if (header->kind == records_kind_component) {
        const RecordsComponent *component = view;
        put_slot(line, component->surface);
        put_slot(line, component->component);
        put_span(line, header, component->component_id);
        put_span(line, header, component->type_name);
    } else if (header->kind == records_kind_property) {
        const RecordsProperty *property = view;
        put_slot(line, property->surface);
        put_slot(line, property->component);
        put_span(line, header, property->key_name);
        put_value(line, header, (DescribeValue){property->value, property->number, property->text});
    } else if (header->kind == records_kind_children) {
        const RecordsChildren *children = view;
        put_slot(line, children->surface);
        put_slot(line, children->component);
        put_span(line, header, children->key_name);
        put_slot(line, children->count);
    }
}

static void put_data_records(DescribeLine *line, const RecordsHeader *header) {
    const void *view = header;
    if (header->kind == records_kind_data_write) {
        const RecordsDataWrite *write = view;
        put_slot(line, write->surface);
        put_span(line, header, write->path);
        put_value(line, header, (DescribeValue){write->value, write->number, write->text});
    } else if (header->kind == records_kind_data_delete) {
        const RecordsDataDelete *remove = view;
        put_slot(line, remove->surface);
        put_span(line, header, remove->path);
    } else if (header->kind == records_kind_error) {
        const RecordsError *error = view;
        put(line, " ");
        put(line, error->code < records_code_count ? records_code_names[error->code] : "?");
        put_span(line, header, error->message);
    }
}

static void put_answered(DescribeLine *line, const RecordsHeader *header) {
    if (header->kind == records_kind_answered) {
        const void *view = header;
        const RecordsAnswered *answered = view;
        put_number(line, answered->input);
    }
}

uint32_t describe_record(const uint8_t *bytes, uint32_t available, DescribeLine *line) {
    line->length = 0;
    line->text[0] = 0;
    uint32_t length = records_check(bytes, available);
    if (length == 0) {
        put(line, "invalid");
        return 0;
    }
    const void *view = bytes;
    const RecordsHeader *header = view;
    put(line, kind_names[header->kind]);
    put_surface_records(line, header);
    put_component_records(line, header);
    put_data_records(line, header);
    put_answered(line, header);
    return length;
}
