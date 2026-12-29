#include <string.h>

#include "ctest/ctest.h"
#include "platform/linux/input/input.h"
#include "platform/native/keys/keys.h"

enum {
    button_q = 24,
    button_p = 33,
    button_a = 38,
    button_l = 46,
    button_z = 52,
    button_c = 54,
    button_m = 58,
    button_comma = 59,
    button_left = 113,
    button_none = 0,
    keysym_cyrillic_a = 0x6c1,
    keysym_cyrillic_ze = 0x6da,
    keysym_cyrillic_upper_ze = 0x6fa,
    keysym_cyrillic_tse = 0x6c3,
    keysym_cyrillic_yu = 0x6c0,
    keysym_unicode_cyrillic_a = 0x1000430,
    keysym_unicode_cyrillic_ya = 0x100044f,
    keysym_unicode_cyrillic_pe = 0x100043f,
    keysym_unicode_cyrillic_el = 0x100043b,
    keysym_unicode_cyrillic_em = 0x100043c,
    keysym_latin_k = 0x6b,
    keysym_latin_y_diaeresis = 0xff,
    keysym_euro = 0x10020ac,
    keysym_left = 0xff51,
    scalar_cyrillic_a = 0x430,
    scalar_cyrillic_ze = 0x437,
    scalar_cyrillic_upper_ze = 0x417,
    scalar_cyrillic_tse = 0x446,
    scalar_cyrillic_yu = 0x44e,
    scalar_euro = 0x20ac
};

static struct wayland_input key_event(uint32_t keysym, const char *text, uint32_t button, uint32_t modifiers) {
    struct wayland_input event = {.kind = wayland_input_key, .pressed = true, .keysym = keysym, .button = button, .modifiers = modifiers};
    event.length = (uint32_t)strlen(text);
    memcpy(event.text, text, event.length);
    return event;
}

static uint32_t code_for(uint32_t keysym, const char *text, uint32_t button, uint32_t modifiers) {
    struct wayland_input event = key_event(keysym, text, button, modifiers);
    return linux_input_key_code(&event);
}

static void control_and_super_cyrillic_become_latin_places(ctest_t *test) {
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_a, "\xD0\xB0", button_a, wayland_control), 'a');
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_ze, "\xD0\xB7", button_z, wayland_control), 'z');
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_upper_ze, "\xD0\x97", button_z, wayland_control | wayland_shift), 'z');
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_tse, "\xD1\x86", button_c, wayland_super), 'c');
}

static void all_three_letter_rows_map_under_control(ctest_t *test) {
    CHECK_EQ_U64(test, code_for(keysym_unicode_cyrillic_ya, "", button_q, wayland_control), 'q');
    CHECK_EQ_U64(test, code_for(keysym_unicode_cyrillic_pe, "", button_p, wayland_control), 'p');
    CHECK_EQ_U64(test, code_for(keysym_unicode_cyrillic_a, "", button_a, wayland_control), 'a');
    CHECK_EQ_U64(test, code_for(keysym_unicode_cyrillic_el, "", button_l, wayland_control), 'l');
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_ze, "\xD0\xB7", button_z, wayland_control), 'z');
    CHECK_EQ_U64(test, code_for(keysym_unicode_cyrillic_em, "", button_m, wayland_control), 'm');
}

static void cyrillic_without_control_or_super_stays_cyrillic(ctest_t *test) {
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_a, "\xD0\xB0", button_a, 0), scalar_cyrillic_a);
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_ze, "\xD0\xB7", button_z, 0), scalar_cyrillic_ze);
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_upper_ze, "\xD0\x97", button_z, wayland_shift), scalar_cyrillic_upper_ze);
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_tse, "\xD1\x86", button_c, 0), scalar_cyrillic_tse);
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_a, "\xD0\xB0", button_a, wayland_alt), scalar_cyrillic_a);
}

static void latin_named_non_letter_and_unnumbered_keys_stay(ctest_t *test) {
    CHECK_EQ_U64(test, code_for(keysym_latin_k, "k", button_c, wayland_control), 'k');
    CHECK_EQ_U64(test, code_for(keysym_latin_y_diaeresis, "", button_a, wayland_control), keysym_latin_y_diaeresis);
    CHECK_EQ_U64(test, code_for(keysym_left, "", button_left, wayland_control), records_key_named_base + platform_key_left);
    CHECK_EQ_U64(test, code_for(keysym_left, "", button_a, wayland_control), records_key_named_base + platform_key_left);
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_yu, "\xD1\x8E", button_comma, wayland_control), scalar_cyrillic_yu);
    CHECK_EQ_U64(test, code_for(keysym_cyrillic_a, "\xD0\xB0", button_none, wayland_control), scalar_cyrillic_a);
}

static void press_release_repeat_and_altgr_euro(ctest_t *test) {
    struct wayland_input event = key_event(keysym_unicode_cyrillic_a, "", button_a, wayland_control);
    uint32_t press = linux_input_key_code(&event);
    event.pressed = false;
    CHECK_EQ_U64(test, press, 'a');
    CHECK_EQ_U64(test, linux_input_key_code(&event), press);
    event.pressed = true;
    event.repeated = true;
    CHECK_EQ_U64(test, linux_input_key_code(&event), 'a');
    CHECK_EQ_U64(test, code_for(keysym_euro, "\xE2\x82\xAC", button_a, 0), scalar_euro);
}

CTEST_SUITE("linux_input_keys",
            {"control_and_super_cyrillic_become_latin_places", control_and_super_cyrillic_become_latin_places},
            {"all_three_letter_rows_map_under_control", all_three_letter_rows_map_under_control},
            {"cyrillic_without_control_or_super_stays_cyrillic", cyrillic_without_control_or_super_stays_cyrillic},
            {"latin_named_non_letter_and_unnumbered_keys_stay", latin_named_non_letter_and_unnumbered_keys_stay},
            {"press_release_repeat_and_altgr_euro", press_release_repeat_and_altgr_euro})
