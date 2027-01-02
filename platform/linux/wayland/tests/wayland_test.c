#define _GNU_SOURCE 1

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/wayland/src/internal.h"

struct xkb_state {
    int unused;
};

static struct xkb_state fake_state;
static struct wayland_window window;
static uint32_t words[8];
static uint32_t unrefs;
static uint32_t contexts;

static void fake_entry(void) {
}

static xkb_any_function lookup_all(const char *name) {
    return name != NULL ? fake_entry : NULL;
}

static xkb_any_function lookup_some(const char *name) {
    return strcmp(name, "xkb_state_update_mask") == 0 ? NULL : fake_entry;
}

static xkb_any_function lookup_none(const char *name) {
    return name == NULL ? fake_entry : NULL;
}

static xkb_keysym_t fake_one_sym(struct xkb_state *state, xkb_keycode_t key) {
    return state == &fake_state && key == 38 ? 0x61u : 0u;
}

static int fake_utf8(struct xkb_state *state, xkb_keycode_t key, char *buffer, size_t size) {
    if (state != &fake_state || key != 38 || size < 2) {
        return 0;
    }
    memcpy(buffer, "a", 2);
    return 1;
}

static int fake_repeats(struct xkb_keymap *keymap, xkb_keycode_t key) {
    return keymap == NULL && key == 38 ? 1 : 0;
}

static void unref_compose_state(struct xkb_compose_state *state) {
    unrefs += state == NULL ? 1u : 1u;
}

static void unref_compose_table(struct xkb_compose_table *table) {
    unrefs += table == NULL ? 1u : 1u;
}

static void unref_state(struct xkb_state *state) {
    unrefs += state == NULL ? 1u : 1u;
}

static void unref_keymap(struct xkb_keymap *keymap) {
    unrefs += keymap == NULL ? 1u : 1u;
}

static void unref_context(struct xkb_context *context) {
    unrefs += context == NULL ? 1u : 1u;
}

static struct xkb_context *fake_context_new(enum xkb_context_flags flags) {
    contexts += flags == XKB_CONTEXT_NO_FLAGS ? 1u : 0u;
    return NULL;
}

static void counting(void) {
    unrefs = 0;
    contexts = 0;
    xkb_compose_state_unref = unref_compose_state;
    xkb_compose_table_unref = unref_compose_table;
    xkb_state_unref = unref_state;
    xkb_keymap_unref = unref_keymap;
    xkb_context_unref = unref_context;
    xkb_context_new = fake_context_new;
}

static int keymap_file(void) {
    FILE *text = tmpfile();
    int file = text != NULL && fputc('k', text) != EOF && fflush(text) == 0 ? dup(fileno(text)) : -1;
    if (text != NULL) {
        fclose(text);
    }
    return file;
}

static void reset(void) {
    memset(&window, 0, sizeof window);
    window.clipboard.reading = -1;
    window.keys.state = &fake_state;
    xkb_state_key_get_one_sym = fake_one_sym;
    xkb_state_key_get_utf8 = fake_utf8;
    xkb_keymap_key_repeats = fake_repeats;
}

static struct wire_message message_of(uint32_t opcode, const uint32_t *values, uint32_t count) {
    memcpy(words, values, count * sizeof values[0]);
    return (struct wire_message){0, opcode, (const uint8_t *)words, count * 4, 0, false};
}

static void key(uint32_t serial, uint32_t code, uint32_t pressed) {
    uint32_t values[] = {serial, 0, code, pressed};
    struct wire_message message = message_of(wl_keyboard_key_event, values, 4);
    keyboard_event(&window, &message);
}

static void press_pushes_key(ctest_t *test) {
    reset();
    key(7, 30, wl_keyboard_key_state_pressed);
    struct wayland_input input = {0};
    CHECK(test, wayland_next_input(&window, &input));
    CHECK_EQ_U64(test, input.kind, wayland_input_key);
    CHECK(test, input.pressed);
    CHECK_EQ_U64(test, input.keysym, 0x61);
    CHECK_EQ_U64(test, input.button, 38);
    CHECK_EQ_MEM(test, input.text, input.length, "a", 1);
    CHECK_EQ_U64(test, window.input_serial, 7);
}

static void release_pushes_key_up(ctest_t *test) {
    reset();
    key(8, 30, wl_keyboard_key_state_released);
    struct wayland_input input = {0};
    CHECK(test, wayland_next_input(&window, &input));
    CHECK(test, !input.pressed);
    CHECK_EQ_U64(test, input.keysym, 0x61);
    CHECK_EQ_U64(test, input.button, 38);
}

