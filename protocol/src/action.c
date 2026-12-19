#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { no_op = UINT16_MAX, object_pair = 2, member_name = 0, member_context = 1, member_message = 2, member_count = 3 };

typedef struct {
    const uint8_t *program;
    uint32_t length;
    uint32_t count;
    uint16_t *first;
    uint16_t *next;
    uint16_t *parent;
    uint16_t *stack;
    bool *key;
    uint32_t *limbs;
    const RecordsOp *ops;
} Tree;

static const char *const member_names[member_count] = {"name", "context", "userMessage"};

static uint32_t pops_of(const RecordsOp *instruction) {
    if (instruction->code == records_op_list) {
        return instruction->count;
    }
    return instruction->code == records_op_object ? instruction->count * object_pair : 0;
}

static void tree_link(Tree *tree, uint16_t *stack, uint32_t *depth, uint32_t node) {
    const RecordsOp *instruction = &tree->ops[node];
    uint32_t pops = pops_of(instruction);
    uint32_t base = *depth - pops;
    tree->first[node] = pops > 0 ? stack[base] & UINT16_MAX : no_op;
    tree->parent[node] = no_op;
    tree->next[node] = no_op;
    tree->key[node] = false;
    for (uint32_t i = base; i < *depth; i++) {
        tree->parent[stack[i]] = node & UINT16_MAX;
        tree->next[stack[i]] = i + 1 < *depth ? stack[i + 1] & UINT16_MAX : no_op;
        tree->key[stack[i]] = instruction->code == records_op_object && (i - base) % object_pair == 0;
    }
    stack[base] = node & UINT16_MAX;
    *depth = base + 1;
}

static bool tree_build(Tree *tree, RecordsOp *ops) {
    uint32_t depth = 0;
    for (uint32_t node = 0; node < tree->count; node++) {
        if (!records_program_op(tree->program, tree->length, node, &ops[node]) || pops_of(&ops[node]) > depth) {
            return false;
        }
        tree_link(tree, tree->stack, &depth, node);
    }
    return depth == 1 && ops[tree->count - 1].code == records_op_object;
}

static ProtocolText tree_text(const Tree *tree, uint32_t node) {
    ProtocolText text = {tree->program + tree->ops[node].offset, tree->ops[node].length};
    return text;
}

static bool is_container(const Tree *tree, uint32_t node) {
    return tree->ops[node].code == records_op_list || tree->ops[node].code == records_op_object;
}

static void enter_node(ProtocolWriter *writer, const Tree *tree, uint32_t node) {
    uint32_t code = tree->ops[node].code;
    ProtocolText text = tree_text(tree, node);
    double number = 0.0;
    if (code == records_op_string) {
        writer_string(writer, text.bytes, text.length);
        writer_raw(writer, ":", tree->key[node] ? 1 : 0);
    } else if (code == records_op_number) {
        memcpy(&number, text.bytes, sizeof number);
        writer_number(writer, number, tree->limbs);
    } else if (is_container(tree, node)) {
        writer_raw(writer, code == records_op_list ? "[" : "{", 1);
    } else {
        writer_text(writer, code == records_op_true ? "true" : code == records_op_false ? "false" : "null");
    }
}

static void close_node(ProtocolWriter *writer, const Tree *tree, uint32_t node) {
    if (is_container(tree, node)) {
        writer_raw(writer, tree->ops[node].code == records_op_list ? "]" : "}", 1);
    }
}

static uint32_t leave_node(ProtocolWriter *writer, const Tree *tree, uint32_t node, uint32_t root) {
    uint32_t cursor = node;
    while (cursor != root) {
        if (tree->next[cursor] != no_op) {
            writer_raw(writer, ",", tree->key[cursor] ? 0 : 1);
            return tree->next[cursor];
        }
        cursor = tree->parent[cursor];
        close_node(writer, tree, cursor);
    }
    return no_op;
}

static void write_tree(ProtocolWriter *writer, const Tree *tree, uint32_t root) {
    uint32_t node = root;
    while (node != no_op && !writer->failed) {
        enter_node(writer, tree, node);
        if (is_container(tree, node) && tree->first[node] != no_op) {
            node = tree->first[node];
            continue;
        }
        close_node(writer, tree, node);
        node = leave_node(writer, tree, node, root);
    }
}

static void find_members(const Tree *tree, uint32_t *members) {
    uint32_t root = tree->count - 1;
    for (uint32_t i = 0; i < member_count; i++) {
        members[i] = no_op;
    }
    for (uint32_t key = tree->first[root]; key != no_op; key = tree->next[tree->next[key]]) {
        ProtocolText text = tree_text(tree, key);
        for (uint32_t i = 0; i < member_count; i++) {
            members[i] = text_is(&text, member_names[i]) ? tree->next[key] : members[i];
        }
    }
}

