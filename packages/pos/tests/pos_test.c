#include "ctest/ctest.h"
#include "packages/pos/pos.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/records.h"
#include "theme/theme.h"

enum { basic_slot = 0, pos_slot = 1, pos_components = 4, pos_tile_kind = 2, pos_cart_kind = 3 };
enum { pos_tile_label_slot = 0, pos_tile_icon_slot = 2 };
enum { pos_cart_label_slot = 0, pos_cart_qty_slot = 1, pos_cart_price_slot = 2, pos_cart_note_slot = 3 };
enum { icon_account_index = 0, icon_warning_index = 58, icon_local_bar_index = 62, icon_warning_enum = 59, icon_local_bar_enum = 60, icon_unknown_enum = 61 };
enum { slot_root = 0, slot_first = 1, slot_second = 2, slot_text = 3, slot_row = 4, buffer_bytes = 512, halves = 2, line_tall = 320 };

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char pos_id[] = "io.github.simplesoftwareorg.jui.pos.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program[buffer_bytes];
static RecordsWriter record_writer;
static RecordsProgramWriter program_writer;
static uint32_t seq_num;
static uint64_t pointer_time;

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = pos_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, pos_id, (uint32_t)strlen(pos_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = pos_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, pos_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_pos_to_its_catalog(ctest_t *test) {
    announce(pos_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, pos_package()), jui_package_ok);
    CHECK(test, engine.packages[pos_slot] == pos_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(pos_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, pos_package()), jui_package_catalog);
    CHECK(test, engine.packages[pos_slot] == 0);
}

static void digits_append_up_to_the_limit(ctest_t *test) {
    CHECK_EQ_U64(test, pos_keypad_apply(0, 6, 999), 1);
    CHECK_EQ_U64(test, pos_keypad_apply(12, 0, 999), 127);
    CHECK_EQ_U64(test, pos_keypad_apply(127, 4, 999), 127);
    CHECK_EQ_U64(test, pos_keypad_apply(99, 2, 999), 999);
    CHECK_EQ_U64(test, pos_keypad_apply(100, 0, 999), 100);
    CHECK_EQ_U64(test, pos_keypad_digit(5, 9, 3), 5);
}

static void double_zero_and_delete(ctest_t *test) {
    CHECK_EQ_U64(test, pos_keypad_apply(12, pos_key_double_zero, 9999), 1200);
    CHECK_EQ_U64(test, pos_keypad_apply(120, pos_key_double_zero, 9999), 120);
    CHECK_EQ_U64(test, pos_keypad_apply(1234, pos_key_delete, 9999), 123);
    CHECK_EQ_U64(test, pos_keypad_apply(0, pos_key_delete, 9999), 0);
    CHECK_EQ_U64(test, pos_keypad_apply(42, pos_key_ok, 9999), 42);
}

static void grids_round_rows_up(ctest_t *test) {
    CHECK_EQ_U64(test, pos_grid_rows(7, 3), 3);
    CHECK_EQ_U64(test, pos_grid_rows(6, 3), 2);
    CHECK_EQ_U64(test, pos_grid_rows(0, 3), 0);
    CHECK_EQ_U64(test, pos_grid_rows(4, 0), 4);
    CHECK_EQ_U64(test, pos_grid_cell(376, 3, 8), 120);
    CHECK_EQ_U64(test, pos_grid_cell(4, 3, 8), 0);
}

