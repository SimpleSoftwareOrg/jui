#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/identity.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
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
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static A11ySnapshot before_hover;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void start_engine(void) {
    RecordsWriter writer;
    sequence = 0;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, form_id, (uint32_t)strlen(form_id));
    apply(&writer);
    (void)jui_engine_register(&engine, form_package());
}

static void start_surface(void) {
    RecordsWriter writer;
    start_engine();
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = form_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 360;
    viewport->height = 640;
    apply(&writer);
}

static void open_component(uint32_t type) {
    RecordsWriter writer;
    start_surface();
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = 0;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
}

static void text_property(uint32_t key, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void number_property(uint32_t key, double amount) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_number;
    record->number = amount;
    apply(&writer);
}

static void bind_property(uint32_t key, const char *path) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void data_text(const char *path, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->surface = 0;
    record->value = records_value_string;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void data_bool(const char *path, bool value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->surface = 0;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}

static void a11y_action(uint32_t identity, uint32_t action) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsA11yAction *record = records_writer_start(&writer, records_kind_a11y_action, 0);
    record->node = identity;
    record->action = action;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void key_send(uint32_t named) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsKey *record = records_writer_start(&writer, records_kind_key, 0);
    record->phase = records_key_down;
    record->code = records_key_named_base + named;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void check_data_text(ctest_t *test, const char *path, const char *expected) {
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
    JuiBytes actual = jui_data_text(&engine.data, found);
    CHECK_EQ_MEM(test, actual.bytes, actual.length, expected, (uint32_t)strlen(expected));
}

static void check_data_bool(ctest_t *test, const char *path, bool expected) {
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, found), jui_kind_bool);
    CHECK_EQ_U64(test, jui_data_flag(&engine.data, found) ? 1 : 0, expected ? 1 : 0);
}

static void pointer_send(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
    record->phase = phase;
    record->pos_x = (int32_t)left * jui_pointer_unit;
    record->pos_y = (int32_t)top * jui_pointer_unit;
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

static void calendar_hover_preview_keeps_a11y(ctest_t *test) {
    open_component(4);
    data_text("/start", "2026-12-10");
    data_text("/end", "2026-12-10");
    bind_property(0, "/start");
    bind_property(1, "/end");
    text_property(2, "2026-12");
    number_property(4, 2);
    jui_engine_frame(&engine);
    hover_after_first_pick(test, 4);
}

static void picker_hover_preview_keeps_a11y(ctest_t *test) {
    open_component(3);
    text_property(0, "Stay");
    data_text("/start", "2026-12-10");
    data_text("/end", "2026-12-10");
    bind_property(1, "/start");
    bind_property(2, "/end");
    number_property(5, 1);
    jui_engine_frame(&engine);
    hover_after_first_pick(test, 3);
}

static void open_bound_picker(const char *start, const char *end, bool bind_end) {
    open_component(3);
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

static void check_collapsed(ctest_t *test, const char *start, const char *end) {
    check_data_bool(test, "/open", false);
    check_data_text(test, "/start", start);
    check_data_text(test, "/end", end);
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
    tap_point(center_of(anchor));
    key_send(records_named_arrow_right);
    a11y_action(jui_frame_identity(&engine.frame, 0), records_a11y_dismiss);
    check_collapsed(test, "2026-12-10", "2026-12-10");
    data_bool("/open", true);
    jui_engine_frame(&engine);
    key_send(records_named_arrow_right);
    key_send(records_named_enter);
    check_data_bool(test, "/open", true);
    check_data_text(test, "/start", "2026-12-11");
    check_data_text(test, "/end", "2026-12-11");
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

CTEST_SUITE("calendar_a11y",
            { "calendar_hover_preview_keeps_a11y", calendar_hover_preview_keeps_a11y },
            { "picker_hover_preview_keeps_a11y", picker_hover_preview_keeps_a11y },
            { "picker_dismiss_collapses_without_picking", picker_dismiss_collapses_without_picking },
            { "picker_with_fixed_end_refuses_input", picker_with_fixed_end_refuses_input })
