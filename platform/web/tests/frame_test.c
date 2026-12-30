#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "platform/web/host/host.h"
#include "records/records.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { call_limit = 64, screen_records = 5, long_letters = 6000 };

static RecordsWriter writer;
static uint32_t used;
static uint32_t draws;
static uint32_t tiles;
static uint32_t tiles_after_draw;
static uint32_t last_draw_count;

static void *start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void end(void) {
    used = records_writer_finish(&writer) > 0 ? writer.used : 0;
}

static void put_surface(uint32_t width, uint32_t height) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    RecordsViewport *viewport = start(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = 1024;
    end();
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    end();
    RecordsSurfaceCreate *surface = start(records_kind_surface_create);
    surface->surface_id = text("main");
    end();
}

static void put_text(const char *words) {
    RecordsComponent *component = start(records_kind_component);
    component->type = RECORDS_NONE;
    component->component_id = text("root");
    component->type_name = text("Text");
    end();
    RecordsProperty *property = start(records_kind_property);
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = text("text");
    property->text = text(words);
    end();
}

static void take_commands(void) {
    const uint32_t *commands = host_commands();
    uint32_t count = jui_web_commands_take();
    for (uint32_t i = 0; i < count; i++) {
        uint32_t operation = commands[i * host_command_words];
        tiles_after_draw += operation == host_op_atlas_tile && draws > 0 ? 1 : 0;
        tiles += operation == host_op_atlas_tile ? 1 : 0;
        last_draw_count = operation == host_op_draw ? commands[i * host_command_words + 2] : last_draw_count;
        draws += operation == host_op_draw ? 1 : 0;
    }
}

static uint32_t run_until_idle(void) {
    draws = 0;
    tiles = 0;
    tiles_after_draw = 0;
    uint32_t calls = 0;
    for (uint32_t answer = jui_web_frame(); answer != 0 && calls < call_limit; answer = jui_web_frame()) {
        take_commands();
        calls++;
    }
    take_commands();
    return calls;
}

static void open_with_font(ctest_t *test) {
    jui_web_start();
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    put_surface(200, 100);
    put_text("Total Pay");
    CHECK_EQ_U64(test, jui_web_accept(used), screen_records);
}

static void draws_text_only_once_its_glyphs_are_in_the_atlas(ctest_t *test) {
    open_with_font(test);
    CHECK(test, run_until_idle() < call_limit);
    CHECK(test, tiles > 0);
    CHECK_EQ_U64(test, draws, 1);
    CHECK_EQ_U64(test, tiles_after_draw, 0);
    CHECK(test, last_draw_count > 1);
}

static void new_letters_arrive_before_the_frame_that_shows_them(ctest_t *test) {
    open_with_font(test);
    CHECK(test, run_until_idle() < call_limit);
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    put_text("Quiz");
    CHECK_EQ_U64(test, jui_web_accept(used), 2);
    CHECK(test, run_until_idle() < call_limit);
    CHECK(test, tiles > 0);
    CHECK_EQ_U64(test, draws, 1);
    CHECK_EQ_U64(test, tiles_after_draw, 0);
}

static void a_lost_device_gets_every_letter_and_the_frame_again(ctest_t *test) {
    open_with_font(test);
    CHECK(test, run_until_idle() < call_limit);
    uint32_t letters = tiles;
    uint32_t shown = last_draw_count;
    CHECK_EQ_U64(test, run_until_idle(), 0);
    jui_web_device_lost(0);
    jui_web_device_returned();
    CHECK(test, run_until_idle() < call_limit);
    CHECK_EQ_U64(test, tiles, letters);
    CHECK_EQ_U64(test, draws, 1);
    CHECK_EQ_U64(test, tiles_after_draw, 0);
    CHECK_EQ_U64(test, last_draw_count, shown);
}

static const char *long_text(void) {
    static char letters[long_letters + 1];
    for (uint32_t i = 0; i < long_letters; i++) {
        letters[i] = i % 8 == 7 ? ' ' : (char)('a' + i % 5);
    }
    return letters;
}

static void show(const char *words) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    put_text(words);
    (void)jui_web_accept(used);
}

static uint32_t instances_of(ctest_t *test, const char *words) {
    show(words);
    CHECK(test, run_until_idle() < call_limit);
    return last_draw_count;
}

static void open_large(ctest_t *test) {
    jui_web_start();
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    put_surface(1000, 1200);
    put_text("Pay");
    CHECK_EQ_U64(test, jui_web_accept(used), screen_records);
}

static void a_record_between_two_parts_starts_the_frame_anew(ctest_t *test) {
    open_large(test);
    uint32_t short_one = instances_of(test, "Pay");
    CHECK(test, instances_of(test, long_text()) != short_one);
    CHECK(test, draws > 1);
    show("Pay");
    CHECK(test, run_until_idle() < call_limit);
    show(long_text());
    draws = 0;
    for (uint32_t calls = 0; draws == 0 && calls < call_limit; calls++) {
        CHECK_EQ_U64(test, jui_web_frame(), jui_core_frame_batch);
        take_commands();
    }
    CHECK_EQ_U64(test, instances_of(test, "Pay"), short_one);
    CHECK_EQ_U64(test, draws, 1);
}

static void a_record_while_glyphs_are_made_starts_the_frame_anew(ctest_t *test) {
    open_large(test);
    uint32_t short_one = instances_of(test, "Pay");
    show("Quiz of the long night");
    CHECK_EQ_U64(test, jui_web_frame(), jui_core_frame_batch);
    CHECK_EQ_U64(test, instances_of(test, "Pay"), short_one);
    CHECK_EQ_U64(test, draws, 1);
}

static uint32_t answer_to(uint32_t input) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
    RecordsAnswered *answered = start(records_kind_answered);
    answered->input = input;
    end();
    return jui_web_accept(used);
}

static void an_answer_that_changes_nothing_has_its_number_and_its_frame(ctest_t *test) {
    open_with_font(test);
    CHECK(test, run_until_idle() < call_limit);
    CHECK_EQ_U64(test, jui_web_answered(), 0);
    CHECK_EQ_U64(test, answer_to(UINT32_MAX), 1);
    CHECK_EQ_U64(test, jui_web_answered(), UINT32_MAX);
    CHECK_EQ_U64(test, jui_web_frame(), jui_core_frame_drawn);
    take_commands();
    CHECK_EQ_U64(test, answer_to(3), 1);
    CHECK_EQ_U64(test, jui_web_answered(), 3);
    jui_web_start();
    CHECK_EQ_U64(test, jui_web_answered(), 0);
}

CTEST_SUITE("web_frame",
            { "draws_text_only_once_its_glyphs_are_in_the_atlas", draws_text_only_once_its_glyphs_are_in_the_atlas },
            { "new_letters_arrive_before_the_frame_that_shows_them", new_letters_arrive_before_the_frame_that_shows_them },
            { "a_lost_device_gets_every_letter_and_the_frame_again", a_lost_device_gets_every_letter_and_the_frame_again },
            { "a_record_between_two_parts_starts_the_frame_anew", a_record_between_two_parts_starts_the_frame_anew },
            { "an_answer_that_changes_nothing_has_its_number_and_its_frame", an_answer_that_changes_nothing_has_its_number_and_its_frame },
            { "a_record_while_glyphs_are_made_starts_the_frame_anew", a_record_while_glyphs_are_made_starts_the_frame_anew })
