#include "ctest/ctest.h"
#include "packages/nav/nav.h"
#include "packages/nav/src/catalog.h"
#include "packages/shared/tests/scene.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    nav_slot = 1, nav_components = 8, buffer_bytes = 256, panes_record_bytes = 1024,
    panes_root_id = 0, panes_part_id = 1, panes_side_id = 2, panes_list_id = 3,
    panes_detail_id = 4, panes_empty_id = 5, panes_button_id = 6, panes_label_id = 7, panes_host_id = 8
};

static const char nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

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

static _Alignas(8) uint8_t panes_buf[panes_record_bytes];
static uint8_t panes_prog[panes_record_bytes];
static RecordsWriter panes_writer;
static RecordsProgramWriter panes_pw;
static uint32_t panes_seq;

static void *panes_begin(uint32_t kind) {
    panes_seq++;
    records_writer_open(&panes_writer, panes_buf, panes_record_bytes, panes_seq);
    return records_writer_start(&panes_writer, kind, 0);
}

static RecordsSpan panes_span(const char *text) {
    return records_writer_tail(&panes_writer, text, (uint32_t)strlen(text));
}

static void panes_send(void) {
    JuiBytes bytes = {panes_buf, records_writer_finish(&panes_writer)};
    (void)jui_engine_apply(&engine, bytes);
}

