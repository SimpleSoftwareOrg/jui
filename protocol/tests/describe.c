#include <stddef.h>
#include <string.h>

#include "harness.h"

typedef struct {
    Capture *capture;
    const uint8_t *record;
} Line;

static void put_text(Line *line, const char *text, uint32_t length) {
    Capture *capture = line->capture;
    if (capture->text_used + length + 1 < sizeof capture->text) {
        memcpy(capture->text + capture->text_used, text, length);
        capture->text_used += length;
        capture->text[capture->text_used] = 0;
    }
}

static void put(Line *line, const char *text) {
    put_text(line, text, (uint32_t)strlen(text));
}

static const char digit_text[] = "0123456789";

static void put_unsigned(Line *line, uint64_t value) {
    char digits[24];
    uint32_t count = 0;
    do {
        digits[23 - count] = digit_text[value % 10];
        value /= 10;
        count++;
    } while (value > 0);
    put_text(line, digits + 24 - count, count);
}

static void put_slot(Line *line, uint32_t value) {
    put(line, " ");
    if (value == RECORDS_NONE) {
        put(line, "-");
    } else {
        put_unsigned(line, value);
    }
}

static uint64_t whole_part(double value, double *rest) {
    uint64_t result = 0;
    *rest = value;
    for (uint32_t bit = 63; bit < 64; bit--) {
        double power = (double)((uint64_t)1 << bit);
        if (*rest >= power) {
            *rest -= power;
            result |= (uint64_t)1 << bit;
        }
    }
    return result;
}

static void put_fraction(Line *line, double rest) {
    double scaled = 0;
    uint64_t fraction = whole_part(rest * 1000000.0 + 0.5, &scaled);
    if (fraction == 0 || fraction >= 1000000) {
        return;
    }
    char digits[7] = {0};
    for (uint32_t i = 6; i > 0; i--) {
        digits[i - 1] = digit_text[fraction % 10];
        fraction /= 10;
    }
    uint32_t last = 5;
    while (last > 0 && digits[last] == '0') {
        digits[last] = 0;
        last--;
    }
    put(line, ".");
    put(line, digits);
}

static void put_number(Line *line, double value) {
    double rest = 0;
    put(line, value < 0 ? "-" : "");
    put_unsigned(line, whole_part(value < 0 ? -value : value, &rest));
    put_fraction(line, rest);
}

static void put_span(Line *line, RecordsSpan span) {
    put(line, " '");
    put_text(line, (const char *)line->record + span.offset, span.length);
    put(line, "'");
}

static void put_call(Line *line, const RecordsOp *entry) {
    put(line, "/");
    put_unsigned(line, entry->count == RECORDS_NO_CATALOG ? 0 : entry->count + 1);
    if (entry->index != RECORDS_NONE) {
        put(line, ".");
        put_unsigned(line, entry->index);
    }
}

static void put_op(Line *line, const uint8_t *program, const RecordsOp *entry) {
    static const char *const names[] = {"?", "null", "true", "false", "n:", "s:", "list:", "object:", "path:", "call:", "index", "component:", "concat:"};
    put(line, " ");
    put(line, names[entry->code]);
    if (entry->code == records_op_number) {
        double number = 0;
        memcpy(&number, program + entry->offset, sizeof number);
        put_number(line, number);
    } else if (entry->code == records_op_string || entry->code == records_op_path || entry->code == records_op_call) {
        put_text(line, (const char *)program + entry->offset, entry->length);
    } else if (entry->code == records_op_list || entry->code == records_op_object || entry->code == records_op_concat) {
        put_unsigned(line, entry->count);
    }
    if (entry->code == records_op_call) {
        put_call(line, entry);
    }
}

static void put_program(Line *line, RecordsSpan span) {
    const uint8_t *program = line->record + span.offset;
    RecordsOp entry;
    put(line, " [");
    for (uint32_t i = 0; records_program_op(program, span.length, i, &entry); i++) {
        put_op(line, program, &entry);
    }
    put(line, " ]");
}

static void put_value(Line *line, uint32_t value, double number, RecordsSpan text) {
    static const char *const names[] = {" null", " bool", " num", " str", " {}", " []", " program"};
    if (value == records_value_boolean) {
        put(line, number != 0 ? " true" : " false");
    } else if (value == records_value_number) {
        put(line, " ");
        put_number(line, number);
    } else if (value == records_value_string) {
        put_span(line, text);
    } else if (value == records_value_program) {
        put_program(line, text);
    } else {
        put(line, names[value]);
    }
}

static void put_key(Line *line, uint32_t key) {
    if (key != RECORDS_NONE) {
        put(line, "#");
        put_unsigned(line, key);
    }
}

static void put_children(Line *line, const RecordsChildren *children) {
    put_slot(line, children->surface);
    put_slot(line, children->component);
    put_span(line, children->key_name);
    put_key(line, children->key);
    if (children->template != RECORDS_NONE) {
        put(line, " template");
        put_slot(line, children->template);
        put_span(line, children->path);
        return;
    }
    put(line, " list");
    uint32_t child = 0;
    for (uint32_t i = 0; records_child(children, i, &child); i++) {
        put_slot(line, child);
    }
}

