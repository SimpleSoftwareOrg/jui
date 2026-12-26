#include "ctest/ctest.h"
#include "packages/nav/nav.h"
#include "packages/nav/src/catalog.h"
#include "packages/shared/tests/scene.h"

#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    nav_slot = 1,
    basic_slot = 0,
    nav_components = 7,
    buffer_bytes = 512,
    icon_warning_index = 58,
    icon_error_index = 14,
    error_pill = sdk_box_button_primary | sdk_variant_error << sdk_variant_shift,
    warning_badge_style = sdk_style_badge | sdk_tone_warning << sdk_text_tone_shift,
    error_badge_style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift
};

static const char nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program_bytes[buffer_bytes];
static RecordsWriter test_writer;
static RecordsProgramWriter program_writer;
static uint32_t test_seq;
static uint32_t test_refused;
static char id_text[16];

static const char *node_name(uint32_t component) {
    if (component == 0) {
        return "root";
    }
    (void)snprintf(id_text, sizeof id_text, "c%u", component);
    return id_text;
}

static RecordsSpan span_of(const char *text) {
    return records_writer_tail(&test_writer, text, (uint32_t)strlen(text));
}

static void end_record(void) {
    JuiBytes bytes = {buffer, records_writer_finish(&test_writer)};
    test_refused += jui_engine_apply(&engine, bytes) != jui_apply_ok ? 1 : 0;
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

static void setup_tree(uint32_t width, uint32_t height) {
    jui_engine_init(&engine);
    test_seq = 0;
    test_refused = 0;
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
    (void)jui_engine_register(&engine, nav_package());
}

static void add_basic(uint32_t component, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = component;
    record->catalog = basic_slot;
    record->type = RECORDS_NONE;
    record->component_id = span_of(node_name(component));
    record->type_name = span_of(type);
    end_record();
}

static void add_nav(uint32_t component, uint32_t kind) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = component;
    record->catalog = nav_slot;
    record->type = kind;
    record->component_id = span_of(node_name(component));
    end_record();
}

static void set_children(uint32_t parent, const uint32_t *kids, uint32_t count) {
    RecordsChildren *record = open_record(records_kind_children);
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = span_of("children");
    record->list = records_writer_tail(&test_writer, kids, count * (uint32_t)sizeof(uint32_t));
    end_record();
}

static void set_text(uint32_t component, uint32_t slot, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_string;
    record->text = span_of(text);
    end_record();
}

static void set_named_text(uint32_t component, const char *name, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = span_of(name);
    record->text = span_of(text);
    end_record();
}

static void set_num(uint32_t component, uint32_t slot, double value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_number;
    record->number = value;
    end_record();
}

static void set_flag(uint32_t component, uint32_t slot, bool value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    end_record();
}

static void set_bound(uint32_t component, uint32_t slot, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program_bytes, buffer_bytes);
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = slot;
    record->value = records_value_program;
    record->text = records_writer_tail(&test_writer, program_bytes, length);
    end_record();
}

static void put_data(const char *path, const char *text) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_string;
    record->path = span_of(path);
    record->text = span_of(text);
    end_record();
}

static void set_viewport(uint32_t width, uint32_t height) {
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    end_record();
}

static void add_item(uint32_t component, const char *label, const char *route, uint32_t icon) {
    add_nav(component, nav_nav_item);
    set_text(component, nav_nav_item_label, label);
    set_text(component, nav_nav_item_route, route);
    set_num(component, nav_nav_item_icon, icon);
}

static uint32_t node_for(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return 0;
}

static bool draw_is_text(const JuiDraw *draw, const char *text) {
    JuiBytes bytes = jui_engine_draw_text(&engine, draw);
    return draw->kind == jui_draw_text && bytes.length == strlen(text) && memcmp(bytes.bytes, text, bytes.length) == 0;
}

static const JuiDraw *find_text(uint32_t node, const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw_is_text(draw, text)) {
            return draw;
        }
    }
    return 0;
}

static uint32_t words_end(uint32_t node, const JuiDraw *other) {
    uint32_t end = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw != other && draw->node == node && draw->kind == jui_draw_text) {
            end = sdk_left(draw->point) + sdk_width(draw->size) > end ? sdk_left(draw->point) + sdk_width(draw->size) : end;
        }
    }
    return end;
}

