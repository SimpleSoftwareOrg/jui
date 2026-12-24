#include "kit.h"

#include <string.h>

static _Alignas(8) uint8_t buffer[8192];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint8_t program[8192];
static uint32_t sequence = 1;

static void *begin(uint32_t kind) {
    records_writer_open(&writer, buffer, sizeof buffer, sequence++);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan tail(const void *bytes, uint32_t length) {
    return records_writer_tail(&writer, bytes, length);
}

static RecordsSpan tail_text(const char *text) {
    return tail(text, (uint32_t)strlen(text));
}

static JuiApplyStatus finish(JuiEngine *engine) {
    uint32_t length = records_writer_finish(&writer);
    JuiBytes bytes = {buffer, length};
    return jui_engine_apply(engine, bytes);
}

JuiApplyStatus kit_raw(JuiEngine *engine, const void *bytes, uint32_t length) {
    memcpy(buffer, bytes, length);
    JuiBytes view = {buffer, length};
    return jui_engine_apply(engine, view);
}

static JuiApplyStatus catalog(JuiEngine *engine) {
    RecordsCatalog *record = begin(records_kind_catalog);
    record->catalog = 0;
    record->catalog_id = tail_text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    return finish(engine);
}

JuiApplyStatus kit_create(JuiEngine *engine) {
    JuiApplyStatus status = catalog(engine);
    if (status != jui_apply_ok) {
        return status;
    }
    RecordsSurfaceCreate *record = begin(records_kind_surface_create);
    record->surface = kit_surface;
    record->catalog = 0;
    record->surface_id = tail_text("main");
    return finish(engine);
}

JuiApplyStatus kit_delete(JuiEngine *engine) {
    RecordsSurfaceDelete *record = begin(records_kind_surface_delete);
    record->surface = kit_surface;
    return finish(engine);
}

JuiApplyStatus kit_metadata(JuiEngine *engine, const char *metadata) {
    RecordsSurfaceMetadata *record = begin(records_kind_surface_metadata);
    record->surface = kit_surface;
    record->metadata = tail_text(metadata);
    return finish(engine);
}

JuiApplyStatus kit_component(JuiEngine *engine, uint32_t slot, const char *identifier, const char *type) {
    RecordsComponent *record = begin(records_kind_component);
    record->surface = kit_surface;
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = tail_text(identifier);
    record->type_name = tail_text(type);
    return finish(engine);
}

JuiApplyStatus kit_catalog(JuiEngine *engine, uint32_t catalog, const char *identifier, uint64_t hash) {
    RecordsCatalog *record = begin(records_kind_catalog);
    record->catalog = catalog;
    record->catalog_hash = hash;
    record->catalog_id = tail_text(identifier);
    return finish(engine);
}

JuiApplyStatus kit_hinted_catalog(JuiEngine *engine, uint32_t catalog, const char *identifier, KitHints hints) {
    RecordsCatalog *record = begin(records_kind_catalog);
    record->catalog = catalog;
    record->catalog_hash = hints.hash;
    record->type_count = hints.types;
    record->catalog_id = tail_text(identifier);
    record->size_hints = tail(hints.pairs, hints.types * 2 * (uint32_t)sizeof hints.pairs[0]);
    return finish(engine);
}

JuiApplyStatus kit_listed_catalog(JuiEngine *engine, uint32_t catalog, const char *identifier, KitListed listed) {
    RecordsCatalog *record = begin(records_kind_catalog);
    record->catalog = catalog;
    record->catalog_hash = listed.hash;
    record->catalog_id = tail_text(identifier);
    record->functions = tail(listed.names, listed.length);
    return finish(engine);
}

JuiApplyStatus kit_typed(JuiEngine *engine, uint32_t slot, uint32_t catalog, uint32_t type) {
    RecordsComponent *record = begin(records_kind_component);
    record->surface = kit_surface;
    record->component = slot;
    record->catalog = catalog;
    record->type = type;
    record->component_id = tail_text("packaged");
    return finish(engine);
}

static RecordsProperty *property(uint32_t slot, const char *key, uint32_t value) {
    RecordsProperty *record = begin(records_kind_property);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = value;
    record->key_name = tail_text(key);
    return record;
}

JuiApplyStatus kit_text(JuiEngine *engine, uint32_t slot, const char *key, const char *text) {
    RecordsProperty *record = property(slot, key, records_value_string);
    record->text = tail_text(text);
    return finish(engine);
}

JuiApplyStatus kit_number(JuiEngine *engine, uint32_t slot, const char *key, double number) {
    RecordsProperty *record = property(slot, key, records_value_number);
    record->number = number;
    return finish(engine);
}

static JuiApplyStatus with_program(JuiEngine *engine, uint32_t slot, const char *key) {
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    RecordsProperty *record = property(slot, key, records_value_program);
    record->text = tail(program, length);
    return finish(engine);
}

JuiApplyStatus kit_program(JuiEngine *engine, uint32_t slot, const char *key, JuiBytes bytes) {
    RecordsProperty *record = property(slot, key, records_value_program);
    record->text = tail(bytes.bytes, bytes.length);
    return finish(engine);
}

static void op_text(uint32_t code, const char *text) {
    records_program_text(&program_writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

JuiApplyStatus kit_bound(JuiEngine *engine, uint32_t slot, const char *key, const char *path) {
    records_program_reset(&program_writer);
    op_text(records_op_path, path);
    return with_program(engine, slot, key);
}

JuiApplyStatus kit_slot_program(JuiEngine *engine, uint32_t slot, uint32_t key, JuiBytes bytes) {
    RecordsProperty *record = property(slot, "", records_value_program);
    record->key = key;
    record->text = tail(bytes.bytes, bytes.length);
    return finish(engine);
}

JuiApplyStatus kit_slot_bound(JuiEngine *engine, uint32_t slot, uint32_t key, const char *path) {
    records_program_reset(&program_writer);
    op_text(records_op_path, path);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    return kit_slot_program(engine, slot, key, (JuiBytes){program, length});
}

JuiApplyStatus kit_action(JuiEngine *engine, uint32_t slot, const char *name, const char *path) {
    records_program_reset(&program_writer);
    op_text(records_op_string, "name");
    op_text(records_op_string, name);
    op_text(records_op_string, "context");
    op_text(records_op_string, "total");
    op_text(records_op_path, path);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    records_program_emit(&program_writer, records_op_object, 2, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    RecordsProperty *record = property(slot, "action", records_value_program);
    record->flags |= records_property_event;
    record->text = tail(program, length);
    return finish(engine);
}

JuiApplyStatus kit_accessibility(JuiEngine *engine, uint32_t slot, const char *label, const char *description) {
    records_program_reset(&program_writer);
    op_text(records_op_string, "label");
    op_text(records_op_string, label);
    op_text(records_op_string, "description");
    op_text(records_op_path, description);
    op_text(records_op_string, "live");
    op_text(records_op_string, "polite");
    records_program_emit(&program_writer, records_op_object, 3, 0);
    return with_program(engine, slot, "@accessibility");
}

static void call_ops(const KitCall *call) {
    if (call->key != 0) {
        op_text(records_op_string, call->key);
        op_text(records_op_string, call->value);
    }
    records_program_emit(&program_writer, records_op_object, call->key != 0 ? 1 : 0, 0);
    op_text(records_op_call, call->name);
    records_program_resolve(&program_writer, call->catalog, RECORDS_NONE);
}

JuiApplyStatus kit_call(JuiEngine *engine, uint32_t slot, const KitCall *call) {
    records_program_reset(&program_writer);
    call_ops(call);
    return with_program(engine, slot, "action");
}

JuiApplyStatus kit_wrapped_call(JuiEngine *engine, uint32_t slot, const KitCall *call) {
    records_program_reset(&program_writer);
    op_text(records_op_string, "functionCall");
    call_ops(call);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    return with_program(engine, slot, "action");
}

JuiApplyStatus kit_index(JuiEngine *engine, uint32_t slot, const char *key, uint32_t offset) {
    records_program_reset(&program_writer);
    records_program_number(&program_writer, (double)offset);
    records_program_emit(&program_writer, records_op_index, 0, 0);
    return with_program(engine, slot, key);
}

JuiApplyStatus kit_children(JuiEngine *engine, uint32_t slot, const uint32_t *children, uint32_t count) {
    RecordsChildren *record = begin(records_kind_children);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = tail_text("children");
    record->list = tail(children, count * sizeof children[0]);
    return finish(engine);
}

JuiApplyStatus kit_child_at(JuiEngine *engine, uint32_t slot, const char *location, uint32_t child) {
    RecordsChildren *record = begin(records_kind_children);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = tail_text(location);
    record->list = tail(&child, sizeof child);
    return finish(engine);
}

JuiApplyStatus kit_template(JuiEngine *engine, uint32_t slot, uint32_t item, const char *path) {
    RecordsChildren *record = begin(records_kind_children);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = item;
    record->key_name = tail_text("children");
    record->path = tail_text(path);
    return finish(engine);
}

static RecordsDataWrite *data_write(const char *path, uint32_t value) {
    RecordsDataWrite *record = begin(records_kind_data_write);
    record->surface = kit_surface;
    record->value = value;
    record->path = tail_text(path);
    return record;
}

JuiApplyStatus kit_data_text(JuiEngine *engine, const char *path, const char *text) {
    RecordsDataWrite *record = data_write(path, records_value_string);
    record->text = tail_text(text);
    return finish(engine);
}

JuiApplyStatus kit_data_number(JuiEngine *engine, const char *path, double number) {
    RecordsDataWrite *record = data_write(path, records_value_number);
    record->number = number;
    return finish(engine);
}

JuiApplyStatus kit_data_container(JuiEngine *engine, const char *path, uint32_t value) {
    data_write(path, value);
    return finish(engine);
}

JuiApplyStatus kit_data_flag(JuiEngine *engine, const char *path, uint32_t flag) {
    RecordsDataWrite *record = data_write(path, records_value_boolean);
    record->number = flag != 0 ? 1 : 0;
    return finish(engine);
}

JuiApplyStatus kit_data_length(JuiEngine *engine, const char *path, uint32_t length) {
    RecordsDataWrite *record = data_write(path, records_value_array);
    record->number = length;
    return finish(engine);
}

JuiApplyStatus kit_data_delete(JuiEngine *engine, const char *path) {
    RecordsDataDelete *record = begin(records_kind_data_delete);
    record->surface = kit_surface;
    record->path = tail_text(path);
    return finish(engine);
}

typedef struct {
    uint32_t phase;
    uint32_t left;
    uint32_t top;
    int32_t delta;
    uint64_t time;
    uint32_t buttons;
} Pointer;

static JuiApplyStatus pointer_record(JuiEngine *engine, Pointer pointer) {
    RecordsPointer *record = begin(records_kind_pointer);
    record->phase = pointer.phase;
    record->pos_x = (int32_t)pointer.left * jui_pointer_unit;
    record->pos_y = (int32_t)pointer.top * jui_pointer_unit;
    record->delta_y = pointer.delta * jui_pointer_unit;
    record->time = pointer.time;
    record->buttons = pointer.buttons;
    return finish(engine);
}

JuiApplyStatus kit_pointer(JuiEngine *engine, uint32_t phase, uint32_t left, uint32_t top) {
    return kit_pointer_at(engine, phase, (KitPlace){left, top, 0});
}

JuiApplyStatus kit_click_at(JuiEngine *engine, KitPlace place) {
    JuiApplyStatus status = kit_pointer_at(engine, records_pointer_down, place);
    return status == jui_apply_ok ? kit_pointer_at(engine, records_pointer_up, place) : status;
}

JuiApplyStatus kit_pointer_at(JuiEngine *engine, uint32_t phase, KitPlace place) {
    return pointer_record(engine, (Pointer){phase, place.left, place.top, 0, place.time, 0});
}

JuiApplyStatus kit_touch_at(JuiEngine *engine, uint32_t phase, KitPlace place) {
    return pointer_record(engine, (Pointer){phase, place.left, place.top, 0, place.time, records_button_touch});
}

JuiApplyStatus kit_right_press(JuiEngine *engine, uint32_t left, uint32_t top) {
    RecordsPointer *record = begin(records_kind_pointer);
    record->phase = records_pointer_down;
    record->pos_x = (int32_t)left * jui_pointer_unit;
    record->pos_y = (int32_t)top * jui_pointer_unit;
    record->buttons = 2;
    return finish(engine);
}

JuiApplyStatus kit_scroll_sideways(JuiEngine *engine, uint32_t left, uint32_t top, int32_t delta) {
    RecordsPointer *record = begin(records_kind_pointer);
    record->phase = records_pointer_scroll;
    record->pos_x = (int32_t)left * jui_pointer_unit;
    record->pos_y = (int32_t)top * jui_pointer_unit;
    record->delta_x = delta * jui_pointer_unit;
    return finish(engine);
}

JuiApplyStatus kit_scroll(JuiEngine *engine, uint32_t left, uint32_t top, int32_t delta) {
    Pointer pointer = {records_pointer_scroll, left, top, delta, 0, 0};
    return pointer_record(engine, pointer);
}

JuiApplyStatus kit_click(JuiEngine *engine, uint32_t left, uint32_t top) {
    return kit_click_at(engine, (KitPlace){left, top, 0});
}

JuiApplyStatus kit_viewport(JuiEngine *engine, uint32_t width, uint32_t height) {
    RecordsViewport *record = begin(records_kind_viewport);
    record->width = width;
    record->height = height;
    record->scale = jui_scale_unit;
    return finish(engine);
}

JuiApplyStatus kit_act_lost(JuiEngine *engine) {
    RecordsError *record = begin(records_kind_error);
    record->code = records_code_act_lost;
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    return finish(engine);
}

JuiApplyStatus kit_a11y(JuiEngine *engine, uint32_t node, uint32_t action) {
    RecordsA11yAction *record = begin(records_kind_a11y_action);
    record->node = node;
    record->action = action;
    return finish(engine);
}

JuiApplyStatus kit_key(JuiEngine *engine, uint32_t usage, uint32_t modifiers) {
    RecordsKey *record = begin(records_kind_key);
    record->phase = records_key_down;
    record->code = usage;
    record->modifiers = modifiers;
    return finish(engine);
}

JuiApplyStatus kit_key_at(JuiEngine *engine, uint32_t usage, bool repeated, uint64_t time) {
    RecordsKey *record = begin(records_kind_key);
    record->phase = records_key_down;
    record->code = usage;
    record->flags = repeated ? 1 : 0;
    record->time = time;
    return finish(engine);
}

JuiApplyStatus kit_key_held(JuiEngine *engine, uint32_t usage) {
    return kit_key_at(engine, usage, true, 0);
}

JuiApplyStatus kit_type(JuiEngine *engine, const char *text) {
    RecordsText *record = begin(records_kind_text);
    record->phase = records_text_commit;
    record->text = tail_text(text);
    return finish(engine);
}

JuiApplyStatus kit_route(JuiEngine *engine, const char *route) {
    RecordsRoute *record = begin(records_kind_route);
    record->route = tail_text(route);
    return finish(engine);
}

JuiApplyStatus kit_frame(JuiEngine *engine, uint64_t wall) {
    RecordsFrame *record = begin(records_kind_frame);
    record->wall = wall;
    return finish(engine);
}

JuiApplyStatus kit_tick(JuiEngine *engine, uint64_t time) {
    RecordsFrame *record = begin(records_kind_frame);
    record->time = time;
    return finish(engine);
}

JuiApplyStatus kit_preferences(JuiEngine *engine, uint32_t motion, uint32_t scroll) {
    RecordsPreferences *record = begin(records_kind_preferences);
    record->motion = motion;
    record->text_scale = 100;
    record->scroll = scroll;
    return finish(engine);
}

uint32_t kit_node_of(const JuiEngine *engine, uint32_t slot) {
    uint32_t row = jui_component_row(&engine->tables, slot);
    for (uint32_t node = 0; node < engine->frame.nodes; node++) {
        if (engine->frame.row[node] == row) {
            return node;
        }
    }
    return UINT32_MAX;
}

int kit_text_is(JuiBytes bytes, const char *text) {
    size_t length = strlen(text);
    return bytes.length == length && (length == 0 || memcmp(bytes.bytes, text, length) == 0);
}

void kit_slider_screen(JuiEngine *engine) {
    jui_engine_init(engine);
    kit_create(engine);
    kit_viewport(engine, 400, 300);
    uint32_t children[] = {kit_slot_slider, kit_slot_hidden};
    kit_component(engine, kit_slot_root, "root", "Column");
    kit_children(engine, kit_slot_root, children, 2);
    kit_component(engine, kit_slot_slider, "slider", "Slider");
    kit_bound(engine, kit_slot_slider, "label", "/options");
    kit_bound(engine, kit_slot_slider, "value", "/level");
    kit_bound(engine, kit_slot_slider, "min", "/chosen");
    kit_component(engine, kit_slot_hidden, "hidden", "Text");
    kit_text(engine, kit_slot_hidden, "text", "Gone");
    kit_data_container(engine, "/options", records_value_array);
    kit_data_text(engine, "/options/0/label", "Red");
    kit_data_text(engine, "/options/0/value", "red");
    kit_data_text(engine, "/options/1/label", "Blue");
    kit_data_text(engine, "/options/1/value", "blue");
    kit_data_number(engine, "/level", 0.25);
    kit_data_container(engine, "/chosen", records_value_array);
    jui_engine_frame(engine);
    jui_frame_enter(engine);
}

uint32_t kit_item_step(const JuiEngine *engine, uint32_t node) {
    uint32_t first = engine->frame.first[node];
    return sdk_height(engine->frame.point[first + 1]) - sdk_height(engine->frame.point[first]);
}

uint32_t kit_first_item(const JuiEngine *engine, uint32_t node) {
    return jui_frame_first_shown(&engine->frame, node);
}
