#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static const char lines_message[] = "lines must be an array of strings";
static const char cap_message[] = "Lines exceed what one message holds";
static const char lines_path[] = "/lines";

static uint32_t cap_fail(Protocol *protocol) {
    ProtocolText path = {(const uint8_t *)lines_path, text_size(lines_path)};
    return protocol_fail_at(protocol, records_code_validation_failed, cap_message, &path);
}

static uint32_t log_component(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    if (event->kind != json_event_string) {
        return protocol_fail(protocol, records_code_validation_failed, "componentId must be a string");
    }
    if (text.length > protocol_id_cap) {
        return protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
    }
    protocol->message.log_named = true;
    return component_intern(protocol, &text, &protocol->message.log_slot);
}

static uint32_t log_lines(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_array_begin) {
        return protocol_fail(protocol, records_code_validation_failed, lines_message);
    }
    if (outbox_start(&protocol->outbox, records_kind_log_append) == NULL) {
        return cap_fail(protocol);
    }
    protocol->message.log_record = protocol->outbox.record;
    protocol->message.log_lines = true;
    (void)frame_push(protocol, context_log, true);
    return 0;
}

static uint32_t log_clear(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_true && event->kind != json_event_false) {
        return protocol_fail(protocol, records_code_validation_failed, "clear must be a boolean");
    }
    protocol->message.log_clear = event->kind == json_event_true;
    return 0;
}

uint32_t log_message_value(Protocol *protocol, const ProtocolFrame *frame, const JsonEvent *event) {
    switch (frame->current) {
    case slot_log_component:
        return log_component(protocol, event);
    case slot_lines:
        return log_lines(protocol, event);
    case slot_log_clear:
        return log_clear(protocol, event);
    default:
        return skip_value(protocol, event->kind);
    }
}

static bool line_clean(const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (bytes[i] == 0 || bytes[i] == '\n' || bytes[i] == '\r') {
            return false;
        }
    }
    return true;
}

static bool part_close(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsLogAppend *record = outbox_record(outbox);
    record->count = protocol->message.log_count;
    record->lines = outbox_span(outbox, records_layouts[records_kind_log_append].size);
    protocol->message.log_count = 0;
    return outbox_finish(outbox);
}

static bool part_takes(Protocol *protocol, uint32_t length) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    bool full = outbox->used - outbox->record + length + records_align > records_cap_record_bytes;
    return !full || (part_close(protocol) && outbox_start(&protocol->outbox, records_kind_log_append) != NULL);
}

uint32_t log_message_line(Protocol *protocol, const JsonEvent *event) {
    const uint8_t end = 0;
    if (event->kind != json_event_string) {
        return protocol_fail(protocol, records_code_validation_failed, lines_message);
    }
    if (!line_clean(event->text, event->length)) {
        return protocol_fail(protocol, records_code_validation_failed, "A log line must not hold a line break or U+0000");
    }
    ProtocolOutbox *outbox = &protocol->outbox;
    if (!part_takes(protocol, event->length) || !outbox_append(outbox, event->text, event->length) || !outbox_append(outbox, &end, 1)) {
        return cap_fail(protocol);
    }
    protocol->message.log_count++;
    return 0;
}

uint32_t log_message_close(Protocol *protocol) {
    bool closed = part_close(protocol);
    frame_pop(protocol);
    return closed ? 0 : cap_fail(protocol);
}
