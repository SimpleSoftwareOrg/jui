#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/refuse.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_filler,
    slot_label,
    slot_group,
    slot_item,
    filler_catalog = 1,
    filler_hash = 0x5eed0588,
    width = 390,
    height = 600,
    narrow = 100,
    batches = 40,
    node_groups = 25,
    node_items = 25,
    halves = 2,
    message_bytes = 96,
    line_bytes = 64,
    long_text = 1000,
    letters = 26,
    press_left = 20,
    press_top = 20
};

typedef enum {
    fill_draws,
    fill_points,
    fill_controls,
    fill_kinds,
    fill_text = fill_kinds,
    fill_every
} Fill;

static const uint32_t caps[fill_kinds] = {jui_draw_cap, jui_point_cap, jui_target_cap};
static JuiEngine engine;
static Fill filled;
static uint32_t amount;
static uint32_t amount_lowered;
static uint32_t paints;
static char last[message_bytes];
static uint32_t last_surface;

static uint32_t long_list;
static uint32_t acts;

static SdkSize filler_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none ? max : 0;
}

static void put_line(SdkNode node, SdkPoint point, uint32_t index) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < line_bytes; i++) {
        (void)sdk_scratch_put(i == 0 ? 'A' + index % letters : 'a');
    }
    sdk_text_draw(node, sdk_ref_scratch, point, sdk_style_body | sdk_text_one_line);
}

static void put_one(SdkNode node, SdkPoint point, SdkSize size, uint32_t index) {
    bool every = filled == fill_every;
    if (every || filled == fill_draws) {
        sdk_rect(point, size, sdk_box_card);
    }
    if (every || filled == fill_points) {
        (void)sdk_path_point(point);
    }
    if (every || filled == fill_controls) {
        sdk_focus(node, point, size);
    }
    if (every || filled == fill_text) {
        put_line(node, point, index);
    }
}

static void filler_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t wanted = engine.notice_height > 0 ? amount_lowered : amount;
    paints++;
    if (long_list > 0) {
        acts = sdk_acts(node, 0, long_list);
    }
    for (uint32_t i = 0; i < wanted; i++) {
        put_one(node, point, size, i);
    }
}

static const SdkComponent components[] = {{0, filler_measure, filler_paint, 0, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = filler_hash, .component_count = 1, .components = components};

static void fill(Fill kind, uint32_t count) {
    filled = kind;
    amount = count;
    amount_lowered = count;
}

static void page(void) {
    static const uint32_t children[] = {slot_filler};
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_typed(&engine, slot_filler, filler_catalog, 0);
}

static void start(void) {
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    kit_catalog(&engine, filler_catalog, "https://example.org/filler.json", filler_hash);
    (void)jui_engine_register(&engine, &package);
    page();
}

static uint32_t errors(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    uint32_t offset = 0;
    last_surface = RECORDS_NONE;
    while (offset < outbox.length && records_check(outbox.bytes + offset, outbox.length - offset) > 0) {
        const RecordsError *error = (const void *)(outbox.bytes + offset);
        if (error->header.kind == records_kind_error) {
            found++;
            last_surface = error->surface;
            memset(last, 0, sizeof last);
            memcpy(last, records_span_bytes(&error->header, error->message), error->message.length);
        }
        offset += error->header.length;
    }
    jui_engine_outbox_clear(&engine);
    return found;
}

static bool line_shown(void) {
    return engine.notice_height > 0;
}

static bool line_drawn(void) {
    const JuiFrame *frame = &engine.frame;
    const JuiDraw *words = &frame->draws[frame->draw_count - 1];
    return frame->draw_count > 0 && words->kind == jui_draw_text &&
           kit_text_is((JuiBytes){frame->text + words->text_offset, words->text_length}, "Some content is not shown");
}

static void records_and_frame(uint32_t batch) {
    kit_data_number(&engine, "/batch", batch);
    jui_engine_frame(&engine);
}

static void a_limit_is_told_one_past_its_last_place(ctest_t *test) {
    static const char *const told[fill_kinds] = {"drawn parts in a frame; the rest is left out", "chart points in a frame; the rest is left out",
                                                 "controls in a frame; the rest is left out"};
    for (uint32_t kind = 0; kind < fill_kinds; kind++) {
        fill(kind, caps[kind]);
        start();
        jui_engine_frame(&engine);
        CHECK(test, !line_shown());
        CHECK_EQ_U64(test, errors(), 0);
        fill(kind, caps[kind] + 1);
        records_and_frame(1);
        CHECK(test, line_shown());
        CHECK_EQ_U64(test, errors(), 1);
        CHECK_EQ_U64(test, last_surface, kit_surface);
        CHECK(test, strncmp(last, "At most ", strlen("At most ")) == 0 && strstr(last, told[kind]) != 0);
    }
}

static void a_list_too_long_to_sort_is_told_to_the_agent_only(ctest_t *test) {
    static const char want[] = "At most 256 rows without `action` are sorted or filtered";
    fill(fill_draws, 1);
    long_list = 256;
    start();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, acts, 0);
    CHECK_EQ_U64(test, errors(), 1);
    CHECK(test, strcmp((const char *)last, want) == 0);
    CHECK(test, !line_shown());
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    records_and_frame(1);
    CHECK_EQ_U64(test, errors(), 0);
    long_list = 0;
}

