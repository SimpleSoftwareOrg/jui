#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/route.h"
#include "rt/conv.h"

enum { outbound_words = 4096, word_cap = 64, probe_digits_cap = 8, decimal_base = 10 };

static const uint8_t newline[] = "\n";
static uint64_t outbound[outbound_words];
static RecordsProgramWriter literal;

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static VText span_text(const RecordsHeader *header, RecordsSpan span) {
    VText text = {records_span_bytes(header, span), span.length};
    return text;
}

static void push_node(uint32_t *list, uint32_t *count, uint32_t node) {
    if (*count >= route_list_cap) {
        route_state.overflow = true;
        return;
    }
    list[*count] = node;
    *count += 1;
}

void route_report(const char *code, VText message) {
    VTree *tree = tree_of();
    uint32_t error = vtree_add(tree, vtree_object);
    uint32_t code_node = vtree_add_text(tree, vtree_string, vtree_cstring(code));
    uint32_t message_node = vtree_add_text(tree, vtree_string, message);
    vtree_set_key(tree, code_node, vtree_cstring("code"));
    vtree_set_key(tree, message_node, vtree_cstring("message"));
    vtree_put(tree, error, code_node);
    vtree_put(tree, error, message_node);
    push_node(route_state.errors, &route_state.error_count, error);
}

static uint32_t mask_of(VText words) {
    uint32_t mask = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i <= words.length; i++) {
        if (i == words.length || words.bytes[i] == ' ') {
            JuiBytes word = {words.bytes + start, i - start};
            mask |= start > 0 ? jui_eval_function_bit(word) : 0;
            start = i + 1;
        }
    }
    return mask;
}

static void catalog_seen(const RecordsCatalog *record) {
    VText ident = span_text(&record->header, record->catalog_id);
    for (uint32_t i = 0; i < route_state.route->local_count && record->catalog < records_cap_catalog; i++) {
        VText entry = vtree_cstring(route_state.route->locals[i]);
        bool named = entry.length > ident.length && entry.bytes[ident.length] == ' ' && memcmp(entry.bytes, ident.bytes, ident.length) == 0;
        route_state.local[record->catalog] = named ? mask_of(entry) : route_state.local[record->catalog];
    }
}

static uint32_t probe_number(VText ident) {
    uint32_t number = 0;
    if (ident.length < 2 || ident.length > probe_digits_cap || ident.bytes[0] != 'p') {
        return route_probe_cap;
    }
    for (uint32_t i = 1; i < ident.length; i++) {
        uint8_t digit = ident.bytes[i];
        number = digit >= '0' && digit <= '9' ? number * decimal_base + (uint32_t)(digit - '0') : route_probe_cap;
    }
    return number;
}

static void component_seen(const RecordsComponent *record) {
    if (record->component < records_cap_component) {
        route_state.probe_of[record->component] = probe_number(span_text(&record->header, record->component_id));
    }
}

static void literal_program(const RecordsProperty *record, RouteProbe *probe) {
    VText text = span_text(&record->header, record->text);
    records_program_reset(&literal);
    if (record->value == records_value_string) {
        records_program_text(&literal, records_op_string, text.bytes, text.length);
    } else if (record->value == records_value_number) {
        records_program_number(&literal, record->number);
    } else if (record->value == records_value_boolean) {
        records_program_emit(&literal, record->number != 0 ? records_op_true : records_op_false, 0, 0);
    } else {
        records_program_emit(&literal, records_op_null, 0, 0);
    }
    probe->length = records_program_finish(&literal, probe->bytes, sizeof probe->bytes);
}

static void property_seen(const RecordsProperty *record) {
    uint32_t number = record->component < records_cap_component ? route_state.probe_of[record->component] : route_probe_cap;
    if (number >= route_probe_cap || !vtree_same_text(span_text(&record->header, record->key_name), vtree_cstring("value"))) {
        return;
    }
    RouteProbe *probe = &route_state.probes[number];
    VText text = span_text(&record->header, record->text);
    if (record->value != records_value_program) {
        literal_program(record, probe);
        return;
    }
    probe->length = text.length <= sizeof probe->bytes ? text.length : 0;
    if (probe->length > 0) {
        memcpy(probe->bytes, text.bytes, probe->length);
    }
}

static void surface_seen(const RecordsSurfaceCreate *record) {
    route_state.surface = record->surface;
    route_state.default_slot = record->catalog;
}

