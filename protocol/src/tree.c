#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { object_pair = 2 };

static uint32_t pops_of(const RecordsOp *instruction) {
    if (instruction->code == records_op_list) {
        return instruction->count;
    }
    return instruction->code == records_op_object ? instruction->count * object_pair : 0;
}

static void tree_link(ConstantTree *tree, uint16_t *stack, uint32_t *depth, uint32_t node) {
    const RecordsOp *instruction = &tree->ops[node];
    uint32_t pops = pops_of(instruction);
    uint32_t base = *depth - pops;
    tree->first[node] = pops > 0 ? stack[base] & UINT16_MAX : tree_none;
    tree->parent[node] = tree_none;
    tree->next[node] = tree_none;
    tree->key[node] = false;
    for (uint32_t i = base; i < *depth; i++) {
        tree->parent[stack[i]] = node & UINT16_MAX;
        tree->next[stack[i]] = i + 1 < *depth ? stack[i + 1] & UINT16_MAX : tree_none;
        tree->key[stack[i]] = instruction->code == records_op_object && (i - base) % object_pair == 0;
    }
    stack[base] = node & UINT16_MAX;
    *depth = base + 1;
}

static bool tree_build(ConstantTree *tree, RecordsOp *ops) {
    uint32_t depth = 0;
    for (uint32_t node = 0; node < tree->count; node++) {
        if (!records_program_op(tree->program, tree->length, node, &ops[node]) || pops_of(&ops[node]) > depth) {
            return false;
        }
        tree_link(tree, tree->stack, &depth, node);
    }
    return depth == 1;
}

static void tree_bind(Protocol *protocol, const uint8_t *program, uint32_t length, ConstantTree *tree) {
    tree->program = program;
    tree->length = length;
    tree->ops = protocol->scratch;
    tree->first = protocol->tree.first;
    tree->next = protocol->tree.next;
    tree->parent = protocol->tree.parent;
    tree->stack = protocol->tree.stack;
    tree->key = protocol->tree.key;
    tree->limbs = protocol->limbs;
    tree->count = 0;
}

bool constant_tree(Protocol *protocol, const uint8_t *program, uint32_t length, ConstantTree *tree) {
    RecordsProgram head = {0, 0};
    tree_bind(protocol, program, length, tree);
    if (length < sizeof head || !records_program_check(program, length, true)) {
        return false;
    }
    memcpy(&head, program, sizeof head);
    tree->count = head.op_count;
    return tree_build(tree, protocol->scratch);
}

static bool constants_only(const ConstantTree *tree) {
    for (uint32_t node = 0; node < tree->count; node++) {
        uint32_t code = tree->ops[node].code;
        bool computed = code == records_op_path || code == records_op_call || code == records_op_index;
        if (computed || code == records_op_component || code == records_op_concat) {
            return false;
        }
    }
    return tree->ops[tree->count - 1].code == records_op_object;
}

bool constant_call(Protocol *protocol, ProtocolText program, ConstantTree *tree, RecordsOp *call) {
    RecordsProgram head = {0, 0};
    tree_bind(protocol, program.bytes, program.length, tree);
    if (program.length < sizeof head || !records_program_check(program.bytes, program.length, false)) {
        return false;
    }
    memcpy(&head, program.bytes, sizeof head);
    bool called = head.op_count > 1 && records_program_op(program.bytes, program.length, head.op_count - 1, call);
    if (!called || call->code != records_op_call) {
        return false;
    }
    tree->count = head.op_count - 1;
    return tree_build(tree, protocol->scratch) && constants_only(tree);
}

ProtocolText constant_text(const ConstantTree *tree, uint32_t node) {
    ProtocolText text = {tree->program + tree->ops[node].offset, tree->ops[node].length};
    return text;
}

static bool is_container(const ConstantTree *tree, uint32_t node) {
    return tree->ops[node].code == records_op_list || tree->ops[node].code == records_op_object;
}

static void enter_node(ProtocolWriter *writer, const ConstantTree *tree, uint32_t node) {
    uint32_t code = tree->ops[node].code;
    ProtocolText text = constant_text(tree, node);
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

static void close_node(ProtocolWriter *writer, const ConstantTree *tree, uint32_t node) {
    if (is_container(tree, node)) {
        writer_raw(writer, tree->ops[node].code == records_op_list ? "]" : "}", 1);
    }
}

static uint32_t leave_node(ProtocolWriter *writer, const ConstantTree *tree, uint32_t node, uint32_t root) {
    uint32_t cursor = node;
    while (cursor != root) {
        if (tree->next[cursor] != tree_none) {
            writer_raw(writer, ",", tree->key[cursor] ? 0 : 1);
            return tree->next[cursor];
        }
        cursor = tree->parent[cursor];
        close_node(writer, tree, cursor);
    }
    return tree_none;
}

void constant_write(ProtocolWriter *writer, const ConstantTree *tree, uint32_t root) {
    uint32_t node = root;
    while (node != tree_none && !writer->failed) {
        enter_node(writer, tree, node);
        if (is_container(tree, node) && tree->first[node] != tree_none) {
            node = tree->first[node];
            continue;
        }
        close_node(writer, tree, node);
        node = leave_node(writer, tree, node, root);
    }
}
