#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_chart,
    slot_pages,
    slot_one,
    slot_two,
    chart_catalog = 1,
    pages_width = 200,
    pages_height = 100,
    chart_hash = 0x1234abcd,
    chart_width = 120,
    chart_height = 40,
    key_tab = records_key_named_base + records_named_tab
};

static JuiEngine engine;
static uint32_t painted;

static SdkSize chart_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(chart_width, chart_height) : 0;
}

static void chart_paint(SdkNode node, SdkPoint point, SdkSize size) {
    painted += node != sdk_node_none ? 1 : 0;
    sdk_rect(point, size, sdk_box_card);
}

static uint32_t constrained;
static uint32_t events;
static uint32_t hidden_child = 1;
static bool drop_to_hidden;

static void pages_constrain(SdkNode node, SdkSize max) {
    constrained += max > 0 ? 1 : 0;
    sdk_hide(sdk_child(node, hidden_child));
}

static SdkSize pages_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(pages_width, pages_height) : 0;
}

static void pages_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, sdk_child_size(sdk_child(node, 0)));
    sdk_place(sdk_child(node, 1), point, sdk_child_size(sdk_child(node, 1)));
    sdk_focus(node, point, size);
}

static uint32_t pages_event(SdkNode node, uint32_t kind, uint32_t argument) {
    events += node != sdk_node_none && kind == sdk_event_press ? 1 + 0 * argument : 0;
    if (drop_to_hidden && kind == sdk_event_press) {
        sdk_focus_move(sdk_child(node, hidden_child));
    }
    return 1;
}

static const SdkComponent chart_components[] = {{0, chart_measure, chart_paint, 0, 0}, {pages_constrain, pages_measure, pages_paint, pages_event, 0}};
enum {
    text_navigate,
    text_back,
    text_route,
    text_stack,
    text_replace,
    text_target,
    text_count
};

static const char *const chart_texts[] = {"navigate", "back", "/nav/route", "/nav/stack", "replace", "route"};

static uint32_t navigate(SdkNode node) {
    uint32_t route = sdk_model(text_route);
    if (sdk_number(node, sdk_argument(text_replace)) == 0) {
        sdk_list_push(node, sdk_model(text_stack), route);
    }
    sdk_write_text(node, route, sdk_argument(text_target));
    return 1;
}

static uint32_t back(SdkNode node) {
    return sdk_list_pop(node, sdk_model(text_stack), sdk_model(text_route));
}

static const SdkFunction chart_functions[] = {{text_navigate, navigate}, {text_back, back}};
static const SdkFunction nameless[] = {{text_count, back}};
static const SdkPackage chart = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash, .component_count = 2, .components = chart_components,
                                 .function_count = 2, .functions = chart_functions, .text_count = text_count, .texts = chart_texts};
static const SdkPackage wrong_abi = {.abi_hash = sdk_abi_hash + 1, .catalog_hash = chart_hash, .component_count = 1, .components = chart_components};
static const SdkPackage wrong_catalog = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash + 1, .component_count = 1, .components = chart_components};
static const SdkPackage empty = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash, .component_count = 0, .components = chart_components};
static const SdkPackage unnamed = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash, .component_count = 1, .components = chart_components,
                                   .function_count = 1, .functions = nameless, .text_count = text_count, .texts = chart_texts};
static const SdkPackage functions_only = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash, .function_count = 2, .functions = chart_functions,
                                         .text_count = text_count, .texts = chart_texts};
static const SdkComponent unmeasured_components[] = {{0, chart_measure, chart_paint, 0, 0}, {0, 0, chart_paint, 0, 0}};
static const SdkComponent unpainted_components[] = {{0, chart_measure, chart_paint, 0, 0}, {0, chart_measure, 0, 0, 0}};
static const SdkPackage unmeasured = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash, .component_count = 2, .components = unmeasured_components};
static const SdkPackage unpainted = {.abi_hash = sdk_abi_hash, .catalog_hash = chart_hash, .component_count = 2, .components = unpainted_components};
static const char chart_id[] = "https://example.org/chart.json";

