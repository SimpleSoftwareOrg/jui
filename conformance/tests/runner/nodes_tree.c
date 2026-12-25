#include <string.h>

#include "conformance/tests/runner/nodes.h"
#include "core/engine/engine.h"
#include "core/eval/eval.h"
#include "core/frame/names.h"
#include "protocol/src/internal.h"

enum { nodes_constant_bytes = 65536, tap_record_bytes = 128, tap_viewport_width = 1024, tap_viewport_height = 768 };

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
static uint32_t tap_sequence;
static uint64_t tap_time;
static _Alignas(8) uint8_t tap_bytes[tap_record_bytes];

static VTree *tree_of(void) {
    return &runner.model.tree;
}

void nodes_begin(void) {
    typed = 0;
    tap_sequence = 1;
    tap_time = 0;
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

void runner_nodes_fold(const uint8_t *records, uint32_t length) {
    uint32_t place = 0;
    while (active && place < length) {
        uint32_t size = records_check(records + place, length - place);
        if (size == 0) {
            return;
        }
        const void *view = records + place;
        const RecordsHeader *header = view;
        if (header->kind == records_kind_property) {
            keep_key(view);
        }
        JuiBytes record = {records + place, size};
        look(record.bytes, size);
        (void)jui_engine_apply(&engine, record);
        place += size;
    }
}

bool nodes_pending(uint32_t node) {
    JuiWalkNode walked;
    return jui_walk_node(&engine, node, &walked) && walked.kind == jui_kind_pending;
}

VText nodes_pending_ident(uint32_t node) {
    JuiWalkNode walked;
    bool found = jui_walk_node(&engine, node, &walked) && walked.component < records_cap_component;
    ProtocolText text = found ? slot_text(&runner.protocol, walked.component) : (ProtocolText){NULL, 0};
    VText ident = {text.bytes, text.length};
    return ident;
}

uint32_t nodes_model(uint32_t node) {
    JuiWalkNode walked;
    bool found = jui_walk_node(&engine, node, &walked) && walked.component < records_cap_component;
    return found ? runner.model.component[walked.component] : 0;
}

static uint32_t key_of(uint32_t node, VText name) {
    JuiWalkNode walked;
    NodeKey *entry = jui_walk_node(&engine, node, &walked) ? key_entry(walked.component, name) : NULL;
    return entry != NULL ? entry->key : RECORDS_NONE;
}

void nodes_typed(uint32_t booleans) {
    typed = booleans;
}

static bool flag_typed(uint32_t node, VText name) {
    VTree *tree = tree_of();
    VText type = vtree_text(tree, vtree_member(tree, nodes_model(node), vtree_cstring("component")));
    uint32_t names = typed == 0 ? 0 : vtree_member(tree, typed, type);
    for (uint32_t item = names == 0 ? 0 : tree->first[names]; item != 0; item = tree->next[item]) {
        if (vtree_same_text(vtree_text(tree, item), name)) {
            return true;
        }
    }
    return false;
}

static uint32_t constant_of(uint32_t node, VText name) {
    JuiValue value;
    JuiWalkProperty property = {{name.bytes, name.length}, key_of(node, name)};
    if (!jui_walk_value(&engine, node, &property, &value)) {
        return 0;
    }
    if (flag_typed(node, name)) {
        bool flag = jui_eval_boolean(&engine.expr, &engine.data, value);
        memset(&value, 0, sizeof value);
        value.type = jui_type_bool;
        value.flag = flag;
    }
    JuiSpace space = {constant, sizeof constant};
    return jui_expr_constant(&engine.expr, &engine.data, value, space);
}

uint32_t nodes_value(uint32_t node, VText name, uint32_t *value) {
    uint32_t size = constant_of(node, name);
    *value = size == 0 ? 0 : model_program_bytes(&runner.model, constant, size);
    return *value != 0 ? outcome_pass : outcome_fail;
}

bool nodes_binding(uint32_t node, VText name, VText *path) {
    JuiBytes bytes = {0, 0};
    JuiWalkProperty property = {{name.bytes, name.length}, key_of(node, name)};
    bool bound = jui_walk_binding(&engine, node, &property, &bytes);
    path->bytes = bytes.bytes;
    path->length = bytes.length;
    return bound;
}

VText nodes_pointer(uint32_t node) {
    JuiWalkNode walked;
    uint32_t length = sizeof pointer_text;
    bool found = jui_walk_node(&engine, node, &walked) && jui_data_pointer(&engine.data, walked.data, pointer_text, &length);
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

static uint64_t props_hash(uint32_t node) {
    VTree *tree = tree_of();
    uint32_t object = nodes_model(node);
    uint64_t hash = hash_basis;
    for (uint32_t member = object == 0 ? 0 : tree->first[object]; member != 0; member = tree->next[member]) {
        VText key = vtree_key(tree, member);
        if (own_property(key)) {
            uint32_t size = constant_of(node, key);
            hash = mix(mix(hash, key.bytes, key.length), constant, size);
        }
    }
    return hash;
}

static uint32_t metadata_of(uint32_t node) {
    uint32_t object = nodes_model(node);
    return object == 0 ? 0 : vtree_member(tree_of(), object, vtree_cstring("@metadata"));
}

static bool same_metadata(uint32_t kept, uint32_t now) {
    return (kept == 0 && now == 0) || (kept != 0 && now != 0 && vtree_equal(tree_of(), kept, now));
}

static bool matches(const NodeShot *last, const JuiWalkNode *walked) {
    bool same_part = last->component == walked->component && last->kind == walked->kind;
    return same_part && last->item == walked->item && last->parent == walked->parent;
}

static void carry(const NodeShot *last, NodeShot *shot, uint32_t metadata) {
    bool marked = !same_metadata(last->metadata, metadata);
    shot->metadata = marked ? (metadata == 0 ? 0 : vtree_copy(tree_of(), metadata)) : last->metadata;
    shot->emitted = last->emitted + (shot->props != last->props ? 1 : 0);
    shot->marked = last->marked + (marked ? 1 : 0);
    shot->created = last->created;
}

static void shoot(uint32_t node, const NodeShot *last, NodeShot *shot) {
    JuiWalkNode walked;
    (void)jui_walk_node(&engine, node, &walked);
    uint32_t metadata = metadata_of(node);
    shot->component = walked.component;
    shot->kind = walked.kind;
    shot->item = walked.item;
    shot->parent = walked.parent;
    shot->props = props_hash(node);
    if (last != NULL && matches(last, &walked)) {
        carry(last, shot, metadata);
        return;
    }
    shot->metadata = metadata == 0 ? 0 : vtree_copy(tree_of(), metadata);
    shot->emitted = 0;
    shot->marked = 0;
    shot->created = true;
}

bool nodes_a11y(uint32_t node, uint32_t *role, uint32_t *flags, VText *label) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (entry->node == node) {
            JuiBytes text = jui_frame_name(&engine, node, entry->text_offset, entry->text_length);
            *role = entry->role;
            *flags = entry->flags;
            *label = (VText){text.bytes, text.length};
            return true;
        }
    }
    return false;
}