static void apply_buffer(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void send_viewport(uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 400;
    viewport->height = 300;
    viewport->scale = jui_scale_unit;
    apply_buffer(&writer);
}

static void send_icon_property(uint32_t seq, int32_t icon) {
    if (icon < 0) {
        return;
    }
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *mark = records_writer_start(&writer, records_kind_property, 0);
    mark->key = pos_tile_icon_slot;
    mark->value = records_value_number;
    mark->number = icon;
    apply_buffer(&writer);
}

static void paint_tile(int32_t icon) {
    RecordsWriter writer;
    announce(pos_package()->catalog_hash);
    (void)jui_engine_register(&engine, pos_package());
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = pos_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_buffer(&writer);
    send_viewport(3);
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->catalog = pos_slot;
    component->type = pos_tile_kind;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply_buffer(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, 5);
    RecordsProperty *label = records_writer_start(&writer, records_kind_property, 0);
    label->key = pos_tile_label_slot;
    label->value = records_value_string;
    label->text = records_writer_tail(&writer, "Bar", 3);
    apply_buffer(&writer);
    send_icon_property(6, icon);
    jui_engine_frame(&engine);
}

static void check_drawn_icon(ctest_t *test, int32_t icon, bool expects, uint32_t expected) {
    paint_tile(icon);
    uint32_t found = 0;
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_icon) {
            found++;
            drawn = engine.frame.draws[i].style >> sdk_pack_shift;
        }
    }
    CHECK_EQ_U64(test, found, expects ? 1 : 0);
    CHECK(test, !expects || drawn == expected);
}

static void product_tile_signs_map_to_the_icon_font(ctest_t *test) {
    check_drawn_icon(test, icon_local_bar_enum, true, icon_local_bar_index);
    check_drawn_icon(test, icon_warning_enum, true, icon_warning_index);
    check_drawn_icon(test, 1, true, icon_account_index);
    check_drawn_icon(test, -1, false, 0);
    check_drawn_icon(test, 0, false, 0);
    check_drawn_icon(test, icon_unknown_enum, false, 0);
}

static void *open_rec(uint32_t kind) {
    seq_num++;
    records_writer_open(&record_writer, buffer, buffer_bytes, seq_num);
    return records_writer_start(&record_writer, kind, 0);
}

static RecordsSpan tail_of(const char *text) {
    return records_writer_tail(&record_writer, text, (uint32_t)strlen(text));
}

static void commit_rec(void) {
    apply_buffer(&record_writer);
}

static void add_catalog(uint32_t slot, uint64_t hash, const char *name) {
    RecordsCatalog *cat = open_rec(records_kind_catalog);
    cat->catalog = slot;
    cat->catalog_hash = hash;
    cat->catalog_id = tail_of(name);
    commit_rec();
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsComponent *comp = open_rec(records_kind_component);
    comp->component = slot;
    comp->catalog = basic_slot;
    comp->type = RECORDS_NONE;
    comp->component_id = tail_of(name);
    comp->type_name = tail_of(type);
    commit_rec();
}

static void start_cart_scene(uint32_t width, uint32_t height, const char *root_type) {
    jui_engine_init(&engine);
    seq_num = 0;
    pointer_time = 1000000;
    add_catalog(basic_slot, 0, basic_id);
    add_catalog(pos_slot, pos_package()->catalog_hash, pos_id);
    (void)jui_engine_register(&engine, pos_package());
    RecordsSurfaceCreate *surface = open_rec(records_kind_surface_create);
    surface->catalog = basic_slot;
    surface->surface_id = tail_of("main");
    commit_rec();
    RecordsViewport *viewport = open_rec(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    commit_rec();
    add_basic(slot_root, "root", root_type);
}

static void set_kids(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *child = open_rec(records_kind_children);
    child->component = slot;
    child->key = RECORDS_NONE;
    child->template = RECORDS_NONE;
    child->count = count;
    child->key_name = tail_of("children");
    child->list = records_writer_tail(&record_writer, kids, count * (uint32_t)sizeof(uint32_t));
    commit_rec();
}

static void set_str(uint32_t slot, uint32_t key, const char *text) {
    RecordsProperty *prop = open_rec(records_kind_property);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_string;
    prop->text = tail_of(text);
    commit_rec();
}

static void set_prog(uint32_t slot, uint32_t key) {
    uint32_t len = records_program_finish(&program_writer, program, buffer_bytes);
    RecordsProperty *prop = open_rec(records_kind_property);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_program;
    prop->text = records_writer_tail(&record_writer, program, len);
    commit_rec();
}

static void set_data_num(const char *path, int32_t value) {
    RecordsDataWrite *write = open_rec(records_kind_data_write);
    write->value = records_value_number;
    write->path = tail_of(path);
    write->number = value;
    commit_rec();
}

static void add_cart(uint32_t slot, const char *name, const char *label, const char *price) {
    RecordsComponent *comp = open_rec(records_kind_component);
    comp->component = slot;
    comp->catalog = pos_slot;
    comp->type = pos_cart_kind;
    comp->component_id = tail_of(name);
    commit_rec();
    set_str(slot, pos_cart_label_slot, label);
    set_str(slot, pos_cart_price_slot, price);
}

static void bind_qty(uint32_t slot, const char *path, int32_t value) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    set_prog(slot, pos_cart_qty_slot);
    set_data_num(path, value);
}

