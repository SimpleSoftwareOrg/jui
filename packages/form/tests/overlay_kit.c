#include "overlay_kit.h"

#include "core/frame/identity.h"
#include "packages/overlay/overlay.h"

#include <string.h>

enum {
    ok_word_bytes = 4,
    ok_field_id = 0,
    ok_field_parent = 1,
    ok_field_role = 3,
    ok_field_flags = 4,
    ok_field_top = 6,
    ok_field_height = 8,
    ok_field_name = 9,
    ok_field_value = 10,
    ok_field_desc = 11,
    ok_row_words = jui_a11y_node_words + jui_a11y_row_positions,
    ok_mirror_tries = 8,
    ok_depth_cap = 8,
    ok_decimal = 10,
    ok_id_bytes = 12,
    ok_id_tens = 5,
    ok_id_ones = 6,
    ok_id_end = 7
};

static const char ok_form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static const char ok_overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
OkState ok_state;

static void ok_apply(RecordsWriter *writer) {
    JuiBytes bytes = {ok_state.buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&ok_state.engine, bytes);
}

static uint32_t ok_len(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static void ok_open(RecordsWriter *writer) {
    ok_state.sequence += 1;
    records_writer_open(writer, ok_state.buffer, ok_buffer_bytes, ok_state.sequence);
}

static void ok_set_viewport(uint32_t width, uint32_t height, uint32_t text_scale) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    ok_apply(&writer);
    ok_open(&writer);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->text_scale = text_scale;
    prefs->scroll = records_scroll_android;
    ok_apply(&writer);
}

static void ok_register(uint32_t slot, const SdkPackage *pkg, const char *id_text) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = slot;
    catalog->catalog_hash = pkg->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, id_text, ok_len(id_text));
    ok_apply(&writer);
    (void)jui_engine_register(&ok_state.engine, pkg);
}

void ok_start(uint32_t width, uint32_t height, uint32_t text_scale) {
    RecordsWriter writer;
    ok_state.sequence = 0;
    ok_state.active_slot = 0;
    jui_engine_init(&ok_state.engine);
    jui_a11y_reset(&ok_state.mirror);
    ok_register(ok_form_slot, form_package(), ok_form_id);
    ok_register(ok_overlay_slot, overlay_package(), ok_overlay_id);
    ok_open(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = 0;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    ok_apply(&writer);
    ok_set_viewport(width, height, text_scale);
}

static void ok_id_text(uint32_t slot, char *out) {
    static const char digits[] = "0123456789";
    if (slot == 0) {
        memcpy(out, "root", 5);
        return;
    }
    memcpy(out, "node_", 5);
    out[ok_id_tens] = digits[slot / ok_decimal % ok_decimal];
    out[ok_id_ones] = digits[slot % ok_decimal];
    out[ok_id_end] = 0;
}

static void ok_add_node(uint32_t slot, uint32_t catalog, uint32_t type, const char *name) {
    RecordsWriter writer;
    char id_buf[ok_id_bytes];
    ok_id_text(slot, id_buf);
    const char *id_text = slot == 0 || catalog == 0 ? id_buf : name;
    ok_open(&writer);
    RecordsComponent *node = records_writer_start(&writer, records_kind_component, 0);
    node->component = slot;
    node->catalog = catalog;
    node->type = type;
    if (catalog == 0) {
        node->type_name = records_writer_tail(&writer, name, ok_len(name));
    }
    node->component_id = records_writer_tail(&writer, id_text, ok_len(id_text));
    ok_apply(&writer);
    ok_state.active_slot = slot;
}

void ok_add_basic(uint32_t slot, const char *type) {
    ok_add_node(slot, 0, 0, type);
}

void ok_add_form(uint32_t slot, const char *name, uint32_t type) {
    ok_add_node(slot, ok_form_slot, type, name);
}

void ok_add_dialog(uint32_t slot, const char *title) {
    ok_add_node(slot, ok_overlay_slot, ok_dialog_kind, "dialog");
    ok_prop_text(ok_dialog_title, title);
    ok_prop_bool(ok_dialog_open, true);
}

void ok_set_kids(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * ok_word_bytes);
    ok_apply(&writer);
}

