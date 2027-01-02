#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "core/host/host.h"
#include "core/sdk/sdk.h"
#include "platform/web/host/host.h"
#include "records/program.h"
#include "records/records.h"
#include "theme/theme_axes.h"

static RecordsWriter writer;
static uint32_t used;

static void *start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void end(void) {
    used = records_writer_finish(&writer) > 0 ? writer.used : 0;
}

static void open_inbox(void) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
}

static void put_surface(void) {
    open_inbox();
    RecordsViewport *viewport = start(records_kind_viewport);
    viewport->width = 200;
    viewport->height = 100;
    viewport->scale = 1024;
    end();
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    end();
    RecordsSurfaceCreate *surface = start(records_kind_surface_create);
    surface->surface_id = text("main");
    end();
}

static void put_component(uint32_t slot, const char *name, const char *type) {
    RecordsComponent *component = start(records_kind_component);
    component->component = slot;
    component->type = RECORDS_NONE;
    component->component_id = text(name);
    component->type_name = text(type);
    end();
}

static void put_words(uint32_t slot, const char *words) {
    RecordsProperty *property = start(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = text("text");
    property->text = text(words);
    end();
}

static void put_screen(void) {
    put_surface();
    put_component(0, "root", "Text");
    put_words(0, "Hello");
}

static uint32_t operations[host_op_atlas_tile + 1];
static uint32_t last_clear;
static uint32_t last_cursor;
static uint32_t last_page;

static void take_commands(void) {
    const uint32_t *commands = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        uint32_t operation = commands[i * host_command_words];
        operations[operation <= host_op_atlas_tile ? operation : 0]++;
        last_page = operation == host_op_atlas ? commands[i * host_command_words + 3] : last_page;
        last_cursor = operation == host_op_cursor ? commands[i * host_command_words + 1] : last_cursor;
        last_clear = operation == host_op_draw ? commands[i * host_command_words + 3] : last_clear;
    }
}

static void drives_a_frame_through_the_host(ctest_t *test) {
    jui_web_start();
    memset(operations, 0, sizeof operations);
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    uint32_t frames = 0;
    uint32_t answer = jui_web_frame();
    CHECK(test, (answer & 1) != 0);
    for (; (answer & 2) != 0 && frames < 64; frames++) {
        take_commands();
        answer = jui_web_frame();
    }
    take_commands();
    CHECK(test, frames < 64);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    CHECK(test, operations[host_op_atlas] > 0);
    CHECK_EQ_U64(test, operations[host_op_viewport], frames + 1);
    CHECK_EQ_U64(test, operations[host_op_a11y], 1);
    CHECK(test, operations[host_op_draw] >= 1);
    CHECK_EQ_U64(test, last_clear >> 24, 255);
    CHECK_EQ_U64(test, jui_core_a11y()->known, 1);
    CHECK(test, jui_web_digest(0) != 0 || jui_web_digest(1) != 0);
    CHECK_EQ_U64(test, jui_web_outbox_take(), 0);
}

static void settle(void) {
    for (uint32_t frames = 0; frames < 64 && jui_web_frame() != 0; frames++) {
        take_commands();
    }
    take_commands();
}

static void the_places_of_the_signs_outlast_the_fonts(ctest_t *test) {
    jui_web_start();
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    settle();
    CHECK_EQ_U64(test, last_page, jui_core_atlas_side);
    uint32_t page = jui_web_signs_ready();
    CHECK(test, page > jui_core_atlas_side);
    jui_web_font_clear();
    settle();
    CHECK_EQ_U64(test, last_page, page);
}

static void picks_the_theme_family_and_density_at_start(ctest_t *test) {
    jui_web_start();
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_DENSITY_COMFORTABLE), 1);
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    settle();
    CHECK_EQ_U64(test, jui_host_theme_id(), JUI_THEME_ID_MATERIAL);
    uint32_t comfortable = jui_host_token(sdk_token_control_height);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_DENSITY_COMPACT), 1);
    CHECK(test, jui_web_frame() != 0);
    settle();
    CHECK(test, jui_host_token(sdk_token_control_height) < comfortable);
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_COUNT, JUI_THEME_DENSITY_COMPACT), 0);
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COUNT), 0);
    CHECK_EQ_U64(test, jui_host_theme_id(), JUI_THEME_ID_MATERIAL);
    CHECK_EQ_U64(test, jui_web_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE), 1);
    CHECK_EQ_U64(test, jui_host_theme_id(), JUI_THEME_ID_ANT);
}

