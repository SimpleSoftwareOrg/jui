#include "item_keys.h"
#include "parts.h"

#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/motion.h"
#include "core/frame/names.h"
#include "core/frame/panels.h"

enum {
    held_rows = 32,
    searched_rows = 1024,
    held_least = 2,
    items_ahead = 32
};

static bool is_kind(const JuiEngine *engine, uint32_t row, uint32_t kind) {
    return jui_component_catalog(&engine->tables, row) == jui_catalog_basic && jui_component_kind(&engine->tables, row) == kind;
}

bool parts_is_list(const JuiEngine *engine, uint32_t row) {
    return is_kind(engine, row, jui_basic_list);
}

uint32_t parts_focus_item(const JuiEngine *engine) {
    const JuiFocus *focus = &engine->focus;
    const JuiScope *top = engine->scope_count > 0 ? &engine->scopes[engine->scope_count - 1] : 0;
    bool inside = top != 0 && top->row == focus->row && top->item == focus->item;
    return inside && is_kind(engine, focus->row, jui_basic_modal) ? focus->item ^ jui_dialog_bit : focus->item;
}

uint32_t parts_list_count(const JuiEngine *engine, uint32_t node) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return jui_children_count(children);
    }
    return jui_data_count(&engine->data, jui_data_find(&engine->data, engine->frame.context[node], path));
}

typedef struct Waiting {
    uint32_t rows[held_rows];
    uint32_t added;
    uint32_t taken;
} Waiting;

static void push(Waiting *waiting, uint32_t row) {
    if (row != jui_row_none && waiting->added - waiting->taken < held_rows) {
        waiting->rows[waiting->added % held_rows] = row;
        waiting->added++;
    }
}

