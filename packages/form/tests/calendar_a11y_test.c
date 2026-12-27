#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/identity.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
    catcher_slot = 2,
    catcher_hash = 0x51a7c300,
    buffer_bytes = 256,
    program_bytes = 64,
    snapshot_cap = 40,
    name_cap = 16
};

typedef struct {
    JuiA11y grid;
    uint8_t grid_name[name_cap];
    uint32_t grid_name_length;
    uint8_t grid_value[name_cap];
    uint32_t grid_value_length;
    uint32_t count;
    JuiA11yRow rows[snapshot_cap];
    uint8_t names[snapshot_cap][name_cap];
    uint32_t name_lengths[snapshot_cap];
} A11ySnapshot;

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static const char catcher_id[] = "https://example.org/catcher.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t current_component;
static uint32_t catcher_escapes;
static uint64_t pointer_time;
static A11ySnapshot before_hover;

static SdkSize catcher_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void catcher_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_child_count(node) > 0) {
        sdk_place(sdk_child(node, 0), point, size);
    }
}

static uint32_t catcher_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    if (kind == sdk_event_key && argument == sdk_key_escape) {
        catcher_escapes++;
        return 1;
    }
    return 0;
}

static const SdkComponent catcher_components[] = {{0, catcher_measure, catcher_paint, catcher_event, 0}};
static const SdkPackage catcher_package = {.abi_hash = sdk_abi_hash, .catalog_hash = catcher_hash, .component_count = 1, .components = catcher_components};

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void *start_record(RecordsWriter *writer, uint32_t kind) {
    records_writer_open(writer, buffer, buffer_bytes, ++sequence);
    return records_writer_start(writer, kind, 0);
}

static void start_catalog(uint32_t slot, uint32_t hash, const char *name) {
    RecordsWriter writer;
    RecordsCatalog *catalog = start_record(&writer, records_kind_catalog);
    catalog->catalog = slot;
    catalog->catalog_hash = hash;
    catalog->catalog_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void start_engine(void) {
    sequence = 0;
    pointer_time = 0;
    jui_engine_init(&engine);
    start_catalog(form_slot, form_package()->catalog_hash, form_id);
    (void)jui_engine_register(&engine, form_package());
}

static void start_surface(void) {
    RecordsWriter writer;
    start_engine();
    RecordsSurfaceCreate *surface = start_record(&writer, records_kind_surface_create);
    surface->surface = 0;
    surface->catalog = form_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    RecordsViewport *viewport = start_record(&writer, records_kind_viewport);
    viewport->width = 360;
    viewport->height = 640;
    apply(&writer);
}

static RecordsSpan tail_of(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, (uint32_t)strlen(text));
}

static void add_component(uint32_t slot, uint32_t catalog, uint32_t type, const char *name) {
    RecordsWriter writer;
    current_component = slot;
    RecordsComponent *rec = start_record(&writer, records_kind_component);
    *rec = (RecordsComponent){.header = rec->header, .component = slot, .catalog = catalog, .type = type, .component_id = tail_of(&writer, name)};
    apply(&writer);
}

static void open_component(uint32_t type) {
    start_surface();
    add_component(0, form_slot, type, "root");
}

static void text_property(uint32_t key, const char *text) {
    RecordsWriter writer;
    RecordsProperty *rec = start_record(&writer, records_kind_property);
    RecordsHeader hdr = rec->header;
    *rec = (RecordsProperty){.header = hdr, .component = current_component, .key = key, .value = records_value_string, .text = tail_of(&writer, text)};
    apply(&writer);
}

static void number_property(uint32_t key, double amount) {
    RecordsWriter writer;
    RecordsProperty *rec = start_record(&writer, records_kind_property);
    RecordsHeader hdr = rec->header;
    *rec = (RecordsProperty){.header = hdr, .component = current_component, .key = key, .value = records_value_number, .number = amount};
    apply(&writer);
}