static const JuiDraw *find_rect(uint32_t node, uint32_t box) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_rect && (draw->style & sdk_pack_mask) == box) {
            return draw;
        }
    }
    return 0;
}

static const JuiDraw *find_icon(uint32_t node, uint32_t icon) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_icon && (draw->style >> sdk_pack_shift) == icon) {
            return draw;
        }
    }
    return 0;
}

static bool description_is(uint32_t node, const char *wanted) {
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        const JuiDescription *entry = &engine.frame.descriptions[i];
        if (entry->node != node) {
            continue;
        }
        JuiBytes bytes = {engine.frame.text + entry->offset, entry->length};
        return bytes.length == strlen(wanted) && memcmp(bytes.bytes, wanted, bytes.length) == 0;
    }
    return wanted == 0;
}

static bool has_a11y_flag(uint32_t node, uint32_t flag) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return (engine.frame.a11y[i].flags & flag) != 0;
        }
    }
    return false;
}

static uint32_t drawer_scene(uint32_t height, bool dense) {
    uint32_t root[] = {1};
    setup_tree(400, height);
    add_basic(0, "Row");
    set_children(0, root, 1);
    add_nav(1, nav_drawer);
    set_num(1, nav_drawer_variant, nav_drawer_variant_permanent);
    set_text(1, nav_drawer_route, "a");
    if (dense) {
        set_flag(1, nav_drawer_dense, true);
    }
    return 1;
}

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = nav_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, nav_id, (uint32_t)strlen(nav_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = nav_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, nav_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_nav_to_its_catalog(ctest_t *test) {
    announce(nav_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, nav_package()), jui_package_ok);
    CHECK(test, engine.packages[nav_slot] == nav_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(nav_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, nav_package()), jui_package_catalog);
    CHECK(test, engine.packages[nav_slot] == 0);
}

static bool host_said(uint32_t how, const char *route) {
    JuiRouteChange change;
    return scene_route_changed(&change) && change.how == how && change.text.length == strlen(route) &&
           memcmp(change.text.bytes, route, change.text.length) == 0;
}

static void only_a_deeper_route_is_a_new_step_of_the_host(ctest_t *test) {
    static const char *const below[] = {"home", "orders"};
    JuiRouteChange change;
    scene_open(nav_package(), nav_nav_host);
    scene_bound(nav_nav_host_route, "/nav/route");
    scene_data_text("/nav/route", "home");
    CHECK(test, host_said(sdk_route_replace, "home"));
    scene_data_texts("/nav/stack", below, 1);
    scene_data_text("/nav/route", "orders");
    CHECK(test, host_said(sdk_route_push, "orders"));
    CHECK(test, !scene_route_changed(&change));
    scene_data_text("/nav/route", "stock");
    CHECK(test, host_said(sdk_route_replace, "stock"));
    scene_data_texts("/nav/stack", below, 2);
    scene_data_text("/nav/route", "staff");
    CHECK(test, host_said(sdk_route_push, "staff"));
    scene_data_texts("/nav/stack", below, 1);
    scene_data_text("/nav/route", "orders");
    CHECK(test, host_said(sdk_route_replace, "orders"));
}

static void a_warning_count_is_not_red(ctest_t *test) {
    uint32_t kids[] = {2};
    (void)drawer_scene(400, false);
    set_children(1, kids, 1);
    add_item(2, "For you", "b", 26);
    set_text(2, nav_nav_item_badge, "3");
    set_bound(2, nav_nav_item_mark, "/mark");
    put_data("/mark", "warning");
    jui_engine_frame(&engine);
    uint32_t node = node_for(2);
    const JuiDraw *badge = find_text(node, "3");
    uint32_t edge = sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) - jui_host_token(sdk_token_control_padding);
    CHECK_EQ_U64(test, test_refused, 0);
    CHECK(test, find_rect(node, error_pill) == 0);
    CHECK(test, badge != 0 && (badge->style & sdk_pack_mask) == warning_badge_style);
    CHECK(test, badge != 0 && sdk_left(badge->point) + sdk_width(badge->size) == edge);
    CHECK(test, description_is(node, "3, needs you"));
    put_data("/mark", "none");
    jui_engine_frame(&engine);
    node = node_for(2);
    CHECK(test, find_rect(node, error_pill) != 0);
    CHECK(test, description_is(node, "3"));
}