static void panes_viewport(uint32_t width, uint32_t height) {
    RecordsViewport *viewport = panes_begin(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    panes_send();
}

static void panes_comp(uint32_t slot, uint32_t catalog, uint32_t kind, const char *name) {
    char id_buf[3] = {'c', (char)('0' + slot), 0};
    RecordsComponent *comp = panes_begin(records_kind_component);
    comp->component = slot;
    comp->catalog = catalog;
    comp->type = kind;
    comp->component_id = panes_span(slot == panes_root_id ? "root" : id_buf);
    if (catalog == 0) {
        comp->type_name = panes_span(name);
    }
    panes_send();
}

static void panes_kids(uint32_t parent, const char *key, const uint32_t *kids, uint32_t count) {
    RecordsChildren *rec = panes_begin(records_kind_children);
    rec->component = parent;
    rec->key = RECORDS_NONE;
    rec->template = RECORDS_NONE;
    rec->count = count;
    rec->key_name = panes_span(key);
    rec->list = records_writer_tail(&panes_writer, kids, count * (uint32_t)sizeof(uint32_t));
    panes_send();
}

static void panes_prop_text(uint32_t slot, const char *name, const char *text) {
    RecordsProperty *rec = panes_begin(records_kind_property);
    rec->component = slot;
    rec->key = RECORDS_NONE;
    rec->value = records_value_string;
    rec->key_name = panes_span(name);
    rec->text = panes_span(text);
    panes_send();
}

static void panes_prop_num(uint32_t slot, uint32_t key, double value) {
    RecordsProperty *rec = panes_begin(records_kind_property);
    rec->component = slot;
    rec->key = key;
    rec->value = records_value_number;
    rec->number = value;
    panes_send();
}

static void panes_bind(uint32_t slot, uint32_t key, const char *path) {
    records_program_reset(&panes_pw);
    records_program_text(&panes_pw, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&panes_pw, panes_prog, panes_record_bytes);
    RecordsProperty *rec = panes_begin(records_kind_property);
    rec->component = slot;
    rec->key = key;
    rec->value = records_value_program;
    rec->text = records_writer_tail(&panes_writer, panes_prog, length);
    panes_send();
}

static void panes_data(const char *path, const char *text) {
    RecordsDataWrite *rec = panes_begin(records_kind_data_write);
    rec->value = records_value_string;
    rec->path = panes_span(path);
    rec->text = panes_span(text);
    panes_send();
}

static void panes_scale(uint32_t percent) {
    RecordsPreferences *pref = panes_begin(records_kind_preferences);
    pref->text_scale = percent;
    panes_send();
}

static void panes_key(uint32_t code) {
    RecordsKey *rec = panes_begin(records_kind_key);
    rec->phase = records_key_down;
    rec->code = code;
    panes_send();
}

static void panes_text_child(uint32_t slot, const char *text) {
    panes_comp(slot, 0, RECORDS_NONE, "Text");
    panes_prop_text(slot, "text", text);
}

static void panes_start(uint32_t width, uint32_t height) {
    static const char basic[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
    jui_engine_init(&engine);
    panes_seq = 0;
    RecordsCatalog *cat0 = panes_begin(records_kind_catalog);
    cat0->catalog_id = panes_span(basic);
    panes_send();
    RecordsCatalog *cat1 = panes_begin(records_kind_catalog);
    cat1->catalog = nav_slot;
    cat1->catalog_hash = nav_package()->catalog_hash;
    cat1->catalog_id = panes_span(nav_id);
    panes_send();
    (void)jui_engine_register(&engine, nav_package());
    RecordsSurfaceCreate *surf = panes_begin(records_kind_surface_create);
    surf->surface_id = panes_span("main");
    panes_send();
    panes_viewport(width, height);
}

static void panes_array(const char *path, const char *first, const char *second) {
    RecordsDataWrite *arr = panes_begin(records_kind_data_write);
    arr->value = records_value_array;
    arr->path = panes_span(path);
    panes_send();
    panes_data(first, "home");
    if (second != 0) {
        panes_data(second, "inbox");
    }
}

static bool panes_path_is(const char *path, const char *want) {
    uint32_t found = jui_data_find_raw(&engine.data, 0, (const uint8_t *)path, (uint32_t)strlen(path));
    JuiBytes text = jui_data_text(&engine.data, found);
    return text.length == strlen(want) && (text.length == 0 || memcmp(text.bytes, want, text.length) == 0);
}

static void panes_fill(uint32_t count) {
    uint32_t kids[3] = {panes_list_id, panes_detail_id, panes_empty_id};
    static const char *const words[3] = {"List", "Detail", "Empty"};
    for (uint32_t i = 0; i < count; i++) {
        panes_text_child(kids[i], words[i]);
    }
    panes_kids(panes_part_id, "children", kids, count);
}

static void panes_build(uint32_t count, uint32_t width, uint32_t height, bool aside) {
    uint32_t root_kids[2] = {panes_side_id, panes_part_id};
    panes_start(width, height);
    panes_comp(panes_root_id, 0, RECORDS_NONE, aside ? "Row" : "Column");
    if (aside) {
        panes_text_child(panes_side_id, "Navigation sidebar menu");
    }
    panes_comp(panes_part_id, nav_slot, nav_list_detail, "panes");
    panes_bind(panes_part_id, nav_list_detail_chosen, "/chosen");
    panes_kids(panes_root_id, "children", aside ? root_kids : root_kids + 1, aside ? 2 : 1);
    panes_fill(count);
}

static uint32_t panes_node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return sdk_node_none;
}

static uint32_t panes_divider_width(uint32_t left) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_divider && sdk_left(draw->point) == left) {
            return sdk_width(draw->size);
        }
    }
    return 0;
}

static bool panes_has_a11y(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return true;
        }
    }
    return false;
}

static bool panes_unnamed_group(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        const JuiA11y *entry = &engine.frame.a11y[i];
        if (entry->node == node) {
            return entry->role == sdk_role_group && entry->text_length == 0;
        }
    }
    return false;
}

static void list_and_detail_side_by_side_from_900(ctest_t *test) {
    panes_build(2, 900, 600, false);
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    uint32_t list = panes_node_of(panes_list_id);
    uint32_t detail = panes_node_of(panes_detail_id);
    uint32_t border = panes_divider_width(384);
    CHECK(test, !jui_frame_hidden(&engine.frame, list) && !jui_frame_hidden(&engine.frame, detail));
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[list]), 0);
    CHECK_EQ_U64(test, sdk_width(engine.frame.size[list]), 384);
    CHECK(test, border > 0);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[detail]), 384 + border);
    CHECK_EQ_U64(test, sdk_width(engine.frame.size[detail]), 900 - 384 - border);
    CHECK(test, panes_unnamed_group(panes_node_of(panes_part_id)));
}