static void bind_property(uint32_t key, const char *path) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t len = records_program_finish(&program_writer, program, sizeof program);
    RecordsWriter writer;
    RecordsProperty *rec = start_record(&writer, records_kind_property);
    RecordsHeader hdr = rec->header;
    RecordsSpan span = records_writer_tail(&writer, program, len);
    *rec = (RecordsProperty){.header = hdr, .component = current_component, .key = key, .value = records_value_program, .text = span};
    apply(&writer);
}

static void data_text(const char *path, const char *text) {
    RecordsWriter writer;
    RecordsDataWrite *rec = start_record(&writer, records_kind_data_write);
    *rec = (RecordsDataWrite){.header = rec->header, .value = records_value_string, .path = tail_of(&writer, path), .text = tail_of(&writer, text)};
    apply(&writer);
}

static void data_bool(const char *path, bool value) {
    RecordsWriter writer;
    RecordsDataWrite *rec = start_record(&writer, records_kind_data_write);
    *rec = (RecordsDataWrite){.header = rec->header, .value = records_value_boolean, .number = value ? 1 : 0, .path = tail_of(&writer, path)};
    apply(&writer);
}

static void a11y_action(uint32_t identity, uint32_t action) {
    RecordsWriter writer;
    RecordsA11yAction *record = start_record(&writer, records_kind_a11y_action);
    RecordsHeader header = record->header;
    *record = (RecordsA11yAction){.header = header, .node = identity, .action = action};
    apply(&writer);
    jui_engine_frame(&engine);
}

static void key_send(uint32_t named) {
    RecordsWriter writer;
    RecordsKey *record = start_record(&writer, records_kind_key);
    RecordsHeader header = record->header;
    *record = (RecordsKey){.header = header, .phase = records_key_down, .code = records_key_named_base + named};
    apply(&writer);
    jui_engine_frame(&engine);
}

static uint32_t find_data(const char *path) {
    return jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
}

static void check_data_text(ctest_t *test, const char *path, const char *expected) {
    JuiBytes actual = jui_data_text(&engine.data, find_data(path));
    CHECK_EQ_MEM(test, actual.bytes, actual.length, expected, (uint32_t)strlen(expected));
}

static void check_data_bool(ctest_t *test, const char *path, bool expected) {
    uint32_t found = find_data(path);
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, found), jui_kind_bool);
    CHECK_EQ_U64(test, jui_data_flag(&engine.data, found) ? 1 : 0, expected ? 1 : 0);
}

static void pointer_send(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    RecordsPointer *rec = start_record(&writer, records_kind_pointer);
    RecordsHeader hdr = rec->header;
    *rec = (RecordsPointer){.header = hdr, .time = pointer_time, .phase = phase,
                            .pos_x = (int32_t)left * jui_pointer_unit, .pos_y = (int32_t)top * jui_pointer_unit};
    apply(&writer);
}

static const JuiA11yRow *find_row(uint32_t row, uint32_t column) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->row == row && entry->column == column) {
            return entry;
        }
    }
    return 0;
}

static uint32_t copy_bytes(uint8_t *out, JuiBytes value) {
    uint32_t length = value.length < name_cap ? value.length : name_cap;
    if (length > 0) {
        memcpy(out, value.bytes, length);
    }
    return length;
}

static void take_snapshot(ctest_t *test, A11ySnapshot *out) {
    CHECK_EQ_U64(test, engine.frame.a11y_count, 1);
    CHECK(test, engine.frame.a11y_rows.count <= snapshot_cap);
    memset(out, 0, sizeof *out);
    out->grid = engine.frame.a11y[0];
    out->grid_name_length = copy_bytes(out->grid_name, jui_frame_name(&engine, out->grid.node, out->grid.text_offset, out->grid.text_length));
    out->grid_value_length = copy_bytes(out->grid_value, jui_frame_text(&engine.frame, out->grid.value_offset, out->grid.value_length));
    out->count = engine.frame.a11y_rows.count;
    for (uint32_t i = 0; i < out->count; i++) {
        out->rows[i] = engine.frame.a11y_rows.rows[i];
        out->name_lengths[i] = copy_bytes(out->names[i], jui_frame_name(&engine, out->rows[i].node, out->rows[i].text_offset, out->rows[i].text_length));
    }
}

