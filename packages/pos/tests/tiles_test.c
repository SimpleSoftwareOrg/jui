#include "ctest/ctest.h"
#include "packages/pos/pos.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/records.h"
#include "theme/theme.h"

enum {
    basic_slot = 0,
    pos_slot = 1,
    pos_grid_kind = 1,
    pos_tile_kind = 2,
    tile_label = 0,
    tile_price = 1,
    tile_icon = 2,
    tile_badge = 3,
    tile_disabled = 4,
    grid_columns = 0,
    icon_add = 1,
    slot_root = 0,
    slot_grid = 1,
    slot_first = 2,
    slot_second = 3,
    slot_third = 4,
    buffer_bytes = 512,
    view_width = 390,
    view_height = 400,
    scale_normal = 100,
    halves = 2,
    ellipsis_len = 3,
    ellipsis_b0 = 0xE2,
    ellipsis_b1 = 0x80,
    ellipsis_b2 = 0xA6
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char pos_id[] = "io.github.simplesoftwareorg.jui.pos.v1";

static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsWriter writer;
static uint32_t seq_num;

static void *open_rec(uint32_t kind) {
    seq_num++;
    records_writer_open(&writer, buffer, buffer_bytes, seq_num);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan tail_of(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void commit_rec(void) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void set_str(uint32_t slot, uint32_t key, const char *text) {
    RecordsProperty *prop = open_rec(records_kind_property);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_string;
    prop->text = tail_of(text);
    commit_rec();
}

static void set_num(uint32_t slot, uint32_t key, int32_t value) {
    RecordsProperty *prop = open_rec(records_kind_property);
    prop->component = slot;
    prop->key = key;
    prop->value = records_value_number;
    prop->number = value;
    commit_rec();
}

static void add_catalog(uint32_t slot, uint64_t hash, const char *name) {
    RecordsCatalog *cat = open_rec(records_kind_catalog);
    cat->catalog = slot;
    cat->catalog_hash = hash;
    cat->catalog_id = tail_of(name);
    commit_rec();
}

static void add_pos(uint32_t slot, const char *name, uint32_t kind) {
    RecordsComponent *comp = open_rec(records_kind_component);
    comp->component = slot;
    comp->catalog = pos_slot;
    comp->type = kind;
    comp->component_id = tail_of(name);
    commit_rec();
}

static void set_kids(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *child = open_rec(records_kind_children);
    child->component = slot;
    child->key = RECORDS_NONE;
    child->template = RECORDS_NONE;
    child->count = count;
    child->key_name = tail_of("children");
    child->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof(uint32_t));
    commit_rec();
}

static void add_tile(uint32_t slot, const char *name, const char *label, const char *price) {
    add_pos(slot, name, pos_tile_kind);
    set_str(slot, tile_label, label);
    set_str(slot, tile_price, price);
}

static void add_root(void) {
    RecordsComponent *root = open_rec(records_kind_component);
    root->component = slot_root;
    root->catalog = basic_slot;
    root->type = RECORDS_NONE;
    root->component_id = tail_of("root");
    root->type_name = tail_of("Column");
    commit_rec();
}

static void start_session(void) {
    jui_engine_init(&engine);
    seq_num = 0;
    add_catalog(basic_slot, 0, basic_id);
    add_catalog(pos_slot, pos_package()->catalog_hash, pos_id);
    (void)jui_engine_register(&engine, pos_package());
}

static void start_grid_at(uint32_t width) {
    uint32_t root_kids[] = {slot_grid};
    uint32_t grid_kids[] = {slot_first, slot_second, slot_third};
    start_session();
    RecordsSurfaceCreate *surface = open_rec(records_kind_surface_create);
    surface->catalog = basic_slot;
    surface->surface_id = tail_of("main");
    commit_rec();
    RecordsViewport *viewport = open_rec(records_kind_viewport);
    viewport->width = width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    commit_rec();
    add_root();
    add_pos(slot_grid, "grid", pos_grid_kind);
    set_num(slot_grid, grid_columns, 3);
    add_tile(slot_first, "first", "Gin", "8,50");
    add_tile(slot_second, "second", "Beer", "8,50");
    add_tile(slot_third, "third", "Tea", "3,00");
    set_kids(slot_grid, grid_kids, 3);
    set_kids(slot_root, root_kids, 1);
    jui_engine_frame(&engine);
}

static void start_grid(void) {
    start_grid_at(view_width);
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

static const JuiDraw *nth_text(uint32_t node, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_text) {
            if (seen == index) {
                return draw;
            }
            seen++;
        }
    }
    return 0;
}

static const JuiDraw *box_of(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        uint32_t box = draw->style & ((1U << sdk_variant_shift) - 1);
        if (draw->node == node && draw->kind == jui_draw_rect && box == sdk_box_button) {
            return draw;
        }
    }
    return 0;
}