static void push_children(const JuiEngine *engine, uint32_t row, Waiting *waiting) {
    JuiBytes children = jui_component_field(&engine->tables, row, jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (jui_children_template(children, &template_slot, &path)) {
        return;
    }
    uint32_t slot = 0;
    for (uint32_t i = 0; jui_children_at(children, i, &slot); i++) {
        push(waiting, jui_component_row(&engine->tables, slot));
    }
}

bool parts_holds_focus(const JuiEngine *engine, uint32_t row) {
    Waiting waiting = {{0}, 0, 0};
    push(&waiting, row);
    while (waiting.taken < waiting.added && waiting.taken < searched_rows) {
        uint32_t seen = waiting.rows[waiting.taken % held_rows];
        waiting.taken++;
        if (seen == engine->focus.row) {
            return true;
        }
        push_children(engine, seen, &waiting);
    }
    return false;
}

static bool is_kept(const JuiFrame *frame, uint32_t node) {
    return (frame->kept[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

static void keep(JuiFrame *frame, uint32_t node) {
    if (node < jui_frame_node_cap) {
        frame->kept[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
    }
}

static void add_listed_child(JuiEngine *engine, uint32_t node, uint32_t row) {
    uint32_t child = row != jui_row_none ? parts_add_node(&engine->frame, row, engine->frame.context[node], node) : jui_row_none;
    if (child != jui_row_none) {
        engine->frame.item[child] = engine->frame.item[node];
        engine->frame.index[child] = engine->frame.index[node];
    }
}

static uint32_t held_listed(const JuiEngine *engine, uint32_t node, JuiBytes children, uint32_t skipped) {
    if (parts_focus_item(engine) != engine->frame.item[node]) {
        return jui_row_none;
    }
    for (uint32_t i = 0; i < skipped; i++) {
        uint32_t row = parts_listed_row(engine, children, i);
        if (row != jui_row_none && parts_holds_focus(engine, row)) {
            return row;
        }
    }
    return jui_row_none;
}

static uint32_t listed_key(JuiBytes children, uint32_t index) {
    uint32_t slot = 0;
    return jui_children_at(children, index, &slot) ? slot + 1 : 0;
}

typedef struct {
    JuiBytes children;
    uint32_t count;
    const ItemSource *source;
} Search;

static uint32_t search(const JuiEngine *engine, const Search *searched, uint32_t index, uint32_t key) {
    if (searched->source != 0) {
        return item_found(engine, searched->source, index, key);
    }
    if (listed_key(searched->children, index) == key) {
        return index;
    }
    for (uint32_t i = 0; i < searched->count; i++) {
        if (listed_key(searched->children, i) == key) {
            return i;
        }
    }
    return jui_row_none;
}

static uint32_t start_found(JuiEngine *engine, uint32_t node, const Search *searched) {
    JuiAnchor anchor = *jui_frame_anchor(engine, node);
    uint32_t key = anchor_key(engine, node);
    uint32_t found = key != 0 ? search(engine, searched, anchor.index, key) : anchor.index;
    for (uint32_t i = 0; found == jui_row_none && i < engine->holds.count; i++) {
        const JuiHold *hold = &engine->holds.parts[i];
        if (hold->key != 0 && hold->place[0] >= 0 && hold->area == engine->frame.row[node]) {
            found = search(engine, searched, anchor.index, hold->key);
            anchor.place = jui_frame_scrolled(engine, node) + (uint32_t)hold->place[0];
        }
    }
    if (found != jui_row_none) {
        jui_frame_keep_scroll(engine, node, jui_frame_scrolled(engine, node), &anchor);
    }
    return found;
}

bool parts_is_dialog(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t parent = frame->parent[node];
    if (parent == jui_row_none || frame->row[parent] != frame->row[node] || (frame->item[parent] ^ frame->item[node]) != jui_dialog_bit) {
        return false;
    }
    uint32_t above = frame->parent[parent];
    return above == jui_row_none || frame->row[above] != frame->row[node];
}

typedef struct {
    uint32_t first;
    uint32_t end;
    uint32_t own;
} Listed;

static void listed_part(const JuiEngine *engine, uint32_t node, JuiBytes children, Listed *part) {
    uint32_t own = engine->frame.row[node];
    if (is_kind(engine, own, jui_basic_modal)) {
        uint32_t first = parts_is_dialog(engine, node) ? 1 : 0;
        bool opens = first == 0 && parts_listed_row(engine, children, 0) != jui_row_none && parts_listed_row(engine, children, 1) != jui_row_none;
        *part = (Listed){first, first + 1, opens ? own : jui_row_none};
        return;
    }
    uint32_t scrolls = parts_scrolls(engine, node);
    uint32_t apart = scrolls == sdk_value_scrolls_rest ? 1 : 0;
    if (scrolls != 0 && !jui_frame_is_pane(&engine->frame, node)) {
        *part = (Listed){0, apart, own};
    } else {
        *part = (Listed){apart, jui_children_count(children), jui_row_none};
    }
}

static void mark_own(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t child = frame->nodes - 1;
    if (child < frame->first[node]) {
        return;
    }
    bool own = frame->row[child] == frame->row[node];
    if (is_kind(engine, frame->row[node], jui_basic_modal)) {
        frame->item[child] ^= own || parts_is_dialog(engine, node) ? jui_dialog_bit : 0;
    } else if (own) {
        jui_frame_mark_pane(frame, child);
    }
}

static bool stays(const JuiEngine *engine, uint32_t row, uint32_t held) {
    return row != jui_row_none && (row == held || parts_says(engine, row, sdk_value_lifted));
}

static void add_listed(JuiEngine *engine, uint32_t node, JuiBytes children) {
    Listed part;
    listed_part(engine, node, children, &part);
    bool list = parts_is_list(engine, engine->frame.row[node]);
    uint32_t skipped = list ? anchor_start(engine, node, part.end, start_found(engine, node, &(Search){children, part.end, 0})) : 0;
    uint32_t held = held_listed(engine, node, children, skipped);
    uint32_t last = part.own != jui_row_none ? part.end + 1 : part.end;
    for (uint32_t i = part.first; i < last; i++) {
        uint32_t row = i < part.end ? parts_listed_row(engine, children, i) : part.own;
        if (i < skipped && !stays(engine, row, held)) {
            engine->frame.shift[node] = i == 0 ? 1 : engine->frame.shift[node];
            continue;
        }
        if (i < skipped) {
            keep(&engine->frame, engine->frame.nodes);
        }
        add_listed_child(engine, node, row);
    }
}

typedef struct {
    uint32_t index;
    uint32_t key;
} Item;

static void add_item(JuiEngine *engine, uint32_t node, const ItemSource *source, Item item) {
    JuiFrame *frame = &engine->frame;
    uint32_t child = parts_add_node(frame, source->row, jui_data_item(&engine->data, source->list, item.index), node);
    if (child == jui_row_none) {
        return;
    }
    frame->item[child] = item.key;
    frame->index[child] = item.index;
    if (item.key == parts_focus_item(engine)) {
        engine->focus.list = source->base;
        engine->focus.index = item.index;
    }
}

static void add_kept(JuiEngine *engine, uint32_t node, const ItemSource *source, uint32_t index) {
    keep(&engine->frame, engine->frame.nodes);
    add_item(engine, node, source, (Item){index, parts_focus_item(engine)});
}

static uint32_t window_end(JuiEngine *engine, uint32_t node, const ItemSource *source, uint32_t first) {
    uint32_t anchor = jui_frame_anchor(engine, node)->index;
    uint32_t ahead = engine->frame.ahead && anchor > first ? parts_min(anchor - first, items_ahead) : 0;
    uint32_t most = page_basic_kind(engine, node) == jui_basic_kind_count ? source->count : jui_list_window + ahead;
    uint32_t wanted = parts_min(source->count - first, most);
    return first + crowd_items(engine, node, wanted);
}

typedef struct {
    uint32_t first;
    uint32_t end;
} Span;

static void add_items(JuiEngine *engine, uint32_t node, const ItemSource *source, Span span) {
    ItemWindow window;
    for (window.first = span.first; window.first < span.end; window.first = window.end) {
        window.end = parts_min(window.first + jui_list_window, span.end);
        item_window(engine, source, &window);
        for (uint32_t index = window.first; index < window.end; index++) {
            add_item(engine, node, source, (Item){index, window.key[index - window.first]});
        }
    }
}

static uint32_t item_held(JuiEngine *engine, uint32_t node, const ItemSource *source) {
    bool own = engine->focus.item != jui_row_none && parts_holds_focus(engine, source->row);
    return own ? item_focused(engine, node, source) : jui_row_none;
}

static void add_template(JuiEngine *engine, uint32_t node, uint32_t template_slot, JuiBytes path) {
    ItemSource source = item_source(engine, node, template_slot, path);
    if (source.row == jui_row_none) {
        return;
    }
    bool list = parts_is_list(engine, engine->frame.row[node]);
    uint32_t first = list ? anchor_start(engine, node, source.count, start_found(engine, node, &(Search){{0, 0}, 0, &source})) : 0;
    uint32_t held = item_held(engine, node, &source);
    if (held != jui_row_none && held < first) {
        add_kept(engine, node, &source, held);
    }
    uint32_t end = window_end(engine, node, &source, first);
    engine->frame.shift[node] = first > 0 && held != 0 ? 1 : 0;
    add_items(engine, node, &source, (Span){first, end});
    if (held != jui_row_none && held >= end) {
        add_kept(engine, node, &source, held);
    }
}

static uint32_t listed_position(const JuiEngine *engine, JuiBytes children, uint32_t child) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->parent[child];
    uint32_t built = frame->first[node] + frame->count[node] - 1;
    for (uint32_t i = jui_children_count(children); i > 0; i--) {
        bool same = parts_listed_row(engine, children, i - 1) == frame->row[built];
        if (same && built == child) {
            return i - 1;
        }
        built -= same ? 1 : 0;
    }
    return jui_row_none;
}

static bool templated(JuiBytes children) {
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    return jui_children_template(children, &template_slot, &path);
}

static JuiBytes siblings(const JuiEngine *engine, uint32_t child) {
    return jui_component_field(&engine->tables, engine->frame.row[engine->frame.parent[child]], jui_field_children);
}

uint32_t parts_list_position(const JuiEngine *engine, uint32_t child) {
    JuiBytes children = siblings(engine, child);
    return templated(children) ? engine->frame.index[child] : listed_position(engine, children, child);
}

uint32_t parts_item_key(const JuiEngine *engine, uint32_t child) {
    const JuiFrame *frame = &engine->frame;
    return templated(siblings(engine, child)) ? frame->item[child] : jui_component_slot_id(&engine->tables, frame->row[child]) + 1;
}

uint32_t parts_list_held(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t first = frame->first[node];
    uint32_t last = first + frame->count[node] - 1;
    if (frame->count[node] < held_least) {
        return jui_row_none;
    }
    while (first < last && is_kept(frame, first)) {
        if (!parts_says(engine, frame->row[first], sdk_value_lifted)) {
            return first;
        }
        first++;
    }
    return is_kept(frame, last) ? last : jui_row_none;
}

__attribute__((minsize)) void parts_built(const JuiEngine *engine, uint32_t list, uint32_t axis, PartsBuilt *built) {
    const JuiFrame *frame = &engine->frame;
    uint32_t first = frame->first[list];
    uint32_t last = first + frame->count[list] - 1;
    while (first < last && (is_kept(frame, first) || jui_frame_hidden(frame, first))) {
        first++;
    }
    while (last > first && (is_kept(frame, last) || jui_frame_hidden(frame, last))) {
        last--;
    }
    uint32_t index = parts_list_position(engine, first);
    *built = (PartsBuilt){list, axis, first, last, index, index + last - first, parts_list_count(engine, list)};
}

static bool expand_template(JuiEngine *engine, uint32_t node, JuiBytes children) {
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path) || (parts_scrolls(engine, node) != 0 && !jui_frame_is_pane(&engine->frame, node))) {
        return false;
    }
    add_template(engine, node, template_slot, path);
    return true;
}

__attribute__((minsize)) static void add_face(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if (jui_frame_host(frame, node) != node && !jui_frame_is_pane(frame, node)) {
        return;
    }
    uint32_t child = frame->nodes;
    add_listed_child(engine, node, frame->row[node]);
    if (child < frame->nodes && !jui_frame_is_pane(frame, node)) {
        jui_frame_mark_pane(frame, child);
    }
}

__attribute__((minsize)) static bool left_out(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    bool asked = is_kind(engine, row, jui_basic_column) && jui_component_field(&engine->tables, row, jui_basic_column_shown).length > 0;
    if (asked && !jui_frame_passes(node, jui_basic_column_shown)) {
        jui_frame_leave_out(&engine->frame, node);
        return true;
    }
    return false;
}

__attribute__((noinline, minsize)) static void expand(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    frame->first[node] = frame->nodes;
    if (diagnose_node(engine, node) || frame->depth[node] + 1 >= jui_frame_level_cap || left_out(engine, node)) {
        return;
    }
    JuiBytes children = jui_component_field(&engine->tables, frame->row[node], jui_field_children);
    if (parts_scrolls(engine, node) == (sdk_value_scrolls_all | sdk_value_scrolls_rest)) {
        add_face(engine, node);
    } else if (children.length > 0 && !expand_template(engine, node, children)) {
        add_listed(engine, node, children);
        mark_own(engine, node);
    }
    frame->count[node] = frame->nodes - frame->first[node];
}

static void reset_inputs(JuiFrame *frame) {
    frame->drag_areas.count = 0;
    frame->editor_node = jui_row_none;
    frame->editor_flags = 0;
    frame->editor_style = sdk_style_body | sdk_text_one_line;
    memset(frame->masked, 0, sizeof frame->masked);
    memset(frame->text_editors, 0, sizeof frame->text_editors);
    memset(&frame->caret_rect, 0, sizeof frame->caret_rect);
    frame->selection_count = 0;
    frame->open_node = jui_row_none;
    frame->open_slot = jui_row_none;
    frame->shortcut_count = 0;
    frame->escape_node = jui_row_none;
    frame->shows = jui_row_none;
    frame->overlay_wanted = false;
}

static void reset_marks(JuiFrame *frame) {
    frame->target_floor = 0;
    frame->tooltip_seen = false;
    frame->losses = 0;
    memset(frame->hidden, 0, sizeof frame->hidden);
    memset(frame->unmounted, 0, sizeof frame->unmounted);
    memset(frame->left_out, 0, sizeof frame->left_out);
    memset(frame->kept, 0, sizeof frame->kept);
    memset(frame->rows, 0, sizeof frame->rows);
    memset(&frame->marks, 0, sizeof frame->marks);
}

static void reset_semantics(JuiFrame *frame) {
    frame->a11y_count = 0;
    frame->a11y_rows.count = 0;
    frame->a11y_rows.unseen = 0;
    frame->description_count = 0;
    frame->unread = 0;
    frame->applied = false;
}

static void reset_scrolls(JuiFrame *frame) {
    frame->scroll_count = 0;
    frame->rows_count = 0;
    frame->shift_node = jui_row_none;
}

void build_reset(JuiFrame *frame) {
    jui_motion_reset(frame);
    frame->nodes = 0;
    frame->point_count = 0;
    frame->text_used = 0;
    frame->clip_count = 0;
    frame->target_count = 0;
    reset_semantics(frame);
    reset_scrolls(frame);
    reset_marks(frame);
    frame->ink_count = 0;
    frame->overlay_count = 0;
    frame->modal_first = jui_row_none;
    frame->scope_mark_count = 0;
    frame->refused = 0;
    frame->crowded = false;
    frame->current = 0;
    frame->gone_from = jui_row_none;
    reset_inputs(frame);
}

bool build_nodes(JuiEngine *engine, bool only_if_it_fits) {
    JuiFrame *frame = &engine->frame;
    build_reset(frame);
    frame->refused = engine->item_states.dropped;
    uint32_t row = jui_surface_root(&engine->tables, engine->surface);
    if (row == jui_row_none) {
        return true;
    }
    (void)parts_add_node(frame, row, jui_data_root(&engine->data, engine->surface), jui_row_none);
    for (uint32_t node = 0; node < frame->nodes && !(only_if_it_fits && frame->crowded); node++) {
        expand(engine, node);
    }
    return !frame->crowded;
}
