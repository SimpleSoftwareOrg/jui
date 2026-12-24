#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/native/replay/replay.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { viewport_width = 480, viewport_height = 320, unit_scale = 1024, subpixels = 64, idle_frames = 700, frame_step = 16000, long_note = 3000, presses = 8 };

static const char session_text[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"event\":{\"name\":\"button\",\"context\":{}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go now\"}]}}\n";

static const char secret_text[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{\"pin\":\"\"}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"pin\",\"shown\"]},"
    "{\"id\":\"pin\",\"component\":\"TextField\",\"label\":\"PIN\",\"variant\":\"obscured\",\"value\":{\"@path\":\"/pin\"}},"
    "{\"id\":\"shown\",\"component\":\"Text\",\"text\":%s}]}}\n";

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",       [jui_basic_row] = "Row",         [jui_basic_column] = "Column",       [jui_basic_list] = "List",
    [jui_basic_card] = "Card",       [jui_basic_divider] = "Divider", [jui_basic_button] = "Button",       [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox", [jui_basic_icon] = "Icon",     [jui_basic_image] = "Image",     [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
};
static const PackagesEntry app_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}};
static const PackagesList app_list = {app_entries, 1};
static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};

static Protocol protocol;
static PackagesProtocol linked;
static _Alignas(8) uint8_t scratch[256];
static _Alignas(8) uint8_t recorded[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static uint64_t clock_micros;

static const char *told = session_text;

static JuiBytes session(void) {
    JuiBytes bytes = {(const uint8_t *)told, (uint32_t)strlen(told)};
    return bytes;
}

static void send_input(uint32_t kind, uint32_t phase, int32_t across) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    if (kind == records_kind_viewport) {
        RecordsViewport *viewport = records_writer_start(&writer, kind, RECORDS_NONE);
        viewport->time = clock_micros;
        viewport->width = viewport_width;
        viewport->height = viewport_height;
        viewport->scale = unit_scale;
    } else if (kind == records_kind_key) {
        RecordsKey *key = records_writer_start(&writer, kind, RECORDS_NONE);
        key->phase = phase;
        key->code = records_key_named_base + records_named_tab;
    } else {
        RecordsPointer *pointer = records_writer_start(&writer, kind, RECORDS_NONE);
        pointer->phase = phase;
        pointer->pos_x = across * subpixels;
        pointer->pos_y = 8 * subpixels;
        pointer->buttons = phase == records_pointer_down ? 1u : 0u;
    }
    driver_input(scratch, records_writer_finish(&writer));
}

static void frame(void) {
    clock_micros += frame_step;
    driver_begin(clock_micros, clock_micros / 1000);
    driver_frame();
}

