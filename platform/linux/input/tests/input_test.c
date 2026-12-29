#include <string.h>

#include "ctest/ctest.h"
#include "platform/linux/input/input.h"
#include "platform/native/keys/keys.h"

enum { keysym_return = 0xff0d, keysym_tab = 0xff09, keysym_left = 0xff51, keysym_space = 0x20, keysym_lower_a = 0x61, keysym_f5 = 0xffc2 };
enum { keysym_kp_home = 0xff95, keysym_menu = 0xff67, keysym_euro = 0x10020ac, keysym_cyrillic_zhe = 0x6c3, keysym_no_text = 0xfe50 };

static LinuxInput input;
static const LinuxInputPlace double_scale = {1000, 240, 36 * linux_input_subpixels};

static const RecordsHeader *first(uint32_t length) {
    return length >= sizeof(RecordsHeader) ? (const RecordsHeader *)(const void *)linux_input_records(&input) : NULL;
}

static const RecordsHeader *second(uint32_t length) {
    const RecordsHeader *head = first(length);
    if (head == NULL || head->length >= length) {
        return NULL;
    }
    return (const RecordsHeader *)(const void *)(linux_input_records(&input) + head->length);
}

static uint32_t code_of(uint32_t keysym, const char *text) {
    struct wayland_input event = {.kind = wayland_input_key, .pressed = true, .keysym = keysym};
    event.length = (uint32_t)strlen(text);
    memcpy(event.text, text, event.length);
    return linux_input_key_code(&event);
}

static void named_keys_follow_the_shared_table(ctest_t *test) {
    CHECK_EQ_U64(test, code_of(keysym_return, "\r"), records_key_named_base + platform_key_enter);
    CHECK_EQ_U64(test, code_of(keysym_tab, "\t"), records_key_named_base + platform_key_tab);
    CHECK_EQ_U64(test, code_of(keysym_left, ""), records_key_named_base + platform_key_left);
    CHECK_EQ_U64(test, code_of(keysym_kp_home, ""), records_key_named_base + platform_key_home);
    CHECK_EQ_U64(test, code_of(keysym_menu, ""), records_key_named_base + platform_key_context_menu);
    CHECK_EQ_U64(test, code_of(keysym_f5, ""), records_key_named_base + platform_key_f1 + 4u);
}

static void printable_keys_are_unicode_scalars(ctest_t *test) {
    CHECK_EQ_U64(test, code_of(keysym_lower_a, "a"), 'a');
    CHECK_EQ_U64(test, code_of(keysym_space, " "), ' ');
    CHECK_EQ_U64(test, code_of(keysym_euro, "\xE2\x82\xAC"), 0x20ac);
    CHECK_EQ_U64(test, code_of(keysym_cyrillic_zhe, "\xD0\xB6"), 0x436);
    CHECK_EQ_U64(test, code_of(keysym_no_text, ""), 0);
    CHECK_EQ_U64(test, code_of(keysym_no_text, "ab"), 0);
}

static void pointer_lands_below_the_title_in_device_pixels(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input press = {.kind = wayland_input_button, .across = 100 * linux_input_subpixels, .down = 50 * linux_input_subpixels,
                                  .button = linux_input_left_button, .pressed = true};
    uint32_t length = linux_input_event(&input, &press, &double_scale);
    const RecordsPointer *record = (const RecordsPointer *)(const void *)first(length);
    CHECK(test, record != NULL && record->header.kind == records_kind_pointer);
    CHECK_EQ_U64(test, record->phase, records_pointer_down);
    CHECK_EQ_I64(test, record->pos_x, 200 * linux_input_subpixels);
    CHECK_EQ_I64(test, record->pos_y, 28 * linux_input_subpixels);
    CHECK_EQ_U64(test, record->buttons, 1);
    CHECK_EQ_U64(test, record->time, 1000);
}

static const RecordsPointer *pointer_record(const struct wayland_input *event) {
    uint32_t length = linux_input_event(&input, event, &double_scale);
    const RecordsHeader *head = first(length);
    return head != NULL && head->kind == records_kind_pointer ? (const RecordsPointer *)(const void *)head : NULL;
}

static const RecordsPointer *button_record(uint32_t button, bool pressed) {
    struct wayland_input event = {.kind = wayland_input_button, .button = button, .pressed = pressed};
    return pointer_record(&event);
}