static void check_mark_icon(ctest_t *test, uint32_t slot, uint32_t icon, uint32_t tone) {
    uint32_t node = node_for(slot);
    const JuiDraw *found = find_icon(node, icon);
    CHECK(test, found != 0 && (found->style & sdk_text_tones) == tone << sdk_text_tone_shift);
}

static void a_mark_without_a_number_is_a_sign(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4};
    (void)drawer_scene(400, false);
    set_children(1, kids, 3);
    add_item(2, "Warn", "b", 26);
    set_num(2, nav_nav_item_mark, nav_nav_item_mark_warning);
    add_item(3, "Broken", "c", 26);
    set_num(3, nav_nav_item_mark, nav_nav_item_mark_error);
    add_item(4, "Both", "d", 26);
    set_num(4, nav_nav_item_mark, nav_nav_item_mark_error);
    set_text(4, nav_nav_item_badge, "2");
    jui_engine_frame(&engine);
    check_mark_icon(test, 2, icon_warning_index, sdk_tone_warning);
    CHECK(test, description_is(node_for(2), "needs you"));
    check_mark_icon(test, 3, icon_error_index, sdk_tone_error);
    CHECK(test, description_is(node_for(3), "trouble"));
    const JuiDraw *both = find_icon(node_for(4), icon_error_index);
    const JuiDraw *pill = find_rect(node_for(4), error_pill);
    CHECK(test, both != 0 && pill != 0 && sdk_left(both->point) + sdk_width(both->size) < sdk_left(pill->point));
    CHECK(test, description_is(node_for(4), "2, trouble"));
}

static void an_unknown_mark_draws_the_plain_entry(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)drawer_scene(400, false);
    set_children(1, kids, 2);
    add_item(2, "Odd", "b", 26);
    set_bound(2, nav_nav_item_mark, "/mark");
    add_item(3, "Four", "c", 26);
    set_num(3, nav_nav_item_mark, 99);
    set_text(3, nav_nav_item_badge, "4");
    put_data("/mark", "urgent");
    jui_engine_frame(&engine);
    CHECK(test, find_icon(node_for(2), icon_warning_index) == 0 && find_icon(node_for(2), icon_error_index) == 0);
    CHECK(test, find_rect(node_for(2), error_pill) == 0 && description_is(node_for(2), 0));
    CHECK(test, find_rect(node_for(3), error_pill) != 0 && description_is(node_for(3), "4"));
}

static void a_long_label_ends_before_the_mark(ctest_t *test) {
    uint32_t kids[] = {2, 3};
    (void)drawer_scene(400, false);
    set_children(1, kids, 2);
    add_item(2, "A label that is much longer than any drawer is wide, whatever its letters are", "b", 26);
    set_num(2, nav_nav_item_mark, 2);
    set_text(2, nav_nav_item_badge, "3");
    add_item(3, "A label that is much longer than any drawer is wide, whatever its letters are", "c", 26);
    set_num(3, nav_nav_item_mark, 2);
    jui_engine_frame(&engine);
    const JuiDraw *count = find_text(node_for(2), "3");
    const JuiDraw *sign = find_icon(node_for(3), icon_warning_index);
    CHECK(test, count != 0 && sign != 0);
    if (count != 0 && sign != 0) {
        CHECK(test, words_end(node_for(2), count) < sdk_left(count->point));
        CHECK(test, words_end(node_for(3), sign) < sdk_left(sign->point));
    }
}