static void a_held_key_is_marked_repeated(ctest_t *test) {
    reset();
    window.keys.repeat_rate = 25;
    window.keys.repeat_delay = 0;
    key(7, 30, wl_keyboard_key_state_pressed);
    keyboard_repeat(&window);
    struct wayland_input first = {0};
    struct wayland_input again = {0};
    CHECK(test, wayland_next_input(&window, &first));
    CHECK(test, wayland_next_input(&window, &again));
    CHECK(test, first.pressed && !first.repeated);
    CHECK(test, again.pressed && again.repeated);
    CHECK_EQ_U64(test, again.keysym, first.keysym);
}

static void unknown_key_pushes_nothing(ctest_t *test) {
    reset();
    key(9, 31, wl_keyboard_key_state_pressed);
    struct wayland_input input = {0};
    CHECK(test, !wayland_next_input(&window, &input));
}

static void no_keymap_pushes_nothing(ctest_t *test) {
    reset();
    window.keys.state = NULL;
    key(10, 30, wl_keyboard_key_state_pressed);
    struct wayland_input input = {0};
    CHECK(test, !wayland_next_input(&window, &input));
}

static void repeat_info_drops_negative_rate(ctest_t *test) {
    reset();
    uint32_t values[] = {0xFFFFFFFBu, 600};
    struct wire_message message = message_of(wl_keyboard_repeat_info_event, values, 2);
    keyboard_event(&window, &message);
    CHECK_EQ_U64(test, window.keys.repeat_rate, 0);
    CHECK_EQ_U64(test, window.keys.repeat_delay, 600);
}

static void fill_needs_every_function(ctest_t *test) {
    CHECK(test, !xkb_fill(lookup_some));
    CHECK(test, !xkb_loaded());
    CHECK(test, xkb_context_new == NULL);
    CHECK(test, xkb_fill(lookup_all));
    CHECK(test, xkb_loaded());
    CHECK(test, !xkb_fill(lookup_none));
    CHECK(test, !xkb_loaded());
}

static void wire_round_trip(ctest_t *test) {
    static struct wire wire;
    memset(&wire, 0, sizeof wire);
    wire_begin(&wire, 3, 2);
    wire_uint(&wire, 77);
    wire_string(&wire, "jui");
    wire_end(&wire);
    memcpy(wire.incoming, wire.out, wire.out_used);
    wire.incoming_used = wire.out_used;
    struct wire_message message = {0};
    CHECK(test, wire_next(&wire, &message));
    CHECK_EQ_U64(test, message.object, 3);
    CHECK_EQ_U64(test, message.opcode, 2);
    CHECK_EQ_U64(test, message_uint(&message), 77);
    struct wire_text text = message_string(&message);
    CHECK_EQ_MEM(test, text.bytes, text.length, "jui", 3);
    CHECK(test, !message.bad);
}

static void wire_refuses_short_size(ctest_t *test) {
    static struct wire wire;
    memset(&wire, 0, sizeof wire);
    uint32_t header[2] = {3, (4u << 16) | 1u};
    memcpy(wire.incoming, header, sizeof header);
    wire.incoming_used = sizeof header;
    struct wire_message message = {0};
    CHECK(test, !wire_next(&wire, &message));
    CHECK(test, wire.failed);
}

static void string_past_the_end_is_bad(ctest_t *test) {
    uint32_t values[] = {100};
    struct wire_message message = message_of(0, values, 1);
    struct wire_text text = message_string(&message);
    CHECK(test, message.bad);
    CHECK_EQ_U64(test, text.length, 0);
}

static void release_unrefs_every_object(ctest_t *test) {
    reset();
    CHECK(test, xkb_fill(lookup_all));
    counting();
    keyboard_release(&window.keys);
    CHECK_EQ_U64(test, unrefs, 5);
    CHECK(test, window.keys.state == NULL);
    CHECK(test, !xkb_fill(lookup_none));
}

static void keymap_with_library_makes_context(ctest_t *test) {
    reset();
    CHECK(test, xkb_fill(lookup_all));
    counting();
    window.wire.incoming_fds[0] = keymap_file();
    window.wire.incoming_fd_count = 1;
    uint32_t values[] = {wl_keyboard_keymap_format_xkb_v1, 1};
    struct wire_message message = message_of(wl_keyboard_keymap_event, values, 2);
    keyboard_event(&window, &message);
    CHECK_EQ_U64(test, contexts, 1);
    CHECK_EQ_U64(test, unrefs, 5);
    CHECK_EQ_U64(test, window.wire.incoming_fd_count, 0);
    CHECK(test, !xkb_fill(lookup_none));
}

static void prepare_maps_a_pool(ctest_t *test) {
    reset();
    window.pool_file = -1;
    window.width = 4;
    window.height = 2;
    window.integer_scale = 1;
    CHECK(test, buffers_prepare(&window));
    CHECK(test, window.pool_file >= 0);
    CHECK(test, window.pool_memory != NULL);
    window.wire.socket = -1;
    wayland_close(&window);
}