static void the_frame_that_finds_the_loss_shows_the_line(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    jui_engine_frame(&engine);
    const JuiFrame *frame = &engine.frame;
    const JuiDraw *words = &frame->draws[frame->draw_count - 1];
    CHECK(test, line_shown());
    CHECK_EQ_U64(test, sdk_height(engine.viewport) + engine.notice_height, height);
    CHECK_EQ_U64(test, sdk_height(jui_frame_window(&engine)), height);
    CHECK_EQ_U64(test, sdk_height(frame->max[0]), height - engine.notice_height);
    CHECK_EQ_U64(test, frame->draw_count, jui_draw_cap);
    CHECK_EQ_U64(test, words->kind, jui_draw_text);
    CHECK(test, kit_text_is((JuiBytes){frame->text + words->text_offset, words->text_length}, "Some content is not shown"));
    CHECK(test, sdk_top(words->point) >= sdk_height(engine.viewport));
    CHECK(test, sdk_top(words->point) + sdk_height(words->size) <= height);
}

static void a_reader_hears_it_and_tab_passes_it(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    jui_engine_frame(&engine);
    const JuiA11yRow *row = &engine.frame.a11y_rows.rows[0];
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 1);
    CHECK_EQ_U64(test, row->role, sdk_role_status);
    CHECK(test, (row->flags & sdk_a11y_live_polite) != 0);
    CHECK(test, kit_text_is((JuiBytes){engine.frame.text + row->text_offset, row->text_length}, "Some content is not shown"));
    CHECK_EQ_U64(test, engine.frame.target_count, 0);
}

static void full_text_bytes_leave_room_for_the_line(ctest_t *test) {
    fill(fill_text, jui_frame_text_bytes / line_bytes * halves);
    start();
    jui_engine_frame(&engine);
    CHECK(test, line_shown() && line_drawn());
    CHECK(test, engine.frame.text_used <= jui_frame_text_bytes);
    CHECK_EQ_U64(test, errors(), 1);
    CHECK_EQ_U64(test, last_surface, kit_surface);
    CHECK(test, strstr(last, "bytes of text") != 0);
}

static void several_full_stores_are_one_line_and_an_error_each(ctest_t *test) {
    fill(fill_every, jui_point_cap + 1);
    start();
    jui_engine_frame(&engine);
    CHECK(test, line_shown() && line_drawn());
    CHECK_EQ_U64(test, engine.frame.draw_count, jui_draw_cap);
    CHECK_EQ_U64(test, errors(), 4);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors(), 0);
}

static void an_error_without_room_goes_out_later(ctest_t *test) {
    fill(fill_draws, 1);
    start();
    jui_engine_frame(&engine);
    while (records_writer_start(&engine.writer, records_kind_error, 0) != 0 && records_writer_finish(&engine.writer) > 0) {
    }
    fill(fill_draws, jui_draw_cap + 1);
    records_and_frame(1);
    CHECK(test, line_drawn());
    memset(last, 0, sizeof last);
    errors();
    CHECK(test, strstr(last, "drawn parts") == 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors(), 1);
    CHECK(test, strstr(last, "drawn parts") != 0);
}

static void a_page_without_a_root_shows_the_line(ctest_t *test) {
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    kit_create(&engine);
    engine.notices[kit_surface].incomplete = true;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.nodes, 0);
    CHECK(test, line_shown() && line_drawn());
}