static void routing_seen(const void *view, uint32_t kind) {
    const RecordsSurfaceDelete *gone = view;
    const RecordsDataWrite *write = view;
    if (kind == records_kind_surface_delete) {
        jui_eval_route_forget(&route_state.routing, gone->surface);
    } else if (kind == records_kind_data_write || kind == records_kind_data_delete) {
        jui_eval_route_touch(&route_state.routing, write->surface);
    } else if (kind == records_kind_function_result) {
        route_state.moved = jui_eval_route_settle(&route_state.routing, view) || route_state.moved;
    }
}

static void record_seen(const void *view) {
    const RecordsHeader *header = view;
    switch (header->kind) {
    case records_kind_catalog: catalog_seen(view); break;
    case records_kind_surface_create: surface_seen(view); break;
    case records_kind_component: component_seen(view); break;
    case records_kind_property: property_seen(view); break;
    default: routing_seen(view, header->kind); break;
    }
}

static void drain_records(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&runner.protocol, &length);
    runner_shadow_fold(records, length);
    for (uint32_t place = 0; place < length;) {
        uint32_t size = records_check(records + place, length - place);
        if (size == 0) {
            break;
        }
        record_seen(records + place);
        place += size;
    }
    protocol_records_drained(&runner.protocol, length);
}

static void line_seen(uint32_t root) {
    VTree *tree = tree_of();
    uint32_t wrapped = vtree_member(tree, root, vtree_cstring("message"));
    uint32_t message = wrapped != 0 && tree->kind[wrapped] == vtree_object ? wrapped : root;
    uint32_t call = vtree_member(tree, message, vtree_cstring("callAgentFunction"));
    uint32_t error = vtree_member(tree, message, vtree_cstring("error"));
    if (call != 0) {
        push_node(route_state.ids, &route_state.id_count, vtree_member(tree, call, vtree_cstring("functionCallId")));
        push_node(route_state.sent, &route_state.sent_count, vtree_member(tree, call, vtree_cstring("callFunction")));
    } else if (error != 0) {
        push_node(route_state.errors, &route_state.error_count, error);
    }
}

static void drain_json(void) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&runner.protocol, &length);
    uint32_t start = 0;
    for (uint32_t i = 0; i < length; i++) {
        if (json[i] == '\n') {
            line_seen(vtree_parse(tree_of(), json + start, i - start));
            start = i + 1;
        }
    }
    protocol_json_drained(&runner.protocol, start);
}

static void drain(void) {
    drain_records();
    drain_json();
}

static void push_bytes(const uint8_t *bytes, uint32_t length) {
    uint32_t done = 0;
    uint32_t stalls = 0;
    while (done < length && stalls < runner_stall_limit) {
        uint32_t used = protocol_feed(&runner.protocol, bytes + done, length - done);
        stalls = used == 0 ? stalls + 1 : 0;
        done += used;
        drain();
    }
}

void route_feed(const char *message) {
    push_bytes((const uint8_t *)message, conv_at_most_u32(strlen(message)));
    push_bytes(newline, 1);
    (void)protocol_feed(&runner.protocol, newline, 0);
    drain();
}

static void report_call(const JuiRouteError *error) {
    VText message = {error->message, error->message_length};
    VText ident = {error->ident, error->ident_length};
    uint32_t before = route_state.error_count;
    route_report(error->code < records_code_count ? records_code_names[error->code] : "", message);
    if (route_state.error_count > before && ident.length > 0) {
        VTree *tree = tree_of();
        uint32_t node = vtree_add_text(tree, vtree_string, ident);
        vtree_set_key(tree, node, vtree_cstring("functionCallId"));
        vtree_put(tree, route_state.errors[before], node);
    }
}

static void take_errors(void) {
    JuiRouteError error;
    while (jui_eval_route_error(&route_state.routing, &error)) {
        report_call(&error);
    }
}

static bool send_calls(void) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)outbound, sizeof outbound, route_state.sequence + 1);
    uint32_t count = jui_eval_route_send(&route_state.routing, &writer, 0);
    route_state.sequence = writer.sequence;
    uint32_t used = route_doubles_take((uint8_t *)outbound, writer.used);
    uint32_t done = 0;
    for (uint32_t i = 0; done < used && i < route_pump_rounds; i++) {
        done += protocol_receive(&runner.protocol, (const uint8_t *)outbound + done, used - done);
        drain();
    }
    return count > 0;
}

void route_pump(void) {
    route_state.moved = true;
    for (uint32_t round = 0; round < route_pump_rounds && route_state.moved; round++) {
        route_state.moved = false;
        drain();
        take_errors();
        route_evaluate_all();
        route_state.moved = send_calls() || route_state.moved;
        take_errors();
    }
}