static void send_to_closed_reader_returns(ctest_t *test) {
    reset();
    CHECK(test, signal(SIGPIPE, SIG_IGN) != SIG_ERR);
    uint32_t values[3] = {5, 0, 0};
    memcpy(&values[1], "TEXT", 5);
    int ends[2] = {-1, -1};
    CHECK(test, pipe2(ends, O_CLOEXEC) == 0);
    close(ends[0]);
    window.clipboard.copied_length = 64;
    window.wire.incoming_fds[0] = ends[1];
    window.wire.incoming_fd_count = 1;
    struct wire_message message = message_of(wl_data_source_send_event, values, 3);
    CHECK(test, clipboard_event(&window, kind_data_source, &message));
    CHECK_EQ_U64(test, window.wire.incoming_fd_count, 0);
    CHECK(test, fcntl(ends[1], F_GETFD) == -1);
}

static int text_window(void) {
    int ends[2] = {-1, -1};
    reset();
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, ends) != 0) {
        return -1;
    }
    window.wire.socket = ends[0];
    window.ids.text_input = 9;
    return ends[1];
}

static uint32_t content_sent(int reader, uint32_t *hints) {
    uint32_t sent[64] = {0};
    uint32_t purpose = UINT32_MAX;
    bool enabled = false;
    bool committed = false;
    ssize_t length = recv(reader, sent, sizeof sent, 0);
    size_t count = length > 0 ? (size_t)length / 4 : 0;
    for (size_t word = 0; word + 1 < count && sent[word + 1] >> 16 >= 8; word += (sent[word + 1] >> 16) / 4) {
        uint32_t opcode = sent[word] == 9 ? sent[word + 1] & 0xFFFF : UINT32_MAX;
        enabled = enabled || opcode == zwp_text_input_v3_enable;
        *hints = opcode == zwp_text_input_v3_set_content_type ? sent[word + 2] : *hints;
        purpose = opcode == zwp_text_input_v3_set_content_type ? sent[word + 3] : purpose;
        committed = opcode == zwp_text_input_v3_commit;
    }
    return enabled && committed ? purpose : UINT32_MAX;
}

static void text_event(uint32_t opcode) {
    uint32_t surface = 3;
    struct wire_message message = message_of(opcode, &surface, 1);
    text_input_event(&window, &message);
}

static int entered_window(ctest_t *test, uint32_t *hints) {
    int reader = text_window();
    CHECK(test, reader >= 0);
    text_event(zwp_text_input_v3_enter_event);
    CHECK(test, wire_flush(&window.wire));
    CHECK_EQ_U64(test, content_sent(reader, hints), zwp_text_input_v3_content_purpose_normal);
    return reader;
}

static void a_password_is_told_at_once_and_only_when_it_changes(ctest_t *test) {
    uint32_t hints = UINT32_MAX;
    int reader = entered_window(test, &hints);
    CHECK_EQ_U64(test, hints, 0);
    wayland_text_secret(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_password);
    CHECK_EQ_U64(test, hints, 0x40 | 0x80);
    wayland_text_secret(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    wayland_text_secret(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_normal);
    CHECK_EQ_U64(test, hints, 0);
    close(reader);
    close(window.wire.socket);
}

static void a_window_that_comes_back_tells_a_password_first(ctest_t *test) {
    uint32_t hints = UINT32_MAX;
    int reader = text_window();
    wayland_text_secret(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    text_event(zwp_text_input_v3_enter_event);
    CHECK(test, wire_flush(&window.wire));
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_password);
    CHECK_EQ_U64(test, hints, 0x40 | 0x80);
    close(reader);
    close(window.wire.socket);
}

static void text_string(uint32_t opcode, const char *text) {
    uint32_t values[4] = {(uint32_t)strlen(text) + 1, 0, 0, 0};
    memcpy(&values[1], text, strlen(text) + 1);
    struct wire_message message = message_of(opcode, values, 4);
    text_input_event(&window, &message);
}

static void composed(const char *text) {
    text_string(zwp_text_input_v3_preedit_string_event, text);
    text_event(zwp_text_input_v3_done_event);
}

static void committed(const char *text) {
    text_string(zwp_text_input_v3_commit_string_event, text);
    text_event(zwp_text_input_v3_done_event);
}

static void take_one(ctest_t *test, uint32_t kind) {
    struct wayland_input input = {0};
    CHECK(test, wayland_next_input(&window, &input));
    CHECK_EQ_U64(test, input.kind, kind);
}

static void a_composition_is_never_broken_off_by_the_early_word(ctest_t *test) {
    uint32_t hints = UINT32_MAX;
    int reader = entered_window(test, &hints);
    composed("ni");
    wayland_text_secret_early(&window);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    wayland_text_secret(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_password);
    wayland_text_secret(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_normal);
    wayland_text_secret_early(&window);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_password);
    close(reader);
    close(window.wire.socket);
}