static bool boxes_meet(const JuiDraw *one, const JuiDraw *two) {
    bool x_hit = sdk_left(one->point) < sdk_left(two->point) + sdk_width(two->size) && sdk_left(two->point) < sdk_left(one->point) + sdk_width(one->size);
    bool y_hit = sdk_top(one->point) < sdk_top(two->point) + sdk_height(two->size) && sdk_top(two->point) < sdk_top(one->point) + sdk_height(one->size);
    return x_hit && y_hit;
}

static uint32_t node_of_slot(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return UINT32_MAX;
}

static uint32_t find_buttons(uint32_t node, const JuiDraw **out) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        uint32_t box = draw->style & ((1U << sdk_variant_shift) - 1);
        if (draw->node == node && draw->kind == jui_draw_rect && box == sdk_box_button && found < halves) {
            out[found++] = draw;
        }
    }
    return found;
}

static bool draw_is(const JuiDraw *draw, const char *text) {
    JuiBytes bytes = jui_engine_draw_text(&engine, draw);
    uint32_t len = (uint32_t)strlen(text);
    return bytes.length == len && memcmp(bytes.bytes, text, len) == 0;
}

static const JuiDraw *find_text(uint32_t node, const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_text && draw_is(draw, text)) {
            return draw;
        }
    }
    return 0;
}

static void check_clear(ctest_t *test, uint32_t node, const JuiDraw **btns) {
    CHECK_EQ_U64(test, find_buttons(node, btns), halves);
    uint32_t bottom = sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && (draw->kind == jui_draw_text || draw->kind == jui_draw_rect)) {
            CHECK(test, sdk_top(draw->point) + sdk_height(draw->size) <= bottom);
            CHECK(test, draw->kind != jui_draw_text || (!boxes_meet(draw, btns[0]) && !boxes_meet(draw, btns[1])));
        }
    }
}

static void paint_single(uint32_t width, const char *label, const char *price, const char *note) {
    uint32_t kids[] = {slot_first};
    start_cart_scene(width, line_tall, "Column");
    add_cart(slot_first, "line", label, price);
    bind_qty(slot_first, "/qty", halves);
    if (note != 0) {
        set_str(slot_first, pos_cart_note_slot, note);
    }
    set_kids(slot_root, kids, 1);
    jui_engine_frame(&engine);
}

static void check_width(ctest_t *test, uint32_t width) {
    paint_single(width, "Draught beer", "1 190,00 €", 0);
    uint32_t node = node_of_slot(slot_first);
    const JuiDraw *btns[halves] = {0, 0};
    check_clear(test, node, btns);
    const JuiDraw *label = find_text(node, "Draught beer");
    const JuiDraw *price = find_text(node, "1 190,00 €");
    CHECK(test, label != 0 && price != 0);
    bool side = width >= 240;
    uint32_t plus_end = sdk_left(btns[1]->point) + sdk_width(btns[1]->size);
    CHECK(test, side ? sdk_left(label->point) >= plus_end : sdk_top(label->point) + sdk_height(label->size) <= sdk_top(btns[0]->point));
    CHECK(test, width == 144 ? sdk_top(price->point) >= sdk_top(btns[0]->point) + sdk_height(btns[0]->size) : (side || sdk_left(price->point) >= plus_end));
}