static void exports_the_replay_ring_in_slices(ctest_t *test) {
    jui_web_start();
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    CHECK(test, (jui_web_frame() & 1) != 0);
    take_commands();
    uint32_t size = jui_web_replay_size();
    CHECK(test, size > sizeof(JuiReplayHeader) && size < jui_web_inbox_capacity());
    CHECK_EQ_U64(test, jui_web_replay_export(0), size);
    JuiReplayHeader header;
    JuiBytes log = {jui_core_inbox(), size};
    CHECK(test, jui_replay_header(log, &header) && header.entries > 0);
    CHECK_EQ_U64(test, jui_web_replay_export(size), 0);
}

static void a_recording_says_first_that_the_regex_is_not_there_yet(ctest_t *test) {
    jui_web_start();
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    JuiBytes log = {jui_core_inbox(), jui_web_replay_export(0)};
    JuiReplayEntry entry;
    JuiReplayPackages packages = {0, 0};
    uint32_t offset = 0;
    CHECK(test, jui_replay_next(log, &offset, &entry));
    CHECK_EQ_U64(test, entry.kind, jui_replay_package);
    memcpy(&packages, entry.bytes.bytes, sizeof packages);
    CHECK_EQ_U64(test, packages.bound, jui_eval_no_regex);
}

static void asks_for_a_package_and_refuses_outside_windows(ctest_t *test) {
    jui_web_start();
    (void)jui_web_commands_take();
    open_inbox();
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog = 2;
    catalog->catalog_id = text("https://example.org/chart.json");
    end();
    CHECK_EQ_U64(test, jui_web_accept(used), 1);
    const uint32_t *commands = host_commands();
    CHECK_EQ_U64(test, jui_web_commands_take(), 1);
    CHECK_EQ_U64(test, commands[0], host_op_catalog);
    CHECK_EQ_U64(test, commands[2], 30);
    CHECK_EQ_U64(test, jui_web_package_register(jui_core_package_slots, 64), 1);
    CHECK_EQ_U64(test, jui_web_package_register(1, 64), 4);
    CHECK_EQ_U64(test, jui_web_package_register(10, 64), 4);
    CHECK_EQ_U64(test, jui_web_package_register(jui_core_package_slots - 1, jui_core_windows[0].start), 4);
}

static uint32_t reserved;

static void reserve_icons(void) {
    reserved = jui_web_font_reserve(jui_font_icons, 64);
}

static void takes_fonts_only_through_the_window(ctest_t *test) {
    jui_web_start();
    CHECK_EQ_U64(test, jui_web_font_window_bytes(), jui_core_font_window_bytes);
    CHECK_EQ_U64(test, jui_web_font_reserve(jui_font_file_count, 64), 0);
    CHECK_EQ_U64(test, jui_web_font_reserve(jui_font_icons, jui_core_font_window_bytes + 1), 0);
    CHECK_EQ_U64(test, jui_web_font_commit(jui_font_icons), jui_core_font_unreserved);
    reserve_icons();
    CHECK_EQ_U64(test, jui_web_font_commit(jui_font_noto_regular), jui_core_font_unreserved);
    reserve_icons();
    CHECK_EQ_U64(test, jui_web_font_commit(jui_font_icons), jui_core_font_refused);
    CHECK(test, !jui_fonts_present(jui_font_icons));
    jui_web_font_clear();
    CHECK_EQ_U64(test, jui_web_font_commit(jui_font_icons), jui_core_font_unreserved);
}

static void refuses_a_bad_record(ctest_t *test) {
    jui_web_start();
    open_inbox();
    RecordsSurfaceDelete *gone = start(records_kind_surface_delete);
    gone->surface = 3;
    end();
    CHECK_EQ_U64(test, jui_web_accept(used), 1u | 1u << jui_core_refused_bit);
    CHECK_EQ_U64(test, jui_web_accept(0), 0);
}

enum {
    note_text = 5,
    note_writes = 4
};

