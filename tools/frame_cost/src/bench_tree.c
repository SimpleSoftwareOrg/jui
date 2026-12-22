#ifdef JUI_FRAME_COST
#define _POSIX_C_SOURCE 200809L
#endif
#include "core/engine/engine.h"

#ifdef JUI_FRAME_COST

#include <stdio.h>
#include <string.h>

#include "records/records.h"

enum {
    surface_id = 1,
    buffer_bytes = 65536,
    identifier_bytes = 64,
    path_bytes = 64,
    root_slot = 0,
    outer_list_slot = 1,
    section_first_slot = 2,
    sections = 46,
    section_slots = 13,
    slot_card = 0,
    slot_column = 1,
    slot_heading = 2,
    slot_caption = 3,
    slot_list = 4,
    slot_row = 5,
    slot_label = 6,
    slot_check = 7,
    slot_button = 8,
    slot_button_label = 9,
    slot_note = 10,
    slot_item_caption = 11,
    slot_icon = 12,
    section_nodes = 5,
    item_nodes = 8,
    tree_base_nodes = 2 + section_nodes * sections,
    tall_leaves = 2045
};

static JuiEngine *tree_engine;
static RecordsWriter writer;
static _Alignas(8) uint8_t record_buffer[buffer_bytes];
static uint32_t sequence = 1;

static void *begin_record(uint32_t kind) {
    records_writer_open(&writer, record_buffer, sizeof record_buffer, sequence++);
    return records_writer_start(&writer, kind, 0);
}

static bool send_record(void) {
    uint32_t length = records_writer_finish(&writer);
    JuiBytes bytes = {record_buffer, length};
    return jui_engine_apply(tree_engine, bytes) == jui_apply_ok;
}

static bool send_component(uint32_t slot, const char *name, const char *kind) {
    RecordsComponent *record = begin_record(records_kind_component);
    if (record == 0) {
        return false;
    }
    record->surface = surface_id;
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->flags = 0;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, kind, (uint32_t)strlen(kind));
    return send_record();
}

static bool send_section_component(uint32_t slot, const char *kind, const char *prefix, uint32_t section) {
    char identifier[identifier_bytes];
    int length = snprintf(identifier, sizeof identifier, "%s-%02u", prefix, section);
    if (length <= 0 || (size_t)length >= sizeof identifier) {
        return false;
    }
    return send_component(slot, identifier, kind);
}

static bool send_text_prop(uint32_t slot, const char *key, const char *text) {
    RecordsProperty *record = begin_record(records_kind_property);
    if (record == 0) {
        return false;
    }
    record->surface = surface_id;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = records_writer_tail(&writer, key, (uint32_t)strlen(key));
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    return send_record();
}

static bool send_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *record = begin_record(records_kind_children);
    if (record == 0) {
        return false;
    }
    record->surface = surface_id;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    return send_record();
}

static bool send_template(uint32_t slot, uint32_t item, const char *path) {
    RecordsChildren *record = begin_record(records_kind_children);
    if (record == 0) {
        return false;
    }
    record->surface = surface_id;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = item;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    return send_record();
}

static bool send_data_array(const char *path, uint32_t count) {
    RecordsDataWrite *record = begin_record(records_kind_data_write);
    if (record == 0) {
        return false;
    }
    record->surface = surface_id;
    record->value = records_value_array;
    record->number = (double)count;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    return send_record();
}

bool frame_cost_setup_surface(JuiEngine *engine) {
    tree_engine = engine;
    sequence = 1;
    RecordsCatalog *catalog = begin_record(records_kind_catalog);
    if (catalog == 0) {
        return false;
    }
    const char *catalog_name = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
    catalog->catalog = 0;
    catalog->catalog_id = records_writer_tail(&writer, catalog_name, (uint32_t)strlen(catalog_name));
    if (!send_record()) {
        return false;
    }
    RecordsSurfaceCreate *create = begin_record(records_kind_surface_create);
    if (create == 0) {
        return false;
    }
    create->surface = surface_id;
    create->catalog = 0;
    create->surface_id = records_writer_tail(&writer, "bench", 5);
    return send_record();
}

bool frame_cost_setup_viewport(JuiEngine *engine, uint32_t width, uint32_t height) {
    tree_engine = engine;
    RecordsViewport *record = begin_record(records_kind_viewport);
    if (record == 0) {
        return false;
    }
    record->width = width;
    record->height = height;
    record->scale = jui_scale_unit;
    record->device = jui_scale_unit;
    return send_record();
}

static bool send_section_components(uint32_t section, uint32_t base) {
    bool done = send_section_component(base + slot_card, "Card", "card", section);
    done = done && send_section_component(base + slot_column, "Column", "column", section);
    done = done && send_section_component(base + slot_heading, "Text", "heading", section);
    done = done && send_text_prop(base + slot_heading, "text", "Section");
    done = done && send_section_component(base + slot_caption, "Text", "caption", section);
    done = done && send_text_prop(base + slot_caption, "text", "Summary");
    done = done && send_text_prop(base + slot_caption, "variant", "caption");
    return done && send_section_component(base + slot_list, "List", "list", section);
}