static RecordsProperty *ok_prop(RecordsWriter *writer, uint32_t key, uint32_t value_kind) {
    ok_open(writer);
    RecordsProperty *prop = records_writer_start(writer, records_kind_property, 0);
    prop->component = ok_state.active_slot;
    prop->key = key;
    prop->value = value_kind;
    return prop;
}

static void ok_prop_text_named(uint32_t key, const char *key_name, const char *text) {
    RecordsWriter writer;
    RecordsProperty *prop = ok_prop(&writer, key, records_value_string);
    if (key_name != 0) {
        prop->key_name = records_writer_tail(&writer, key_name, ok_len(key_name));
    }
    prop->text = records_writer_tail(&writer, text, ok_len(text));
    ok_apply(&writer);
}

void ok_prop_text(uint32_t key, const char *text) {
    ok_prop_text_named(key, 0, text);
}

void ok_prop_bool(uint32_t key, bool value) {
    RecordsWriter writer;
    RecordsProperty *prop = ok_prop(&writer, key, records_value_boolean);
    prop->number = value ? 1 : 0;
    ok_apply(&writer);
}

void ok_prop_num(uint32_t key, int32_t value) {
    RecordsWriter writer;
    RecordsProperty *prop = ok_prop(&writer, key, records_value_number);
    prop->number = value;
    ok_apply(&writer);
}

void ok_prop_weight(int32_t value) {
    RecordsWriter writer;
    RecordsProperty *prop = ok_prop(&writer, sdk_slot_weight, records_value_number);
    prop->key_name = records_writer_tail(&writer, "weight", 6);
    prop->number = value;
    ok_apply(&writer);
}

static void ok_prop_program(uint32_t key, uint32_t flags, const uint8_t *code, uint32_t length) {
    RecordsWriter writer;
    RecordsProperty *prop = ok_prop(&writer, key, records_value_program);
    prop->flags = flags;
    if (flags == records_property_event) {
        prop->key_name = records_writer_tail(&writer, "action", 6);
    }
    prop->text = records_writer_tail(&writer, code, length);
    ok_apply(&writer);
}

void ok_prop_path(uint32_t key, const char *path) {
    uint8_t code[ok_program_bytes];
    records_program_reset(&ok_state.program_writer);
    records_program_text(&ok_state.program_writer, records_op_path, (const uint8_t *)path, ok_len(path));
    ok_prop_program(key, 0, code, records_program_finish(&ok_state.program_writer, code, ok_program_bytes));
}

void ok_prop_action(const char *name) {
    uint8_t code[ok_program_bytes];
    records_program_reset(&ok_state.program_writer);
    records_program_text(&ok_state.program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&ok_state.program_writer, records_op_string, (const uint8_t *)name, ok_len(name));
    records_program_emit(&ok_state.program_writer, records_op_object, 1, 0);
    ok_prop_program(1, records_property_event, code, records_program_finish(&ok_state.program_writer, code, ok_program_bytes));
}

void ok_set_text(const char *path, const char *text) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_string;
    write->path = records_writer_tail(&writer, path, ok_len(path));
    write->text = records_writer_tail(&writer, text, ok_len(text));
    ok_apply(&writer);
}

void ok_set_bool(const char *path, bool flag) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_boolean;
    write->number = flag ? 1 : 0;
    write->path = records_writer_tail(&writer, path, ok_len(path));
    ok_apply(&writer);
}

static uint32_t ok_data_node(const char *path) {
    return jui_data_find(&ok_state.engine.data, jui_data_root(&ok_state.engine.data, 0), jui_bytes_of(path));
}

bool ok_data_flag(const char *path) {
    uint32_t node = ok_data_node(path);
    return jui_data_kind(&ok_state.engine.data, node) == jui_kind_bool && jui_data_flag(&ok_state.engine.data, node);
}

bool ok_data_is(const char *path, const char *wanted) {
    JuiBytes got = jui_data_text(&ok_state.engine.data, ok_data_node(path));
    size_t length = strlen(wanted);
    return got.length == length && memcmp(got.bytes, wanted, length) == 0;
}