static uint32_t put_data(const char *path, const char *value) {
    open_inbox();
    RecordsDataWrite *write = start(records_kind_data_write);
    write->value = records_value_string;
    write->path = text(path);
    write->text = text(value);
    end();
    return jui_web_accept(used);
}

static char note[note_text + 1] = "12:00";
static uint8_t program[256];
static RecordsProgramWriter program_writer;

static void put_field(void) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)"/note", 5);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    open_inbox();
    RecordsComponent *component = start(records_kind_component);
    component->type = RECORDS_NONE;
    component->component_id = text("root");
    component->type_name = text("TextField");
    end();
    RecordsProperty *property = start(records_kind_property);
    property->key = RECORDS_NONE;
    property->value = records_value_program;
    property->key_name = text("value");
    property->text = records_writer_tail(&writer, program, length);
    end();
}

static void put_tab(void) {
    open_inbox();
    RecordsKey *key = start(records_kind_key);
    key->phase = records_key_down;
    key->code = records_key_named_base + records_named_tab;
    end();
}

static void tells_a_text_that_differs_in_one_letter(ctest_t *test) {
    jui_web_start();
    put_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5);
    CHECK_EQ_U64(test, put_data("/note", note), 1);
    put_field();
    CHECK_EQ_U64(test, jui_web_accept(used), 2);
    settle();
    put_tab();
    CHECK_EQ_U64(test, jui_web_accept(used), 1);
    settle();
    for (uint32_t write = 0; write < note_writes; write++) {
        memset(operations, 0, sizeof operations);
        note[note_text - 1] = write % 2 == 0 ? '1' : '2';
        CHECK_EQ_U64(test, put_data("/note", note), 1);
        settle();
        CHECK_EQ_U64(test, operations[host_op_ime_area], 1);
    }
}

static void even_split(ctest_t *test) {
    CHECK_EQ_U64(test, jui_core_share_of_extent(300, 3, 0), 100);
    CHECK_EQ_U64(test, jui_core_share_of_extent(300, 3, 2), 100);
}

static void remainder_goes_to_first_shares(ctest_t *test) {
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 0), 4);
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 1), 3);
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 2), 3);
}

static void shares_sum_to_extent(ctest_t *test) {
    uint32_t total = 0;
    for (uint32_t share_index = 0; share_index < 7; share_index++) {
        total += jui_core_share_of_extent(1001, 7, share_index);
    }
    CHECK_EQ_U64(test, total, 1001);
}

enum {
    long_rows = 30,
    flick_us = 16000,
    glide_frames = 600
};

static void put_long_screen(void) {
    uint32_t rows[long_rows];
    put_surface();
    put_component(0, "root", "Column");
    RecordsChildren *children = start(records_kind_children);
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = long_rows;
    children->key_name = text("children");
    for (uint32_t i = 0; i < long_rows; i++) {
        rows[i] = i + 1;
    }
    children->list = records_writer_tail(&writer, rows, sizeof rows);
    end();
    for (uint32_t i = 0; i < long_rows; i++) {
        put_component(rows[i], i % 2 == 0 ? "even" : "odd", "Text");
        put_words(rows[i], "Hello");
    }
}

static void point_at(uint32_t phase, uint32_t top, uint64_t time) {
    open_inbox();
    RecordsPointer *pointer = start(records_kind_pointer);
    pointer->time = time;
    pointer->phase = phase;
    pointer->pos_x = 50 * 64;
    pointer->pos_y = (int32_t)top * 64;
    end();
    (void)jui_web_accept(used);
}

static void step_to(uint64_t time) {
    open_inbox();
    RecordsFrame *frame = start(records_kind_frame);
    frame->time = time;
    end();
    (void)jui_web_accept(used);
    settle();
}

static uint64_t flick(void) {
    uint64_t time = flick_us;
    point_at(records_pointer_down, 90, time);
    for (uint32_t top = 70; top >= 30; top -= 20) {
        time += flick_us;
        point_at(records_pointer_move, top, time);
    }
    point_at(records_pointer_up, 30, time);
    settle();
    return time;
}