static void check_dense_for(ctest_t *test, uint32_t density) {
    uint32_t kids[] = {2, 3, 4, 5};
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density));
    (void)drawer_scene(500, true);
    set_children(1, kids, 4);
    add_item(2, "One", "a", 21);
    add_item(3, "Two", "b", 21);
    add_basic(4, "Text");
    set_named_text(4, "text", "Office");
    add_item(5, "Team", "c", 21);
    jui_engine_frame(&engine);
    uint32_t height = jui_host_token(sdk_token_control_height);
    uint32_t gap = jui_host_token(sdk_token_gap);
    uint32_t one = node_for(2);
    uint32_t two = node_for(3);
    uint32_t office = node_for(4);
    uint32_t team = node_for(5);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[one]), height);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[two]), height);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[two]) - (sdk_top(engine.frame.point[one]) + height), gap / 2);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[office]) - (sdk_top(engine.frame.point[two]) + height), gap);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[team]) - (sdk_top(engine.frame.point[office]) + sdk_height(engine.frame.size[office])), gap / 2);
    const JuiDraw *mark_rect = find_rect(one, sdk_box_mark);
    CHECK(test, mark_rect != 0 && sdk_height(mark_rect->size) == height);
}

static void dense_entries_are_one_control_high(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    check_dense_for(test, JUI_THEME_DENSITY_COMFORTABLE);
    check_dense_for(test, JUI_THEME_DENSITY_TOUCH);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void the_foot_stands_at_the_end_and_follows_when_it_is_low(ctest_t *test) {
    uint32_t kids[] = {2, 3, 4, 5};
    (void)drawer_scene(500, true);
    set_children(1, kids, 4);
    add_item(2, "First", "a", 21);
    add_item(3, "Vera", "v", 34);
    set_flag(3, nav_nav_item_foot, true);
    add_item(4, "Second", "b", 21);
    add_item(5, "Add", "add", 2);
    set_flag(5, nav_nav_item_foot, true);
    jui_engine_frame(&engine);
    uint32_t pad = jui_host_token(sdk_token_padding);
    uint32_t gap = jui_host_token(sdk_token_gap);
    CHECK(test, sdk_top(engine.frame.point[node_for(2)]) < sdk_top(engine.frame.point[node_for(4)]));
    CHECK(test, sdk_top(engine.frame.point[node_for(4)]) + sdk_height(engine.frame.size[node_for(4)]) + gap < sdk_top(engine.frame.point[node_for(3)]));
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[node_for(5)]) + sdk_height(engine.frame.size[node_for(5)]), 500 - pad);
    CHECK(test, has_a11y_flag(node_for(1), sdk_a11y_drawn_order));
    set_viewport(400, 120);
    jui_engine_frame(&engine);
    uint32_t second_end = sdk_top(engine.frame.point[node_for(4)]) + sdk_height(engine.frame.size[node_for(4)]);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[node_for(3)]), second_end + gap / 2);
}

static void a_badge_from_before_is_drawn_as_before(ctest_t *test) {
    uint32_t root[] = {1};
    uint32_t kids[] = {2};
    setup_tree(400, 200);
    add_basic(0, "Column");
    set_children(0, root, 1);
    add_nav(1, nav_nav_bar);
    set_children(1, kids, 1);
    add_item(2, "Inbox", "inbox", 26);
    set_text(2, nav_nav_item_badge, "3");
    jui_engine_frame(&engine);
    uint32_t node = node_for(2);
    const JuiDraw *pill = find_rect(node, error_pill);
    const JuiDraw *digits = find_text(node, "3");
    CHECK_EQ_U64(test, test_refused, 0);
    CHECK(test, pill != 0 && digits != 0);
    CHECK(test, digits != 0 && (digits->style & sdk_pack_mask) == error_badge_style);
    CHECK(test, description_is(node, "3"));
}

CTEST_SUITE("nav",
            { "only_a_deeper_route_is_a_new_step_of_the_host", only_a_deeper_route_is_a_new_step_of_the_host },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_nav_to_its_catalog", the_core_binds_nav_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "a_warning_count_is_not_red", a_warning_count_is_not_red },
            { "a_mark_without_a_number_is_a_sign", a_mark_without_a_number_is_a_sign },
            { "an_unknown_mark_draws_the_plain_entry", an_unknown_mark_draws_the_plain_entry },
            { "a_long_label_ends_before_the_mark", a_long_label_ends_before_the_mark },
            { "dense_entries_are_one_control_high", dense_entries_are_one_control_high },
            { "the_foot_stands_at_the_end_and_follows_when_it_is_low", the_foot_stands_at_the_end_and_follows_when_it_is_low },
            { "a_badge_from_before_is_drawn_as_before", a_badge_from_before_is_drawn_as_before })
