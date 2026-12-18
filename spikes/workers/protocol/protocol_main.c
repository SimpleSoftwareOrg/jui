#include <stdint.h>

#include "protocol_ids.h"
#include "protocol_sink.h"
#include "records.h"

enum {
    json_inbox_capacity = 16384,
    record_outbox_capacity = 65536,
    record_inbox_capacity = 4096,
    json_outbox_capacity = 8192,
    escape_length = 6,
    bench_type = 1
};

static char json_inbox[json_inbox_capacity];
static _Alignas(8) uint8_t record_outbox[record_outbox_capacity];
static _Alignas(8) uint8_t record_inbox[record_inbox_capacity];
static char json_outbox[json_outbox_capacity];
static uint32_t json_used;
static uint32_t bench_sequence;
static uint32_t rejected_records;

static const char hex_digits[] = "0123456789abcdef";

static void write_text(const char *text, uint32_t length) {
    if (length > json_outbox_capacity - json_used) {
        return;
    }
    __builtin_memcpy(json_outbox + json_used, text, length);
    json_used += length;
}

static void write_literal(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    write_text(text, length);
}

static void write_escaped_byte(uint8_t byte) {
    char escape[escape_length] = {'\\', 'u', '0', '0', hex_digits[byte >> 4], hex_digits[byte & 15]};
    if (byte == '"' || byte == '\\') {
        char pair[2] = {'\\', (char)byte};
        write_text(pair, 2);
    } else if (byte < 0x20) {
        write_text(escape, escape_length);
    } else {
        write_text((const char *)&byte, 1);
    }
}

static void write_string(const char *text, uint32_t length) {
    write_text("\"", 1);
    for (uint32_t index = 0; index < length; index++) {
        write_escaped_byte((uint8_t)text[index]);
    }
    write_text("\"", 1);
}

static void write_number(uint32_t value) {
    char digits[10];
    uint32_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        write_text(&digits[--count], 1);
    }
}

static void write_action(const ActionRecord *record) {
    uint32_t length = 0;
    const char *surface = protocol_surface_text(&length);
    write_literal("{\"version\":\"1.0\",\"action\":{\"name\":\"press\",\"surfaceId\":");
    write_string(surface, length);
    write_literal(",\"sourceComponentId\":");
    const char *component = protocol_id_text(record->component, &length);
    write_string(component, length);
    write_literal(",\"context\":{\"inputSequence\":");
    write_number(record->input_sequence);
    write_literal("}}}\n");
}

__attribute__((export_name("proto_start"))) void proto_start(void) {
    protocol_sink_start();
}

__attribute__((export_name("proto_feed"))) uint32_t proto_feed(uint32_t length) {
    if (length > json_inbox_capacity) {
        return 0;
    }
    return protocol_sink_feed(json_inbox, length, record_outbox, record_outbox_capacity);
}

__attribute__((export_name("proto_bench"))) uint32_t proto_bench(uint32_t count, uint32_t first) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < count; index++) {
        ComponentRecord record = {record_header(record_kind_component, ++bench_sequence, first), 0,
                                  (first + index) % record_component_cap, bench_type, 0};
        used = record_append(record_outbox, used, record_outbox_capacity, &record);
    }
    return used;
}

static void answer_record(const RecordHeader *header) {
    if (header->kind == record_kind_action) {
        write_action((const ActionRecord *)header);
    } else {
        rejected_records++;
    }
}

__attribute__((export_name("proto_actions"))) uint32_t proto_actions(uint32_t length) {
    json_used = 0;
    uint32_t offset = 0;
    while (offset < length && length <= record_inbox_capacity) {
        uint32_t size = record_check(record_inbox + offset, length - offset);
        if (size == record_invalid) {
            rejected_records++;
            break;
        }
        answer_record((const RecordHeader *)(record_inbox + offset));
        offset += size;
    }
    return json_used;
}

__attribute__((export_name("proto_json_inbox_address"))) char *proto_json_inbox_address(void) {
    return json_inbox;
}

__attribute__((export_name("proto_json_inbox_capacity"))) uint32_t proto_json_inbox_capacity(void) {
    return json_inbox_capacity;
}

__attribute__((export_name("proto_outbox_address"))) uint8_t *proto_outbox_address(void) {
    return record_outbox;
}

__attribute__((export_name("proto_record_inbox_address"))) uint8_t *proto_record_inbox_address(void) {
    return record_inbox;
}

__attribute__((export_name("proto_record_inbox_capacity"))) uint32_t proto_record_inbox_capacity(void) {
    return record_inbox_capacity;
}

__attribute__((export_name("proto_json_outbox_address"))) char *proto_json_outbox_address(void) {
    return json_outbox;
}

__attribute__((export_name("proto_failures"))) uint32_t proto_failures(void) {
    return protocol_sink_failures() + rejected_records;
}
