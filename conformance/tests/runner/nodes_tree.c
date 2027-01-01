#include <string.h>

#include "conformance/tests/runner/nodes.h"
#include "core/engine/engine.h"
#include "core/eval/eval.h"
#include "core/frame/names.h"
#include "protocol/src/internal.h"

enum { nodes_constant_bytes = 65536 };

static const uint64_t hash_basis = 14695981039346656037ull;
static const uint64_t hash_prime = 1099511628211ull;

typedef struct {
    uint32_t component;
    uint32_t key;
    uint32_t length;
    uint8_t name[nodes_name_bytes];
} NodeKey;

static JuiEngine engine;
static uint32_t typed;
static bool active;
static NodeFrame current;
static NodeFrame next;
static NodeKey keys[nodes_key_cap];
static uint32_t key_count;
static _Alignas(8) uint8_t constant[nodes_constant_bytes];
static uint8_t pointer_text[nodes_pointer_bytes];
static uint32_t raw_of[jui_frame_node_cap];
static uint32_t prev_of[jui_frame_node_cap];
static bool claimed[jui_frame_node_cap];

static VTree *tree_of(void) {
    return &runner.model.tree;
}

JuiEngine *nodes_engine(void) {
    return &engine;
}

void nodes_begin(void) {
    typed = 0;
    nodes_tap_reset();
    jui_engine_init(&engine);
    memset(&current, 0, sizeof current);
    key_count = 0;
    active = true;
}

void nodes_end(void) {
    active = false;
    current.count = 0;
}

const NodeFrame *nodes_frame(void) {
    return &current;
}

static NodeKey *key_entry(uint32_t component, VText name) {
    for (uint32_t i = 0; i < key_count; i++) {
        if (keys[i].component == component && vtree_same_text((VText){keys[i].name, keys[i].length}, name)) {
            return &keys[i];
        }
    }
    if (key_count == nodes_key_cap || name.length > nodes_name_bytes) {
        return NULL;
    }
    NodeKey *entry = &keys[key_count++];
    entry->component = component;
    entry->length = name.length;
    memcpy(entry->name, name.bytes, name.length);
    return entry;
}

static void keep_key(const RecordsProperty *record) {
    VText name = {records_span_bytes(&record->header, record->key_name), record->key_name.length};
    NodeKey *entry = key_entry(record->component, name);
    if (entry != NULL) {
        entry->key = record->key;
    }
}

static VText watched;
static bool watched_seen;

void nodes_watch(VText text) {
    watched = text;
    watched_seen = false;
}

bool nodes_watched_seen(void) {
    return watched_seen;
}

static void look(const uint8_t *bytes, uint32_t length) {
    for (uint32_t offset = 0; watched.length > 0 && watched.length <= length && offset <= length - watched.length; offset++) {
        watched_seen = watched_seen || memcmp(bytes + offset, watched.bytes, watched.length) == 0;
    }
}

static void fold_one(const uint8_t *bytes, uint32_t size) {
    const void *view = bytes;
    const RecordsHeader *header = view;
    if (header->kind == records_kind_property) {
        keep_key(view);
    }
    look(bytes, size);
    (void)jui_engine_apply(&engine, (JuiBytes){bytes, size});
    if (header->kind == records_kind_catalog) {
        nodes_announce_increment(view);
    }
}

void runner_nodes_fold(const uint8_t *records, uint32_t length) {
    uint32_t place = 0;
    while (active && place < length) {
        uint32_t size = records_check(records + place, length - place);
        if (size == 0) {
            return;
        }
        fold_one(records + place, size);
        place += size;
    }
}

uint32_t nodes_raw(uint32_t node) {
    return node < current.count ? raw_of[node] : jui_row_none;
}

bool nodes_pending(uint32_t node) {
    JuiWalkNode walked;
    return jui_walk_node(&engine, nodes_raw(node), &walked) && walked.kind == jui_kind_pending;
}

VText nodes_pending_ident(uint32_t node) {
    JuiWalkNode walked;
    bool found = jui_walk_node(&engine, nodes_raw(node), &walked) && walked.component < records_cap_component;
    ProtocolText text = found ? slot_text(&runner.protocol, walked.component) : (ProtocolText){NULL, 0};
    VText ident = {text.bytes, text.length};
    return ident;
}

static uint32_t raw_model(uint32_t raw) {
    JuiWalkNode walked;
    bool found = jui_walk_node(&engine, raw, &walked) && walked.component < records_cap_component;
    return found ? runner.model.component[walked.component] : 0;
}

uint32_t nodes_model(uint32_t node) {
    return raw_model(nodes_raw(node));
}

static uint32_t key_of(uint32_t raw, VText name) {
    JuiWalkNode walked;
    NodeKey *entry = jui_walk_node(&engine, raw, &walked) ? key_entry(walked.component, name) : NULL;
    return entry != NULL ? entry->key : RECORDS_NONE;
}

void nodes_typed(uint32_t booleans) {
    typed = booleans;
}