typedef struct {
    ProtocolText surface;
    ProtocolText component;
    uint64_t time;
    uint64_t digest;
    uint32_t members[member_count];
} ActionParts;

static bool action_names(const Protocol *protocol, const RecordsAction *action, ActionParts *parts) {
    if (action->surface >= records_cap_surface || !protocol->surfaces.active[action->surface]) {
        return false;
    }
    if (action->component >= records_cap_component || protocol->slots.surface[action->component] != action->surface) {
        return false;
    }
    parts->surface = surface_id(protocol, action->surface);
    parts->component = slot_text(protocol, action->component);
    parts->time = action->time;
    parts->digest = action->digest;
    return true;
}

static void write_action(ProtocolWriter *writer, const Tree *tree, const ActionParts *parts) {
    writer_text(writer, "{\"version\":\"1.0\",\"action\":{\"name\":");
    write_tree(writer, tree, parts->members[member_name]);
    writer_member(writer, "surfaceId", false);
    writer_string(writer, parts->surface.bytes, parts->surface.length);
    writer_member(writer, "sourceComponentId", false);
    writer_string(writer, parts->component.bytes, parts->component.length);
    writer_member(writer, "timestamp", false);
    writer_raw(writer, "\"", 1);
    writer_timestamp(writer, parts->time);
    writer_raw(writer, "\"", 1);
}

static void write_metadata(ProtocolWriter *writer, uint64_t digest) {
    if (digest == 0) {
        return;
    }
    writer_text(writer, ",\"metadata\":{\"extensions\":{");
    writer_member(writer, extension_digest_key, true);
    writer_raw(writer, "\"", 1);
    writer_hex(writer, digest);
    writer_text(writer, "\"}}");
}

static void write_action_tail(ProtocolWriter *writer, const Tree *tree, const ActionParts *parts) {
    writer_member(writer, "context", false);
    if (parts->members[member_context] == no_op) {
        writer_text(writer, "{}");
    } else {
        write_tree(writer, tree, parts->members[member_context]);
    }
    if (parts->members[member_message] != no_op) {
        writer_member(writer, "userMessage", false);
        write_tree(writer, tree, parts->members[member_message]);
    }
    write_metadata(writer, parts->digest);
    writer_text(writer, "}}\n");
}

static bool action_tree(Protocol *protocol, const uint8_t *record, const RecordsAction *action, Tree *tree) {
    RecordsProgram head = {0, 0};
    tree->program = record + action->payload.offset;
    tree->length = action->payload.length;
    tree->ops = protocol->scratch;
    tree->first = protocol->tree.first;
    tree->next = protocol->tree.next;
    tree->parent = protocol->tree.parent;
    tree->stack = protocol->tree.stack;
    tree->key = protocol->tree.key;
    tree->limbs = protocol->limbs;
    if (tree->length < sizeof head || !records_program_check(tree->program, tree->length, true)) {
        return false;
    }
    memcpy(&head, tree->program, sizeof head);
    tree->count = head.op_count;
    return tree_build(tree, protocol->scratch);
}

static bool action_named(const Tree *tree, ActionParts *parts) {
    find_members(tree, parts->members);
    uint32_t name = parts->members[member_name];
    return name != no_op && tree->ops[name].code == records_op_string;
}

bool action_json(Protocol *protocol, const uint8_t *record, bool *valid) {
    Tree tree;
    RecordsAction action;
    ActionParts parts;
    memcpy(&action, record, sizeof action);
    *valid = action_names(protocol, &action, &parts) && action_tree(protocol, record, &action, &tree);
    if (!*valid) {
        return false;
    }
    *valid = action_named(&tree, &parts);
    if (!*valid) {
        return false;
    }
    ProtocolWriter writer = json_writer(protocol);
    write_action(&writer, &tree, &parts);
    write_action_tail(&writer, &tree, &parts);
    json_commit(protocol, &writer);
    return !writer.failed;
}

bool error_json(Protocol *protocol, const uint8_t *record, bool *valid) {
    RecordsError error;
    memcpy(&error, record, sizeof error);
    ProtocolText path = {record + error.path.offset, error.path.length};
    ProtocolText message = {record + error.message.offset, error.message.length};
    ProtocolText surface = {NULL, 0};
    bool known = error.surface < records_cap_surface && protocol->surfaces.active[error.surface];
    *valid = error.code > 0 && error.code < records_code_count;
    if (!*valid) {
        return false;
    }
    surface = known ? surface_id(protocol, error.surface) : surface;
    ProtocolError line = {error.code, known ? &surface : NULL, path, message};
    return json_error_text(protocol, &line);
}
