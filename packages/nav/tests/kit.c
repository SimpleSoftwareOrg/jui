#include "kit.h"

#include <stdio.h>
#include <string.h>

#include "packages/nav/nav.h"
#include "packages/nav/src/catalog.h"
#include "records/records.h"

enum {
    nav_slot = 1,
    basic_slot = 0,
    buffer_bytes = 512,
    number_bytes = 4
};

static const char nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
JuiEngine kit_engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program_bytes[buffer_bytes];
static RecordsWriter test_writer;
static RecordsProgramWriter program_writer;
static uint32_t test_seq;
uint32_t kit_refused;
static char id_text[16];

static uint32_t length_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static const char *node_name(uint32_t component) {
    if (component == 0) {
        return "root";
    }
    (void)snprintf(id_text, sizeof id_text, "c%u", component);
    return id_text;
}

static RecordsSpan span_of(const char *text) {
    return records_writer_tail(&test_writer, text, length_of(text));
}

static void end_record(void) {
    JuiBytes bytes = {buffer, records_writer_finish(&test_writer)};
    kit_refused += jui_engine_apply(&kit_engine, bytes) != jui_apply_ok ? 1 : 0;
}

static void *open_record(uint32_t kind) {
    test_seq++;
    records_writer_open(&test_writer, buffer, buffer_bytes, test_seq);
    return records_writer_start(&test_writer, kind, 0);
}

static void put_catalog(uint32_t slot, const char *name, uint64_t hash) {
    RecordsCatalog *record = open_record(records_kind_catalog);
    record->catalog = slot;
    record->catalog_hash = hash;
    record->catalog_id = span_of(name);
    end_record();
}

void kit_setup_tree(uint32_t width, uint32_t height) {
    jui_engine_init(&kit_engine);
    test_seq = 0;
    kit_refused = 0;
    put_catalog(basic_slot, basic_id, 0);
    put_catalog(nav_slot, nav_id, nav_package()->catalog_hash);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = basic_slot;
    surface->surface_id = span_of("main");
    end_record();
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    end_record();
    (void)jui_engine_register(&kit_engine, nav_package());
}

void kit_add_basic(uint32_t component, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = component;
    record->catalog = basic_slot;
    record->type = RECORDS_NONE;
    record->component_id = span_of(node_name(component));
    record->type_name = span_of(type);
    end_record();
}

void kit_add_nav(uint32_t component, uint32_t kind) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = component;
    record->catalog = nav_slot;
    record->type = kind;
    record->component_id = span_of(node_name(component));
    end_record();
}

static void put_children(uint32_t parent, const char *name, const uint32_t *kids, uint32_t count) {
    RecordsChildren *record = open_record(records_kind_children);
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = span_of(name);
    record->list = records_writer_tail(&test_writer, kids, count * number_bytes);
    end_record();
}

void kit_set_children(uint32_t parent, const uint32_t *kids, uint32_t count) {
    put_children(parent, "children", kids, count);
}

void kit_set_child(uint32_t parent, const uint32_t *kid) {
    put_children(parent, "child", kid, 1);
}

void kit_set_template(uint32_t parent, uint32_t item, const char *path) {
    RecordsChildren *record = open_record(records_kind_children);
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = item;
    record->key_name = span_of("children");
    record->path = span_of(path);
    end_record();
}

void kit_add_text(uint32_t component, const char *words) {
    kit_add_basic(component, "Text");
    kit_set_named_text(component, "text", words);
}

void kit_set_text_scale(uint32_t percent) {
    RecordsPreferences *record = open_record(records_kind_preferences);
    record->text_scale = percent;
    end_record();
}

void kit_press_key(uint32_t code) {
    RecordsKey *record = open_record(records_kind_key);
    record->phase = records_key_down;
    record->code = code;
    end_record();
}

void kit_put_array(const char *path) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_array;
    record->path = span_of(path);
    end_record();
}

void kit_set_text(uint32_t component, uint32_t slot, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_string;
    record->text = span_of(text);
    end_record();
}

void kit_set_named_text(uint32_t component, const char *name, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = span_of(name);
    record->text = span_of(text);
    end_record();
}

void kit_set_named_flag(uint32_t component, const char *name, bool value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->key_name = span_of(name);
    record->number = value ? 1 : 0;
    end_record();
}