static void check_row_matches(ctest_t *test, uint32_t index, const A11ySnapshot *saved) {
    const JuiA11yRow *expected = &saved->rows[index];
    const JuiA11yRow *actual = &engine.frame.a11y_rows.rows[index];
    JuiBytes name = jui_frame_name(&engine, actual->node, actual->text_offset, actual->text_length);
    CHECK_EQ_U64(test, actual->row, expected->row);
    CHECK_EQ_U64(test, actual->column, expected->column);
    CHECK_EQ_U64(test, actual->role, expected->role);
    CHECK_EQ_U64(test, actual->flags, expected->flags);
    CHECK_EQ_U64(test, actual->down[0], expected->down[0]);
    CHECK_EQ_U64(test, actual->down[1], expected->down[1]);
    CHECK_EQ_U64(test, actual->across[0], expected->across[0]);
    CHECK_EQ_U64(test, actual->across[1], expected->across[1]);
    CHECK_EQ_U64(test, actual->point, expected->point);
    CHECK_EQ_U64(test, actual->size, expected->size);
    CHECK_EQ_MEM(test, name.bytes, name.length, saved->names[index], saved->name_lengths[index]);
}

static void check_matches_snapshot(ctest_t *test, const A11ySnapshot *saved) {
    CHECK_EQ_U64(test, engine.frame.a11y_count, 1);
    const JuiA11y *grid = &engine.frame.a11y[0];
    CHECK_EQ_U64(test, grid->role, saved->grid.role);
    CHECK_EQ_U64(test, grid->flags, saved->grid.flags);
    JuiBytes name = jui_frame_name(&engine, grid->node, grid->text_offset, grid->text_length);
    JuiBytes value = jui_frame_text(&engine.frame, grid->value_offset, grid->value_length);
    CHECK_EQ_MEM(test, name.bytes, name.length, saved->grid_name, saved->grid_name_length);
    CHECK_EQ_MEM(test, value.bytes, value.length, saved->grid_value, saved->grid_value_length);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, saved->count);
    for (uint32_t i = 0; i < saved->count && i < engine.frame.a11y_rows.count; i++) {
        check_row_matches(test, i, saved);
    }
}

static void check_selected(ctest_t *test, uint32_t row, uint32_t column, bool chosen) {
    const JuiA11yRow *entry = find_row(row, column);
    CHECK(test, entry != 0);
    if (entry != 0) {
        CHECK_EQ_U64(test, (entry->flags & sdk_a11y_selected) != 0, chosen ? 1 : 0);
    }
}

static SdkPoint center_of(const JuiA11yRow *cell) {
    return sdk_point(sdk_left(cell->point) + sdk_width(cell->size) / 2, sdk_top(cell->point) + sdk_height(cell->size) / 2);
}

static void tap_point(SdkPoint where) {
    pointer_send(records_pointer_down, sdk_left(where), sdk_top(where));
    jui_engine_frame(&engine);
    pointer_send(records_pointer_up, sdk_left(where), sdk_top(where));
    jui_engine_frame(&engine);
}

static void check_arrow_preview(ctest_t *test, uint32_t type) {
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, form_package()->components[type].event(0, sdk_event_key, sdk_key_right), 1);
    jui_engine_frame(&engine);
    check_selected(test, 2, 4, true);
    check_selected(test, 2, 5, false);
    const JuiA11yRow *cursor = find_row(2, 5);
    CHECK(test, cursor != 0 && (cursor->flags & sdk_a11y_active) != 0);
}