static void right_button_presses_and_releases(ctest_t *test) {
    linux_input_open(&input);
    const RecordsPointer *down = button_record(linux_input_right_button, true);
    CHECK(test, down != NULL && down->phase == records_pointer_down && down->buttons == 2);
    const RecordsPointer *released = button_record(linux_input_right_button, false);
    CHECK(test, released != NULL && released->phase == records_pointer_up && released->buttons == 0);
}

static void both_buttons_move_between_down_and_up(ctest_t *test) {
    linux_input_open(&input);
    const RecordsPointer *first_down = button_record(linux_input_left_button, true);
    CHECK(test, first_down != NULL && first_down->phase == records_pointer_down && first_down->buttons == 1);
    const RecordsPointer *second_down = button_record(linux_input_right_button, true);
    CHECK(test, second_down != NULL && second_down->phase == records_pointer_move && second_down->buttons == 3);
    const RecordsPointer *first_up = button_record(linux_input_left_button, false);
    CHECK(test, first_up != NULL && first_up->phase == records_pointer_move && first_up->buttons == 2);
    const RecordsPointer *second_up = button_record(linux_input_right_button, false);
    CHECK(test, second_up != NULL && second_up->phase == records_pointer_up && second_up->buttons == 0);
}

static void leave_clears_held_buttons(ctest_t *test) {
    linux_input_open(&input);
    const RecordsPointer *first_down = button_record(linux_input_right_button, true);
    CHECK(test, first_down != NULL && first_down->phase == records_pointer_down && first_down->buttons == 2);
    struct wayland_input leave = {.kind = wayland_input_leave};
    const RecordsPointer *cancelled = pointer_record(&leave);
    CHECK(test, cancelled != NULL && cancelled->phase == records_pointer_cancel && cancelled->buttons == 0);
    const RecordsPointer *next_down = button_record(linux_input_left_button, true);
    CHECK(test, next_down != NULL && next_down->phase == records_pointer_down && next_down->buttons == 1);
}

static void other_buttons_are_ignored(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input press = {.kind = wayland_input_button, .button = linux_input_right_button + 1, .pressed = true};
    CHECK_EQ_U64(test, linux_input_event(&input, &press, &double_scale), 0);
}

static void typed_letters_are_a_key_and_text(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input letter = {.kind = wayland_input_key, .pressed = true, .keysym = keysym_cyrillic_zhe, .text = "\xD0\xB6", .length = 2};
    uint32_t length = linux_input_event(&input, &letter, &double_scale);
    const RecordsKey *key = (const RecordsKey *)(const void *)first(length);
    const RecordsText *record = (const RecordsText *)(const void *)second(length);
    CHECK(test, key != NULL && key->header.kind == records_kind_key && key->code == 0x436);
    CHECK(test, record != NULL && record->header.kind == records_kind_text);
    CHECK_EQ_U64(test, record->phase, records_text_commit);
    CHECK_EQ_MEM(test, records_span_bytes(&record->header, record->text), record->text.length, "\xD0\xB6", 2);
}

static void a_repeated_key_is_flagged(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input held = {.kind = wayland_input_key, .pressed = true, .repeated = true, .keysym = keysym_return};
    uint32_t length = linux_input_event(&input, &held, &double_scale);
    const RecordsKey *key = (const RecordsKey *)(const void *)first(length);
    CHECK(test, key != NULL && key->flags == 1);
}

static void releases_are_keys_without_text(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input release = {.kind = wayland_input_key, .pressed = false, .keysym = keysym_lower_a, .text = "a", .length = 1};
    uint32_t length = linux_input_event(&input, &release, &double_scale);
    const RecordsKey *key = (const RecordsKey *)(const void *)first(length);
    CHECK(test, key != NULL && key->phase == records_key_up && key->code == 'a' && second(length) == NULL);
}

static void space_is_a_key_and_text(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input space = {.kind = wayland_input_key, .pressed = true, .keysym = keysym_space, .text = " ", .length = 1};
    uint32_t length = linux_input_event(&input, &space, &double_scale);
    const RecordsKey *key = (const RecordsKey *)(const void *)first(length);
    const RecordsHeader *after = second(length);
    CHECK(test, key != NULL && key->header.kind == records_kind_key && key->code == ' ');
    CHECK(test, after != NULL && after->kind == records_kind_text);
}