static bool draw_is(const JuiDraw *draw, const char *text) {
    JuiBytes bytes = jui_engine_draw_text(&engine, draw);
    uint32_t len = (uint32_t)strlen(text);
    return draw != 0 && bytes.length == len && memcmp(bytes.bytes, text, len) == 0;
}

static bool draw_cut(const JuiDraw *draw) {
    JuiBytes bytes = jui_engine_draw_text(&engine, draw);
    if (draw == 0 || bytes.length < ellipsis_len) {
        return false;
    }
    const uint8_t *tail = bytes.bytes + bytes.length - ellipsis_len;
    return tail[0] == ellipsis_b0 && tail[1] == ellipsis_b1 && tail[2] == ellipsis_b2;
}

static bool rects_meet(const JuiDraw *one, const JuiDraw *two) {
    bool hit_x = sdk_left(one->point) < sdk_left(two->point) + sdk_width(two->size) && sdk_left(two->point) < sdk_left(one->point) + sdk_width(one->size);
    bool hit_y = sdk_top(one->point) < sdk_top(two->point) + sdk_height(two->size) && sdk_top(two->point) < sdk_top(one->point) + sdk_height(one->size);
    return hit_x && hit_y;
}

static void check_a11y_name(ctest_t *test, uint32_t node, const char *expected) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            uint32_t len = (uint32_t)strlen(expected);
            CHECK_EQ_U64(test, engine.frame.a11y[i].text_length, len);
            CHECK(test, memcmp(engine.frame.text + engine.frame.a11y[i].text_offset, expected, len) == 0);
            return;
        }
    }
    CHECK(test, false);
}

static void update_long_names_draw_whole_on_two_lines(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale_normal));
    start_grid();
    set_str(slot_first, tile_label, "Gin and tonic large");
    set_str(slot_second, tile_label, "Gin and tonic small");
    jui_engine_frame(&engine);
    uint32_t one = node_of_slot(slot_first);
    uint32_t two = node_of_slot(slot_second);
    uint32_t three = node_of_slot(slot_third);
    const JuiDraw *large = nth_text(one, 0);
    const JuiDraw *small = nth_text(two, 0);
    const JuiDraw *short_lbl = nth_text(three, 0);
    uint32_t line = sdk_height(short_lbl->size);
    CHECK(test, draw_is(large, "Gin and tonic large") && draw_is(small, "Gin and tonic small"));
    CHECK_EQ_U64(test, sdk_height(large->size), line * halves);
    CHECK_EQ_U64(test, sdk_height(small->size), line * halves);
    CHECK_EQ_U64(test, sdk_top(large->point), sdk_top(short_lbl->point) - line);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[one]), sdk_height(engine.frame.size[three]));
    CHECK_EQ_U64(test, sdk_top(nth_text(one, 1)->point), sdk_top(nth_text(three, 1)->point));
    check_a11y_name(test, one, "Gin and tonic large, 8,50");
    CHECK(test, jui_host_theme_restore(&saved));
}

