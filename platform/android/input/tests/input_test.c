#include <string.h>

#include "ctest/ctest.h"
#include "platform/android/input/input.h"
#include "platform/native/keys/keys.h"

enum android_keycodes {
    keycode_enter = 66,
    keycode_del = 67,
    keycode_forward_del = 112,
    keycode_dpad_left = 21,
    keycode_f1 = 131,
    keycode_f12 = 142,
    keycode_back = 4,
    keycode_a = 29,
    keycode_z = 54,
    keycode_digit_seven = 14,
    keycode_space = 62,
    keycode_comma = 55,
    keycode_volume_up = 24
};

static struct input_inbox inbox;

static bool first_record(uint32_t kind, void *out, size_t size) {
    uint32_t used = input_inbox_used(&inbox);
    uint32_t offset = 0;
    while (offset < used) {
        uint32_t length = records_check(inbox.bytes + offset, used - offset);
        RecordsHeader header;
        memcpy(&header, inbox.bytes + offset, sizeof header);
        if (length == 0 || header.kind == kind) {
            memcpy(out, inbox.bytes + offset, size);
            return length != 0;
        }
        offset += length;
    }
    return false;
}

static bool text_record(uint32_t wanted, uint8_t *out, size_t size) {
    uint32_t used = input_inbox_used(&inbox);
    uint32_t seen = 0;
    for (uint32_t offset = 0; offset < used;) {
        uint32_t length = records_check(inbox.bytes + offset, used - offset);
        RecordsHeader header;
        memcpy(&header, inbox.bytes + offset, sizeof header);
        if (length == 0 || (header.kind == records_kind_text && seen++ == wanted)) {
            memcpy(out, inbox.bytes + offset, length < size ? length : size);
            return length != 0;
        }
        offset += length;
    }
    return false;
}

static void named_keys_follow_the_shared_table(ctest_t *test) {
    CHECK_EQ_U64(test, input_key_code(keycode_enter, 0), records_key_named_base);
    CHECK_EQ_U64(test, input_key_code(keycode_del, 0), records_key_named_base + platform_key_backspace);
    CHECK_EQ_U64(test, input_key_code(keycode_forward_del, 0), records_key_named_base + platform_key_delete);
    CHECK_EQ_U64(test, input_key_code(keycode_dpad_left, 0), records_key_named_base + platform_key_left);
    CHECK_EQ_U64(test, input_key_code(keycode_f1, 0), records_key_named_base + platform_key_f1);
    CHECK_EQ_U64(test, input_key_code(keycode_f12, 0), records_key_named_base + platform_key_f12);
    CHECK_EQ_U64(test, input_key_code(keycode_back, 0), records_key_named_base + platform_key_escape);
}

static void letters_follow_shift_and_caps_lock(ctest_t *test) {
    CHECK_EQ_U64(test, input_key_code(keycode_a, 0), 'a');
    CHECK_EQ_U64(test, input_key_code(keycode_z, input_meta_shift), 'Z');
    CHECK_EQ_U64(test, input_key_code(keycode_a, input_meta_caps_lock), 'A');
    CHECK_EQ_U64(test, input_key_code(keycode_a, input_meta_caps_lock | input_meta_shift), 'a');
}

static void digits_and_punctuation_are_unshifted_only(ctest_t *test) {
    CHECK_EQ_U64(test, input_key_code(keycode_digit_seven, 0), '7');
    CHECK_EQ_U64(test, input_key_code(keycode_space, 0), ' ');
    CHECK_EQ_U64(test, input_key_code(keycode_comma, 0), ',');
    CHECK_EQ_U64(test, input_key_code(keycode_digit_seven, input_meta_shift), input_unidentified);
    CHECK_EQ_U64(test, input_key_code(keycode_volume_up, 0), input_unidentified);
}

static void modifiers_map_every_meta_bit(ctest_t *test) {
    uint32_t meta = input_meta_shift | input_meta_alt | input_meta_control | input_meta_meta | input_meta_caps_lock;
    CHECK_EQ_U64(test, input_modifiers(meta), records_modifier_shift | records_modifier_control | records_modifier_alt | records_modifier_meta);
    CHECK_EQ_U64(test, input_modifiers(input_meta_caps_lock), 0);
}

