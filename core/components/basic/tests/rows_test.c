#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "records/records.h"

enum {
    buffer_bytes = 512,
    view_width = 300,
    view_height = 400,
    slot_root = 0,
    slot_first = 1,
    slot_inner = 2,
    slot_second = 3,
    slot_third = 4,
    slot_wrap_one = 5,
    slot_wrap_two = 6,
    slot_wrap_three = 7,
    slot_heading = 8,
    slot_other = 9,
    slot_extra = 10,
    slot_last = 11
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsWriter writer;
static uint32_t sequence;

static RecordsSpan tail_text(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void *open_record(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, buffer, buffer_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static void finish_record(ctest_t *test) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer)};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, bytes), jui_apply_ok);
}

static void add_part(ctest_t *test, uint32_t slot, const char *name, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = tail_text(name);
    record->type_name = tail_text(type);
    finish_record(test);
}

static void set_text(ctest_t *test, uint32_t slot, const char *key, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = tail_text(key);
    record->text = tail_text(text);
    finish_record(test);
}

static void set_flag(ctest_t *test, uint32_t slot, const char *key, bool value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->key_name = tail_text(key);
    record->number = value ? 1 : 0;
    finish_record(test);
}

static void set_children(ctest_t *test, uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsChildren *list = open_record(records_kind_children);
    list->component = slot;
    list->key = RECORDS_NONE;
    list->template = RECORDS_NONE;
    list->count = count;
    list->key_name = tail_text("children");
    list->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    finish_record(test);
}

static void add_text(ctest_t *test, uint32_t slot, const char *name, const char *words) {
    add_part(test, slot, name, "Text");
    set_text(test, slot, "text", words);
}

static void start_rows_kind(ctest_t *test, const char *kind) {
    jui_engine_init(&engine);
    sequence = 0;
    RecordsCatalog *catalog = open_record(records_kind_catalog);
    catalog->catalog = 0;
    catalog->catalog_id = tail_text(basic_id);
    finish_record(test);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = 0;
    surface->surface_id = tail_text("main");
    finish_record(test);
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = view_width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    finish_record(test);
    add_part(test, slot_root, "root", kind);
    set_flag(test, slot_root, "juiRows", true);
}

static void start_rows(ctest_t *test) {
    start_rows_kind(test, "Column");
}

static uint32_t node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return 0;
}

static const JuiDraw *text_draw_of(uint32_t slot) {
    uint32_t node = node_of(slot);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == node) {
            return draw;
        }
    }
    return 0;
}

static uint32_t divider_count(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        count += draw->kind == jui_draw_rect && draw->style == sdk_box_divider ? 1 : 0;
    }
    return count;
}

static void add_inner_rows(ctest_t *test, const char *kind, bool empty) {
    static const uint32_t inner[] = {slot_second, slot_third};
    add_part(test, slot_inner, "inner", kind);
    set_flag(test, slot_inner, "juiRows", true);
    if (!empty) {
        add_text(test, slot_second, "second", "Second");
        add_text(test, slot_third, "third", "Third");
        set_children(test, slot_inner, inner, 2);
    }
}

static void build_with_wrappers(ctest_t *test, const char *kind, uint32_t depth, bool empty) {
    static const uint32_t wraps[] = {slot_wrap_one, slot_wrap_two, slot_wrap_three};
    static const char *const names[] = {"wrap_one", "wrap_two", "wrap_three"};
    start_rows(test);
    add_text(test, slot_first, "first", "First");
    add_text(test, slot_last, "last", "Last");
    add_inner_rows(test, kind, empty);
    uint32_t held = slot_inner;
    for (uint32_t i = 0; i < depth; i++) {
        add_part(test, wraps[i], names[i], "Column");
        set_children(test, wraps[i], &held, 1);
        held = wraps[i];
    }
    uint32_t outer[] = {slot_first, held, slot_last};
    set_children(test, slot_root, outer, 3);
    jui_engine_frame(&engine);
}

static void check_equal_steps(ctest_t *test, const char *kind, uint32_t depth) {
    build_with_wrappers(test, kind, depth, false);
    const JuiDraw *one = text_draw_of(slot_first);
    const JuiDraw *two = text_draw_of(slot_second);
    const JuiDraw *three = text_draw_of(slot_third);
    const JuiDraw *four = text_draw_of(slot_last);
    uint32_t step = sdk_height(engine.frame.size[node_of(slot_first)]) + jui_host_token(sdk_token_border_width);
    CHECK(test, one != 0 && two != 0 && three != 0 && four != 0);
    if (one != 0 && two != 0 && three != 0 && four != 0) {
        CHECK_EQ_U64(test, sdk_top(two->point) - sdk_top(one->point), step);
        CHECK_EQ_U64(test, sdk_top(three->point) - sdk_top(two->point), step);
        CHECK_EQ_U64(test, sdk_top(four->point) - sdk_top(three->point), step);
    }
    CHECK_EQ_U64(test, divider_count(), 3);
}

