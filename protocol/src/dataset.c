#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static uint32_t padding_for(const Protocol *protocol, uint32_t parent, uint32_t index) {
    uint32_t existing = parent == 0 ? 0 : protocol->data.child_count[parent];
    return index > existing ? index - existing : 0;
}

typedef struct {
    uint32_t parent;
    uint32_t kind;
    uint32_t nodes;
    uint32_t bytes;
    ProtocolRoom core;
} Plan;

static uint32_t plan_step(Protocol *protocol, Plan *plan, uint32_t segment) {
    uint32_t index = 0;
    if (plan->kind == node_array) {
        uint32_t code = array_index(protocol, plan->parent, segment, &index);
        plan->nodes += code == 0 ? padding_for(protocol, plan->parent, index) : 0;
        return code;
    }
    if (plan->kind != node_object) {
        return data_error(protocol, "Cannot set path through a primitive value");
    }
    bool present = plan->parent != 0 && lookup_child(protocol, plan->parent, segment) != 0;
    plan->bytes += present ? 0 : arena_block_bytes(protocol->path.length[segment]);
    plan->core.bytes += present ? 0 : room_text(protocol->path.length[segment]);
    return 0;
}

static uint32_t plan_room(Protocol *protocol, Plan *plan, uint32_t replaced) {
    plan->core.nodes = plan->nodes;
    if (!room_enough(protocol, replaced, &plan->core)) {
        return data_error(protocol, limit_data);
    }
    if (plan->nodes > node_free_count(protocol)) {
        return data_error(protocol, limit_data);
    }
    if (plan->bytes > arena_room(&protocol->data.arena)) {
        arena_compact(protocol, arena_values);
    }
    return plan->bytes > arena_room(&protocol->data.arena) ? data_error(protocol, limit_data) : 0;
}

uint32_t data_plan(Protocol *protocol, uint32_t cursor, uint32_t first) {
    Plan plan = {cursor, protocol->data.kind[cursor], 0, 0, {0, 0}};
    uint32_t replaced = first < protocol->path.count ? lookup_child(protocol, cursor, first) : cursor;
    for (uint32_t segment = first; segment < protocol->path.count; segment++) {
        uint32_t code = plan_step(protocol, &plan, segment);
        if (code != 0) {
            return code;
        }
        if (segment + 1 < protocol->path.count) {
            plan.nodes++;
            plan.kind = container_kind_for(protocol, segment + 1);
            plan.parent = 0;
        }
    }
    return plan_room(protocol, &plan, replaced);
}

static void attach_member(Protocol *protocol, uint32_t object, uint32_t segment, uint32_t node) {
    uint32_t existing = lookup_child(protocol, object, segment);
    if (existing != 0) {
        node_replace(protocol, existing, node);
        return;
    }
    ProtocolText key = path_segment(protocol, segment);
    if (node_set_text(protocol, node, &key, false)) {
        node_append_child(protocol, object, node);
    }
}

static void attach_element(Protocol *protocol, uint32_t array, uint32_t segment, uint32_t node) {
    uint32_t index = 0;
    if (segment_position(protocol, array, segment, &index) != index_valid) {
        return;
    }
    uint32_t existing = node_child_at(protocol, array, index);
    if (existing != 0) {
        node_replace(protocol, existing, node);
        return;
    }
    while (protocol->data.child_count[array] < index) {
        node_append_child(protocol, array, node_allocate(protocol, node_null));
    }
    node_append_child(protocol, array, node);
}

static void attach(Protocol *protocol, uint32_t parent, uint32_t segment, uint32_t node) {
    if (protocol->data.kind[parent] == node_array) {
        attach_element(protocol, parent, segment, node);
    } else {
        attach_member(protocol, parent, segment, node);
    }
}

static void create_path(Protocol *protocol, uint32_t cursor, uint32_t first, uint32_t value) {
    uint32_t parent = cursor;
    for (uint32_t segment = first; segment + 1 < protocol->path.count; segment++) {
        uint32_t container = node_allocate(protocol, container_kind_for(protocol, segment + 1));
        attach(protocol, parent, segment, container);
        parent = container;
    }
    attach(protocol, parent, protocol->path.count - 1, value);
}

static void delete_at(Protocol *protocol, uint32_t cursor, uint32_t segment) {
    uint32_t child = 0;
    if (step_existing(protocol, cursor, segment, &child) != 0 || child == 0) {
        return;
    }
    if (protocol->data.kind[cursor] == node_object) {
        node_free_tree(protocol, child);
        return;
    }
    node_replace(protocol, child, node_allocate(protocol, node_null));
}

void data_apply(Protocol *protocol, uint32_t *root, uint32_t value) {
    if (protocol->path.count == 0) {
        node_free_tree(protocol, *root);
        *root = value != 0 ? value : node_allocate(protocol, node_object);
        return;
    }
    uint32_t cursor = *root;
    uint32_t segment = 0;
    if (walk_existing(protocol, &cursor, &segment) != 0) {
        return;
    }
    if (value == 0) {
        if (segment + 1 == protocol->path.count) {
            delete_at(protocol, cursor, segment);
        }
        return;
    }
    create_path(protocol, cursor, segment, value);
}

static uint32_t data_fail(Protocol *protocol, uint32_t code) {
    bool large = protocol->path.detail == limit_data || protocol->path.detail == limit_message;
    const char *place = large ? "/value" : "/path";
    ProtocolText path = {(const uint8_t *)place, text_size(place)};
    return protocol_fail_at(protocol, code, protocol->path.detail, &path);
}

static uint32_t value_fail(Protocol *protocol) {
    static const uint8_t path_text[] = "/value";
    ProtocolText path = {path_text, sizeof path_text - 1};
    return protocol_fail_at(protocol, records_code_validation_failed, "value is required", &path);
}

static uint32_t flat_fail(Protocol *protocol) {
    bool flat = protocol->message.flat_failed;
    protocol->path.detail = flat ? "Data path exceeds the flat path cap" : limit_message;
    return data_fail(protocol, flat ? records_code_data_error : records_code_validation_failed);
}

static void drop_null_value(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (message->data_root != 0 && protocol->data.kind[message->data_root] == node_null) {
        node_free_tree(protocol, message->data_root);
        message->data_root = 0;
    }
}

uint32_t commit_data(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    uint32_t root = protocol->surfaces.data_root[message->surface];
    uint32_t code = message->has_value ? window_apply(protocol) : value_fail(protocol);
    if (code != 0) {
        return code;
    }
    drop_null_value(protocol);
    ProtocolText source = {message->data_path, message->data_path_length};
    code = path_parse(protocol, &source);
    uint32_t cursor = root;
    uint32_t segment = 0;
    code = code == 0 ? walk_existing(protocol, &cursor, &segment) : code;
    code = code == 0 && message->data_root != 0 ? data_plan(protocol, cursor, segment) : code;
    if (code != 0) {
        return data_fail(protocol, code);
    }
    return flat_update(protocol, root, message->data_root) ? 0 : flat_fail(protocol);
}