static void narrow_cart_line_clears_buttons(ctest_t *test) {
    const uint32_t widths[] = {144, 180, 200, 240};
    for (uint32_t i = 0; i < 4; i++) {
        check_width(test, widths[i]);
    }
}

static void click_at(SdkPoint point) {
    uint32_t phases[] = {records_pointer_down, records_pointer_up};
    for (uint32_t i = 0; i < halves; i++) {
        pointer_time += 20000;
        RecordsPointer *event = open_rec(records_kind_pointer);
        event->phase = phases[i];
        event->pos_x = (int32_t)sdk_left(point) * jui_pointer_unit;
        event->pos_y = (int32_t)sdk_top(point) * jui_pointer_unit;
        event->time = pointer_time;
        event->buttons = 1;
        commit_rec();
        jui_engine_frame(&engine);
    }
}

static void narrow_short_price_sits_beside_stepper(ctest_t *test) {
    paint_single(144, "Draught beer", "19,00", 0);
    uint32_t node = node_of_slot(slot_first);
    const JuiDraw *btns[halves] = {0, 0};
    check_clear(test, node, btns);
    const JuiDraw *label = find_text(node, "Draught beer");
    const JuiDraw *price = find_text(node, "19,00");
    CHECK(test, label != 0 && price != 0);
    CHECK(test, sdk_top(label->point) + sdk_height(label->size) <= sdk_top(btns[0]->point));
    CHECK(test, sdk_left(price->point) >= sdk_left(btns[1]->point) + sdk_width(btns[1]->size));
    uint32_t gap_y = sdk_top(btns[1]->point) + sdk_height(btns[1]->size) + halves;
    CHECK(test, gap_y < sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]));
    click_at(sdk_point(sdk_left(btns[1]->point) + sdk_width(btns[1]->size) / halves, gap_y));
    CHECK(test, find_text(node_of_slot(slot_first), "3") != 0);
}

static bool ends_with_ellipsis(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes bytes = jui_engine_draw_text(&engine, draw);
        bool match = draw->node == node && draw->kind == jui_draw_text && bytes.length >= 3;
        if (match && bytes.bytes[bytes.length - 3] == 0xE2 && bytes.bytes[bytes.length - 2] == 0x80 && bytes.bytes[bytes.length - 1] == 0xA6) { return true; }
    }
    return false;
}

static void narrow_note_and_long_name(ctest_t *test) {
    paint_single(144, "Draught beer", "1 190,00 €", "Cold glass");
    uint32_t node = node_of_slot(slot_first);
    const JuiDraw *btns[halves] = {0, 0};
    check_clear(test, node, btns);
    const JuiDraw *label = find_text(node, "Draught beer");
    const JuiDraw *note = find_text(node, "Cold glass");
    const JuiDraw *price = find_text(node, "1 190,00 €");
    CHECK(test, label != 0 && note != 0 && price != 0);
    CHECK(test, sdk_top(label->point) + sdk_height(label->size) <= sdk_top(note->point));
    CHECK(test, sdk_top(note->point) + sdk_height(note->size) <= sdk_top(btns[0]->point));
    CHECK(test, sdk_top(price->point) >= sdk_top(btns[0]->point) + sdk_height(btns[0]->size));
    paint_single(144, "A very long draught beer name indeed", "1 190,00 €", 0);
    node = node_of_slot(slot_first);
    check_clear(test, node, btns);
    CHECK(test, find_text(node, "1 190,00 €") != 0 && ends_with_ellipsis(node));
}

