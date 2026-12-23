#include <stdio.h>
#include <string.h>

#include "core/a11y/a11y.h"
#include "core/frame/names.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_list,
    slot_item,
    slot_pay,
    agent_catalog = 1,
    agent_hash = 0xacc,
    item_total = 40,
    item_bytes = 500,
    last_item = item_total - 1,
    view_width = 400,
    view_height = 200,
    wheel_step = 7,
    wheel_rounds = 80,
    start_time = 1000000,
    move_time = 8000,
    settle_rounds = 100,
    program_bytes = 256,
    answer_bytes = 512
};

static JuiEngine engine;
static JuiA11yMirror mirror;
static char path[32];
static char long_text[item_bytes + 1];
static RecordsProgramWriter writer;
static uint8_t program[program_bytes];
static _Alignas(8) uint8_t answer[answer_bytes];

static const char *text_of(uint32_t index) {
    memset(long_text, 'a' + (int)(index % 26), item_bytes);
    long_text[0] = (char)('0' + index / 10);
    long_text[1] = (char)('0' + index % 10);
    return long_text;
}

static void name_item(uint32_t index, const char *text) {
    snprintf(path, sizeof path, "/items/%u/name", index);
    kit_data_text(&engine, path, text);
}

static void items_screen(void) {
    static const uint32_t children[] = {slot_list, slot_pay};
    jui_engine_init(&engine);
    jui_a11y_reset(&mirror);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_list, "list", "List");
    kit_number(&engine, slot_list, "weight", 1);
    kit_template(&engine, slot_list, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_component(&engine, slot_pay, "pay", "Text");
    kit_text(&engine, slot_pay, "text", "Close the shift");
    for (uint32_t i = 0; i < item_total; i++) {
        name_item(i, text_of(i));
    }
    jui_engine_frame(&engine);
}

static uint32_t entry_of_item(uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t row = frame->row[frame->a11y[i].node];
        bool item = jui_component_slot_id(&engine.tables, row) == slot_item;
        if (item && seen++ == index) {
            return i;
        }
    }
    return UINT32_MAX;
}

static JuiBytes name_of(uint32_t entry) {
    const JuiA11y *kept = &engine.frame.a11y[entry];
    return jui_frame_name(&engine, kept->node, kept->text_offset, kept->text_length);
}

static bool overlaps(int64_t start, uint32_t length, int64_t other, uint32_t room) {
    return start < other + room && start + length > other;
}

static bool in_every_view(const JuiDraw *draw) {
    const JuiFrame *frame = &engine.frame;
    JuiShift shift = jui_frame_content_shift(frame, draw->node);
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (!jui_frame_within(frame, draw->node, scroll->node)) {
            continue;
        }
        JuiShift own = jui_frame_content_shift(frame, scroll->node);
        int64_t left = (int64_t)sdk_left(scroll->rect.point) - own.across;
        int64_t top = (int64_t)sdk_top(scroll->rect.point) - own.down;
        bool across = overlaps((int64_t)sdk_left(draw->point) - shift.across, sdk_width(draw->size), left, sdk_width(scroll->rect.size));
        bool down = overlaps((int64_t)sdk_top(draw->point) - shift.down, sdk_height(draw->size), top, sdk_height(scroll->rect.size));
        if (!across || !down) {
            return false;
        }
    }
    return true;
}

typedef struct {
    uint32_t shown;
    uint32_t empty;
    uint32_t spare;
    uint32_t unmarked;
} Draws;

static Draws count_draws(void) {
    const JuiFrame *frame = &engine.frame;
    Draws draws = {0, 0, 0, 0};
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind != jui_draw_text) {
            continue;
        }
        bool seen = in_every_view(draw);
        draws.shown += seen ? 1 : 0;
        draws.empty += seen && draw->text_length == 0 ? 1 : 0;
        draws.unmarked += seen == (draw->text_offset == jui_text_unread) ? 1 : 0;
        draws.spare += !seen && draw->text_length > 0 ? 1 : 0;
    }
    return draws;
}