static bool flag_typed(uint32_t raw, VText name) {
    VTree *tree = tree_of();
    VText type = vtree_text(tree, vtree_member(tree, raw_model(raw), vtree_cstring("component")));
    uint32_t names = typed == 0 ? 0 : vtree_member(tree, typed, type);
    for (uint32_t item = names == 0 ? 0 : tree->first[names]; item != 0; item = tree->next[item]) {
        if (vtree_same_text(vtree_text(tree, item), name)) {
            return true;
        }
    }
    return false;
}

static uint32_t constant_of(uint32_t raw, VText name) {
    JuiValue value;
    JuiWalkProperty property = {{name.bytes, name.length}, key_of(raw, name)};
    if (!jui_walk_value(&engine, raw, &property, &value)) {
        return 0;
    }
    if (flag_typed(raw, name)) {
        bool flag = jui_eval_boolean(&engine.expr, &engine.data, value);
        memset(&value, 0, sizeof value);
        value.type = jui_type_bool;
        value.flag = flag;
    }
    JuiSpace space = {constant, sizeof constant};
    return jui_expr_constant(&engine.expr, &engine.data, value, space);
}

uint32_t nodes_value(uint32_t node, VText name, uint32_t *value) {
    uint32_t size = constant_of(nodes_raw(node), name);
    *value = size == 0 ? 0 : model_program_bytes(&runner.model, constant, size);
    return *value != 0 ? outcome_pass : outcome_fail;
}

static uint32_t data_at(uint32_t base, VText pointer, uint32_t *node) {
    JuiBytes path = {pointer.bytes, pointer.length};
    uint32_t found = jui_data_find(&engine.data, base, path);
    JuiSpace space = {constant, sizeof constant};
    JuiValue value;
    jui_expr_at(&engine.data, found, &value);
    uint32_t size = found != jui_data_none ? jui_expr_constant_raw(&engine.expr, &engine.data, &value, &space) : 0;
    *node = size == 0 ? 0 : model_program_bytes(&runner.model, constant, size);
    return *node != 0 ? outcome_pass : outcome_fail;
}

uint32_t nodes_data(VText pointer, uint32_t *node) {
    return data_at(jui_data_root(&engine.data, engine.surface), pointer, node);
}

uint32_t nodes_data_at(uint32_t node, VText pointer, uint32_t *value) {
    JuiWalkNode walked;
    uint32_t base = jui_walk_node(&engine, nodes_raw(node), &walked) ? walked.data : jui_data_none;
    return data_at(base, pointer, value);
}

bool nodes_binding(uint32_t node, VText name, VText *path) {
    uint32_t raw = nodes_raw(node);
    JuiBytes bytes = {0, 0};
    JuiWalkProperty property = {{name.bytes, name.length}, key_of(raw, name)};
    bool bound = jui_walk_binding(&engine, raw, &property, &bytes);
    path->bytes = bytes.bytes;
    path->length = bytes.length;
    return bound;
}

VText nodes_pointer(uint32_t node) {
    JuiWalkNode walked;
    uint32_t length = sizeof pointer_text;
    bool found = jui_walk_node(&engine, nodes_raw(node), &walked) && jui_data_pointer(&engine.data, walked.data, pointer_text, &length);
    VText text = {pointer_text, found ? length : 0};
    return text;
}

static uint64_t mix(uint64_t hash, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        hash = (hash ^ bytes[i]) * hash_prime;
    }
    return hash;
}

static bool own_property(VText key) {
    bool reserved = vtree_same_text(key, vtree_cstring("id")) || vtree_same_text(key, vtree_cstring("component"));
    return key.length > 0 && key.bytes[0] != '@' && !reserved;
}

static uint64_t props_hash(uint32_t raw) {
    VTree *tree = tree_of();
    uint32_t object = raw_model(raw);
    uint64_t hash = hash_basis;
    for (uint32_t member = object == 0 ? 0 : tree->first[object]; member != 0; member = tree->next[member]) {
        VText key = vtree_key(tree, member);
        if (own_property(key)) {
            uint32_t size = constant_of(raw, key);
            hash = mix(mix(hash, key.bytes, key.length), constant, size);
        }
    }
    return hash;
}

static uint32_t metadata_of(uint32_t raw) {
    uint32_t object = raw_model(raw);
    return object == 0 ? 0 : vtree_member(tree_of(), object, vtree_cstring("@metadata"));
}

static bool same_metadata(uint32_t kept, uint32_t now) {
    return (kept == 0 && now == 0) || (kept != 0 && now != 0 && vtree_equal(tree_of(), kept, now));
}

static bool same_parent(const NodeShot *last, uint32_t parent) {
    if (parent == jui_row_none) {
        return last->parent == jui_row_none;
    }
    return prev_of[parent] != jui_row_none && last->parent == prev_of[parent];
}

static bool matches(const NodeShot *last, const JuiWalkNode *walked, uint32_t parent) {
    bool same_part = last->component == walked->component && last->kind == walked->kind;
    return same_part && last->item == walked->item && same_parent(last, parent);
}