static void two_narrow_lines_and_press(ctest_t *test) {
    const JuiDraw *btns[halves] = {0, 0};
    uint32_t kids[] = {slot_first, slot_second};
    start_cart_scene(144, line_tall, "Column");
    add_cart(slot_first, "one", "Draught beer", "1 190,00 €");
    add_cart(slot_second, "two", "Draught beer", "1 190,00 €");
    bind_qty(slot_first, "/a", halves);
    bind_qty(slot_second, "/b", halves);
    set_kids(slot_root, kids, halves);
    jui_engine_frame(&engine);
    uint32_t one = node_of_slot(slot_first);
    uint32_t two = node_of_slot(slot_second);
    CHECK(test, sdk_top(engine.frame.point[two]) >= sdk_top(engine.frame.point[one]) + sdk_height(engine.frame.size[one]));
    check_clear(test, one, btns);
    CHECK_EQ_U64(test, find_buttons(two, btns), halves);
    click_at(sdk_point(sdk_left(btns[1]->point) + sdk_width(btns[1]->size) / halves, sdk_top(btns[1]->point) + sdk_height(btns[1]->size) / halves));
    CHECK(test, find_text(one, "2") != 0 && find_text(two, "3") != 0);
}

static void weighted_row_cart_line_fits(ctest_t *test) {
    uint32_t root_kids[] = {slot_row};
    uint32_t row_kids[] = {slot_first, slot_text};
    start_cart_scene(line_tall, line_tall, "Column");
    add_basic(slot_row, "row", "Row");
    add_cart(slot_first, "line", "Draught beer", "1 190,00 €");
    bind_qty(slot_first, "/qty", halves);
    RecordsProperty *weight = open_rec(records_kind_property);
    weight->component = slot_first;
    weight->key = sdk_slot_weight;
    weight->value = records_value_number;
    weight->number = 1;
    commit_rec();
    add_basic(slot_text, "note", "Text");
    set_str(slot_text, 0, "Table twelve summary for the terrace");
    set_kids(slot_row, row_kids, halves);
    set_kids(slot_root, root_kids, 1);
    jui_engine_frame(&engine);
    uint32_t node = node_of_slot(slot_first);
    const JuiDraw *btns[halves] = {0, 0};
    check_clear(test, node, btns);
    CHECK(test, sdk_height(engine.frame.size[node]) < line_tall);
}

static void click_ys(ctest_t *test, uint32_t left, const uint32_t *rows, uint32_t count) {
    static const char *const digits[] = {"3", "4", "5", "6"};
    for (uint32_t i = 0; i < count; i++) {
        click_at(sdk_point(left, rows[i]));
        CHECK(test, find_text(node_of_slot(slot_first), digits[i]) != 0);
    }
}

static void wide_line_column_presses(ctest_t *test) {
    static const uint32_t plain[] = {3, 24, 44};
    static const uint32_t noted[] = {3, 24, 46, 54};
    static const uint32_t touched[] = {3, 30, 60};
    paint_single(400, "Beer", "5,00", 0);
    click_ys(test, 80, plain, 3);
    paint_single(400, "Beer", "5,00", "Cold glass");
    click_ys(test, 80, noted, 4);
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    paint_single(400, "Beer", "5,00", 0);
    click_ys(test, 120, touched, 3);
    CHECK(test, jui_host_theme_restore(&saved));
}

CTEST_SUITE("pos",
            { "narrow_cart_line_clears_buttons", narrow_cart_line_clears_buttons },
            { "narrow_short_price_sits_beside_stepper", narrow_short_price_sits_beside_stepper },
            { "wide_line_column_presses", wide_line_column_presses },
            { "narrow_note_and_long_name", narrow_note_and_long_name },
            { "two_narrow_lines_and_press", two_narrow_lines_and_press },
            { "weighted_row_cart_line_fits", weighted_row_cart_line_fits },
            { "product_tile_signs_map_to_the_icon_font", product_tile_signs_map_to_the_icon_font },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_pos_to_its_catalog", the_core_binds_pos_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "digits_append_up_to_the_limit", digits_append_up_to_the_limit },
            { "double_zero_and_delete", double_zero_and_delete },
            { "grids_round_rows_up", grids_round_rows_up })