static void check_frame(ctest_t *test) {
    jui_engine_frame(&engine);
    Draws draws = count_draws();
    CHECK_EQ_U64(test, draws.empty, 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK(test, draws.shown > 1);
    CHECK(test, draws.spare <= 1);
    CHECK(test, draws.unmarked <= 1);
}

static void only_shown_text_takes_the_frames_room(ctest_t *test) {
    items_screen();
    check_frame(test);
    CHECK(test, engine.frame.text_used < 3 * item_bytes);
    CHECK_EQ_U64(test, engine.frame.a11y_count, item_total + 3);
}

static void a_row_has_its_text_in_the_frame_it_scrolls_into(ctest_t *test) {
    items_screen();
    for (uint32_t i = 0; i < wheel_rounds; i++) {
        kit_scroll(&engine, 50, 50, wheel_step);
        check_frame(test);
    }
    kit_scroll(&engine, 50, 50, 100000);
    check_frame(test);
    for (uint32_t i = 0; i < wheel_rounds; i++) {
        kit_scroll(&engine, 50, 50, -wheel_step);
        check_frame(test);
    }
}

static void a_pull_past_the_end_keeps_to_the_shown_rows(ctest_t *test) {
    items_screen();
    kit_preferences(&engine, records_motion_full, records_scroll_ios);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 10, start_time});
    bool pulled = false;
    for (uint32_t i = 1; i <= 16; i++) {
        kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 10 + i * 10, start_time + i * move_time});
        check_frame(test);
        pulled = pulled || engine.drag.over != 0;
    }
    CHECK(test, pulled);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 170, start_time + 17 * move_time});
    for (uint32_t i = 0; i < settle_rounds; i++) {
        kit_tick(&engine, start_time + (18 + i) * move_time);
        check_frame(test);
    }
}

static void a_name_outside_the_view_is_complete(ctest_t *test) {
    items_screen();
    for (uint32_t i = 0; i < item_total; i++) {
        uint32_t entry = entry_of_item(i);
        CHECK(test, entry != UINT32_MAX && kit_text_is(name_of(entry), text_of(i)));
    }
}

static bool told(const char *text) {
    size_t length = strlen(text);
    for (uint32_t i = 0; i + length <= mirror.length; i++) {
        if (memcmp(mirror.bytes + i, text, length) == 0) {
            return true;
        }
    }
    return false;
}

static void tell_all(ctest_t *test) {
    for (uint32_t i = 0; i < settle_rounds && jui_a11y_update(&mirror, &engine) > 0; i++) {
    }
    CHECK(test, !mirror.pending);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
}

static void a_change_outside_the_view_is_told(ctest_t *test) {
    items_screen();
    tell_all(test);
    uint64_t before = engine.frame.digest;
    static char text[item_bytes + 1];
    memcpy(text, text_of(last_item), sizeof text);
    text[0] = long_text[1];
    text[1] = long_text[0];
    name_item(last_item, text);
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.digest != before);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, told(text));
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
}

static void a_change_after_the_frame_waits_for_the_next(ctest_t *test) {
    items_screen();
    tell_all(test);
    name_item(last_item, "Paid at the bar");
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
    CHECK(test, mirror.pending);
    kit_data_length(&engine, "/items", 1);
    CHECK_EQ_U64(test, jui_a11y_update(&mirror, &engine), 0);
    CHECK(test, mirror.pending);
    jui_engine_frame(&engine);
    CHECK(test, jui_a11y_update(&mirror, &engine) > 0);
    CHECK(test, !told("Paid at the bar"));
}

static void a_part_reads_its_name_late(ctest_t *test) {
    items_screen();
    uint32_t node = kit_node_of(&engine, slot_pay);
    uint32_t used = engine.frame.text_used;
    uint32_t part = sdk_a11y_row(node, 0, 0, sdk_role_row);
    sdk_a11y_row_text(part, 0);
    const JuiA11yRow *kept = &engine.frame.a11y_rows.rows[part];
    CHECK_EQ_U64(test, engine.frame.text_used, used);
    CHECK(test, kit_text_is(jui_frame_name(&engine, node, kept->text_offset, kept->text_length), "Close the shift"));
}

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void ask_the_agent(void) {
    kit_catalog(&engine, agent_catalog, "https://example.com/account.json", agent_hash);
    records_program_reset(&writer);
    records_program_emit(&writer, records_op_object, 0, 0);
    text_op(records_op_call, "accountName");
    records_program_resolve(&writer, agent_catalog, RECORDS_NONE);
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    kit_program(&engine, slot_pay, "text", bytes);
    jui_engine_frame(&engine);
}

