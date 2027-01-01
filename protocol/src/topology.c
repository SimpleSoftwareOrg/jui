#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"
#include "rt/conv.h"

enum { graph_absent = 0, graph_member = 1, graph_fresh = 2 };
enum { visit_white = 0, visit_grey = 1, visit_black = 2 };

static uint32_t fail_graph(Protocol *protocol, uint32_t code, const char *message) {
    ProtocolText empty = {NULL, 0};
    return protocol_fail_at(protocol, code, message, &empty);
}

static void add_target(ProtocolGraph *graph, uint32_t owner, uint32_t target) {
    if (graph->used < protocol_edge_cap) {
        graph->targets[graph->used] = conv_low_u16(target);
        graph->used++;
        graph->count[owner]++;
    }
}

static void join(Protocol *protocol, uint32_t slot, uint32_t kind) {
    ProtocolGraph *graph = &protocol->graph;
    ProtocolText text = slot_text(protocol, slot);
    graph->member[slot] = conv_low_u8(kind);
    graph->first[slot] = conv_low_u16(graph->used);
    graph->count[slot] = 0;
    if (text_is(&text, "root")) {
        graph->root = slot;
    }
}

static void describe(ProtocolGraph *graph, uint32_t slot, uint32_t catalog, uint32_t type) {
    graph->catalog[slot] = conv_low_u8(catalog);
    graph->type[slot] = conv_low_u16(type);
    graph->batch[slot] = UINT16_MAX;
    graph->place[slot] = RECORDS_NONE;
}

static uint32_t message_owner(Protocol *protocol, uint32_t place, uint32_t index) {
    RecordsComponent component;
    memcpy(&component, outbox_view(&protocol->outbox) + place, sizeof component);
    uint32_t slot = slot_final(protocol, component.component);
    join(protocol, slot, graph_fresh);
    describe(&protocol->graph, slot, component.catalog, component.type);
    protocol->graph.batch[slot] = conv_low_u16(index);
    protocol->graph.place[slot] = place;
    return slot;
}

static void add_children(Protocol *protocol, uint32_t place, uint32_t owner) {
    RecordsChildren children;
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    memcpy(&children, record, sizeof children);
    if (children.template != RECORDS_NONE) {
        add_target(&protocol->graph, owner, slot_final(protocol, children.template));
    }
    for (uint32_t i = 0; i < children.count; i++) {
        uint32_t target = 0;
        memcpy(&target, record + children.list.offset + i * sizeof target, sizeof target);
        add_target(&protocol->graph, owner, slot_final(protocol, target));
    }
}

__attribute__((minsize)) static void add_message(Protocol *protocol) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t owner = RECORDS_NONE;
    uint32_t index = 0;
    for (uint32_t place = protocol->message.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        uint32_t kind = outbox_record_kind(outbox, place);
        if (kind == records_kind_component) {
            owner = message_owner(protocol, place, index);
            index++;
        } else if (kind == records_kind_children && owner != RECORDS_NONE) {
            add_children(protocol, place, owner);
        }
    }
}

static void add_stored(Protocol *protocol, uint32_t slot) {
    const ProtocolSlots *slots = &protocol->slots;
    join(protocol, slot, graph_member);
    describe(&protocol->graph, slot, slots->catalog[slot], slots->type[slot]);
    for (uint32_t i = 0; i < slots->edge_count[slot]; i++) {
        add_target(&protocol->graph, slot, protocol->edges.target[slots->first_edge[slot] + i]);
    }
}

static void add_committed(Protocol *protocol, uint32_t surface) {
    const ProtocolSlots *slots = &protocol->slots;
    for (uint32_t slot = 0; slot < slots->high_water; slot++) {
        bool stored = slots->surface[slot] == surface && slots->defined[slot] != 0;
        if (stored && protocol->graph.member[slot] == graph_absent) {
            add_stored(protocol, slot);
        }
    }
}

static bool is_member(const ProtocolGraph *graph, uint32_t slot) {
    return slot < records_cap_component && graph->member[slot] != graph_absent;
}