bool nodes_occupies(uint32_t node) {
    const JuiFrame *frame = &engine.frame;
    bool hidden = (frame->hidden[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
    return node < frame->nodes && !hidden && sdk_height(frame->size[node]) > 0;
}

static void open_tap_record(RecordsWriter *writer) {
    records_writer_open(writer, tap_bytes, sizeof tap_bytes, tap_sequence);
    tap_sequence++;
}

static bool ensure_viewport(void) {
    if (engine.viewport != 0) {
        return true;
    }
    RecordsWriter writer;
    open_tap_record(&writer);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, 0);
    if (record == NULL) {
        return false;
    }
    record->width = tap_viewport_width;
    record->height = tap_viewport_height;
    record->scale = jui_scale_unit;
    JuiBytes bytes = {tap_bytes, records_writer_finish(&writer)};
    if (jui_engine_apply(&engine, bytes) != jui_apply_ok) {
        return false;
    }
    jui_engine_frame(&engine);
    return true;
}

static void pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    open_tap_record(&writer);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
    if (record == NULL) {
        return;
    }
    record->phase = phase;
    record->pos_x = (int32_t)(left * jui_pointer_unit);
    record->pos_y = (int32_t)(top * jui_pointer_unit);
    record->time = tap_time;
    JuiBytes bytes = {tap_bytes, records_writer_finish(&writer)};
    (void)jui_engine_apply(&engine, bytes);
}

static void pump_outbox(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    if (outbox.length > 0) {
        (void)protocol_receive(&runner.protocol, outbox.bytes, outbox.length);
    }
    jui_engine_outbox_clear(&engine);
}

bool nodes_tap(uint32_t node) {
    if (!ensure_viewport() || !nodes_occupies(node)) {
        return false;
    }
    const JuiFrame *frame = &engine.frame;
    uint32_t left = sdk_left(frame->point[node]) + sdk_width(frame->size[node]) / 2;
    uint32_t top = sdk_top(frame->point[node]) + sdk_height(frame->size[node]) / 2;
    tap_time = (engine.clock > tap_time ? engine.clock : tap_time) + jui_shown_us;
    pointer(records_pointer_down, left, top);
    pointer(records_pointer_up, left, top);
    nodes_settle();
    return true;
}

void nodes_settle(void) {
    jui_engine_frame(&engine);
    pump_outbox();
    next.count = jui_walk_count(&engine);
    for (uint32_t node = 0; node < next.count; node++) {
        shoot(node, node < current.count ? &current.shots[node] : NULL, &next.shots[node]);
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