void kit_set_num(uint32_t component, uint32_t slot, double value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_number;
    record->number = value;
    end_record();
}

void kit_set_flag(uint32_t component, uint32_t slot, bool value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    end_record();
}

void kit_set_bound(uint32_t component, uint32_t slot, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, length_of(path));
    uint32_t length = records_program_finish(&program_writer, program_bytes, buffer_bytes);
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_program;
    record->text = records_writer_tail(&test_writer, program_bytes, length);
    end_record();
}

void kit_put_data(const char *path, const char *text) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_string;
    record->path = span_of(path);
    record->text = span_of(text);
    end_record();
}

void kit_set_viewport(uint32_t width, uint32_t height) {
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    end_record();
}

void kit_add_item(uint32_t component, const char *label, const char *route, uint32_t icon) {
    kit_add_nav(component, nav_nav_item);
    kit_set_text(component, nav_nav_item_label, label);
    kit_set_text(component, nav_nav_item_route, route);
    kit_set_num(component, nav_nav_item_icon, icon);
}

uint32_t kit_node_for(uint32_t slot) {
    uint32_t row = jui_component_row(&kit_engine.tables, slot);
    for (uint32_t i = 0; i < kit_engine.frame.nodes; i++) {
        if (kit_engine.frame.row[i] == row) {
            return i;
        }
    }
    return 0;
}

static bool draw_is_text(const JuiDraw *draw, const char *text) {
    JuiBytes bytes = jui_engine_draw_text(&kit_engine, draw);
    return draw->kind == jui_draw_text && bytes.length == strlen(text) && memcmp(bytes.bytes, text, bytes.length) == 0;
}

const JuiDraw *kit_find_text(uint32_t node, const char *text) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->node == node && draw_is_text(draw, text)) {
            return draw;
        }
    }
    return 0;
}

uint32_t kit_words_end(uint32_t node, const JuiDraw *other) {
    uint32_t end = 0;
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw != other && draw->node == node && draw->kind == jui_draw_text) {
            end = sdk_left(draw->point) + sdk_width(draw->size) > end ? sdk_left(draw->point) + sdk_width(draw->size) : end;
        }
    }
    return end;
}

const JuiDraw *kit_find_rect(uint32_t node, uint32_t box) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_rect && (draw->style & sdk_pack_mask) == box) {
            return draw;
        }
    }
    return 0;
}

const JuiDraw *kit_find_icon(uint32_t node, uint32_t icon) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_icon && (draw->style >> sdk_pack_shift) == icon) {
            return draw;
        }
    }
    return 0;
}

bool kit_description_is(uint32_t node, const char *wanted) {
    for (uint32_t i = 0; i < kit_engine.frame.description_count; i++) {
        const JuiDescription *entry = &kit_engine.frame.descriptions[i];
        if (entry->node != node) {
            continue;
        }
        JuiBytes bytes = {kit_engine.frame.text + entry->offset, entry->length};
        return bytes.length == strlen(wanted) && memcmp(bytes.bytes, wanted, bytes.length) == 0;
    }
    return wanted == 0;
}

bool kit_has_a11y_flag(uint32_t node, uint32_t flag) {
    for (uint32_t i = 0; i < kit_engine.frame.a11y_count; i++) {
        if (kit_engine.frame.a11y[i].node == node) {
            return (kit_engine.frame.a11y[i].flags & flag) != 0;
        }
    }
    return false;
}

bool kit_has_a11y(uint32_t node) {
    for (uint32_t i = 0; i < kit_engine.frame.a11y_count; i++) {
        if (kit_engine.frame.a11y[i].node == node) {
            return true;
        }
    }
    return false;
}

bool kit_unnamed_group(uint32_t node) {
    for (uint32_t i = 0; i < kit_engine.frame.a11y_count; i++) {
        const JuiA11y *entry = &kit_engine.frame.a11y[i];
        if (entry->node == node) {
            return entry->role == sdk_role_group && entry->text_length == 0;
        }
    }
    return false;
}