static const NodeShot *find_last(uint32_t slot, const JuiWalkNode *walked, uint32_t parent) {
    if (slot < current.count && !claimed[slot] && matches(&current.shots[slot], walked, parent)) {
        claimed[slot] = true;
        prev_of[slot] = slot;
        return &current.shots[slot];
    }
    for (uint32_t i = 0; i < current.count; i++) {
        if (!claimed[i] && matches(&current.shots[i], walked, parent)) {
            claimed[i] = true;
            prev_of[slot] = i;
            return &current.shots[i];
        }
    }
    prev_of[slot] = jui_row_none;
    return NULL;
}

static void carry(const NodeShot *last, NodeShot *shot, uint32_t metadata) {
    bool marked = !same_metadata(last->metadata, metadata);
    shot->metadata = marked ? (metadata == 0 ? 0 : vtree_copy(tree_of(), metadata)) : last->metadata;
    shot->emitted = last->emitted + (shot->props != last->props ? 1 : 0);
    shot->marked = last->marked + (marked ? 1 : 0);
    shot->created = last->created;
}

static void shoot(uint32_t raw, uint32_t parent, uint32_t slot, NodeShot *shot) {
    JuiWalkNode walked;
    (void)jui_walk_node(&engine, raw, &walked);
    uint32_t metadata = metadata_of(raw);
    shot->component = walked.component;
    shot->kind = walked.kind;
    shot->item = walked.item;
    shot->parent = parent;
    shot->props = props_hash(raw);
    const NodeShot *last = find_last(slot, &walked, parent);
    if (last != NULL) {
        carry(last, shot, metadata);
        return;
    }
    shot->metadata = metadata == 0 ? 0 : vtree_copy(tree_of(), metadata);
    shot->emitted = 0;
    shot->marked = 0;
    shot->created = true;
}

bool nodes_a11y(uint32_t node, uint32_t *role, uint32_t *flags, VText *label) {
    uint32_t raw = nodes_raw(node);
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; raw < frame->nodes && i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (entry->node == raw) {
            JuiBytes text = jui_frame_name(&engine, raw, entry->text_offset, entry->text_length);
            *role = entry->role;
            *flags = entry->flags;
            *label = (VText){text.bytes, text.length};
            return true;
        }
    }
    return false;
}

bool nodes_occupies(uint32_t node) {
    uint32_t raw = nodes_raw(node);
    const JuiFrame *frame = &engine.frame;
    bool hidden = raw < frame->nodes && (frame->hidden[raw / jui_frame_hidden_bits] >> (raw % jui_frame_hidden_bits) & 1) != 0;
    return raw < frame->nodes && !hidden && sdk_height(frame->size[raw]) > 0;
}

static bool is_dialog(uint32_t raw) {
    const JuiFrame *frame = &engine.frame;
    uint32_t parent = frame->parent[raw];
    if (parent == jui_row_none || frame->row[parent] != frame->row[raw] || (frame->item[parent] ^ frame->item[raw]) != jui_dialog_bit) {
        return false;
    }
    uint32_t above = frame->parent[parent];
    return above == jui_row_none || frame->row[above] != frame->row[raw];
}

static void pump_outbox(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t refused = runner.protocol.refused;
    uint32_t taken = outbox.length == 0 ? 0 : protocol_receive(&runner.protocol, outbox.bytes, outbox.length);
    if (taken < outbox.length || runner.protocol.refused != refused) {
        runner_say("the protocol did not take what the page sent");
        runner.model.refused++;
    }
    jui_engine_outbox_clear(&engine);
}

static void enqueue_view(uint32_t raw, uint32_t parent) {
    uint32_t slot = next.count++;
    raw_of[slot] = raw;
    shoot(raw, parent, slot, &next.shots[slot]);
}

static void enqueue_plain(uint32_t owner, uint32_t parent) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t inner = frame->first[owner]; inner < frame->first[owner] + frame->count[owner]; inner++) {
        JuiWalkNode walked;
        if (jui_walk_node(&engine, inner, &walked) && walked.mounted && !is_dialog(inner)) {
            enqueue_view(inner, parent);
        }
    }
}

static void expand_view(uint32_t raw, uint32_t parent) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t child = frame->first[raw]; child < frame->first[raw] + frame->count[raw]; child++) {
        JuiWalkNode walked;
        if (!jui_walk_node(&engine, child, &walked) || !walked.mounted) {
            continue;
        }
        if (is_dialog(child)) {
            enqueue_plain(child, parent);
        } else {
            enqueue_view(child, parent);
        }
    }
}

void nodes_settle(void) {
    jui_engine_frame(&engine);
    pump_outbox();
    next.count = 0;
    memset(claimed, 0, sizeof claimed);
    JuiWalkNode walked;
    if (jui_walk_count(&engine) > 0 && jui_walk_node(&engine, 0, &walked) && walked.mounted) {
        enqueue_view(0, jui_row_none);
    }
    for (uint32_t view = 0; view < next.count; view++) {
        expand_view(raw_of[view], view);
    }
    current = next;
}

void nodes_step(void) {
    for (uint32_t node = 0; node < current.count; node++) {
        current.shots[node].emitted = 0;
        current.shots[node].marked = 0;
        current.shots[node].created = false;
    }
}