static void the_same_loss_is_told_once(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    for (uint32_t batch = 0; batch < batches; batch++) {
        records_and_frame(batch);
    }
    CHECK_EQ_U64(test, errors(), 1);
    fill(fill_draws, 1);
    records_and_frame(0);
    CHECK(test, !line_shown());
    fill(fill_draws, jui_draw_cap + 1);
    records_and_frame(1);
    CHECK(test, line_shown());
    CHECK_EQ_U64(test, errors(), 1);
}

static void a_page_at_rest_draws_and_sends_nothing(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors(), 1);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    CHECK(test, !jui_engine_due(&engine));
    uint64_t digest = engine.frame.digest;
    uint32_t before = paints;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, paints, before + 1);
    CHECK_EQ_U64(test, engine.frame.digest, digest);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static uint32_t turns_over_batches(bool alternating) {
    uint32_t turns = 0;
    bool shown = false;
    for (uint32_t batch = 0; batch < batches; batch++) {
        if (alternating) {
            fill(fill_draws, batch % halves == 0 ? jui_draw_cap + 1 : 1);
        }
        records_and_frame(batch);
        turns += line_shown() != shown ? 1 : 0;
        shown = line_shown();
    }
    return turns;
}

static void a_stream_at_the_edge_does_not_blink(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    amount_lowered = 1;
    start();
    CHECK_EQ_U64(test, turns_over_batches(false), 1);
    CHECK(test, line_shown());
    CHECK_EQ_U64(test, errors(), 1);
    start();
    CHECK_EQ_U64(test, turns_over_batches(true), 3);
    CHECK(test, line_shown());
}

static void the_height_waits_for_the_lift(ctest_t *test) {
    fill(fill_draws, 1);
    start();
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_down, press_left, press_top);
    fill(fill_draws, jui_draw_cap + 1);
    records_and_frame(1);
    CHECK(test, !line_shown());
    CHECK_EQ_U64(test, sdk_height(engine.viewport), height);
    CHECK_EQ_U64(test, errors(), 1);
    kit_pointer(&engine, records_pointer_up, press_left, press_top);
    jui_engine_frame(&engine);
    CHECK(test, line_shown());
    kit_pointer(&engine, records_pointer_down, press_left, press_top);
    fill(fill_draws, 1);
    records_and_frame(2);
    CHECK(test, line_shown());
    kit_pointer(&engine, records_pointer_up, press_left, press_top);
    jui_engine_frame(&engine);
    CHECK(test, !line_shown());
}

static void a_surface_created_anew_starts_clean(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    CHECK_EQ_U64(test, turns_over_batches(true), 3);
    errors();
    kit_delete(&engine);
    fill(fill_draws, 1);
    page();
    jui_engine_frame(&engine);
    CHECK(test, !line_shown());
    CHECK_EQ_U64(test, sdk_height(engine.viewport), height);
    fill(fill_draws, jui_draw_cap + 1);
    records_and_frame(1);
    CHECK(test, line_shown());
    CHECK_EQ_U64(test, errors(), 1);
}

static void a_narrow_window_wraps_the_words(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    jui_engine_frame(&engine);
    uint32_t one = engine.notice_height;
    kit_viewport(&engine, narrow, height);
    jui_engine_frame(&engine);
    CHECK(test, engine.notice_height > one);
    CHECK_EQ_U64(test, jui_frame_window(&engine), sdk_size(narrow, height));
    CHECK_EQ_U64(test, sdk_height(engine.frame.max[0]) + engine.notice_height, height);
}

static void put_rows(const char *path, uint32_t count) {
    char item_path[line_bytes];
    kit_data_length(&engine, path, count);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t len = (uint32_t)strlen(path);
        memcpy(item_path, path, len);
        item_path[len++] = '/';
        if (index >= 10) {
            item_path[len++] = (char)('0' + index / 10);
        }
        item_path[len++] = (char)('0' + index % 10);
        item_path[len] = 0;
        kit_data_text(&engine, item_path, "x");
    }
}