static void hover_after_first_pick(ctest_t *test, uint32_t type) {
    const JuiA11yRow *anchor = find_row(2, 4);
    const JuiA11yRow *target = find_row(2, 6);
    CHECK(test, anchor != 0 && target != 0);
    if (anchor == 0 || target == 0) {
        return;
    }
    SdkPoint later = center_of(target);
    tap_point(center_of(anchor));
    uint64_t digest = engine.frame.digest;
    check_selected(test, 2, 4, true);
    check_selected(test, 2, 5, false);
    check_selected(test, 2, 6, false);
    take_snapshot(test, &before_hover);
    pointer_send(records_pointer_move, sdk_left(later), sdk_top(later));
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.digest != digest);
    check_matches_snapshot(test, &before_hover);
    check_arrow_preview(test, type);
}

static void set_range_data(uint32_t first, const char *start, const char *end) {
    data_text("/start", start);
    data_text("/end", end);
    bind_property(first, "/start");
    bind_property(first + 1, "/end");
}

static void calendar_hover_preview_keeps_a11y(ctest_t *test) {
    open_component(4);
    set_range_data(0, "2026-12-10", "2026-12-10");
    text_property(2, "2026-12");
    number_property(4, 2);
    jui_engine_frame(&engine);
    hover_after_first_pick(test, 4);
}

static void open_fixed_picker(const char *start, const char *end) {
    open_component(3);
    text_property(0, "Stay");
    set_range_data(1, start, end);
    number_property(5, 1);
    jui_engine_frame(&engine);
}

static void picker_hover_preview_keeps_a11y(ctest_t *test) {
    open_fixed_picker("2026-12-10", "2026-12-10");
    hover_after_first_pick(test, 3);
}

static void bind_picker(const char *start, const char *end, bool bind_end) {
    text_property(0, "Stay");
    data_text("/start", start);
    data_bool("/open", true);
    bind_property(1, "/start");
    if (bind_end) {
        data_text("/end", end);
        bind_property(2, "/end");
    } else {
        text_property(2, end);
    }
    bind_property(5, "/open");
    jui_engine_frame(&engine);
}

static void open_bound_picker(const char *start, const char *end, bool bind_end) {
    open_component(3);
    bind_picker(start, end, bind_end);
}

static void check_range(ctest_t *test, const char *start, const char *end) {
    check_data_text(test, "/start", start);
    check_data_text(test, "/end", end);
}

static void check_collapsed(ctest_t *test, const char *start, const char *end) {
    check_data_bool(test, "/open", false);
    check_range(test, start, end);
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_button);
    CHECK_EQ_U64(test, engine.frame.a11y[0].flags & (sdk_a11y_has_expanded | sdk_a11y_expanded), sdk_a11y_has_expanded);
}

static void dismiss_cancels_picking(ctest_t *test) {
    data_bool("/open", true);
    jui_engine_frame(&engine);
    const JuiA11yRow *anchor = find_row(2, 4);
    CHECK(test, anchor != 0);
    if (anchor == 0) {
        return;
    }
    pointer_time = jui_shown_us;
    tap_point(center_of(anchor));
    key_send(records_named_arrow_right);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_dismiss);
    check_collapsed(test, "2026-12-24", "2026-12-27");
    data_bool("/open", true);
    jui_engine_frame(&engine);
    key_send(records_named_arrow_right);
    key_send(records_named_enter);
    check_data_bool(test, "/open", true);
    check_range(test, "2026-12-24", "2026-12-27");
    key_send(records_named_enter);
    check_data_bool(test, "/open", false);
    check_range(test, "2026-12-25", "2026-12-25");
}

static void picker_dismiss_collapses_without_picking(ctest_t *test) {
    open_bound_picker("2026-12-24", "2026-12-27", true);
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_activate);
    check_data_bool(test, "/open", true);
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_grid);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_dismiss);
    check_collapsed(test, "2026-12-24", "2026-12-27");
    data_bool("/open", true);
    jui_engine_frame(&engine);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_focus);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_dismiss);
    check_collapsed(test, "2026-12-24", "2026-12-27");
    dismiss_cancels_picking(test);
}