static void screen(void) {
    static const uint32_t root[] = {slot_chart};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, chart_catalog, chart_id, chart_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_chart, chart_catalog, 0);
    painted = 0;
}

static void a_named_catalog_is_requested_once(ctest_t *test) {
    screen();
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, jui_engine_wanted_catalog(&engine, &name), chart_catalog);
    CHECK(test, kit_text_is(name, chart_id));
    CHECK_EQ_U64(test, jui_engine_wanted_catalog(&engine, &name), RECORDS_NONE);
}

static void unloaded_components_draw_placeholders(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, painted, 0);
    CHECK(test, engine.frame.draw_count > 0);
}

static void a_hinted_placeholder_keeps_the_package_box(ctest_t *test) {
    static const uint16_t pairs[] = {0, chart_height};
    screen();
    KitHints hints = {chart_hash, pairs, 1};
    CHECK_EQ_U64(test, kit_hinted_catalog(&engine, chart_catalog, chart_id, hints), jui_apply_ok);
    jui_engine_frame(&engine);
    uint32_t node = kit_node_of(&engine, slot_chart);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[node]), chart_height);
    CHECK_EQ_U64(test, engine.size_hints.count, 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, painted, 1);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[kit_node_of(&engine, slot_chart)]), chart_height);
}

static void wrong_packages_are_refused(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, 0), jui_package_bounds);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &wrong_abi), jui_package_abi);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &wrong_catalog), jui_package_catalog);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &empty), jui_package_shape);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &unnamed), jui_package_shape);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, painted, 0);
}

static void a_package_without_measure_or_paint_never_binds(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &unmeasured), jui_package_shape);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &unpainted), jui_package_shape);
    CHECK(test, engine.packages[chart_catalog] == 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, painted, 0);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &unmeasured), jui_package_shape);
    CHECK(test, engine.packages[chart_catalog] == &chart);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, painted, 1);
}

static void a_registered_package_measures_and_paints(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    CHECK(test, engine.packages[chart_catalog] == &chart);
    CHECK(test, engine.packages[0] == 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, painted, 1);
}

static bool drawn(const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && kit_text_is(jui_engine_draw_text(&engine, draw), text)) {
            return true;
        }
    }
    return false;
}

static void packages_constrain_hide_and_take_events(ctest_t *test) {
    static const uint32_t root[] = {slot_pages};
    static const uint32_t pages[] = {slot_one, slot_two};
    screen();
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_pages, chart_catalog, 1);
    kit_children(&engine, slot_pages, pages, 2);
    kit_component(&engine, slot_one, "one", "Text");
    kit_text(&engine, slot_one, "text", "One");
    kit_component(&engine, slot_two, "two", "Text");
    kit_text(&engine, slot_two, "text", "Two");
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    constrained = 0;
    events = 0;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, constrained, 1);
    CHECK(test, drawn("One"));
    CHECK(test, !drawn("Two"));
    CHECK_EQ_U64(test, engine.frame.size[kit_node_of(&engine, slot_two)], 0);
    kit_click(&engine, 10, 10);
    CHECK_EQ_U64(test, events, 1);
}

static void press_button(uint32_t slot) {
    jui_engine_frame(&engine);
    JuiRect rect = {engine.frame.point[kit_node_of(&engine, slot)], engine.frame.size[kit_node_of(&engine, slot)]};
    kit_click(&engine, sdk_left(rect.point) + 2, sdk_top(rect.point) + 2);
}

static uint32_t data_at(const char *path) {
    JuiBytes bytes = {0, (uint32_t)strlen(path)};
    memcpy(&bytes.bytes, &path, sizeof path);
    return jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), bytes);
}

static bool data_is(const char *path, const char *text) {
    uint32_t found = data_at(path);
    JuiBytes bytes = {0, 0};
    if (found != jui_data_none) {
        bytes = jui_data_text(&engine.data, found);
    }
    return kit_text_is(bytes, text) != 0;
}

static uint32_t stack_length(void) {
    uint32_t found = data_at("/nav/stack");
    return found == jui_data_none ? 0 : jui_data_count(&engine.data, found);
}