static void direct_and_plain_columns_match(ctest_t *test) {
    for (uint32_t depth = 0; depth <= 2; depth++) {
        check_equal_steps(test, "List", depth);
        check_equal_steps(test, "Column", depth);
    }
}

static void check_padded_after(ctest_t *test, uint32_t first_slot, uint32_t next_slot) {
    const JuiDraw *one = text_draw_of(first_slot);
    const JuiDraw *two = text_draw_of(next_slot);
    uint32_t step = sdk_height(engine.frame.size[node_of(slot_first)]) + jui_host_token(sdk_token_border_width);
    CHECK(test, one != 0 && two != 0);
    if (one != 0 && two != 0) {
        CHECK_EQ_U64(test, sdk_top(two->point) - sdk_top(one->point), step + jui_host_token(sdk_token_gap));
    }
}

static void a_column_with_a_heading_keeps_its_space(ctest_t *test) {
    static const uint32_t wrapped[] = {slot_heading, slot_inner};
    static const uint32_t outer[] = {slot_first, slot_wrap_one, slot_last};
    start_rows(test);
    add_text(test, slot_first, "first", "First");
    add_text(test, slot_heading, "heading", "Heading");
    add_text(test, slot_last, "last", "Last");
    add_inner_rows(test, "List", false);
    add_part(test, slot_wrap_one, "wrap", "Column");
    set_children(test, slot_wrap_one, wrapped, 2);
    set_children(test, slot_root, outer, 3);
    jui_engine_frame(&engine);
    const JuiDraw *one = text_draw_of(slot_first);
    const JuiDraw *head = text_draw_of(slot_heading);
    uint32_t step = sdk_height(engine.frame.size[node_of(slot_first)]) + jui_host_token(sdk_token_border_width);
    CHECK(test, one != 0 && head != 0);
    if (one != 0 && head != 0) {
        CHECK_EQ_U64(test, sdk_top(head->point) - sdk_top(one->point), step);
    }
    check_padded_after(test, slot_third, slot_last);
}

static void an_empty_inner_list_takes_no_room(ctest_t *test) {
    build_with_wrappers(test, "List", 1, true);
    uint32_t first = node_of(slot_first);
    uint32_t last = node_of(slot_last);
    uint32_t line = jui_host_token(sdk_token_border_width);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[last]), sdk_height(engine.frame.size[first]) + line);
    CHECK_EQ_U64(test, divider_count(), 1);
}

static void only_deeper_columns_keep_their_space(ctest_t *test) {
    build_with_wrappers(test, "List", 3, false);
    check_padded_after(test, slot_first, slot_second);
    check_padded_after(test, slot_third, slot_last);
    build_with_wrappers(test, "List", 1, false);
    set_text(test, slot_wrap_one, "align", "center");
    set_text(test, slot_wrap_one, "justify", "center");
    jui_engine_frame(&engine);
    const JuiDraw *one = text_draw_of(slot_first);
    const JuiDraw *two = text_draw_of(slot_second);
    uint32_t step = sdk_height(engine.frame.size[node_of(slot_first)]) + jui_host_token(sdk_token_border_width);
    CHECK(test, one != 0 && two != 0);
    if (one != 0 && two != 0) {
        CHECK_EQ_U64(test, sdk_top(two->point) - sdk_top(one->point), step);
    }
}

static void a_hidden_sibling_still_counts_as_rows(ctest_t *test) {
    static const uint32_t wrapped[] = {slot_extra, slot_inner};
    static const uint32_t outer[] = {slot_first, slot_wrap_one, slot_last};
    start_rows(test);
    add_text(test, slot_first, "first", "First");
    add_part(test, slot_extra, "empty", "Column");
    add_text(test, slot_last, "last", "Last");
    add_inner_rows(test, "List", false);
    add_part(test, slot_wrap_one, "wrap", "Column");
    set_children(test, slot_wrap_one, wrapped, 2);
    set_children(test, slot_root, outer, 3);
    jui_engine_frame(&engine);
    uint32_t step = sdk_height(engine.frame.size[node_of(slot_first)]) + jui_host_token(sdk_token_border_width);
    const JuiDraw *one = text_draw_of(slot_first);
    const JuiDraw *two = text_draw_of(slot_second);
    const JuiDraw *four = text_draw_of(slot_last);
    CHECK(test, one != 0 && two != 0 && four != 0);
    if (one != 0 && two != 0 && four != 0) {
        CHECK_EQ_U64(test, sdk_top(two->point) - sdk_top(one->point), step);
        CHECK_EQ_U64(test, sdk_top(four->point) - sdk_top(two->point), step * 2);
    }
}

