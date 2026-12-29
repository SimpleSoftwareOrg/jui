#include "item_keys.h"
#include "core/frame/refuse.h"

static const uint32_t item_mix = 0x9E3779B1u;

static uint32_t first_key(const JuiEngine *engine, uint32_t node) {
    uint32_t slot = jui_component_slot_id(&engine->tables, engine->frame.row[node]);
    return ((engine->frame.item[node] + 1) * item_mix + slot + 1) * item_mix;
}

ItemSource item_source(const JuiEngine *engine, uint32_t node, uint32_t template_slot, JuiBytes path) {
    uint32_t list = jui_data_find(&engine->data, engine->frame.context[node], path);
    uint32_t row = jui_component_row(&engine->tables, template_slot);
    return (ItemSource){row, list, first_key(engine, node), jui_data_count(&engine->data, list)};
}

static uint32_t index_key(const ItemSource *source, uint32_t index) {
    uint32_t key = source->base + index;
    return key == jui_row_none ? 0 : key;
}

static uint32_t number_hash(JuiNumber number) {
    JuiBytes mantissa = {(const uint8_t *)&number.mantissa, sizeof number.mantissa};
    return jui_bytes_hash(mantissa) + number.scale;
}

static uint32_t own_key(const JuiEngine *engine, const ItemSource *source, uint32_t element) {
    static const uint8_t field[] = {'i', 'd'};
    uint32_t value = jui_data_find(&engine->data, element, (JuiBytes){field, sizeof field});
    JuiBytes text = jui_data_text(&engine->data, value);
    bool number = jui_data_kind(&engine->data, value) == jui_kind_number;
    if (!number && text.length == 0) {
        return jui_row_none;
    }
    uint32_t hash = number ? number_hash(jui_data_number(&engine->data, value)) : jui_bytes_hash(text);
    uint32_t key = (source->base ^ hash) * item_mix;
    return key - source->base < source->count ? jui_row_none : key;
}

static void settle_doubles(const JuiEngine *engine, const ItemSource *source, ItemWindow *window) {
    const JuiData *data = &engine->data;
    for (uint32_t element = data->first[source->list]; element != jui_data_none && data->slot[element] < window->end; element = data->next[element]) {
        uint32_t key = own_key(engine, source, element);
        uint32_t after = data->slot[element] + 1;
        for (uint32_t i = after > window->first ? after : window->first; i < window->end && key != jui_row_none; i++) {
            uint32_t *held = &window->key[i - window->first];
            *held = *held == key ? index_key(source, i) : *held;
        }
    }
}

void item_window(const JuiEngine *engine, const ItemSource *source, ItemWindow *window) {
    bool array = jui_data_kind(&engine->data, source->list) == jui_kind_array;
    for (uint32_t index = window->first; index < window->end; index++) {
        uint32_t key = array ? own_key(engine, source, jui_data_item(&engine->data, source->list, index)) : jui_row_none;
        window->key[index - window->first] = key != jui_row_none ? key : index_key(source, index);
    }
    if (array) {
        settle_doubles(engine, source, window);
    }
}

uint32_t item_key(const JuiEngine *engine, const ItemSource *source, uint32_t index) {
    ItemWindow window;
    window.first = index;
    window.end = index + 1;
    item_window(engine, source, &window);
    return window.key[0];
}

static uint32_t search(const JuiEngine *engine, const ItemSource *source, uint32_t key) {
    const JuiData *data = &engine->data;
    bool array = jui_data_kind(data, source->list) == jui_kind_array;
    uint32_t element = array ? data->first[source->list] : jui_data_none;
    while (element != jui_data_none && own_key(engine, source, element) != key) {
        element = data->next[element];
    }
    return element != jui_data_none ? data->slot[element] : jui_row_none;
}

__attribute__((minsize)) uint32_t item_found(const JuiEngine *engine, const ItemSource *source, uint32_t index, uint32_t key) {
    bool same = index < source->count && item_key(engine, source, index) == key;
    return same ? index : search(engine, source, key);
}

static uint32_t in_place_of(JuiEngine *engine, uint32_t node, const ItemSource *source, uint32_t index) {
    if (source->count == 0) {
        opener_alone(engine, engine->frame.row[node], engine->frame.item[node]);
        return jui_row_none;
    }
    uint32_t place = parts_min(index, source->count - 1);
    engine->focus.item = item_key(engine, source, place);
    return place;
}

static void note_gone(JuiEngine *engine, uint32_t node, bool known, uint32_t index) {
    if (!known) {
        return;
    }
    if (index == jui_row_none) {
        engine->frame.gone_from = node;
        engine->frame.gone_index = engine->focus.index;
    } else {
        engine->focus.index = index;
    }
}

__attribute__((minsize)) uint32_t item_focused(JuiEngine *engine, uint32_t node, const ItemSource *source) {
    JuiFocus *focus = &engine->focus;
    uint32_t item = parts_focus_item(engine);
    bool known = focus->list == source->base;
    uint32_t index = known ? focus->index : item - source->base;
    if (!known && index >= source->count) {
        return jui_row_none;
    }
    uint32_t found = item_found(engine, source, index, item);
    index = known && found == jui_row_none && openers_due(engine) ? in_place_of(engine, node, source, index) : found;
    note_gone(engine, node, known, index);
    return index;
}

static void clear_geometry(JuiFrame *frame, uint32_t node) {
    frame->max[node] = 0;
    frame->size[node] = 0;
    frame->point[node] = 0;
    frame->clip[node] = 0;
    frame->inner[node] = 0;
    frame->shift[node] = 0;
}

uint32_t parts_add_node(JuiFrame *frame, uint32_t row, uint32_t context, uint32_t parent) {
    uint32_t node = frame->nodes;
    if (node >= jui_frame_node_cap) {
        jui_frame_refuse(frame, jui_limit_components, jui_frame_node_cap, parent);
        frame->crowded = true;
        return jui_row_none;
    }
    frame->row[node] = row;
    frame->context[node] = context;
    frame->parent[node] = parent;
    frame->item[node] = jui_row_none;
    frame->index[node] = jui_row_none;
    frame->first[node] = 0;
    frame->count[node] = 0;
    clear_geometry(frame, node);
    frame->depth[node] = parent == jui_row_none ? 0 : frame->depth[parent] + 1;
    frame->nodes++;
    return node;
}

uint32_t parts_listed_row_raw(const JuiEngine *engine, const uint8_t *bytes, uint32_t length, uint32_t index) {
    uint32_t slot = 0;
    if (!jui_children_at((JuiBytes){bytes, length}, index, &slot)) {
        return jui_row_none;
    }
    uint32_t row = jui_component_row(&engine->tables, slot);
    return row != jui_row_none && jui_component_surface(&engine->tables, row) == engine->surface ? row : jui_row_none;
}