void ok_pointer(uint32_t phase, uint32_t left, uint32_t top, uint32_t buttons) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = phase;
    event->pos_x = (int32_t)left * jui_pointer_unit;
    event->pos_y = (int32_t)top * jui_pointer_unit;
    event->buttons = buttons;
    event->time = (uint64_t)ok_state.sequence * ok_event_step_us;
    ok_apply(&writer);
    jui_engine_frame(&ok_state.engine);
}

void ok_scroll_wheel(uint32_t left, uint32_t top, int32_t delta_y) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = records_pointer_scroll;
    event->pos_x = (int32_t)left * jui_pointer_unit;
    event->pos_y = (int32_t)top * jui_pointer_unit;
    event->delta_y = delta_y * jui_pointer_unit;
    event->time = (uint64_t)ok_state.sequence * ok_event_step_us;
    ok_apply(&writer);
    jui_engine_frame(&ok_state.engine);
}

void ok_click(uint32_t left, uint32_t top) {
    ok_pointer(records_pointer_down, left, top, 1);
    ok_pointer(records_pointer_up, left, top, 1);
}

static void send_key(uint32_t code, uint32_t modifiers) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = code;
    key->modifiers = modifiers;
    ok_apply(&writer);
    jui_engine_frame(&ok_state.engine);
}

void ok_key_code(uint32_t code) {
    send_key(code, 0);
}

void ok_key_back(uint32_t named) {
    send_key(records_key_named_base + named, records_modifier_shift);
}

void ok_key_named(uint32_t named) {
    ok_key_code(records_key_named_base + named);
}

void ok_add_button(uint32_t slot, uint32_t text_slot, const char *action) {
    ok_add_basic(slot, "Button");
    ok_prop_action(action);
    ok_add_basic(text_slot, "Text");
    ok_prop_text_named(0, "text", action);
    ok_set_kids(slot, &text_slot, 1);
}

void ok_add_tall_card(uint32_t slot, uint32_t text_slot) {
    ok_add_basic(slot, "Card");
    ok_add_basic(text_slot, "Text");
    ok_prop_text_named(0, "text",
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word "
                       "word word word word word word word word word word word word word word word word word word word word");
    ok_set_kids(slot, &text_slot, 1);
}

uint32_t ok_node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&ok_state.engine.tables, slot);
    for (uint32_t node = 0; node < ok_state.engine.frame.nodes; node++) {
        if (ok_state.engine.frame.row[node] == row) {
            return node;
        }
    }
    return jui_row_none;
}

uint32_t ok_pane_of(uint32_t slot) {
    uint32_t field = ok_node_of(slot);
    for (uint32_t node = 0; node < ok_state.engine.frame.nodes; node++) {
        if (node != field && ok_state.engine.frame.parent[node] == field) {
            return node;
        }
    }
    return jui_row_none;
}

bool ok_text_is(uint32_t offset, uint32_t length, const char *wanted) {
    JuiBytes got = jui_frame_text(&ok_state.engine.frame, offset, length);
    size_t want_len = strlen(wanted);
    return got.length == want_len && memcmp(got.bytes, wanted, want_len) == 0;
}

const JuiA11yRow *ok_find_row(const char *wanted) {
    for (uint32_t i = 0; i < ok_state.engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *row = &ok_state.engine.frame.a11y_rows.rows[i];
        if (ok_text_is(row->text_offset, row->text_length, wanted)) {
            return row;
        }
    }
    return 0;
}

void ok_drag_panel_up(uint32_t overlay_index) {
    JuiRect box = ok_state.engine.frame.overlays[overlay_index].box;
    uint32_t start_x = sdk_left(box.point) + sdk_width(box.size) / ok_halves;
    uint32_t start_y = sdk_top(box.point) + sdk_height(box.size) - ok_edge_inset;
    ok_pointer(records_pointer_down, start_x, start_y, records_button_touch);
    ok_pointer(records_pointer_move, start_x, start_y - ok_finger_step, records_button_touch);
    ok_pointer(records_pointer_move, start_x, start_y - ok_finger_step * ok_halves, records_button_touch);
    ok_pointer(records_pointer_up, start_x, start_y - ok_finger_step * ok_halves, records_button_touch);
}

static void ok_copy_text(char *out, const uint8_t *src, uint32_t length) {
    uint32_t kept = length < ok_text_cap - 1 ? length : ok_text_cap - 1;
    if (kept > 0) {
        memcpy(out, src, kept);
    }
    out[kept] = 0;
}