static void motion_actions_become_phases(ctest_t *test) {
    CHECK_EQ_U64(test, input_pointer_phase(input_action_down), records_pointer_down);
    CHECK_EQ_U64(test, input_pointer_phase(input_action_pointer_up), records_pointer_up);
    CHECK_EQ_U64(test, input_pointer_phase(input_action_hover_move), records_pointer_move);
    CHECK_EQ_U64(test, input_pointer_phase(input_action_scroll), records_pointer_scroll);
    CHECK_EQ_U64(test, input_pointer_phase(input_action_outside), records_pointer_cancel);
}

static void pointer_record_carries_subpixels(ctest_t *test) {
    input_inbox_reset(&inbox, 7);
    struct input_pointer pointer = {1234, input_action_down, 2, 10.5f, 20.25f, 0.0f, -1.0f, 1, input_tool_mouse, input_meta_shift};
    CHECK(test, input_write_pointer(&inbox, &pointer));
    RecordsPointer record;
    CHECK(test, first_record(records_kind_pointer, &record, sizeof record));
    CHECK(test, record.pos_x == 672 && record.pos_y == 1296 && record.delta_y == -64);
    CHECK(test, record.header.sequence == 7 && record.phase == records_pointer_down && record.pointer == 2);
    CHECK(test, record.modifiers == records_modifier_shift && record.time == 1234);
}

static uint32_t buttons_of(uint32_t tool) {
    input_inbox_reset(&inbox, 0);
    struct input_pointer pointer = {.time = 1, .action = input_action_down, .tool = tool};
    RecordsPointer record;
    bool read = input_write_pointer(&inbox, &pointer) && first_record(records_kind_pointer, &record, sizeof record);
    return read ? record.buttons : UINT32_MAX;
}

static void only_a_finger_is_marked_as_touch(ctest_t *test) {
    CHECK_EQ_U64(test, buttons_of(input_tool_finger), records_button_touch);
    CHECK_EQ_U64(test, buttons_of(input_tool_stylus), 0);
    CHECK_EQ_U64(test, buttons_of(input_tool_mouse), 0);
}

static void key_record_carries_code_and_repeat(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    struct input_key key = {99, true, keycode_a, input_meta_shift, 3};
    CHECK(test, input_write_key(&inbox, &key));
    RecordsKey record;
    CHECK(test, first_record(records_kind_key, &record, sizeof record));
    CHECK(test, record.code == 'A' && record.phase == records_key_down);
    CHECK(test, record.flags == input_key_repeated && record.modifiers == records_modifier_shift);
}

static void viewport_scale_follows_density(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    struct input_viewport viewport = {5, 1080, 2400, 420, records_device_phone};
    CHECK(test, input_write_viewport(&inbox, &viewport));
    RecordsViewport record;
    CHECK(test, first_record(records_kind_viewport, &record, sizeof record));
    CHECK(test, record.width == 1080 && record.height == 2400 && record.scale == 2688);
    CHECK_EQ_U64(test, record.device, records_device_phone);
    struct input_viewport unknown = {5, 10, 10, 0, records_device_other};
    CHECK(test, input_write_viewport(&inbox, &unknown));
}

static void text_record_carries_utf8_and_cursor(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    static const uint8_t word[] = "\xd0\xb7\xd0\xb4\xd1\x80";
    struct input_text text = {7, input_text_preedit, 6, 6, word, sizeof word - 1u};
    CHECK(test, input_write_text(&inbox, &text));
    uint8_t bytes[sizeof(RecordsText) + sizeof word];
    CHECK(test, first_record(records_kind_text, bytes, sizeof bytes));
    RecordsText record;
    memcpy(&record, bytes, sizeof record);
    CHECK(test, record.phase == records_text_preedit && record.cursor_start == 6 && record.cursor_end == 6);
    CHECK_EQ_U64(test, record.text.length, sizeof word - 1u);
    CHECK(test, record.text.offset + record.text.length <= sizeof bytes);
    CHECK(test, memcmp(bytes + record.text.offset, word, record.text.length) == 0);
}