static void control_a_is_a_key_with_its_modifier(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input chord = {.kind = wayland_input_key, .pressed = true, .keysym = keysym_lower_a, .modifiers = wayland_control, .text = "\x01", .length = 1};
    uint32_t length = linux_input_event(&input, &chord, &double_scale);
    const RecordsKey *key = (const RecordsKey *)(const void *)first(length);
    CHECK(test, key != NULL && key->header.kind == records_kind_key && second(length) == NULL);
    CHECK_EQ_U64(test, key->code, 'a');
    CHECK_EQ_U64(test, key->modifiers, records_modifier_control);
}

static void preedit_keeps_its_caret(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input preedit = {.kind = wayland_input_preedit, .text = "abc", .length = 3, .caret = 2};
    const RecordsText *record = (const RecordsText *)(const void *)first(linux_input_event(&input, &preedit, &double_scale));
    CHECK(test, record != NULL && record->phase == records_text_preedit);
    CHECK_EQ_U64(test, record->cursor_start, 2);
}

static void viewport_leaves_out_the_title(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_size size = {400, 300, 800, 600, 240};
    const RecordsViewport *record = (const RecordsViewport *)(const void *)first(linux_input_viewport(&input, &size, 36 * linux_input_subpixels, 5));
    CHECK(test, record != NULL && record->header.kind == records_kind_viewport);
    CHECK_EQ_U64(test, record->width, 800);
    CHECK_EQ_U64(test, record->height, 528);
    CHECK_EQ_U64(test, record->scale, 2048);
}

static void preferences_ask_for_the_desktop_profile(ctest_t *test) {
    linux_input_open(&input);
    const RecordsPreferences *record = (const RecordsPreferences *)(const void *)first(linux_input_preferences(&input, records_scheme_dark, 5));
    CHECK(test, record != NULL && record->header.kind == records_kind_preferences);
    CHECK_EQ_U64(test, record->scroll, records_scroll_desktop);
    CHECK_EQ_U64(test, record->scheme, records_scheme_dark);
    CHECK_EQ_U64(test, record->text_scale, 100);
    CHECK_EQ_U64(test, record->motion, records_motion_full);
}

static void sequences_continue(ctest_t *test) {
    linux_input_open(&input);
    struct wayland_input move = {.kind = wayland_input_move};
    const RecordsHeader *head = first(linux_input_event(&input, &move, &double_scale));
    uint32_t before = head != NULL ? head->sequence : 0;
    head = first(linux_input_event(&input, &move, &double_scale));
    CHECK(test, head != NULL && head->sequence == before + 1);
}

static void pastes_split_between_characters(ctest_t *test) {
    static uint8_t text[linux_input_paste_bytes + 200];
    for (uint32_t index = 0; index < sizeof text; index += 2) {
        text[index] = 0xd0;
        text[index + 1] = 0xb0;
    }
    linux_input_open(&input);
    uint32_t taken = 0;
    uint32_t length = linux_input_paste(&input, text, linux_input_paste_bytes + 101, 7, &taken);
    const RecordsHeader *head = first(length);
    CHECK(test, head != NULL && head->kind == records_kind_text);
    CHECK_EQ_U64(test, taken, linux_input_paste_bytes);
    uint32_t rest = 0;
    length = linux_input_paste(&input, text + taken, linux_input_paste_bytes + 101 - taken, 7, &rest);
    CHECK_EQ_U64(test, rest, 101);
    CHECK(test, first(length) != NULL);
    length = linux_input_paste(&input, text + 1, 3, 7, &rest);
    CHECK_EQ_U64(test, rest, 3);
}

static uint64_t time_of(uint32_t time_ms, uint64_t now) {
    struct wayland_input move = {.kind = wayland_input_move, .timed = true, .time_ms = time_ms};
    LinuxInputPlace place = {now, linux_input_scale_unit, 0};
    const RecordsPointer *record = (const RecordsPointer *)(const void *)first(linux_input_event(&input, &move, &place));
    return record != NULL ? record->time : 0;
}

static void pointer_times_are_the_events_own_on_our_clock(ctest_t *test) {
    linux_input_open(&input);
    CHECK_EQ_U64(test, time_of(5000, 90000000), 90000000);
    CHECK_EQ_U64(test, time_of(5080, 90700000), 90080000);
    CHECK_EQ_U64(test, time_of(5100, 90090000), 90090000);
    CHECK_EQ_U64(test, time_of(5300, 90500000), 90290000);
}