static void ok_store_mirror(const uint32_t *words, const uint8_t *text) {
    OkMirrorItem *item = &ok_state.items[ok_state.item_count++];
    item->node_id = words[ok_field_id];
    item->parent_id = words[ok_field_parent];
    item->role = words[ok_field_role];
    item->flags = words[ok_field_flags];
    item->top = (int32_t)words[ok_field_top];
    item->height = (int32_t)words[ok_field_height];
    ok_copy_text(item->name, text, words[ok_field_name]);
    ok_copy_text(item->value, text + words[ok_field_name], words[ok_field_value]);
}

static void ok_read_mirror(void) {
    uint32_t size = jui_a11y_update(&ok_state.mirror, &ok_state.engine);
    uint32_t count = 0;
    uint32_t offset = ok_word_bytes;
    if (size < ok_word_bytes) {
        return;
    }
    memcpy(&count, ok_state.mirror.bytes, ok_word_bytes);
    for (uint32_t i = 0; i < count && offset < size && ok_state.item_count < ok_day_cap; i++) {
        uint32_t words[ok_row_words];
        memcpy(words, ok_state.mirror.bytes + offset, jui_a11y_node_words * ok_word_bytes);
        uint32_t head = (words[ok_field_flags] & sdk_a11y_positioned) != 0 ? ok_row_words : jui_a11y_node_words;
        ok_store_mirror(words, ok_state.mirror.bytes + offset + head * ok_word_bytes);
        uint32_t total = words[ok_field_name] + words[ok_field_value] + words[ok_field_desc];
        offset += head * ok_word_bytes + (total + ok_word_bytes - 1) / ok_word_bytes * ok_word_bytes;
    }
}

void ok_collect_mirror(void) {
    ok_state.item_count = 0;
    jui_a11y_reset(&ok_state.mirror);
    for (uint32_t i = 0; i < ok_mirror_tries; i++) {
        ok_read_mirror();
        if (!ok_state.mirror.pending) {
            return;
        }
    }
}

void ok_activate_row(const JuiA11yRow *row) {
    RecordsWriter writer;
    ok_open(&writer);
    RecordsA11yAction *action = records_writer_start(&writer, records_kind_a11y_action, 0);
    action->node = jui_frame_row_identity(&ok_state.engine.frame, row);
    action->action = records_a11y_activate;
    ok_apply(&writer);
    jui_engine_frame(&ok_state.engine);
}

const OkMirrorItem *ok_mirror_named(const char *wanted) {
    for (uint32_t i = 0; i < ok_state.item_count; i++) {
        if (strcmp(ok_state.items[i].name, wanted) == 0) {
            return &ok_state.items[i];
        }
    }
    return 0;
}

uint32_t ok_mirror_count(const char *wanted) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < ok_state.item_count; i++) {
        found += strcmp(ok_state.items[i].name, wanted) == 0 ? 1 : 0;
    }
    return found;
}

static const OkMirrorItem *ok_mirror_by_id(uint32_t wanted) {
    for (uint32_t i = 0; i < ok_state.item_count; i++) {
        if (ok_state.items[i].node_id == wanted) {
            return &ok_state.items[i];
        }
    }
    return 0;
}

bool ok_under_id(const OkMirrorItem *item, uint32_t target_id) {
    uint32_t current = item != 0 ? item->parent_id : 0;
    for (uint32_t i = 0; i < ok_depth_cap && current != 0; i++) {
        if (current == target_id) {
            return true;
        }
        const OkMirrorItem *parent = ok_mirror_by_id(current);
        current = parent != 0 ? parent->parent_id : 0;
    }
    return false;
}

void ok_add_when(uint32_t slot, const char *name, const char *value_path, const char *open_path) {
    ok_add_form(slot, name, ok_when_kind);
    ok_prop_text(ok_when_label, name);
    ok_prop_path(ok_when_value, value_path);
    ok_prop_path(ok_when_open, open_path);
    ok_prop_bool(ok_when_time, true);
    ok_prop_num(ok_when_step, 15);
    ok_set_text(value_path, "2027-01-09T20:00");
    ok_set_bool(open_path, false);
}