bool kit_a11y_is(uint32_t node, uint32_t role, const char *wanted) {
    for (uint32_t i = 0; i < kit_engine.frame.a11y_count; i++) {
        const JuiA11y *entry = &kit_engine.frame.a11y[i];
        if (entry->node != node) {
            continue;
        }
        JuiBytes bytes = jui_frame_name(&kit_engine, entry->node, entry->text_offset, entry->text_length);
        return entry->role == role && bytes.length == strlen(wanted) && memcmp(bytes.bytes, wanted, bytes.length) == 0;
    }
    return false;
}

const JuiDraw *kit_any_text(uint32_t node) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_text) {
            return draw;
        }
    }
    return 0;
}

uint32_t kit_drawer_scene(uint32_t height, bool dense) {
    uint32_t root[] = {1};
    kit_setup_tree(400, height);
    kit_add_basic(0, "Row");
    kit_set_children(0, root, 1);
    kit_add_nav(1, nav_drawer);
    kit_set_num(1, nav_drawer_variant, nav_drawer_variant_permanent);
    kit_set_text(1, nav_drawer_route, "a");
    if (dense) {
        kit_set_flag(1, nav_drawer_dense, true);
    }
    return 1;
}

uint32_t kit_bar_scene(uint32_t width, const char *route) {
    uint32_t root[] = {1};
    kit_setup_tree(width, 200);
    kit_add_basic(0, "Column");
    kit_set_children(0, root, 1);
    kit_add_nav(1, nav_nav_bar);
    if (route != 0) {
        kit_set_text(1, nav_nav_bar_route, route);
    } else {
        kit_set_bound(1, nav_nav_bar_route, "/route");
    }
    return 1;
}

enum {
    panes_root,
    panes_part,
    panes_list = 3,
    panes_detail,
    panes_row = 9,
    panes_row_label,
    panes_detail_row,
    panes_detail_label
};

static void panes_button(uint32_t button, uint32_t label) {
    uint32_t child = label;
    kit_add_basic(button, "Button");
    kit_set_named_text(button, "variant", "borderless");
    kit_set_child(button, &child);
    kit_add_basic(label, "Text");
    kit_set_bound(label, 0, "name");
}

static void panes_rooms(void) {
    kit_put_array("/rooms");
    kit_put_data("/rooms/0/id", "a");
    kit_put_data("/rooms/0/name", "Alpha");
    kit_put_data("/rooms/1/id", "b");
    kit_put_data("/rooms/1/name", "Bravo");
    kit_put_data("/rooms/2/id", "c");
    kit_put_data("/rooms/2/name", "Charlie");
}

void kit_panes_rows_scene(uint32_t width) {
    uint32_t root_kids[1] = {panes_part};
    uint32_t part_kids[2] = {panes_list, panes_detail};
    kit_setup_tree(width, 600);
    kit_add_basic(panes_root, "Column");
    kit_add_nav(panes_part, nav_list_detail);
    kit_set_bound(panes_part, nav_list_detail_chosen, "/chosen");
    kit_add_basic(panes_list, "List");
    kit_set_named_flag(panes_list, "juiRows", true);
    kit_set_template(panes_list, panes_row, "/rooms");
    panes_button(panes_row, panes_row_label);
    kit_add_basic(panes_detail, "Column");
    kit_set_named_flag(panes_detail, "juiRows", true);
    kit_set_template(panes_detail, panes_detail_row, "/notes");
    panes_button(panes_detail_row, panes_detail_label);
    kit_set_children(panes_part, part_kids, 2);
    kit_set_children(panes_root, root_kids, 1);
    panes_rooms();
}

static uint32_t panes_node(uint32_t slot, uint32_t item) {
    uint32_t row = jui_component_row(&kit_engine.tables, slot);
    for (uint32_t node = 0; node < kit_engine.frame.nodes; node++) {
        if (kit_engine.frame.row[node] == row && kit_engine.frame.index[node] == item) {
            return node;
        }
    }
    return jui_row_none;
}

uint32_t kit_panes_row(uint32_t item) {
    return panes_node(panes_row, item);
}

uint32_t kit_panes_detail_row(uint32_t item) {
    return panes_node(panes_detail_row, item);
}

bool kit_any_box(uint32_t box) {
    for (uint32_t i = 0; i < kit_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &kit_engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && (draw->style & 0xFF) == box) {
            return true;
        }
    }
    return false;
}