static void call_screen(void) {
    static const uint32_t root[] = {slot_one, slot_two};
    static const KitCall forward = {chart_catalog, "navigate", "route", "/orders"};
    static const KitCall away = {chart_catalog, "back", 0, 0};
    screen();
    kit_children(&engine, slot_root, root, 2);
    kit_component(&engine, slot_one, "go", "Button");
    kit_call(&engine, slot_one, &forward);
    kit_component(&engine, slot_two, "away", "Button");
    kit_call(&engine, slot_two, &away);
    kit_data_text(&engine, "/nav/route", "/home");
}

static void package_functions_write_the_data_model(ctest_t *test) {
    call_screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    press_button(slot_one);
    CHECK(test, data_is("/nav/route", "/orders"));
    CHECK(test, data_is("/nav/stack/0", "/home"));
    CHECK_EQ_U64(test, stack_length(), 1);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    press_button(slot_two);
    CHECK(test, data_is("/nav/route", "/home"));
    CHECK_EQ_U64(test, stack_length(), 0);
    press_button(slot_two);
    CHECK(test, data_is("/nav/route", "/home"));
}

static void wrapped_calls_read_their_own_arguments(ctest_t *test) {
    static const KitCall forward = {chart_catalog, "navigate", "route", "/staff"};
    call_screen();
    kit_wrapped_call(&engine, slot_one, &forward);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    press_button(slot_one);
    CHECK(test, data_is("/nav/route", "/staff"));
    CHECK(test, data_is("/nav/stack/0", "/home"));
}

static void a_package_may_bring_only_functions(ctest_t *test) {
    call_screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, &functions_only), jui_package_ok);
    press_button(slot_one);
    CHECK(test, data_is("/nav/route", "/orders"));
}

static void calls_without_a_package_send_nothing(ctest_t *test) {
    call_screen();
    press_button(slot_one);
    CHECK(test, data_is("/nav/route", "/home"));
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void owned_screen(void) {
    static const uint32_t root[] = {slot_pages};
    static const uint32_t pages[] = {slot_one};
    screen();
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_pages, chart_catalog, 1);
    kit_children(&engine, slot_pages, pages, 1);
    kit_slot_bound(&engine, slot_pages, 0, "/picked");
    kit_typed(&engine, slot_one, chart_catalog, 0);
    kit_slot_bound(&engine, slot_one, 1, "/source/count");
    kit_slot_bound(&engine, slot_one, 2, "/source/name");
    kit_slot_bound(&engine, slot_one, 3, "/source/open");
    kit_data_number(&engine, "/source/count", 7);
    kit_data_text(&engine, "/source/name", "Tea");
    kit_data_flag(&engine, "/source/open", 1);
    kit_data_text(&engine, "/picked", "");
    (void)jui_engine_register(&engine, &chart);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void a_node_writes_into_its_owners_binding(ctest_t *test) {
    owned_screen();
    SdkNode option = kit_node_of(&engine, slot_one);
    SdkNode owner = kit_node_of(&engine, slot_pages);
    sdk_write_to(option, owner, 0, 2);
    CHECK(test, data_is("/picked", "Tea"));
    sdk_write_to(option, owner, 0, 1);
    CHECK_EQ_U64(test, (uint64_t)jui_data_number(&engine.data, data_at("/picked")).mantissa, 7);
    sdk_write_to(option, owner, 0, 3);
    CHECK(test, jui_data_flag(&engine.data, data_at("/picked")));
    sdk_write_to(option, owner, 1, 2);
    CHECK_EQ_U64(test, (uint64_t)jui_data_number(&engine.data, data_at("/source/count")).mantissa, 7);
}

static uint32_t built_in(const char *kind, uint32_t items) {
    static const uint32_t root[] = {slot_pages, slot_two};
    static char path[32];
    screen();
    (void)jui_engine_register(&engine, &chart);
    if (kind != 0) {
        kit_component(&engine, slot_pages, "pages", kind);
    } else {
        kit_typed(&engine, slot_pages, chart_catalog, 1);
    }
    kit_children(&engine, slot_root, root, 2);
    kit_component(&engine, slot_two, "two", "Text");
    kit_component(&engine, slot_one, "one", "Text");
    kit_template(&engine, slot_pages, slot_one, "/items");
    kit_data_container(&engine, "/items", records_value_array);
    for (uint32_t i = 0; i < items; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
    jui_engine_frame(&engine);
    return engine.frame.count[kit_node_of(&engine, slot_pages)];
}

static void a_part_of_a_package_gets_every_item(ctest_t *test) {
    CHECK_EQ_U64(test, built_in(0, 200), 200);
    CHECK_EQ_U64(test, built_in("Row", 200), jui_list_window);
}

static void a_part_with_too_many_items_leaves_room(ctest_t *test) {
    uint32_t built = built_in(0, 600);
    CHECK(test, built > jui_list_window && built < jui_frame_node_cap);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK(test, kit_node_of(&engine, slot_two) != jui_row_none);
}

static void pages_buttons_screen(void) {
    static const uint32_t root[] = {slot_pages};
    static const uint32_t pages[] = {slot_one, slot_two};
    hidden_child = 1;
    drop_to_hidden = false;
    screen();
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_pages, chart_catalog, 1);
    kit_children(&engine, slot_pages, pages, 2);
    kit_component(&engine, slot_one, "one", "Button");
    kit_component(&engine, slot_two, "two", "Button");
}

static void hidden_focus_moves_to_enclosing_target(ctest_t *test) {
    pages_buttons_screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    jui_engine_frame(&engine);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_one));
    hidden_child = 0;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_pages));
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_two));
    hidden_child = 1;
    drop_to_hidden = true;
    jui_engine_frame(&engine);
    kit_click(&engine, pages_width - 2, pages_height - 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
    hidden_child = 1;
    drop_to_hidden = false;
}

