#include "core/a11y/a11y.h"

#include "core/frame/editing.h"
#include "core/frame/identity.h"
#include "core/frame/names.h"
#include "core/frame/scroll.h"

#include <string.h>

enum {
    word_bytes = 4,
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    byte_bits = 8,
    byte_mask = 255,
    word_bits = 32,
    id_mask = 0x7fffffff,
    field_id = 0,
    field_parent = 1,
    field_order = 2,
    field_role = 3,
    field_flags = 4,
    field_x = 5,
    field_y = 6,
    field_width = 7,
    field_height = 8,
    field_name = 9,
    field_value = 10,
    field_description = 11,
    field_positions = 12,
    word_cap = jui_a11y_node_words + jui_a11y_row_positions,
    joint_bytes = 2,
    item_text_bytes = jui_a11y_update_bytes - (1 + word_cap) * word_bytes,
    text_name = 0,
    text_value = 1,
    text_description = 2,
    text_count = 3
};

typedef struct {
    uint32_t words[word_cap];
    uint32_t word_count;
    JuiBytes texts[text_count];
} Node;

typedef struct {
    uint32_t node;
    uint32_t clip;
    JuiRect rect;
} Box;

static const uint64_t hash_basis = 14695981039346656037u;
static const uint64_t hash_prime = 1099511628211u;

static uint64_t mix_word(uint64_t hash, uint32_t word) {
    for (uint32_t shift = 0; shift < word_bits; shift += byte_bits) {
        hash = (hash ^ (word >> shift & byte_mask)) * hash_prime;
    }
    return hash;
}

static uint64_t hash_node(const Node *node) {
    uint64_t hash = hash_basis;
    for (uint32_t i = 0; i < node->word_count && i < word_cap; i++) {
        hash = mix_word(hash, node->words[i]);
    }
    for (uint32_t text = 0; text < text_count; text++) {
        for (uint32_t i = 0; i < node->texts[text].length; i++) {
            hash = (hash ^ node->texts[text].bytes[i]) * hash_prime;
        }
    }
    return hash;
}

static uint32_t device(uint32_t value, uint32_t scale) {
    return jui_low_half((uint64_t)value * scale / jui_scale_unit) & id_mask;
}

static uint32_t device_at(int32_t place, uint32_t scale) {
    int32_t moved = jui_signed_part((int64_t)place * scale / jui_scale_unit);
    return moved < 0 ? 0u - (uint32_t)-moved : (uint32_t)moved;
}

static uint32_t length_of(JuiSpan span) {
    return jui_unsigned_part((int64_t)span.end - span.start);
}

static JuiView seen_box(JuiA11yMirror *mirror, const JuiFrame *frame, Box box) {
    if (mirror->view_clip != box.clip) {
        mirror->view_clip = box.clip;
        mirror->view = jui_frame_view(frame, box.node, box.clip);
    }
    return jui_view_cut(jui_view_of(box.rect, jui_frame_outer_shift(frame, box.node)), mirror->view);
}

static void fill_box(JuiA11yMirror *mirror, const JuiEngine *engine, Box place, uint32_t *words) {
    JuiView box = seen_box(mirror, &engine->frame, place);
    uint32_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    words[field_x] = device_at(box.across.start, scale);
    words[field_y] = device_at(box.down.start, scale);
    words[field_width] = device(length_of(box.across), scale);
    words[field_height] = device(length_of(box.down), scale);
}

void jui_a11y_reset(JuiA11yMirror *mirror) {
    mirror->known = 0;
    mirror->next_known = 0;
    mirror->length = 0;
    mirror->pending = false;
}

static uint32_t parent_entry(const JuiA11yMirror *mirror, const JuiFrame *frame, uint32_t node) {
    uint32_t current = node;
    for (uint32_t depth = 0; depth < jui_frame_level_cap; depth++) {
        uint32_t parent = frame->parent[current];
        if (parent >= frame->nodes || parent == current) {
            return jui_a11y_none;
        }
        if (mirror->entry_of[parent] != jui_a11y_none) {
            return mirror->entry_of[parent];
        }
        current = parent;
    }
    return jui_a11y_none;
}

static void map_parents(JuiA11yMirror *mirror, const JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        mirror->parent_of[i] = parent_entry(mirror, frame, frame->a11y[i].node);
    }
}

static void map_entries(JuiA11yMirror *mirror, const JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->nodes && i < jui_frame_node_cap; i++) {
        mirror->entry_of[i] = jui_a11y_none;
    }
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t node = frame->a11y[i].node;
        if (node < frame->nodes && mirror->entry_of[node] == jui_a11y_none) {
            mirror->entry_of[node] = i;
        }
    }
    for (uint32_t i = 0; i <= jui_a11y_cap; i++) {
        mirror->order_next[i] = 0;
    }
    map_parents(mirror, frame);
}