static void tells_the_page_once_when_a_glide_begins_and_ends(ctest_t *test) {
    jui_web_start();
    put_long_screen();
    CHECK_EQ_U64(test, jui_web_accept(used), 5 + 2 * long_rows);
    settle();
    memset(operations, 0, sizeof operations);
    uint64_t time = flick();
    CHECK_EQ_U64(test, operations[host_op_cursor], 1);
    CHECK_EQ_U64(test, last_cursor & jui_core_cursor_gliding, jui_core_cursor_gliding);
    step_to(time + flick_us);
    CHECK_EQ_U64(test, operations[host_op_cursor], 1);
    for (uint32_t i = 2; i < glide_frames; i++) {
        step_to(time + (uint64_t)i * flick_us);
    }
    CHECK_EQ_U64(test, operations[host_op_cursor], 2);
    CHECK_EQ_U64(test, last_cursor & jui_core_cursor_gliding, 0);
    CHECK_EQ_U64(test, jui_web_frame(), 0);
}

static void out_of_range_is_zero(ctest_t *test) {
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 0, 0), 0);
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 3), 0);
    CHECK_EQ_U64(test, jui_core_share_of_extent(UINT32_MAX, 1, 0), UINT32_MAX);
}

enum {
    long_note = 5000,
    presses = 4,
    press_us = 1000000
};

static char long_value[long_note + 1];

static void put_action(void) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"save", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"context", 7);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"note", 4);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)"/note", 5);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    records_program_emit(&program_writer, records_op_object, 2, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    RecordsProperty *property = start(records_kind_property);
    property->key = RECORDS_NONE;
    property->value = records_value_program;
    property->key_name = text("action");
    property->text = records_writer_tail(&writer, program, length);
    end();
}

static void put_pointer(uint32_t phase, uint64_t time) {
    RecordsPointer *pointer = start(records_kind_pointer);
    pointer->time = time;
    pointer->phase = phase;
    pointer->buttons = phase == records_pointer_down ? 1u : 0u;
    pointer->pos_x = 10 * 64;
    pointer->pos_y = 10 * 64;
    end();
}

static void put_button(void) {
    jui_web_start();
    put_surface();
    put_component(0, "root", "Button");
    put_action();
    (void)jui_web_accept(used);
}

static void each_action_has_the_whole_outbox(ctest_t *test) {
    put_button();
    memset(long_value, 'n', long_note);
    CHECK_EQ_U64(test, put_data("/note", long_value), 1);
    settle();
    open_inbox();
    for (uint32_t press = 1; press <= presses; press++) {
        put_pointer(records_pointer_down, press * (uint64_t)press_us);
        put_pointer(records_pointer_up, press * (uint64_t)press_us + flick_us);
    }
    for (uint32_t press = 1; press <= presses; press++) {
        CHECK_EQ_U64(test, jui_web_accept(used), press < presses ? 2u | 1u << jui_core_more_bit : 2u);
        uint32_t sent = jui_web_outbox_take();
        CHECK(test, sent > long_note && sent < 2 * long_note);
    }
    CHECK_EQ_U64(test, jui_web_accept(0), 0);
}

CTEST_SUITE("core",
            { "each_action_has_the_whole_outbox", each_action_has_the_whole_outbox },
            { "drives_a_frame_through_the_host", drives_a_frame_through_the_host },
            { "a_recording_says_first_that_the_regex_is_not_there_yet", a_recording_says_first_that_the_regex_is_not_there_yet },
            { "exports_the_replay_ring_in_slices", exports_the_replay_ring_in_slices },
            { "picks_the_theme_family_and_density_at_start", picks_the_theme_family_and_density_at_start },
            { "refuses_a_bad_record", refuses_a_bad_record },
            { "takes_fonts_only_through_the_window", takes_fonts_only_through_the_window },
            { "asks_for_a_package_and_refuses_outside_windows", asks_for_a_package_and_refuses_outside_windows },
            { "tells_a_text_that_differs_in_one_letter", tells_a_text_that_differs_in_one_letter },
            { "tells_the_page_once_when_a_glide_begins_and_ends", tells_the_page_once_when_a_glide_begins_and_ends },
            { "even_split", even_split },
            { "the_places_of_the_signs_outlast_the_fonts", the_places_of_the_signs_outlast_the_fonts },
            { "remainder_goes_to_first_shares", remainder_goes_to_first_shares },
            { "shares_sum_to_extent", shares_sum_to_extent },
            { "out_of_range_is_zero", out_of_range_is_zero })