static bool send_item_components(uint32_t section, uint32_t base) {
    bool done = send_section_component(base + slot_row, "Row", "item-row", section);
    done = done && send_section_component(base + slot_label, "Text", "item-label", section);
    done = done && send_text_prop(base + slot_label, "text", "Item");
    done = done && send_section_component(base + slot_check, "CheckBox", "item-check", section);
    done = done && send_text_prop(base + slot_check, "label", "Task");
    done = done && send_section_component(base + slot_button, "Button", "item-button", section);
    done = done && send_text_prop(base + slot_button, "variant", "borderless");
    done = done && send_section_component(base + slot_button_label, "Text", "item-button-label", section);
    done = done && send_text_prop(base + slot_button_label, "text", "Open");
    done = done && send_section_component(base + slot_note, "Text", "item-note", section);
    done = done && send_text_prop(base + slot_note, "text", "Note");
    done = done && send_section_component(base + slot_item_caption, "Text", "item-caption", section);
    done = done && send_text_prop(base + slot_item_caption, "text", "Row");
    done = done && send_text_prop(base + slot_item_caption, "variant", "caption");
    done = done && send_section_component(base + slot_icon, "Icon", "item-icon", section);
    return done && send_text_prop(base + slot_icon, "name", "check");
}

static bool send_section_links(uint32_t base) {
    uint32_t card_kids[] = {base + slot_column};
    uint32_t column_kids[] = {base + slot_heading, base + slot_caption, base + slot_list};
    uint32_t row_kids[] = {base + slot_label, base + slot_button, base + slot_note,
                           base + slot_item_caption, base + slot_icon, base + slot_check};
    uint32_t button_kids[] = {base + slot_button_label};
    bool done = send_children(base + slot_card, card_kids, 1);
    done = done && send_children(base + slot_column, column_kids, 3);
    done = done && send_children(base + slot_row, row_kids, 6);
    done = done && send_children(base + slot_button, button_kids, 1);
    return done && send_template(base + slot_list, base + slot_row, "items");
}

static bool send_section_array(uint32_t section, uint32_t count) {
    char path[path_bytes];
    int length = snprintf(path, sizeof path, "/sections/%u/items", section);
    if (length <= 0 || (size_t)length >= sizeof path) {
        return false;
    }
    return send_data_array(path, count);
}

static bool send_sections(uint32_t items) {
    uint32_t base_items = items / sections;
    uint32_t extra = items % sections;
    bool done = true;
    for (uint32_t section = 0; section < sections && done; section++) {
        uint32_t count = base_items + (section < extra ? 1 : 0);
        uint32_t base = section_first_slot + section * section_slots;
        done = send_section_components(section, base) && send_item_components(section, base) &&
               send_section_links(base) && send_section_array(section, count);
    }
    return done;
}

bool frame_cost_build_tree(JuiEngine *engine, uint32_t target_nodes) {
    tree_engine = engine;
    if (target_nodes < tree_base_nodes || (target_nodes - tree_base_nodes) % item_nodes != 0) {
        return false;
    }
    uint32_t items = (target_nodes - tree_base_nodes) / item_nodes;
    if (items > sections * jui_list_window) {
        return false;
    }
    uint32_t root_kids[] = {outer_list_slot};
    bool done = send_component(root_slot, "root", "Column");
    done = done && send_component(outer_list_slot, "sections", "List");
    done = done && send_data_array("/sections", sections);
    done = done && send_sections(items);
    done = done && send_children(root_slot, root_kids, 1);
    return done && send_template(outer_list_slot, section_first_slot + slot_card, "/sections");
}

bool frame_cost_build_tall_tree(JuiEngine *engine) {
    tree_engine = engine;
    static uint32_t leaves[tall_leaves];
    for (uint32_t i = 0; i < tall_leaves; i++) {
        leaves[i] = 1;
    }
    bool done = send_component(0, "root", "Column");
    done = done && send_component(1, "leaf", "CheckBox");
    done = done && send_text_prop(1, "label", "Item");
    return done && send_children(0, leaves, tall_leaves);
}

bool frame_cost_send_tab(JuiEngine *engine) {
    tree_engine = engine;
    RecordsKey *record = begin_record(records_kind_key);
    if (record == 0) {
        return false;
    }
    record->code = records_key_named_base + records_named_tab;
    record->phase = records_key_down;
    return send_record();
}

bool frame_cost_send_move(JuiEngine *engine, SdkPoint point) {
    tree_engine = engine;
    RecordsPointer *record = begin_record(records_kind_pointer);
    if (record == 0) {
        return false;
    }
    record->phase = records_pointer_move;
    record->pos_x = (int32_t)(sdk_left(point) * (uint32_t)jui_pointer_unit);
    record->pos_y = (int32_t)(sdk_top(point) * (uint32_t)jui_pointer_unit);
    return send_record();
}

#endif