static void focus_hidden_at_once_moves_too(ctest_t *test) {
    pages_buttons_screen();
    (void)jui_engine_register(&engine, &chart);
    jui_engine_frame(&engine);
    kit_key(&engine, key_tab, 0);
    hidden_child = 0;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_pages));
}

static void focus_shown_after_the_move_counts_as_shown(ctest_t *test) {
    pages_buttons_screen();
    (void)jui_engine_register(&engine, &chart);
    drop_to_hidden = true;
    jui_engine_frame(&engine);
    kit_click(&engine, pages_width - 2, pages_height - 2);
    hidden_child = 0;
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_two));
    hidden_child = 1;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_pages));
    drop_to_hidden = false;
}

CTEST_SUITE("packages",
            { "focus_hidden_at_once_moves_too", focus_hidden_at_once_moves_too },
            { "focus_shown_after_the_move_counts_as_shown", focus_shown_after_the_move_counts_as_shown },
            { "a_part_with_too_many_items_leaves_room", a_part_with_too_many_items_leaves_room },
            { "a_part_of_a_package_gets_every_item", a_part_of_a_package_gets_every_item },
            { "hidden_focus_moves_to_enclosing_target", hidden_focus_moves_to_enclosing_target },
            { "a_node_writes_into_its_owners_binding", a_node_writes_into_its_owners_binding },
            { "a_package_may_bring_only_functions", a_package_may_bring_only_functions },
            { "package_functions_write_the_data_model", package_functions_write_the_data_model },
            { "wrapped_calls_read_their_own_arguments", wrapped_calls_read_their_own_arguments },
            { "calls_without_a_package_send_nothing", calls_without_a_package_send_nothing },
            { "packages_constrain_hide_and_take_events", packages_constrain_hide_and_take_events },
            { "a_named_catalog_is_requested_once", a_named_catalog_is_requested_once },
            { "unloaded_components_draw_placeholders", unloaded_components_draw_placeholders },
            { "a_hinted_placeholder_keeps_the_package_box", a_hinted_placeholder_keeps_the_package_box },
            { "wrong_packages_are_refused", wrong_packages_are_refused },
            { "a_package_without_measure_or_paint_never_binds", a_package_without_measure_or_paint_never_binds },
            { "a_registered_package_measures_and_paints", a_registered_package_measures_and_paints })