static void text_phases_outside_the_stub_are_refused(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    struct input_text removal = {7, input_text_delete_surrounding, 3, 0, NULL, 0};
    CHECK(test, input_write_text(&inbox, &removal));
    struct input_text unknown = {7, input_text_phase_limit, 0, 0, NULL, 0};
    CHECK(test, !input_write_text(&inbox, &unknown));
    struct input_text none = {7, 0, 0, 0, NULL, 0};
    CHECK(test, !input_write_text(&inbox, &none));
}

static void full_inbox_drops_and_recovers(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    struct input_key key = {1, false, keycode_enter, 0, 0};
    uint32_t written = 0;
    while (input_write_key(&inbox, &key)) {
        written++;
    }
    CHECK(test, written > 0 && inbox.dropped == 1);
    input_inbox_reset(&inbox, inbox.sequence);
    CHECK(test, input_write_key(&inbox, &key));
    CHECK_EQ_U64(test, inbox.sequence, written + 1u);
}

static void ime_keys_become_key_records(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    struct input_text erase = {3, input_ime_key_down, keycode_del, 0, NULL, 0};
    CHECK(test, input_write_ime(&inbox, &erase));
    RecordsKey record;
    CHECK(test, first_record(records_kind_key, &record, sizeof record));
    CHECK(test, record.code == records_key_named_base + platform_key_backspace && record.phase == records_key_down && record.time == 3);
    input_inbox_reset(&inbox, 0);
    struct input_text copy = {4, input_ime_key_up, keycode_a, input_meta_control, NULL, 0};
    CHECK(test, input_write_ime(&inbox, &copy));
    CHECK(test, first_record(records_kind_key, &record, sizeof record));
    CHECK(test, record.code == 'a' && record.phase == records_key_up && record.modifiers == records_modifier_control);
    struct input_text loud = {5, input_ime_key_down, keycode_volume_up, 0, NULL, 0};
    CHECK(test, !input_write_ime(&inbox, &loud));
}

static void printable_presses_also_type_their_character(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    struct input_key five = {8, true, keycode_digit_seven, 0, 0};
    CHECK(test, input_write_press(&inbox, &five));
    uint8_t bytes[sizeof(RecordsText) + 8];
    CHECK(test, text_record(0, bytes, sizeof bytes));
    RecordsText record;
    memcpy(&record, bytes, sizeof record);
    CHECK(test, record.phase == records_text_compose_region && record.cursor_start == 0 && record.cursor_end == 0);
    CHECK(test, text_record(1, bytes, sizeof bytes));
    memcpy(&record, bytes, sizeof record);
    CHECK(test, record.phase == records_text_commit && record.text.length == 1 && bytes[record.text.offset] == '7');
    input_inbox_reset(&inbox, 0);
    struct input_key command = {8, true, keycode_a, input_meta_control, 0};
    CHECK(test, input_write_press(&inbox, &command));
    CHECK(test, !first_record(records_kind_text, &record, sizeof record));
    struct input_key released = {8, false, keycode_a, 0, 0};
    CHECK(test, input_write_press(&inbox, &released));
    CHECK(test, !first_record(records_kind_text, &record, sizeof record));
    struct input_key enter = {8, true, keycode_enter, 0, 0};
    CHECK(test, input_write_press(&inbox, &enter));
    CHECK(test, !first_record(records_kind_text, &record, sizeof record));
}

static void a_scanners_burst_fits_one_inbox_and_counts_as_typing(ctest_t *test) {
    enum { digits = 13, keycode_digit_zero = 7 };
    input_inbox_reset(&inbox, 0);
    inbox.typed = 0;
    for (uint32_t i = 0; i <= digits; i++) {
        uint32_t code = i < digits ? keycode_digit_zero + i % 10 : keycode_enter;
        struct input_key pressed = {8, true, code, 0, 0};
        struct input_key released = {8, false, code, 0, 0};
        CHECK(test, input_write_press(&inbox, &pressed) && input_write_press(&inbox, &released));
    }
    CHECK_EQ_U64(test, inbox.typed, digits + 1u);
    CHECK_EQ_U64(test, inbox.dropped, 0);
    uint8_t bytes[sizeof(RecordsText) + 8];
    for (uint32_t i = 0; i < digits; i++) {
        CHECK(test, text_record(i * 2 + 1, bytes, sizeof bytes));
        RecordsText record;
        memcpy(&record, bytes, sizeof record);
        CHECK(test, record.phase == records_text_commit && bytes[record.text.offset] == '0' + i % 10);
    }
    CHECK(test, !text_record(digits * 2, bytes, sizeof bytes));
}

