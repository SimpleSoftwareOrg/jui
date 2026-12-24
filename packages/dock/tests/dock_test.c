#include "ctest/ctest.h"
#include "packages/dock/dock.h"

#include <string.h>

#include "core/engine/engine.h"
#include "kit.h"
#include "packages/dock/layouts_txt.h"
#include "records/records.h"

enum {
    dock_slot = 1,
    dock_components = 2,
    buffer_bytes = 256,
    window_width = 1280,
    window_height = 800
};

static const char dock_id[] = "io.github.simplesoftwareorg.jui.dock.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static DockLayout layout;

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = dock_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, dock_id, (uint32_t)strlen(dock_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static bool place(const char *text, SdkSize size) {
    bool good = kit_read(&layout, text, (uint32_t)strlen(text));
    kit_know_all(&layout, 0);
    dock_places(&layout, 0, size);
    return good;
}

static void check_box(ctest_t *test, uint32_t node, SdkPoint point, SdkSize size) {
    CHECK_EQ_U64(test, layout.nodes[node].point, point);
    CHECK_EQ_U64(test, layout.nodes[node].size, size);
}

static void the_core_binds_dock_to_its_catalog(ctest_t *test) {
    announce(dock_package()->catalog_hash);
    CHECK_EQ_U64(test, dock_package()->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, dock_package()->component_count, dock_components);
    CHECK_EQ_U64(test, jui_engine_register(&engine, dock_package()), jui_package_ok);
    CHECK(test, engine.packages[dock_slot] == dock_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(dock_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, dock_package()), jui_package_catalog);
    CHECK(test, engine.packages[dock_slot] == 0);
}

static bool line_agrees(const char *line, const char *end) {
    bool good = strncmp(line, "good ", 5) == 0;
    const char *text = strchr(line, ' ') + 1;
    text = good ? text : strchr(text, ' ') + 1;
    return kit_read(&layout, text, (uint32_t)(end - text)) == good;
}

static void the_reader_agrees_with_the_shared_file(ctest_t *test) {
    const char *line = (const char *)layouts_txt;
    uint32_t lines = 0;
    uint32_t first_wrong = 0;
    for (const char *end = strchr(line, '\n'); end != 0; end = strchr(line, '\n')) {
        lines++;
        first_wrong = first_wrong == 0 && !line_agrees(line, end) ? lines : first_wrong;
        line = end + 1;
    }
    CHECK_EQ_U64(test, first_wrong, 0);
    CHECK(test, lines > 70);
}

static void a_small_share_keeps_the_least_size(ctest_t *test) {
    CHECK(test, place("row(50:tabs(a),950:tabs(b))", sdk_size(window_width, window_height)));
    check_box(test, 1, 0, sdk_size(243, window_height));
    check_box(test, 2, sdk_point(255, 0), sdk_size(1025, window_height));
    CHECK(test, place("column(1:tabs(a),999:tabs(b))", sdk_size(window_width, 252)));
    check_box(test, 1, 0, sdk_size(window_width, dock_least_height));
    check_box(test, 2, sdk_point(0, 132), sdk_size(window_width, dock_least_height));
}

static void nested_splits_fill_the_dock(ctest_t *test) {
    CHECK(test, place("row(600:tabs(a),400:column(500:tabs(b),500:row(500:tabs(c),500:tabs(d))))", sdk_size(window_width, window_height)));
    CHECK(test, kit_inside(&layout) && kit_apart(&layout) && kit_least(&layout));
    check_box(test, 1, 0, sdk_size(593, window_height));
    check_box(test, 2, sdk_point(605, 0), sdk_size(675, window_height));
    check_box(test, 3, sdk_point(605, 0), sdk_size(675, 394));
    check_box(test, 4, sdk_point(605, 406), sdk_size(675, 394));
    check_box(test, 6, sdk_point(948, 406), sdk_size(332, 394));
}

static void a_dock_that_is_too_small_shrinks_every_group(ctest_t *test) {
    CHECK(test, place("row(10:tabs(a),990:column(500:tabs(b),500:tabs(c)))", sdk_size(212, 112)));
    check_box(test, 1, 0, sdk_size(100, 112));
    check_box(test, 3, sdk_point(112, 0), sdk_size(100, 50));
    check_box(test, 4, sdk_point(112, 62), sdk_size(100, 50));
}

static void a_name_without_a_tab_leaves_no_hole(ctest_t *test) {
    static const char text[] = "row(300:column(500:tabs(a),500:tabs(b)),300:tabs(c,d,e*),400:tabs(f))";
    CHECK(test, kit_read(&layout, text, sizeof text - 1));
    kit_know_all(&layout, 1 << 0 | 1 << 1 | 1 << 4);
    dock_places(&layout, 0, sdk_size(1012, window_height));
    CHECK_EQ_U64(test, layout.nodes[1].parts, 0);
    check_box(test, 4, 0, sdk_size(457, window_height));
    check_box(test, 5, sdk_point(469, 0), sdk_size(543, window_height));
    CHECK_EQ_U64(test, dock_open_tab(&layout, 4), 2);
    CHECK_EQ_U64(test, dock_group_of(&layout, 2), 4);
    CHECK_EQ_U64(test, dock_group_of(&layout, 3), dock_nothing);
}

static void the_marked_tab_is_open(ctest_t *test) {
    CHECK(test, place("row(500:tabs(a,b*),500:tabs(c,d))", sdk_size(window_width, window_height)));
    CHECK_EQ_U64(test, dock_group_of(&layout, 0), dock_nothing);
    CHECK_EQ_U64(test, dock_group_of(&layout, 1), 1);
    CHECK_EQ_U64(test, dock_group_of(&layout, 2), 2);
}

static void one_group_holds_every_tab(ctest_t *test) {
    dock_one_group(&layout, 3);
    dock_places(&layout, 0, sdk_size(window_width, window_height));
    check_box(test, 0, 0, sdk_size(window_width, window_height));
    CHECK_EQ_U64(test, layout.nodes[0].parts, 3);
    CHECK_EQ_U64(test, dock_open_tab(&layout, 0), 0);
    dock_one_group(&layout, dock_known_most + 1);
    CHECK_EQ_U64(test, layout.panel_count, dock_known_most);
}

static void a_title_stands_in_the_middle_of_its_tab(ctest_t *test) {
    CHECK_EQ_U64(test, dock_title_inset(64, 34, 15), 15);
    CHECK_EQ_U64(test, dock_title_inset(64, 29, 15), 17);
    CHECK_EQ_U64(test, dock_title_inset(230, 200, 15), 15);
}

static void a_cut_tab_gives_its_padding_before_its_title(ctest_t *test) {
    CHECK_EQ_U64(test, dock_title_inset(100, 80, 15), 10);
    CHECK_EQ_U64(test, dock_title_inset(90, 80, 15), 7);
    CHECK_EQ_U64(test, dock_title_inset(40, 80, 15), 5);
    CHECK_EQ_U64(test, dock_title_inset(1, 80, 15), 0);
}

CTEST_SUITE("dock",
            { "the_core_binds_dock_to_its_catalog", the_core_binds_dock_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "the_reader_agrees_with_the_shared_file", the_reader_agrees_with_the_shared_file },
            { "a_small_share_keeps_the_least_size", a_small_share_keeps_the_least_size },
            { "nested_splits_fill_the_dock", nested_splits_fill_the_dock },
            { "a_dock_that_is_too_small_shrinks_every_group", a_dock_that_is_too_small_shrinks_every_group },
            { "a_name_without_a_tab_leaves_no_hole", a_name_without_a_tab_leaves_no_hole },
            { "the_marked_tab_is_open", the_marked_tab_is_open },
            { "one_group_holds_every_tab", one_group_holds_every_tab },
            { "a_title_stands_in_the_middle_of_its_tab", a_title_stands_in_the_middle_of_its_tab },
            { "a_cut_tab_gives_its_padding_before_its_title", a_cut_tab_gives_its_padding_before_its_title })