static void picker_with_fixed_end_refuses_input(ctest_t *test) {
    open_bound_picker("2026-12-24", "2026-12-27", false);
    const JuiA11yRow *first = find_row(2, 4);
    const JuiA11yRow *second = find_row(2, 6);
    CHECK(test, first != 0 && second != 0);
    if (first == 0 || second == 0) {
        return;
    }
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_grid);
    CHECK(test, (engine.frame.a11y[0].flags & sdk_a11y_read_only) != 0);
    tap_point(center_of(first));
    key_send(records_named_enter);
    tap_point(center_of(second));
    key_send(records_named_enter);
    check_data_bool(test, "/open", true);
    check_data_text(test, "/start", "2026-12-24");
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_grid);
    CHECK(test, (engine.frame.a11y[0].flags & sdk_a11y_read_only) != 0);
}

static void picker_end_is_never_before_a_fixed_start(ctest_t *test) {
    open_component(3);
    text_property(0, "Until");
    text_property(1, "2026-12-10");
    data_text("/end", "2026-12-12");
    bind_property(2, "/end");
    data_bool("/open", true);
    bind_property(5, "/open");
    jui_engine_frame(&engine);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_focus);
    key_send(records_named_arrow_left);
    key_send(records_named_enter);
    check_data_text(test, "/end", "2026-12-12");
    key_send(records_named_arrow_left);
    key_send(records_named_enter);
    check_data_text(test, "/end", "2026-12-10");
    check_data_bool(test, "/open", false);
}

static void register_catcher(void) {
    start_catalog(catcher_slot, catcher_package.catalog_hash, catcher_id);
    (void)jui_engine_register(&engine, &catcher_package);
}

static void open_wrapped_picker(bool bind_end) {
    RecordsWriter writer;
    uint32_t child = 1;
    catcher_escapes = 0;
    start_surface();
    register_catcher();
    add_component(0, catcher_slot, 0, "root");
    RecordsChildren *children = start_record(&writer, records_kind_children);
    children->component = 0;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = 1;
    children->key_name = records_writer_tail(&writer, "children", 8);
    children->list = records_writer_tail(&writer, &child, sizeof child);
    apply(&writer);
    add_component(1, form_slot, 3, "stay");
    bind_picker("2026-12-24", "2026-12-27", bind_end);
}

static void picker_dismiss_bubbles_only_when_fixed(ctest_t *test) {
    open_wrapped_picker(true);
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_grid);
    a11y_action(jui_frame_identity(&engine.frame, engine.frame.a11y[0].node), records_a11y_dismiss);
    CHECK_EQ_U64(test, catcher_escapes, 0);
    check_collapsed(test, "2026-12-24", "2026-12-27");
    open_wrapped_picker(false);
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_grid);
    CHECK(test, (engine.frame.a11y[0].flags & sdk_a11y_read_only) != 0);
    a11y_action(jui_frame_identity(&engine.frame, engine.frame.a11y[0].node), records_a11y_dismiss);
    CHECK_EQ_U64(test, catcher_escapes, 1);
    check_data_bool(test, "/open", true);
}

static void picker_with_fixed_open_escape_clears_pending(ctest_t *test) {
    open_fixed_picker("2026-12-24", "2026-12-27");
    key_send(records_named_tab);
    key_send(records_named_enter);
    CHECK_EQ_U64(test, engine.frame.description_count, 1);
    key_send(records_named_escape);
    check_range(test, "2026-12-24", "2026-12-27");
    CHECK_EQ_U64(test, engine.frame.description_count, 0);
}

CTEST_SUITE("calendar_a11y",
            { "calendar_hover_preview_keeps_a11y", calendar_hover_preview_keeps_a11y },
            { "picker_hover_preview_keeps_a11y", picker_hover_preview_keeps_a11y },
            { "picker_dismiss_collapses_without_picking", picker_dismiss_collapses_without_picking },
            { "picker_with_fixed_end_refuses_input", picker_with_fixed_end_refuses_input },
            { "picker_end_is_never_before_a_fixed_start", picker_end_is_never_before_a_fixed_start },
            { "picker_dismiss_bubbles_only_when_fixed", picker_dismiss_bubbles_only_when_fixed },
            { "picker_with_fixed_open_escape_clears_pending", picker_with_fixed_open_escape_clears_pending })