static JuiBytes description_of(const JuiFrame *frame, uint32_t node) {
    JuiBytes found = {0, 0};
    for (uint32_t i = 0; i < frame->description_count; i++) {
        if (frame->descriptions[i].node == node) {
            found = (JuiBytes){frame->text + frame->descriptions[i].offset, frame->descriptions[i].length};
        }
    }
    return found;
}

static void fill_text(JuiEngine *engine, const JuiA11y *entry, Node *out) {
    const JuiFrame *frame = &engine->frame;
    out->texts[text_name] = jui_frame_name(engine, entry->node, entry->text_offset, entry->text_length);
    out->texts[text_value] = jui_frame_text(frame, entry->value_offset, entry->value_length);
    out->texts[text_description] = description_of(frame, entry->node);
    out->words[field_name] = out->texts[text_name].length;
    out->words[field_value] = entry->value_length;
    out->words[field_description] = out->texts[text_description].length;
}

static void place_item(const JuiFrame *frame, uint32_t node, uint32_t parent, Node *out) {
    out->words[field_flags] &= ~(uint32_t)sdk_a11y_positioned;
    bool numbered = parent != jui_a11y_none && (frame->a11y[parent].flags & sdk_a11y_positioned) != 0;
    if (!numbered || frame->parent[node] != frame->a11y[parent].node || out->words[field_role] != sdk_role_text) {
        return;
    }
    out->words[field_role] = sdk_role_listitem;
    out->words[field_flags] |= sdk_a11y_positioned;
    out->words[field_positions] = node - frame->first[frame->parent[node]] + 1;
    out->words[field_positions + 1] = frame->count[frame->parent[node]];
    out->word_count = word_cap;
}

static void join_item(Node *out) {
    static const uint8_t joint[joint_bytes] = {',', ' '};
    uint32_t described = out->texts[text_description].length;
    uint32_t length = out->texts[text_name].length + joint_bytes + described;
    bool item = out->words[field_role] == sdk_role_listitem && (out->words[field_flags] & sdk_a11y_positioned) != 0;
    if (!item || described == 0 || out->texts[text_value].length > 0 || length > item_text_bytes) {
        return;
    }
    out->texts[text_value] = (JuiBytes){joint, joint_bytes};
    out->words[field_name] = length;
    out->words[field_description] = 0;
}

static void fill_node(JuiA11yMirror *mirror, JuiEngine *engine, uint32_t index, Node *out) {
    const JuiFrame *frame = &engine->frame;
    const JuiA11y *entry = &frame->a11y[index];
    uint32_t node = entry->node;
    uint32_t parent = mirror->parent_of[index];
    memset(out->words, 0, sizeof out->words);
    out->word_count = jui_a11y_node_words;
    out->words[field_id] = jui_frame_identity(frame, node);
    out->words[field_parent] = parent != jui_a11y_none ? jui_frame_identity(frame, frame->a11y[parent].node) : 0;
    out->words[field_role] = entry->role;
    out->words[field_flags] = entry->flags;
    place_item(frame, node, parent, out);
    fill_box(mirror, engine, (Box){node, frame->clip[node], jui_frame_visible_box(frame, node)}, out->words);
    fill_text(engine, entry, out);
    join_item(out);
}

static uint32_t reading_flags(const JuiFrame *frame, uint32_t node) {
    const JuiScroll *rows = jui_frame_rows_at(frame, jui_frame_place(frame, node), sdk_axis_vertical);
    const JuiScroll *scroll = rows != 0 ? rows : jui_frame_scroll_of(frame, node);
    JuiToldRows told = jui_frame_told_rows(frame, node);
    bool back = told.first > told.top || (scroll != 0 && scroll->offset > 0);
    bool onward = told.last < told.bottom || (scroll != 0 && scroll->offset < jui_scroll_limit(scroll));
    return (back ? sdk_a11y_reads_back : 0) | (onward ? sdk_a11y_reads_on : 0);
}

static uint32_t state_flags(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t flags = reading_flags(frame, node);
    for (uint32_t i = 0; i < frame->target_count; i++) {
        flags |= frame->targets[i].node == node ? sdk_a11y_focusable : 0;
    }
    bool focused = engine->focus.row == frame->row[node] && engine->focus.item == frame->item[node];
    bool held = focused && ((flags & sdk_a11y_focusable) != 0 || jui_frame_unavailable(frame, node));
    return flags | (held ? sdk_a11y_focusable | sdk_a11y_focused : 0);
}