static void one_pane_under_900(ctest_t *test) {
    panes_build(3, 899, 600, false);
    panes_data("/chosen", "");
    jui_engine_frame(&engine);
    uint32_t list = panes_node_of(panes_list_id);
    uint32_t detail = panes_node_of(panes_detail_id);
    uint32_t empty = panes_node_of(panes_empty_id);
    CHECK(test, !jui_frame_hidden(&engine.frame, list) && sdk_width(engine.frame.size[list]) == 899);
    CHECK(test, jui_frame_hidden(&engine.frame, detail) && jui_frame_hidden(&engine.frame, empty));
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, list) && jui_frame_hidden(&engine.frame, empty));
    CHECK(test, !jui_frame_hidden(&engine.frame, detail) && sdk_width(engine.frame.size[detail]) == 899);
    panes_build(3, 940, 600, true);
    panes_data("/chosen", "");
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
}

static void the_chosen_word_decides_the_pane(ctest_t *test) {
    panes_build(2, 600, 500, false);
    panes_data("/chosen", "");
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
    panes_data("/chosen", "alpha");
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
    panes_viewport(1000, 500);
    jui_engine_frame(&engine);
    CHECK(test, panes_path_is("/chosen", "alpha"));
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
    panes_viewport(600, 500);
    jui_engine_frame(&engine);
    CHECK(test, panes_path_is("/chosen", "alpha"));
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
}

static void nothing_chosen_shows_the_third_child(ctest_t *test) {
    panes_build(3, 1000, 600, false);
    panes_data("/chosen", "");
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_empty_id)));
    panes_data("/chosen", "row2");
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_empty_id)));
    panes_build(2, 1000, 600, false);
    panes_data("/chosen", "");
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    CHECK(test, jui_frame_hidden(&engine.frame, panes_node_of(panes_detail_id)));
}

static uint32_t panes_measured_list(double wanted) {
    panes_build(2, 1200, 600, false);
    if (wanted != 0) {
        panes_prop_num(panes_part_id, nav_list_detail_list_width, wanted);
    }
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    return sdk_width(engine.frame.size[panes_node_of(panes_list_id)]);
}

static void list_width_is_held_between_its_limits(ctest_t *test) {
    CHECK_EQ_U64(test, panes_measured_list(0), 384);
    CHECK_EQ_U64(test, panes_measured_list(100), 240);
    CHECK_EQ_U64(test, panes_measured_list(-50), 240);
    CHECK_EQ_U64(test, panes_measured_list(420), 420);
    CHECK_EQ_U64(test, panes_measured_list(900), 560);
}

static void a_hidden_pane_is_not_laid_out(ctest_t *test) {
    panes_build(3, 600, 500, false);
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    uint32_t list = panes_node_of(panes_list_id);
    uint32_t empty = panes_node_of(panes_empty_id);
    CHECK(test, jui_frame_hidden(&engine.frame, list) && engine.frame.size[list] == 0);
    CHECK(test, (engine.frame.unmounted[list / jui_frame_hidden_bits] >> (list % jui_frame_hidden_bits) & 1) != 0);
    CHECK(test, !panes_has_a11y(list) && !panes_has_a11y(empty));
}

static void panes_build_detail_button(void) {
    uint32_t detail_kid = panes_button_id;
    uint32_t label_kid = panes_label_id;
    panes_comp(panes_detail_id, 0, RECORDS_NONE, "Column");
    panes_comp(panes_button_id, 0, RECORDS_NONE, "Button");
    panes_text_child(panes_label_id, "Close");
    panes_kids(panes_detail_id, "children", &detail_kid, 1);
    panes_kids(panes_button_id, "child", &label_kid, 1);
}