static uint32_t check_edge(Protocol *protocol, uint32_t owner, uint32_t edge) {
    uint32_t target = protocol->graph.targets[protocol->graph.first[owner] + edge];
    if (target == owner && (protocol->allowed & protocol_allow_cycles) == 0) {
        return fail_graph(protocol, records_code_recursion_limit_exceeded, "Self-reference detected");
    }
    if ((protocol->allowed & protocol_allow_dangling) == 0 && !is_member(&protocol->graph, target)) {
        ProtocolPlace place = graph_edge_place(protocol, owner, edge);
        return protocol_fail_place(protocol, records_code_integrity_error, "Dangling reference to a component that does not exist", &place);
    }
    return 0;
}

static uint32_t check_references(Protocol *protocol) {
    const ProtocolGraph *graph = &protocol->graph;
    uint32_t code = 0;
    for (uint32_t slot = 0; code == 0 && slot < protocol->slots.high_water; slot++) {
        for (uint32_t i = 0; code == 0 && is_member(graph, slot) && i < graph->count[slot]; i++) {
            code = check_edge(protocol, slot, i);
        }
    }
    return code;
}

static uint32_t push(Protocol *protocol, uint32_t slot) {
    ProtocolGraph *graph = &protocol->graph;
    if (graph->height > protocol_depth_cap) {
        return fail_graph(protocol, records_code_recursion_limit_exceeded, limit_depth);
    }
    graph->stack[graph->height] = conv_low_u16(slot);
    graph->cursor[graph->height] = 0;
    graph->height++;
    graph->visit[slot] = visit_grey;
    return 0;
}

static uint32_t step(Protocol *protocol) {
    ProtocolGraph *graph = &protocol->graph;
    uint32_t top = graph->height - 1;
    uint32_t node = graph->stack[top];
    if (graph->cursor[top] == graph->count[node]) {
        graph->visit[node] = visit_black;
        graph->height--;
        return 0;
    }
    uint32_t target = graph->targets[graph->first[node] + graph->cursor[top]];
    graph->cursor[top]++;
    if (!is_member(graph, target) || graph->visit[target] == visit_black) {
        return 0;
    }
    if (graph->visit[target] == visit_grey) {
        bool allowed = (protocol->allowed & protocol_allow_cycles) != 0;
        return allowed ? 0 : fail_graph(protocol, records_code_recursion_limit_exceeded, "Circular reference detected");
    }
    return push(protocol, target);
}

static uint32_t walk_from(Protocol *protocol, uint32_t slot) {
    uint32_t code = push(protocol, slot);
    while (code == 0 && protocol->graph.height > 0) {
        code = step(protocol);
    }
    return code;
}

static uint32_t walk_all(Protocol *protocol) {
    const ProtocolGraph *graph = &protocol->graph;
    uint32_t code = graph->root != RECORDS_NONE ? walk_from(protocol, graph->root) : 0;
    for (uint32_t slot = 0; code == 0 && slot < protocol->slots.high_water; slot++) {
        if (!is_member(graph, slot) || graph->visit[slot] != visit_white) {
            continue;
        }
        code = (protocol->allowed & protocol_allow_orphans) == 0 ? fail_graph(protocol, records_code_integrity_error, "Component is not reachable from root")
                                : walk_from(protocol, slot);
    }
    return code;
}

static void open_graph(Protocol *protocol) {
    ProtocolGraph *graph = &protocol->graph;
    uint32_t slots = protocol->slots.high_water;
    memset(graph->member, graph_absent, slots);
    memset(graph->visit, visit_white, slots);
    graph->used = 0;
    graph->root = RECORDS_NONE;
    graph->height = 0;
}

__attribute__((minsize)) uint32_t graph_check(Protocol *protocol) {
    if (protocol->message.components == 0) {
        return 0;
    }
    open_graph(protocol);
    add_message(protocol);
    add_committed(protocol, protocol->message.surface);
    uint32_t code = composition_check(protocol);
    if (code == 0 && (protocol->allowed & protocol_allow_missing_root) == 0 && protocol->graph.root == RECORDS_NONE) {
        return fail_graph(protocol, records_code_integrity_error, "Missing root component");
    }
    code = code != 0 ? code : check_references(protocol);
    return code != 0 ? code : walk_all(protocol);
}