static uint32_t opened_entry(const JuiA11yMirror *mirror, const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t count = jui_frame_unchosen(engine) ? frame->a11y_count : 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t node = frame->a11y[i].node;
        if (engine->focus.row == frame->row[node] && engine->focus.item == frame->item[node]) {
            return (state_flags(engine, node) & sdk_a11y_focusable) != 0 ? mirror->parent_of[i] : i;
        }
    }
    return jui_a11y_none;
}

static uint32_t padded(uint32_t length) {
    return (length + word_bytes - 1) / word_bytes * word_bytes;
}

static void count_one(JuiA11yMirror *mirror) {
    uint32_t count = 0;
    memcpy(&count, mirror->bytes, sizeof count);
    count++;
    memcpy(mirror->bytes, &count, sizeof count);
}

static void put_texts(uint8_t *out, const Node *node) {
    for (uint32_t text = 0; text < text_count; text++) {
        if (node->texts[text].length > 0) {
            memcpy(out, node->texts[text].bytes, node->texts[text].length);
            out += node->texts[text].length;
        }
    }
}

static bool emit(JuiA11yMirror *mirror, const Node *node) {
    uint32_t head = node->word_count * word_bytes;
    uint32_t size = head + padded(node->texts[text_name].length + node->texts[text_value].length + node->texts[text_description].length);
    if (mirror->length + size > sizeof mirror->bytes) {
        mirror->pending = true;
        return false;
    }
    uint8_t *out = mirror->bytes + mirror->length;
    memset(out, 0, size);
    memcpy(out, node->words, head);
    put_texts(out + head, node);
    mirror->length += size;
    count_one(mirror);
    return true;
}

static uint32_t old_index(JuiA11yMirror *mirror, uint32_t identity, uint32_t hint) {
    if (hint < mirror->known && mirror->ids[hint] == identity) {
        return hint;
    }
    for (uint32_t i = 0; i < mirror->known; i++) {
        if (mirror->ids[i] == identity) {
            return i;
        }
    }
    return jui_a11y_none;
}

static void remember(JuiA11yMirror *mirror, uint32_t identity, uint32_t hash) {
    if (mirror->next_known < jui_a11y_entry_cap) {
        mirror->next_ids[mirror->next_known] = identity;
        mirror->next_hashes[mirror->next_known] = hash;
        mirror->next_known++;
    }
}

static void cut(Node *node, uint32_t room) {
    static const uint8_t order[text_count] = {text_name, text_description, text_value};
    for (uint32_t i = 0; i < text_count; i++) {
        JuiBytes *text = &node->texts[order[i]];
        if (text->length > room) {
            text->length = room;
            while (text->length > 0 && (text->bytes[text->length] & continuation_mask) == continuation_mark) {
                text->length--;
            }
            node->words[field_name + order[i]] = text->length;
            node->words[field_flags] |= sdk_a11y_shortened;
        }
        room -= text->length;
    }
}

static void send(JuiA11yMirror *mirror, Node *node, uint32_t hint) {
    cut(node, sizeof mirror->bytes - (1 + node->word_count) * word_bytes);
    uint32_t hash = jui_low_half(hash_node(node));
    uint32_t old = old_index(mirror, node->words[field_id], hint);
    bool known = old < jui_a11y_entry_cap;
    if (known) {
        mirror->seen[old] = 1;
    }
    bool same = known && mirror->hashes[old] == hash;
    bool sent = same || emit(mirror, node);
    remember(mirror, node->words[field_id], sent ? hash : 0);
}

static bool drawn_before(const JuiFrame *frame, uint32_t first, uint32_t second) {
    SdkPoint one = frame->point[frame->a11y[first].node];
    SdkPoint two = frame->point[frame->a11y[second].node];
    if (sdk_top(one) != sdk_top(two)) {
        return sdk_top(one) < sdk_top(two);
    }
    if (sdk_left(one) != sdk_left(two)) {
        return sdk_left(one) < sdk_left(two);
    }
    return first < second;
}

static uint32_t drawn_rank(const JuiA11yMirror *mirror, const JuiFrame *frame, uint32_t index) {
    uint32_t rank = 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        bool sibling = i != index && mirror->parent_of[i] == mirror->parent_of[index];
        rank += sibling && drawn_before(frame, i, index) ? 1 : 0;
    }
    return rank;
}

static uint32_t sibling_order(JuiA11yMirror *mirror, const JuiFrame *frame, uint32_t index) {
    uint32_t parent = mirror->parent_of[index];
    uint32_t sibling = parent != jui_a11y_none ? parent : jui_a11y_cap;
    uint32_t next = mirror->order_next[sibling];
    mirror->order_next[sibling] += 1;
    bool drawn = parent != jui_a11y_none && (frame->a11y[parent].flags & sdk_a11y_drawn_order) != 0;
    return drawn ? drawn_rank(mirror, frame, index) : next;
}