static void orange_juice_draws_whole_when_narrow(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale_normal));
    start_grid_at(320);
    set_str(slot_first, tile_label, "Orange juice");
    jui_engine_frame(&engine);
    const JuiDraw *label = nth_text(node_of_slot(slot_first), 0);
    uint32_t line = sdk_height(nth_text(node_of_slot(slot_third), 0)->size);
    CHECK(test, draw_is(label, "Orange juice"));
    CHECK_EQ_U64(test, sdk_height(label->size), line * halves);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void check_one_line_cut(ctest_t *test, uint32_t slot, uint32_t line) {
    const JuiDraw *draw = nth_text(node_of_slot(slot), 0);
    CHECK(test, draw_cut(draw));
    CHECK_EQ_U64(test, sdk_height(draw->size), line);
}

static void icon_long_word_and_three_lines_stay_one_line(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale_normal));
    start_grid();
    set_str(slot_first, tile_label, "Gin and tonic large");
    set_num(slot_first, tile_icon, icon_add);
    set_str(slot_second, tile_label, "Espressomacchiato");
    set_str(slot_third, tile_label, "Gin and tonic large with lime and ice");
    jui_engine_frame(&engine);
    uint32_t line = sdk_height(nth_text(node_of_slot(slot_first), 0)->size);
    check_one_line_cut(test, slot_first, line);
    check_one_line_cut(test, slot_second, line);
    check_one_line_cut(test, slot_third, line);
    set_num(slot_first, tile_icon, 0);
    set_str(slot_first, tile_label, "Espressomacchiato x");
    jui_engine_frame(&engine);
    check_one_line_cut(test, slot_first, line);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void check_badge_clear(ctest_t *test, bool expect_whole) {
    jui_engine_frame(&engine);
    uint32_t node = node_of_slot(slot_first);
    const JuiDraw *label = nth_text(node, 0);
    const JuiDraw *badge = nth_text(node, 2);
    CHECK(test, !rects_meet(label, badge));
    CHECK(test, expect_whole ? draw_is(label, "Gin and tonic large") : draw_cut(label));
}

static void badge_never_overlaps_two_line_label(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale_normal));
    start_grid();
    set_str(slot_first, tile_label, "Gin and tonic large");
    set_str(slot_first, tile_badge, "2");
    check_badge_clear(test, true);
    set_str(slot_first, tile_badge, "1234567890123456");
    check_badge_clear(test, false);
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    set_str(slot_first, tile_badge, "2");
    check_badge_clear(test, true);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void disabled_tile_keeps_placeholder_style(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale_normal));
    start_grid();
    set_str(slot_first, tile_label, "Gin and tonic large");
    set_num(slot_first, tile_disabled, 1);
    jui_engine_frame(&engine);
    uint32_t node = node_of_slot(slot_first);
    const JuiDraw *label = nth_text(node, 0);
    const JuiDraw *box = box_of(node);
    CHECK(test, draw_is(label, "Gin and tonic large"));
    CHECK_EQ_U64(test, label->style & sdk_pack_mask, sdk_style_placeholder);
    CHECK(test, box != 0 && (box->style & (sdk_variant_disabled << sdk_variant_shift)) != 0);
    CHECK(test, jui_host_theme_restore(&saved));
}

CTEST_SUITE("pos_tiles",
            { "update_long_names_draw_whole_on_two_lines", update_long_names_draw_whole_on_two_lines },
            { "orange_juice_draws_whole_when_narrow", orange_juice_draws_whole_when_narrow },
            { "icon_long_word_and_three_lines_stay_one_line", icon_long_word_and_three_lines_stay_one_line },
            { "badge_never_overlaps_two_line_label", badge_never_overlaps_two_line_label },
            { "disabled_tile_keeps_placeholder_style", disabled_tile_keeps_placeholder_style })
