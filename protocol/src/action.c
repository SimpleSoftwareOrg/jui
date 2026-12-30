#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { member_name = 0, member_context = 1, member_message = 2, member_count = 3 };

static const char *const member_names[member_count] = {"name", "context", "userMessage"};

static void find_members(const ConstantTree *tree, uint32_t *members) {
    uint32_t root = tree->count - 1;
    for (uint32_t i = 0; i < member_count; i++) {
        members[i] = tree_none;
    }
    for (uint32_t key = tree->first[root]; key != tree_none; key = tree->next[tree->next[key]]) {
        ProtocolText text = constant_text(tree, key);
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
    uint64_t session;
    uint32_t input;
    bool numbered;
    ProtocolText extensions;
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
    parts->session = protocol->press.session;
    parts->input = action->input;
    parts->numbered = protocol->press.numbered;
    return true;
}

static void write_action(ProtocolWriter *writer, const ConstantTree *tree, const ActionParts *parts) {
    writer_text(writer, "{\"version\":\"1.0\",\"action\":{\"name\":");
    constant_write(writer, tree, parts->members[member_name]);
    writer_member(writer, "surfaceId", false);
    writer_string(writer, parts->surface.bytes, parts->surface.length);
    writer_member(writer, "sourceComponentId", false);
    writer_string(writer, parts->component.bytes, parts->component.length);
    writer_member(writer, "timestamp", false);
    writer_raw(writer, "\"", 1);
    writer_timestamp(writer, parts->time);
    writer_raw(writer, "\"", 1);
}

static void host_extensions(Protocol *protocol, const RecordsAction *action, ActionParts *parts) {
    ProtocolActionMetadata *metadata = &protocol->action_metadata;
    bool held = metadata->held && metadata->cause == action->header.cause;
    parts->extensions.bytes = metadata->bytes;
    parts->extensions.length = held ? metadata->length : 0;
    metadata->held = false;
}

static bool write_digest(ProtocolWriter *writer, const ActionParts *parts, bool first) {
    if (parts->digest == 0) {
        return first;
    }
    writer_member(writer, extension_digest_key, first);
    writer_raw(writer, "\"", 1);
    writer_hex(writer, parts->digest);
    writer_raw(writer, "\"", 1);
    return false;
}

static bool write_press(ProtocolWriter *writer, const ActionParts *parts, bool first) {
    if (!parts->numbered) {
        return first;
    }
    writer_member(writer, extension_press_key, first);
    writer_raw(writer, "\"", 1);
    writer_hex(writer, parts->session);
    writer_raw(writer, "-", 1);
    writer_unsigned(writer, parts->input, 1);
    writer_raw(writer, "\"", 1);
    return false;
}

static void write_metadata(ProtocolWriter *writer, const ActionParts *parts) {
    if (parts->digest == 0 && !parts->numbered && parts->extensions.length == 0) {
        return;
    }
    writer_text(writer, ",\"metadata\":{\"extensions\":{");
    bool first = write_press(writer, parts, write_digest(writer, parts, true));
    writer_text(writer, first || parts->extensions.length == 0 ? "" : ",");
    writer_raw(writer, parts->extensions.bytes, parts->extensions.length);
    writer_text(writer, "}}");
}

static void write_action_tail(ProtocolWriter *writer, const ConstantTree *tree, const ActionParts *parts) {
    writer_member(writer, "context", false);
    if (parts->members[member_context] == tree_none) {
        writer_text(writer, "{}");
    } else {
        constant_write(writer, tree, parts->members[member_context]);
    }
    if (parts->members[member_message] != tree_none) {
        writer_member(writer, "userMessage", false);
        constant_write(writer, tree, parts->members[member_message]);
    }
    write_metadata(writer, parts);
    writer_text(writer, "}}");
}

static bool action_tree(Protocol *protocol, const uint8_t *record, const RecordsAction *action, ConstantTree *tree) {
    if (!constant_tree(protocol, record + action->payload.offset, action->payload.length, tree)) {
        return false;
    }
    return tree->ops[tree->count - 1].code == records_op_object;
}

static bool action_named(const ConstantTree *tree, ActionParts *parts) {
    find_members(tree, parts->members);
    uint32_t name = parts->members[member_name];
    return name != tree_none && tree->ops[name].code == records_op_string;
}

static bool action_line(Protocol *protocol, const ConstantTree *tree, const ActionParts *parts) {
    ProtocolWriter writer = json_writer(protocol);
    line_open(&writer, protocol);
    write_action(&writer, tree, parts);
    write_action_tail(&writer, tree, parts);
    line_close(&writer, protocol);
    json_commit(protocol, &writer);
    if (!writer.failed) {
        press_sent(protocol, parts->input);
    }
    return !writer.failed;
}

__attribute__((minsize)) bool action_json(Protocol *protocol, const uint8_t *record, bool *valid) {
    ConstantTree tree;
    RecordsAction action;
    ActionParts parts;
    memcpy(&action, record, sizeof action);
    host_extensions(protocol, &action, &parts);
    *valid = action_names(protocol, &action, &parts) && action_tree(protocol, record, &action, &tree);
    if (!*valid) {
        return false;
    }
    *valid = action_named(&tree, &parts);
    if (!*valid) {
        return false;
    }
    return action_line(protocol, &tree, &parts);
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
    return json_error_synced(protocol, &line);
}