static void visit(JuiA11yMirror *mirror, JuiEngine *engine, uint32_t index, uint32_t opened) {
    const uint32_t held = sdk_a11y_focusable | sdk_a11y_focused;
    Node node;
    fill_node(mirror, engine, index, &node);
    node.words[field_order] = sibling_order(mirror, &engine->frame, index);
    uint32_t flags = state_flags(engine, engine->frame.a11y[index].node);
    bool chosen = opened == jui_a11y_none;
    node.words[field_flags] |= chosen ? flags : (flags & ~(uint32_t)sdk_a11y_focused) | (opened == index ? held : 0);
    send(mirror, &node, index);
}

static void visit_nodes(JuiA11yMirror *mirror, JuiEngine *engine) {
    uint32_t opened = opened_entry(mirror, engine);
    for (uint32_t i = 0; i < engine->frame.a11y_count; i++) {
        visit(mirror, engine, i, opened);
    }
}

static bool has_row(const JuiFrame *frame, uint32_t node, uint32_t row) {
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        if (entry->node == node && entry->row == row && entry->column == 0) {
            return true;
        }
    }
    return false;
}

static void place_row(JuiA11yMirror *mirror, const JuiFrame *frame, const JuiA11yRow *entry, Node *out) {
    uint32_t owner = entry->node < frame->nodes ? mirror->entry_of[entry->node] : jui_a11y_none;
    bool in_row = entry->column != 0 && has_row(frame, entry->node, entry->row);
    uint32_t sibling = owner != jui_a11y_none ? owner : jui_a11y_cap;
    uint32_t parent = owner != jui_a11y_none ? jui_frame_identity(frame, entry->node) : 0;
    out->words[field_parent] = in_row ? jui_frame_row_parent(frame, entry) : parent;
    out->words[field_order] = in_row ? entry->column - 1 : mirror->order_next[sibling];
    mirror->order_next[sibling] += in_row ? 0 : 1;
}

static void fill_row(JuiA11yMirror *mirror, JuiEngine *engine, const JuiA11yRow *entry, Node *out) {
    const JuiFrame *frame = &engine->frame;
    memset(out, 0, sizeof *out);
    out->word_count = word_cap;
    out->words[field_id] = jui_frame_row_identity(frame, entry);
    out->words[field_role] = entry->role;
    out->words[field_flags] = entry->flags | sdk_a11y_positioned;
    fill_box(mirror, engine, (Box){entry->node, frame->inner[entry->node], {entry->point, entry->size}}, out->words);
    out->texts[text_name] = jui_frame_name(engine, entry->node, entry->text_offset, entry->text_length);
    out->words[field_name] = out->texts[text_name].length;
    const uint32_t positions[jui_a11y_row_positions] = {entry->down[0], entry->down[1], entry->across[0], entry->across[1], entry->level};
    memcpy(out->words + field_positions, positions, sizeof positions);
}

static void visit_rows(JuiA11yMirror *mirror, JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        Node node;
        fill_row(mirror, engine, &frame->a11y_rows.rows[i], &node);
        place_row(mirror, frame, &frame->a11y_rows.rows[i], &node);
        send(mirror, &node, frame->a11y_count + i);
    }
}

static void remove_unseen(JuiA11yMirror *mirror) {
    for (uint32_t i = 0; i < mirror->known; i++) {
        if (mirror->seen[i] != 0) {
            continue;
        }
        Node gone;
        memset(&gone, 0, sizeof gone);
        gone.word_count = jui_a11y_node_words;
        gone.words[field_id] = mirror->ids[i];
        gone.words[field_flags] = sdk_a11y_removed;
        if (!emit(mirror, &gone)) {
            remember(mirror, mirror->ids[i], 0);
        }
    }
}

static uint32_t finish(JuiA11yMirror *mirror) {
    memcpy(mirror->ids, mirror->next_ids, sizeof mirror->ids);
    memcpy(mirror->hashes, mirror->next_hashes, sizeof mirror->hashes);
    mirror->known = mirror->next_known;
    uint32_t count = 0;
    memcpy(&count, mirror->bytes, sizeof count);
    return count > 0 ? mirror->length : 0;
}

uint32_t jui_a11y_update(JuiA11yMirror *mirror, JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    if (frame->applied) {
        mirror->pending = true;
        return 0;
    }
    map_entries(mirror, frame);
    memset(mirror->seen, 0, sizeof mirror->seen);
    memset(mirror->bytes, 0, word_bytes);
    mirror->length = word_bytes;
    mirror->pending = false;
    mirror->next_known = 0;
    mirror->view_clip = jui_a11y_none;
    visit_nodes(mirror, engine);
    visit_rows(mirror, engine);
    remove_unseen(mirror);
    return finish(mirror);
}