static void answer_it(const char *text) {
    RecordsWriter records;
    uint8_t value[program_bytes];
    records_program_reset(&writer);
    text_op(records_op_string, text);
    uint32_t length = records_program_finish(&writer, value, sizeof value);
    records_writer_open(&records, answer, sizeof answer, 1);
    RecordsFunctionResult *record = records_writer_start(&records, records_kind_function_result, 0);
    record->call_id = records_writer_tail(&records, "r1", 2);
    record->value = records_writer_tail(&records, value, length);
    record->message = records_writer_tail(&records, "", 0);
    kit_raw(&engine, answer, records_writer_finish(&records));
    jui_engine_frame(&engine);
}

static void an_agents_answer_is_not_asked_for_again(ctest_t *test) {
    items_screen();
    ask_the_agent();
    answer_it("Table nine");
    uint32_t calls = engine.routing.book.clock_now;
    tell_all(test);
    CHECK(test, calls > 0);
    CHECK_EQ_U64(test, engine.routing.book.clock_now, calls);
    const JuiFrame *frame = &engine.frame;
    uint32_t node = kit_node_of(&engine, slot_pay);
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        CHECK(test, frame->a11y[i].node != node || (frame->a11y[i].text_length == 10 && kit_text_is(name_of(i), "Table nine")));
    }
}

static void fields_screen(void) {
    items_screen();
    kit_component(&engine, slot_item, "item", "TextField");
    kit_bound(&engine, slot_item, "label", "name");
    kit_bound(&engine, slot_item, "value", "note");
    for (uint32_t i = 0; i < item_total; i++) {
        snprintf(path, sizeof path, "/items/%u/note", i);
        kit_data_text(&engine, path, "Window seat");
    }
    jui_engine_frame(&engine);
}

static uint32_t check_fields(ctest_t *test) {
    check_frame(test);
    uint32_t told_of = 0;
    for (uint32_t i = 0; i < item_total; i++) {
        uint32_t entry = entry_of_item(i);
        if (entry == UINT32_MAX) {
            continue;
        }
        const JuiA11y *field = &engine.frame.a11y[entry];
        told_of++;
        CHECK_EQ_U64(test, field->role, sdk_role_textbox);
        CHECK_EQ_U64(test, field->flags & sdk_a11y_shortened, 0);
        CHECK(test, kit_text_is((JuiBytes){engine.frame.text + field->value_offset, field->value_length}, "Window seat"));
    }
    return told_of;
}

static void a_field_out_of_view_can_still_be_edited(ctest_t *test) {
    fields_screen();
    CHECK_EQ_U64(test, check_fields(test), item_total);
    kit_scroll(&engine, 50, 50, 100000);
    CHECK(test, check_fields(test) > 1);
    kit_scroll(&engine, 50, 50, -100000);
    CHECK_EQ_U64(test, check_fields(test), item_total);
}

CTEST_SUITE("unseen",
            { "only_shown_text_takes_the_frames_room", only_shown_text_takes_the_frames_room },
            { "a_row_has_its_text_in_the_frame_it_scrolls_into", a_row_has_its_text_in_the_frame_it_scrolls_into },
            { "a_pull_past_the_end_keeps_to_the_shown_rows", a_pull_past_the_end_keeps_to_the_shown_rows },
            { "a_name_outside_the_view_is_complete", a_name_outside_the_view_is_complete },
            { "a_change_outside_the_view_is_told", a_change_outside_the_view_is_told },
            { "a_change_after_the_frame_waits_for_the_next", a_change_after_the_frame_waits_for_the_next },
            { "a_part_reads_its_name_late", a_part_reads_its_name_late },
            { "an_agents_answer_is_not_asked_for_again", an_agents_answer_is_not_asked_for_again },
            { "a_field_out_of_view_can_still_be_edited", a_field_out_of_view_can_still_be_edited })