static void panes_build_in_host(void) {
    uint32_t root_kid = panes_host_id;
    uint32_t host_kids[2] = {panes_empty_id, panes_part_id};
    uint32_t kids[2] = {panes_list_id, panes_detail_id};
    panes_start(600, 500);
    panes_comp(panes_root_id, 0, RECORDS_NONE, "Column");
    panes_comp(panes_host_id, nav_slot, nav_nav_host, "host");
    panes_bind(panes_host_id, nav_nav_host_route, "/nav/route");
    panes_bind(panes_host_id, nav_nav_host_routes, "/routes");
    panes_text_child(panes_empty_id, "Home");
    panes_comp(panes_part_id, nav_slot, nav_list_detail, "panes");
    panes_bind(panes_part_id, nav_list_detail_chosen, "/chosen");
    panes_text_child(panes_list_id, "List");
    panes_build_detail_button();
    panes_kids(panes_root_id, "children", &root_kid, 1);
    panes_kids(panes_host_id, "children", host_kids, 2);
    panes_kids(panes_part_id, "children", kids, 2);
}

static void panes_host_escape(ctest_t *test) {
    panes_build_in_host();
    panes_array("/routes", "/routes/0", "/routes/1");
    panes_array("/nav/stack", "/nav/stack/0", 0);
    panes_data("/nav/route", "inbox");
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    panes_key(records_key_named_base + records_named_tab);
    panes_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&engine);
    CHECK(test, panes_path_is("/chosen", "") && panes_path_is("/nav/route", "inbox"));
    panes_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&engine);
    CHECK(test, panes_path_is("/nav/route", "home"));
}

static void escape_closes_the_detail_only_when_narrow(ctest_t *test) {
    panes_build(2, 1000, 600, false);
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    panes_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&engine);
    CHECK(test, panes_path_is("/chosen", "row1"));
    panes_viewport(600, 600);
    jui_engine_frame(&engine);
    panes_key(records_key_named_base + records_named_escape);
    jui_engine_frame(&engine);
    CHECK(test, panes_path_is("/chosen", ""));
    panes_host_escape(test);
}

static void two_hundred_percent_text_leaves_half_to_the_detail(ctest_t *test) {
    panes_build(2, 1200, 600, false);
    panes_scale(200);
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    uint32_t list_wide = sdk_width(engine.frame.size[panes_node_of(panes_list_id)]);
    uint32_t detail_wide = sdk_width(engine.frame.size[panes_node_of(panes_detail_id)]);
    panes_scale(100);
    CHECK(test, list_wide > 384 && list_wide <= 600 && detail_wide >= 600);
}

static void one_child_or_none_does_not_break(ctest_t *test) {
    panes_build(0, 1000, 600, false);
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[panes_node_of(panes_part_id)]), 0);
    panes_build(1, 600, 600, false);
    panes_data("/chosen", "row1");
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    panes_viewport(1000, 600);
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, panes_node_of(panes_list_id)));
    CHECK_EQ_U64(test, panes_divider_width(384), 0);
}

CTEST_SUITE("nav",
            { "only_a_deeper_route_is_a_new_step_of_the_host", only_a_deeper_route_is_a_new_step_of_the_host },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_nav_to_its_catalog", the_core_binds_nav_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "list_and_detail_side_by_side_from_900", list_and_detail_side_by_side_from_900 },
            { "one_pane_under_900", one_pane_under_900 },
            { "the_chosen_word_decides_the_pane", the_chosen_word_decides_the_pane },
            { "nothing_chosen_shows_the_third_child", nothing_chosen_shows_the_third_child },
            { "list_width_is_held_between_its_limits", list_width_is_held_between_its_limits },
            { "a_hidden_pane_is_not_laid_out", a_hidden_pane_is_not_laid_out },
            { "escape_closes_the_detail_only_when_narrow", escape_closes_the_detail_only_when_narrow },
            { "two_hundred_percent_text_leaves_half_to_the_detail", two_hundred_percent_text_leaves_half_to_the_detail },
            { "one_child_or_none_does_not_break", one_child_or_none_does_not_break })