static void node_page(void) {
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Column");
    kit_template(&engine, slot_root, slot_group, "/groups");
    kit_component(&engine, slot_group, "group", "Column");
    kit_template(&engine, slot_group, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_text(&engine, slot_item, "text", "x");
    put_rows("/groups", node_groups);
    put_rows("/items", node_items);
    jui_engine_frame(&engine);
}

static void check_node_loss(ctest_t *test) {
    CHECK_EQ_U64(test, engine.frame.nodes, jui_frame_node_cap);
    CHECK(test, engine.frame.refused > 0);
    CHECK(test, line_shown() && line_drawn());
    CHECK_EQ_U64(test, errors(), 1);
    CHECK_EQ_U64(test, last_surface, kit_surface);
}

static void too_many_nodes_shows_the_line_and_tells_once(ctest_t *test) {
    node_page();
    check_node_loss(test);
    CHECK(test, strcmp(last, "At most 512 components in a frame; the rest is left out") == 0);
    for (uint32_t batch = 0; batch < batches; batch++) {
        records_and_frame(batch);
    }
    CHECK(test, line_shown() && line_drawn());
    CHECK_EQ_U64(test, errors(), 0);
    put_rows("/items", 1);
    jui_engine_frame(&engine);
    CHECK(test, !line_shown());
    CHECK_EQ_U64(test, errors(), 0);
    put_rows("/items", node_items);
    jui_engine_frame(&engine);
    check_node_loss(test);
}

static void a_record_that_found_no_room_shows_the_line(ctest_t *test) {
    fill(fill_draws, 1);
    start();
    kit_component(&engine, slot_label, "label", "Text");
    jui_engine_frame(&engine);
    CHECK(test, !line_shown());
    static char text[long_text + 1];
    memset(text, 'a', long_text);
    JuiApplyStatus status = jui_apply_ok;
    for (uint32_t slot = slot_label + 1; slot < records_cap_component && status == jui_apply_ok; slot++) {
        kit_component(&engine, slot, "more", "Text");
        status = kit_text(&engine, slot, "text", text);
    }
    CHECK_EQ_U64(test, status, jui_apply_full);
    jui_engine_frame(&engine);
    CHECK(test, line_shown());
}

static void the_line_goes_with_its_page_under_a_held_finger(ctest_t *test) {
    fill(fill_draws, jui_draw_cap + 1);
    start();
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_down, press_left, press_top);
    jui_engine_frame(&engine);
    CHECK(test, line_shown());
    kit_delete(&engine);
    fill(fill_draws, 1);
    jui_engine_frame(&engine);
    CHECK(test, !line_shown());
    page();
    jui_engine_frame(&engine);
    CHECK(test, !line_shown() && !line_drawn());
    CHECK_EQ_U64(test, sdk_height(engine.viewport), height);
}

CTEST_SUITE("notice",
            {"a_limit_is_told_one_past_its_last_place", a_limit_is_told_one_past_its_last_place},
            { "a_list_too_long_to_sort_is_told_to_the_agent_only", a_list_too_long_to_sort_is_told_to_the_agent_only },
            {"the_frame_that_finds_the_loss_shows_the_line", the_frame_that_finds_the_loss_shows_the_line},
            {"a_reader_hears_it_and_tab_passes_it", a_reader_hears_it_and_tab_passes_it},
            {"full_text_bytes_leave_room_for_the_line", full_text_bytes_leave_room_for_the_line},
            {"several_full_stores_are_one_line_and_an_error_each", several_full_stores_are_one_line_and_an_error_each},
            {"an_error_without_room_goes_out_later", an_error_without_room_goes_out_later},
            {"a_page_without_a_root_shows_the_line", a_page_without_a_root_shows_the_line},
            {"the_same_loss_is_told_once", the_same_loss_is_told_once},
            {"a_page_at_rest_draws_and_sends_nothing", a_page_at_rest_draws_and_sends_nothing},
            {"a_stream_at_the_edge_does_not_blink", a_stream_at_the_edge_does_not_blink},
            {"the_height_waits_for_the_lift", the_height_waits_for_the_lift},
            {"a_surface_created_anew_starts_clean", a_surface_created_anew_starts_clean},
            {"a_narrow_window_wraps_the_words", a_narrow_window_wraps_the_words},
            {"too_many_nodes_shows_the_line_and_tells_once", too_many_nodes_shows_the_line_and_tells_once},
            {"a_record_that_found_no_room_shows_the_line", a_record_that_found_no_room_shows_the_line},
            {"the_line_goes_with_its_page_under_a_held_finger", the_line_goes_with_its_page_under_a_held_finger})