static bool bring_font(void) {
    bool font = jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
    driver_font_noted(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
    return font || jui_fonts_present(jui_font_roboto_regular);
}

static bool open_page(void) {
    protocol_open(&protocol, &linked.config);
    JuiBytes text = session();
    uint32_t fed = protocol_feed(&protocol, text.bytes, text.length);
    protocol_finish(&protocol);
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    protocol_records_drained(&protocol, driver_records(records, size));
    send_input(records_kind_viewport, 0, 0);
    return fed == text.length && size > 0;
}

static bool open_session(void) {
    return packages_protocol(&app_list, &linked) && driver_start(&app_list, material) && bring_font() && open_page();
}

static JuiBytes record_session(uint32_t idle) {
    clock_micros = 0;
    bool opened = open_session();
    frame();
    for (uint32_t i = 0; i < idle; i++) {
        send_input(records_kind_pointer, records_pointer_move, 300 + (int32_t)(i % 50));
        frame();
    }
    send_input(records_kind_pointer, records_pointer_down, 12);
    send_input(records_kind_pointer, records_pointer_up, 12);
    frame();
    frame();
    JuiBytes log = {recorded, opened ? jui_replay_export(driver_replay(), recorded, sizeof recorded) : 0u};
    return log;
}

static uint32_t first_frame(JuiBytes log) {
    uint32_t offset = 0;
    JuiReplayEntry entry;
    while (jui_replay_next(log, &offset, &entry)) {
        if (entry.kind == jui_replay_frame) {
            return (uint32_t)(entry.bytes.bytes - log.bytes);
        }
    }
    return 0;
}

static void a_recorded_session_replays_to_the_same_digests(ctest_t *test) {
    JuiBytes log = record_session(3);
    CHECK(test, log.length > sizeof(JuiReplayHeader));
    CHECK(test, replay_start(&app_list, material));
    ReplayVerdict verdict = replay_check(log, session());
    CHECK_EQ_U64(test, verdict.status, replay_same);
    CHECK_EQ_U64(test, verdict.frames, 6);
    CHECK_EQ_U64(test, verdict.from_snapshot, 0);
    CHECK(test, verdict.found == verdict.expected && verdict.found != 0);
}

static uint32_t press(void) {
    send_input(records_kind_pointer, records_pointer_down, 12);
    send_input(records_kind_pointer, records_pointer_up, 12);
    uint32_t sent = driver_outgoing().length;
    driver_sent(sent);
    return sent;
}

static void actions_over_the_outbox_replay_to_the_same_digests(ctest_t *test) {
    static char long_session[sizeof session_text + long_note];
    const char *context = strstr(session_text, "{}}}") + 1;
    memset(long_session, 'n', sizeof long_session - 1);
    size_t head = (size_t)(context - session_text);
    memcpy(long_session, session_text, head);
    memcpy(long_session + head, "\"note\":\"", 8);
    long_session[head + long_note - 1] = '"';
    memcpy(long_session + head + long_note, context, strlen(context) + 1);
    told = long_session;
    clock_micros = 0;
    CHECK(test, open_session());
    frame();
    uint32_t sent = 0;
    for (uint32_t i = 0; i < presses; i++) {
        sent += press();
    }
    CHECK(test, sent > presses * (long_note - 16));
    CHECK(test, sent > jui_outbox_bytes);
    frame();
    frame();
    JuiBytes log = {recorded, jui_replay_export(driver_replay(), recorded, sizeof recorded)};
    CHECK(test, replay_start(&app_list, material));
    CHECK_EQ_U64(test, replay_check(log, session()).status, replay_same);
    told = session_text;
}

static void type(const char *letters) {
    uint32_t length = (uint32_t)strlen(letters);
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsText *text = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    text->phase = records_text_commit;
    text->text = records_writer_tail(&writer, (const uint8_t *)letters, length);
    driver_input(scratch, records_writer_finish(&writer));
}

static uint32_t replay_of_a_pin(ctest_t *test, const char *shown) {
    static char page[2048];
    (void)snprintf(page, sizeof page, secret_text, shown);
    told = page;
    clock_micros = 0;
    CHECK(test, open_session());
    frame();
    uint64_t empty = driver_digest();
    send_input(records_kind_key, records_key_down, 0);
    type("Zq7W");
    JuiEditState state;
    uint32_t field = 0;
    CHECK(test, driver_edit_state(&state, &field));
    frame();
    CHECK(test, driver_digest() != empty);
    frame();
    JuiBytes log = {recorded, jui_replay_export(driver_replay(), recorded, sizeof recorded)};
    CHECK(test, replay_start(&app_list, material));
    ReplayVerdict verdict = replay_check(log, session());
    CHECK_EQ_U64(test, verdict.frames, 3);
    told = session_text;
    return verdict.status;
}

static void a_secret_drawn_as_dots_replays_to_the_same_digests(ctest_t *test) {
    CHECK_EQ_U64(test, replay_of_a_pin(test, "\"PIN\""), replay_same);
}

static void a_secret_shown_elsewhere_differs_and_says_why(ctest_t *test) {
    CHECK_EQ_U64(test, replay_of_a_pin(test, "{\"@path\":\"/pin\"}"), replay_after_secret);
}

static void a_changed_digest_is_a_divergence_at_its_frame(ctest_t *test) {
    JuiBytes log = record_session(3);
    uint32_t place = first_frame(log);
    CHECK(test, place > 0);
    recorded[place] ^= 1;
    CHECK(test, replay_start(&app_list, material));
    ReplayVerdict verdict = replay_check(log, session());
    CHECK_EQ_U64(test, verdict.status, replay_diverged);
    CHECK_EQ_U64(test, verdict.frames, 1);
}

static void another_build_is_refused(ctest_t *test) {
    JuiBytes log = record_session(0);
    JuiReplayHeader header;
    memcpy(&header, recorded, sizeof header);
    header.build ^= 1;
    memcpy(recorded, &header, sizeof header);
    CHECK(test, replay_start(&app_list, material));
    CHECK_EQ_U64(test, replay_check(log, session()).status, replay_other_build);
    CHECK_EQ_U64(test, replay_check((JuiBytes){recorded, 8}, session()).status, replay_unreadable);
}

static void a_system_font_is_not_replayable(ctest_t *test) {
    JuiBytes plain = record_session(0);
    JuiReplayHeader header;
    memcpy(&header, recorded, sizeof header);
    CHECK_EQ_U64(test, header.fonts[driver_font_system_slot], 0);
    CHECK(test, plain.length > 0 && open_session());
    driver_font_noted(jui_font_roboto_fallback, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
    frame();
    JuiBytes log = {recorded, jui_replay_export(driver_replay(), recorded, sizeof recorded)};
    CHECK(test, replay_start(&app_list, material));
    CHECK_EQ_U64(test, replay_check(log, session()).status, replay_system_font);
}

static void letters_that_come_late_start_the_recording_anew(ctest_t *test) {
    clock_micros = 0;
    jui_fonts_reset(driver_text_atlas());
    CHECK(test, packages_protocol(&app_list, &linked) && driver_start(&app_list, material) && open_page());
    frame();
    uint64_t without = driver_digest();
    CHECK(test, bring_font());
    frame();
    CHECK(test, driver_digest() != without);
    frame();
    JuiBytes log = {recorded, jui_replay_export(driver_replay(), recorded, sizeof recorded)};
    CHECK(test, replay_start(&app_list, material));
    ReplayVerdict verdict = replay_check(log, session());
    CHECK_EQ_U64(test, verdict.status, replay_same);
    CHECK_EQ_U64(test, verdict.from_snapshot, 1);
    CHECK_EQ_U64(test, verdict.frames, 2);
}

static void a_full_ring_replays_from_the_newest_snapshot(ctest_t *test) {
    JuiBytes log = record_session(idle_frames);
    JuiReplayHeader header;
    memcpy(&header, recorded, sizeof header);
    CHECK(test, header.dropped > 0);
    CHECK(test, replay_start(&app_list, material));
    ReplayVerdict verdict = replay_check(log, session());
    CHECK_EQ_U64(test, verdict.status, replay_same);
    CHECK_EQ_U64(test, verdict.from_snapshot, 1);
    CHECK(test, verdict.frames >= 1);
}

CTEST_SUITE("native_replay", {"actions_over_the_outbox_replay_to_the_same_digests", actions_over_the_outbox_replay_to_the_same_digests},
            {"a_recorded_session_replays_to_the_same_digests", a_recorded_session_replays_to_the_same_digests},
            {"a_changed_digest_is_a_divergence_at_its_frame", a_changed_digest_is_a_divergence_at_its_frame},
            {"a_secret_drawn_as_dots_replays_to_the_same_digests", a_secret_drawn_as_dots_replays_to_the_same_digests},
            {"a_secret_shown_elsewhere_differs_and_says_why", a_secret_shown_elsewhere_differs_and_says_why},
            {"another_build_is_refused", another_build_is_refused}, {"a_system_font_is_not_replayable", a_system_font_is_not_replayable},
            {"letters_that_come_late_start_the_recording_anew", letters_that_come_late_start_the_recording_anew},
            {"a_full_ring_replays_from_the_newest_snapshot", a_full_ring_replays_from_the_newest_snapshot})