static void ime_text_phases_stay_text_records(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    static const uint8_t word[] = "\xd0\xb4\xd0\xb0";
    struct input_text commit = {6, input_text_commit, 0, 0, word, sizeof word - 1u};
    CHECK(test, input_write_ime(&inbox, &commit));
    RecordsText record;
    CHECK(test, first_record(records_kind_text, &record, sizeof record));
    CHECK(test, record.phase == records_text_commit && record.text.length == sizeof word - 1u);
}

static void edit_state_packs_nine_words_then_the_text(ctest_t *test) {
    static const uint8_t word[] = "\xd0\xbf\xd1\x80\xd0\xb8";
    struct input_edit edit = {9, 3, 4, 0, 2, 6, 0, 6, word, sizeof word - 1u};
    uint8_t bytes[input_edit_header_bytes + 8];
    uint32_t length = input_edit_pack(&edit, bytes, sizeof bytes);
    CHECK_EQ_U64(test, length, input_edit_header_bytes + sizeof word - 1u);
    uint32_t words[input_edit_header_bytes / sizeof(uint32_t)];
    memcpy(words, bytes, sizeof words);
    CHECK(test, words[0] == 9 && words[1] == 3 && words[2] == 4 && words[4] == 2 && words[5] == 6 && words[7] == 6 && words[8] == sizeof word - 1u);
    CHECK(test, memcmp(bytes + input_edit_header_bytes, word, sizeof word - 1u) == 0);
    CHECK_EQ_U64(test, input_edit_pack(&edit, bytes, input_edit_header_bytes + 2), 0);
    CHECK_EQ_U64(test, input_edit_pack(&edit, bytes, 4), 0);
}

static void an_action_names_its_node_and_no_place(ctest_t *test) {
    input_inbox_reset(&inbox, 0);
    CHECK(test, input_write_action(&inbox, 7, 41, records_a11y_focus));
    RecordsA11yAction record;
    CHECK_EQ_U64(test, input_inbox_used(&inbox), sizeof record);
    memcpy(&record, inbox.bytes, sizeof record);
    CHECK(test, record.header.kind == records_kind_a11y_action && record.time == 7);
    CHECK(test, record.node == 41 && record.action == records_a11y_focus && record.argument == 0);
}

CTEST_SUITE("input", {"named_keys_follow_the_shared_table", named_keys_follow_the_shared_table},
            {"letters_follow_shift_and_caps_lock", letters_follow_shift_and_caps_lock},
            {"digits_and_punctuation_are_unshifted_only", digits_and_punctuation_are_unshifted_only},
            {"modifiers_map_every_meta_bit", modifiers_map_every_meta_bit}, {"motion_actions_become_phases", motion_actions_become_phases},
            {"pointer_record_carries_subpixels", pointer_record_carries_subpixels},
            {"only_a_finger_is_marked_as_touch", only_a_finger_is_marked_as_touch},
            {"key_record_carries_code_and_repeat", key_record_carries_code_and_repeat},
            {"viewport_scale_follows_density", viewport_scale_follows_density},
            {"text_record_carries_utf8_and_cursor", text_record_carries_utf8_and_cursor},
            {"text_phases_outside_the_stub_are_refused", text_phases_outside_the_stub_are_refused},
            {"full_inbox_drops_and_recovers", full_inbox_drops_and_recovers}, {"ime_keys_become_key_records", ime_keys_become_key_records},
            {"ime_text_phases_stay_text_records", ime_text_phases_stay_text_records},
            {"a_scanners_burst_fits_one_inbox_and_counts_as_typing", a_scanners_burst_fits_one_inbox_and_counts_as_typing},
            {"printable_presses_also_type_their_character", printable_presses_also_type_their_character},
            {"edit_state_packs_nine_words_then_the_text", edit_state_packs_nine_words_then_the_text},
            {"an_action_names_its_node_and_no_place", an_action_names_its_node_and_no_place})