__attribute__((noinline)) static void press_button(ctest_t *test) {
    struct wayland_input press = {.kind = wayland_input_button, .pressed = true};
    window_push(&window, &press);
    take_one(test, wayland_input_button);
}

static void a_dropped_composition_starts_the_input_method_anew(ctest_t *test) {
    uint32_t hints = UINT32_MAX;
    int reader = entered_window(test, &hints);
    composed("abc");
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    take_one(test, wayland_input_preedit);
    wayland_text_composes(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    press_button(test);
    uint32_t before = window.text.commits;
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_normal);
    CHECK_EQ_U64(test, window.text.commits, before + 1);
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    close(reader);
    close(window.wire.socket);
}

static void a_composition_that_ends_by_itself_sends_nothing(ctest_t *test) {
    uint32_t hints = UINT32_MAX;
    int reader = entered_window(test, &hints);
    composed("abc");
    take_one(test, wayland_input_preedit);
    composed("");
    take_one(test, wayland_input_preedit);
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    composed("abc");
    take_one(test, wayland_input_preedit);
    committed("abc");
    take_one(test, wayland_input_text);
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    text_string(zwp_text_input_v3_commit_string_event, "ab");
    composed("cd");
    take_one(test, wayland_input_text);
    take_one(test, wayland_input_preedit);
    wayland_text_composes(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_normal);
    close(reader);
    close(window.wire.socket);
}

static void a_password_or_leave_during_a_composition_enables_at_most_once(ctest_t *test) {
    uint32_t hints = UINT32_MAX;
    int reader = entered_window(test, &hints);
    composed("abc");
    take_one(test, wayland_input_preedit);
    wayland_text_secret_early(&window);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    uint32_t before = window.text.commits;
    wayland_text_secret(&window, true);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_password);
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    CHECK_EQ_U64(test, window.text.commits, before + 1);
    wayland_text_secret(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_normal);
    composed("abc");
    take_one(test, wayland_input_preedit);
    text_event(zwp_text_input_v3_leave_event);
    before = window.text.commits;
    wayland_text_composes(&window, false);
    CHECK(test, wire_flush(&window.wire));
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    CHECK_EQ_U64(test, window.text.commits, before);
    text_event(zwp_text_input_v3_enter_event);
    CHECK(test, wire_flush(&window.wire));
    CHECK_EQ_U64(test, content_sent(reader, &hints), zwp_text_input_v3_content_purpose_normal);
    wayland_text_composes(&window, false);
    CHECK_EQ_U64(test, content_sent(reader, &hints), UINT32_MAX);
    close(reader);
    close(window.wire.socket);
}

CTEST_SUITE("linux_wayland",
            {"press_pushes_key", press_pushes_key},
            {"release_pushes_key_up", release_pushes_key_up},
            {"a_held_key_is_marked_repeated", a_held_key_is_marked_repeated},
            {"unknown_key_pushes_nothing", unknown_key_pushes_nothing},
            {"no_keymap_pushes_nothing", no_keymap_pushes_nothing},
            {"repeat_info_drops_negative_rate", repeat_info_drops_negative_rate},
            {"fill_needs_every_function", fill_needs_every_function},
            {"release_unrefs_every_object", release_unrefs_every_object},
            {"keymap_with_library_makes_context", keymap_with_library_makes_context},
            {"prepare_maps_a_pool", prepare_maps_a_pool},
            {"wire_round_trip", wire_round_trip},
            {"wire_refuses_short_size", wire_refuses_short_size},
            {"string_past_the_end_is_bad", string_past_the_end_is_bad},
            {"send_to_closed_reader_returns", send_to_closed_reader_returns},
            {"a_password_is_told_at_once_and_only_when_it_changes", a_password_is_told_at_once_and_only_when_it_changes},
            {"a_window_that_comes_back_tells_a_password_first", a_window_that_comes_back_tells_a_password_first},
            {"a_composition_is_never_broken_off_by_the_early_word", a_composition_is_never_broken_off_by_the_early_word},
            {"a_dropped_composition_starts_the_input_method_anew", a_dropped_composition_starts_the_input_method_anew},
            {"a_composition_that_ends_by_itself_sends_nothing", a_composition_that_ends_by_itself_sends_nothing},
            {"a_password_or_leave_during_a_composition_enables_at_most_once", a_password_or_leave_during_a_composition_enables_at_most_once})