static void pointer_times_survive_the_wrap_and_a_clock_that_jumps(ctest_t *test) {
    linux_input_open(&input);
    CHECK_EQ_U64(test, time_of(UINT32_MAX - 9, 20000000), 20000000);
    CHECK_EQ_U64(test, time_of(20, 20500000), 20030000);
    CHECK_EQ_U64(test, time_of(10, 20600000), 20030000);
    CHECK_EQ_U64(test, time_of(900000, 21000000), 21000000);
    CHECK_EQ_U64(test, time_of(100, 22000000), 22000000);
}

static void a_press_a_tab_and_enter_may_move_the_focus(ctest_t *test) {
    static const uint32_t movers[] = {0xff09, 0xfe20, 0xff0d, 0xff8d};
    struct wayland_input event = {.kind = wayland_input_button, .button = linux_input_left_button, .pressed = true};
    CHECK(test, linux_input_moves_focus(&event));
    event.pressed = false;
    CHECK(test, !linux_input_moves_focus(&event));
    for (uint32_t i = 0; i < sizeof movers / sizeof movers[0]; i++) {
        event = (struct wayland_input){.kind = wayland_input_key, .keysym = movers[i], .pressed = true};
        CHECK(test, linux_input_moves_focus(&event));
    }
    event.keysym = 'a';
    CHECK(test, !linux_input_moves_focus(&event));
    event.kind = wayland_input_move;
    CHECK(test, !linux_input_moves_focus(&event));
}

static void a11y_actions_keep_their_identity_and_sequence(ctest_t *test) {
    linux_input_open(&input);
    uint32_t length = linux_input_a11y_action(&input, 42, records_a11y_activate, 777);
    const RecordsA11yAction *first_record = (const RecordsA11yAction *)(const void *)first(length);
    CHECK(test, first_record != NULL && first_record->header.kind == records_kind_a11y_action);
    CHECK_EQ_U64(test, first_record->node, 42);
    CHECK_EQ_U64(test, first_record->action, records_a11y_activate);
    CHECK_EQ_U64(test, first_record->argument, 0);
    CHECK_EQ_U64(test, first_record->time, 777);
    uint32_t before = first_record->header.sequence;
    length = linux_input_a11y_action(&input, 43, records_a11y_focus, 888);
    const RecordsHeader *next = first(length);
    CHECK(test, next != NULL && next->sequence == before + 1);
}

CTEST_SUITE("linux_input", {"named_keys_follow_the_shared_table", named_keys_follow_the_shared_table},
            {"a11y_actions_keep_their_identity_and_sequence", a11y_actions_keep_their_identity_and_sequence},
            {"pointer_times_are_the_events_own_on_our_clock", pointer_times_are_the_events_own_on_our_clock},
            {"pointer_times_survive_the_wrap_and_a_clock_that_jumps", pointer_times_survive_the_wrap_and_a_clock_that_jumps},
            {"printable_keys_are_unicode_scalars", printable_keys_are_unicode_scalars},
            {"pointer_lands_below_the_title_in_device_pixels", pointer_lands_below_the_title_in_device_pixels},
            {"other_buttons_are_ignored", other_buttons_are_ignored},
            {"right_button_presses_and_releases", right_button_presses_and_releases},
            {"both_buttons_move_between_down_and_up", both_buttons_move_between_down_and_up},
            {"leave_clears_held_buttons", leave_clears_held_buttons},
            {"typed_letters_are_a_key_and_text", typed_letters_are_a_key_and_text},
            {"a_repeated_key_is_flagged", a_repeated_key_is_flagged},
            {"releases_are_keys_without_text", releases_are_keys_without_text},
            {"space_is_a_key_and_text", space_is_a_key_and_text}, {"control_a_is_a_key_with_its_modifier", control_a_is_a_key_with_its_modifier},
            {"preedit_keeps_its_caret", preedit_keeps_its_caret}, {"viewport_leaves_out_the_title", viewport_leaves_out_the_title},
            {"preferences_ask_for_the_desktop_profile", preferences_ask_for_the_desktop_profile},
            {"sequences_continue", sequences_continue},
            {"a_press_a_tab_and_enter_may_move_the_focus", a_press_a_tab_and_enter_may_move_the_focus}, {"pastes_split_between_characters", pastes_split_between_characters})