static void two_inner_lists_keep_their_space(ctest_t *test) {
    static const uint32_t second_list[] = {slot_extra};
    static const uint32_t wrapped[] = {slot_inner, slot_other};
    static const uint32_t outer[] = {slot_first, slot_wrap_one, slot_last};
    start_rows(test);
    add_text(test, slot_first, "first", "First");
    add_text(test, slot_last, "last", "Last");
    add_inner_rows(test, "List", false);
    add_part(test, slot_other, "other", "List");
    set_flag(test, slot_other, "juiRows", true);
    add_text(test, slot_extra, "extra", "Extra");
    set_children(test, slot_other, second_list, 1);
    add_part(test, slot_wrap_one, "wrap", "Column");
    set_children(test, slot_wrap_one, wrapped, 2);
    set_children(test, slot_root, outer, 3);
    jui_engine_frame(&engine);
    check_padded_after(test, slot_first, slot_second);
    check_padded_after(test, slot_extra, slot_last);
}

static void rows_without_lines_touch(ctest_t *test) {
    static const uint32_t kids[] = {slot_first, slot_last};
    static const char *const kinds[] = {"Column", "List"};
    for (uint32_t kind = 0; kind < 2; kind++) {
        start_rows_kind(test, kinds[kind]);
        set_flag(test, slot_root, "juiRowLines", false);
        add_text(test, slot_first, "first", "First");
        add_text(test, slot_last, "last", "Last");
        set_children(test, slot_root, kids, 2);
        jui_engine_frame(&engine);
        const JuiDraw *one = text_draw_of(slot_first);
        const JuiDraw *two = text_draw_of(slot_last);
        CHECK(test, one != 0 && two != 0);
        if (one != 0 && two != 0) {
            CHECK_EQ_U64(test, sdk_top(two->point) - sdk_top(one->point), sdk_height(engine.frame.size[node_of(slot_first)]));
        }
        CHECK_EQ_U64(test, divider_count(), 0);
    }
}

static void one_row_has_the_same_height_as_with_lines(ctest_t *test) {
    static const uint32_t kids[] = {slot_first};
    uint32_t with_lines = 0;
    for (uint32_t plain = 0; plain < 2; plain++) {
        start_rows_kind(test, "List");
        if (plain != 0) {
            set_flag(test, slot_root, "juiRowLines", false);
        }
        add_text(test, slot_first, "first", "First");
        set_children(test, slot_root, kids, 1);
        jui_engine_frame(&engine);
        if (plain == 0) {
            with_lines = sdk_height(engine.frame.size[node_of(slot_first)]);
        } else {
            CHECK_EQ_U64(test, sdk_height(engine.frame.size[node_of(slot_first)]), with_lines);
            CHECK_EQ_U64(test, divider_count(), 0);
        }
    }
}

static void a_vanished_row_leaves_no_gap_without_lines(ctest_t *test) {
    static const uint32_t kids[] = {slot_first, slot_wrap_one, slot_last};
    start_rows(test);
    set_flag(test, slot_root, "juiRowLines", false);
    add_text(test, slot_first, "first", "First");
    add_part(test, slot_wrap_one, "empty", "Column");
    add_text(test, slot_last, "last", "Last");
    set_children(test, slot_root, kids, 3);
    jui_engine_frame(&engine);
    const JuiDraw *one = text_draw_of(slot_first);
    const JuiDraw *two = text_draw_of(slot_last);
    CHECK(test, one != 0 && two != 0);
    if (one != 0 && two != 0) {
        CHECK_EQ_U64(test, sdk_top(two->point) - sdk_top(one->point), sdk_height(engine.frame.size[node_of(slot_first)]));
    }
    CHECK_EQ_U64(test, divider_count(), 0);
}

static void lines_true_and_missing_are_the_same(ctest_t *test) {
    static const uint32_t kids[] = {slot_first, slot_last};
    uint64_t missing = 0;
    for (uint32_t written = 0; written < 2; written++) {
        start_rows(test);
        if (written != 0) {
            set_flag(test, slot_root, "juiRowLines", true);
        }
        add_text(test, slot_first, "first", "First");
        add_text(test, slot_last, "last", "Last");
        set_children(test, slot_root, kids, 2);
        jui_engine_frame(&engine);
        if (written == 0) {
            missing = engine.frame.digest;
            CHECK_EQ_U64(test, divider_count(), 1);
        } else {
            CHECK_EQ_U64(test, engine.frame.digest, missing);
        }
    }
}

CTEST_SUITE("rows",
            { "direct_and_plain_columns_match", direct_and_plain_columns_match },
            { "a_column_with_a_heading_keeps_its_space", a_column_with_a_heading_keeps_its_space },
            { "an_empty_inner_list_takes_no_room", an_empty_inner_list_takes_no_room },
            { "only_deeper_columns_keep_their_space", only_deeper_columns_keep_their_space },
            { "a_hidden_sibling_still_counts_as_rows", a_hidden_sibling_still_counts_as_rows },
            { "two_inner_lists_keep_their_space", two_inner_lists_keep_their_space },
            { "rows_without_lines_touch", rows_without_lines_touch },
            { "one_row_has_the_same_height_as_with_lines", one_row_has_the_same_height_as_with_lines },
            { "a_vanished_row_leaves_no_gap_without_lines", a_vanished_row_leaves_no_gap_without_lines },
            { "lines_true_and_missing_are_the_same", lines_true_and_missing_are_the_same })