static void put_component(Line *line, const RecordsComponent *component) {
    put_slot(line, component->surface);
    put_slot(line, component->component);
    put_slot(line, component->catalog);
    put_slot(line, component->type);
    put_slot(line, component->property_count);
    put_span(line, component->component_id);
    put_span(line, component->type_name);
}

static void put_property(Line *line, const RecordsProperty *property) {
    put_slot(line, property->surface);
    put_slot(line, property->component);
    put_span(line, property->key_name);
    put_key(line, property->key);
    put_value(line, property->value, property->number, property->text);
    put(line, (property->flags & records_property_action) != 0 ? " action" : "");
    put(line, (property->flags & records_property_event) != 0 ? " event" : "");
}

static void put_surface(Line *line, const RecordsSurfaceCreate *create) {
    put_slot(line, create->surface);
    put_slot(line, create->catalog);
    put_slot(line, create->flags);
    put_span(line, create->surface_id);
    put_span(line, create->catalog_id);
}

static void put_data(Line *line, const RecordsHeader *header) {
    const void *view = header;
    if (header->kind == records_kind_data_write) {
        const RecordsDataWrite *write = view;
        put_slot(line, write->surface);
        put_span(line, write->path);
        put_value(line, write->value, write->number, write->text);
        if (write->value == records_value_array && write->number != 0) {
            put(line, " ");
            put_number(line, write->number);
        }
        return;
    }
    const RecordsDataDelete *remove = view;
    put_slot(line, remove->surface);
    put_span(line, remove->path);
}

static void put_catalog(Line *line, const RecordsCatalog *catalog) {
    put_slot(line, catalog->catalog);
    put_slot(line, catalog->type_count);
    put_span(line, catalog->catalog_id);
}

static void put_result(Line *line, const RecordsFunctionResult *result) {
    put_slot(line, result->code);
    put_span(line, result->call_id);
    if (result->code == 0) {
        put_program(line, result->value);
    } else {
        put_span(line, result->message);
    }
}

static void put_log(Line *line, const RecordsLogAppend *log) {
    uint32_t start = 0;
    put_slot(line, log->surface);
    put_slot(line, log->component);
    put_slot(line, log->count);
    put(line, (log->flags & records_log_clear) != 0 ? " clear" : "");
    for (uint32_t i = 0; i < log->lines.length; i++) {
        if (line->record[log->lines.offset + i] == 0) {
            RecordsSpan one = {log->lines.offset + start, i - start};
            put_span(line, one);
            start = i + 1;
        }
    }
}

static void put_call_record(Line *line, const RecordsHeader *header) {
    const void *view = header;
    if (header->kind == records_kind_function_result) {
        put_result(line, view);
    } else if (header->kind == records_kind_function_call) {
        const RecordsFunctionCall *call = view;
        put_slot(line, call->surface);
        put_span(line, call->call_id);
        put_program(line, call->program);
    } else if (header->kind == records_kind_surface_metadata) {
        const RecordsSurfaceMetadata *metadata = view;
        put_slot(line, metadata->surface);
        put_program(line, metadata->metadata);
    } else if (header->kind == records_kind_log_append) {
        put_log(line, view);
    } else if (header->kind == records_kind_answered) {
        const RecordsAnswered *answered = view;
        put(line, " ");
        put_unsigned(line, answered->input);
    } else if (header->kind == records_kind_error) {
        const RecordsError *error = view;
        put_slot(line, error->surface);
        put_slot(line, error->code);
    }
}

static void put_record(Line *line, const RecordsHeader *header) {
    static const char *const kinds[] = {"?",      "hello",  "commit", "catalog", "create",     "delete", "component", "property",
                                        "children", "write", "remove", "action",  "error",      "pointer", "key",      "text",
                                        "viewport", "frame", "preferences", "a11y", "call", "result", "metadata", "agent", "route", "log",
                                        "link",     "answered"};
    const void *view = header;
    put(line, kinds[header->kind]);
    put_call_record(line, header);
    if (header->kind == records_kind_commit) {
        const RecordsCommit *commit = view;
        put_slot(line, commit->message);
    } else if (header->kind == records_kind_catalog) {
        put_catalog(line, view);
    } else if (header->kind == records_kind_surface_create) {
        put_surface(line, view);
    } else if (header->kind == records_kind_surface_delete) {
        const RecordsSurfaceDelete *remove = view;
        put_slot(line, remove->surface);
    } else if (header->kind == records_kind_component) {
        put_component(line, view);
    } else if (header->kind == records_kind_property) {
        put_property(line, view);
    } else if (header->kind == records_kind_children) {
        put_children(line, view);
    } else if (header->kind == records_kind_data_write || header->kind == records_kind_data_delete) {
        put_data(line, header);
    }
    put(line, "\n");
}

const char *harness_describe(Capture *capture) {
    const uint8_t *bytes = harness_records(capture);
    capture->text_used = 0;
    capture->text[0] = 0;
    for (uint32_t offset = 0; offset < capture->records_used;) {
        uint32_t length = records_check(bytes + offset, capture->records_used - offset);
        Line line = {capture, bytes + offset};
        if (length == 0) {
            put(&line, "invalid\n");
            break;
        }
        const void *view = bytes + offset;
        put_record(&line, view);
        offset += length;
    }
    return capture->text;
}
