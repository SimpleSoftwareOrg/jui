#define _GNU_SOURCE 1

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/engine/engine.h"
#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/linux/access/access.h"
#include "platform/linux/client/client.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { request_bytes = 8192, url_bytes = 96, rounds = 400, wait_ms = 20, step_micros = 20000, texel_bytes = 4, scratch_bytes = 256, eased_rounds = 15 };

static const uint64_t idle_hour_micros = 3600000000ull;
static const uint64_t idle_hour_wall = 1700003600000ull;

static const char stream_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{\"said\":\"nothing yet\"}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"go\",\"said\"]},"
    "{\"id\":\"go\",\"component\":\"Button\",\"child\":\"label\",\"action\":{\"event\":{\"name\":\"press\",\"context\":{\"which\":\"go\"}}}},"
    "{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go now\"},{\"id\":\"said\",\"component\":\"Text\",\"text\":{\"@path\":\"/said\"}}]}}\n";
static const char answer_body[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"path\":\"/said\",\"value\":\"pressed\"}}\n";
static const char toast_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"io.github.simplesoftwareorg.jui.overlay.v1\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{\"toast\":true}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Toast\","
    "\"message\":\"Saved\",\"duration\":3000,\"open\":{\"@path\":\"/toast\"}}]}}\n";
static const char context_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"context\"]},"
    "{\"id\":\"context\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.overlay.v1\",\"component\":\"ContextMenu\",\"children\":[\"table\",\"move\"]},"
    "{\"id\":\"table\",\"component\":\"Button\",\"child\":\"table_label\",\"action\":{\"event\":{\"name\":\"open\"}}},"
    "{\"id\":\"table_label\",\"component\":\"Text\",\"text\":\"Table 7\"},"
    "{\"id\":\"move\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.overlay.v1\",\"component\":\"MenuItem\",\"label\":\"Move table\","
    "\"action\":{\"event\":{\"name\":\"move\"}}}]}}\n";

static const char link_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"https://example.org/pull/614\"}}}},"
    "{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Open it\"}]}}\n";
static const char bad_link_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"http://example.org/plain\"}}}},"
    "{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Open bad\"}]}}\n";
static const char link_url[] = "https://example.org/pull/614";

struct server {
    int listener;
    int peer;
    uint16_t port;
    uint32_t used;
    uint32_t served;
    bool close_post;
    const char *stream;
    char request[request_bytes];
    char last[request_bytes];
};

static struct server server;
static AccessTree tree;
static uint64_t clock_now;
static uint8_t texels[(size_t)client_atlas_side * client_atlas_side * texel_bytes];
static _Alignas(8) uint8_t scratch[scratch_bytes];

static bool server_open(void) {
    server.stream = stream_body;
    server.close_post = false;
    server.listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    server.peer = -1;
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof address;
    void *place = &address;
    bool bound = server.listener >= 0 && bind(server.listener, place, sizeof address) == 0 && listen(server.listener, 4) == 0;
    bool named = bound && getsockname(server.listener, place, &size) == 0;
    server.port = ntohs(address.sin_port);
    return named;
}

static uint32_t wanted_bytes(void) {
    const char *end = memmem(server.request, server.used, "\r\n\r\n", 4);
    if (end == NULL) {
        return 0;
    }
    const char *field = memmem(server.request, server.used, "Content-Length: ", 16);
    unsigned long body = 0;
    if (field != NULL && sscanf(field + 16, "%lu", &body) != 1) {
        return 0;
    }
    return (uint32_t)(end + 4 - server.request) + (uint32_t)body;
}

static void answer(void) {
    bool is_get = strncmp(server.request, "GET ", 4) == 0;
    memcpy(server.last, server.request, server.used);
    server.last[server.used] = 0;
    if (!is_get && server.close_post) {
        close(server.peer);
        server.peer = -1;
        server.used = 0;
        return;
    }
    const char *body = is_get ? server.stream : answer_body;
    char head[128];
    int written = snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", strlen(body));
    bool sent = written > 0 && send(server.peer, head, (size_t)written, MSG_NOSIGNAL) == written;
    sent = sent && send(server.peer, body, strlen(body), MSG_NOSIGNAL) == (ssize_t)strlen(body);
    server.served += sent ? 1u : 0u;
    close(server.peer);
    server.peer = -1;
    server.used = 0;
}

static void server_poll(void) {
    if (server.peer < 0) {
        server.peer = accept4(server.listener, NULL, NULL, SOCK_CLOEXEC);
        server.used = 0;
    }
    ssize_t got = server.peer >= 0 ? recv(server.peer, server.request + server.used, request_bytes - 1 - server.used, MSG_DONTWAIT) : 0;
    server.used += got > 0 ? (uint32_t)got : 0u;
    uint32_t wanted = wanted_bytes();
    if (server.peer >= 0 && wanted > 0 && server.used >= wanted) {
        answer();
    }
}

static void wait_a_little(void) {
    struct pollfd watched[1 + client_poll_count] = {{server.peer >= 0 ? server.peer : server.listener, POLLIN, 0}};
    uint32_t count = 1 + client_descriptors(watched + 1, client_poll_count);
    (void)poll(watched, count, wait_ms);
}

static bool viewport(void) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    if (record == NULL) {
        return false;
    }
    *record = (RecordsViewport){record->header, 0, 480, 320, 1024, 0};
    client_input(scratch, records_writer_finish(&writer));
    return true;
}

static void pointer(uint32_t phase, const AccessNode *node) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    if (record != NULL) {
        record->phase = phase;
        record->pos_x = (node->left + node->width / 2) * 64;
        record->pos_y = (node->top + node->height / 2) * 64;
        record->buttons = phase == records_pointer_down ? 1u : 0u;
        client_input(scratch, records_writer_finish(&writer));
    }
}

static void pointer_at(const AccessNode *node, uint32_t phase, uint64_t time) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    if (record != NULL) {
        record->time = time;
        record->phase = phase;
        record->pos_x = (node->left + node->width / 2) * 64;
        record->pos_y = (node->top + node->height / 2) * 64;
        record->buttons = phase == records_pointer_down ? 1 : 0;
        client_input(scratch, records_writer_finish(&writer));
    }
}

static void press_at(const AccessNode *node) {
    pointer_at(node, records_pointer_down, clock_now);
}

static void round_trip(void) {
    wait_a_little();
    server_poll();
    clock_now += step_micros;
    (void)client_step(clock_now, 1700000000000u + clock_now / 1000);
    (void)client_frame(clock_now, 1700000000000u + clock_now / 1000, true);
    uint32_t length = 0;
    const uint8_t *update = client_access(&length);
    if (length > 0) {
        (void)access_apply(&tree, update, length);
    }
}

static const AccessNode *wait_for(const char *name) {
    for (uint32_t i = 0; i < rounds && access_named(&tree, name, false) == NULL; i++) {
        round_trip();
    }
    return access_named(&tree, name, false);
}

static uint64_t wall_now(void) {
    return 1700000000000u + clock_now / 1000;
}

static uint32_t frame_count(void) {
    return client_report().frames;
}

static void take_access(void) {
    uint32_t length = 0;
    const uint8_t *update = client_access(&length);
    if (length > 0) {
        (void)access_apply(&tree, update, length);
    }
}

static bool open_session_for(const char *body) {
    static char stream[url_bytes];
    static char actions[url_bytes];
    server.stream = body;
    (void)snprintf(stream, sizeof stream, "http://127.0.0.1:%u/g.jsonl", server.port);
    (void)snprintf(actions, sizeof actions, "http://127.0.0.1:%u/g/actions", server.port);
    ClientConfig config = {stream, actions, {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE}};
    access_reset(&tree);
    return client_open(&config) && client_atlas(texels) && client_font(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len) &&
           viewport();
}

static bool open_session(void) {
    return open_session_for(stream_body);
}

static bool still_after_a_move(const AccessNode *node) {
    pointer(records_pointer_move, node);
    clock_now += step_micros;
    return client_still(clock_now, 1700000000000u + clock_now / 1000);
}

static bool rests_after_easing(void) {
    for (uint32_t round = 0; round < eased_rounds && client_next_at(true) <= clock_now; round++) {
        clock_now += step_micros;
        (void)client_step(clock_now, 1700000000000u + clock_now / 1000);
        (void)client_frame(clock_now, 1700000000000u + clock_now / 1000, true);
    }
    return client_next_at(true) > clock_now;
}

static void idle_moves(ctest_t *test, const AccessNode *button) {
    CHECK(test, !still_after_a_move(button));
    uint32_t frames = client_report().frames;
    (void)client_frame(clock_now, 1700000000000u + clock_now / 1000, true);
    CHECK_EQ_U64(test, client_report().frames, frames);
    CHECK_EQ_U64(test, driver_cursor(), jui_cursor_pointer);
    CHECK(test, rests_after_easing());
    CHECK(test, still_after_a_move(button));
    static AccessNode beside;
    beside = *button;
    beside.top += beside.height / 4;
    CHECK(test, still_after_a_move(&beside));
}

static void agent_session_draws_and_answers_a_press(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session());
    const AccessNode *button = wait_for("Go now");
    CHECK(test, button != NULL);
    CHECK(test, access_named(&tree, "nothing yet", false) != NULL);
    if (button == NULL) {
        return;
    }
    static AccessNode pressed;
    pressed = *button;
    idle_moves(test, &pressed);
    pointer(records_pointer_down, &pressed);
    pointer(records_pointer_up, &pressed);
    CHECK(test, wait_for("pressed") != NULL);
    CHECK(test, strstr(server.last, "POST /g/actions") != NULL && strstr(server.last, "\"name\":\"press\"") != NULL);
    CHECK(test, strstr(server.last, "\"org_simplesoftware_jui_press\":\"") != NULL);
    ClientReport report = client_report();
    CHECK_EQ_U64(test, report.transport.actions_sent, 1);
    CHECK_EQ_U64(test, report.driver.refused, 0);
    CHECK(test, report.digest != 0 && report.fonts == 1);
    client_close();
    close(server.listener);
}

static void action_after_an_idle_hour_has_the_press_time(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session());
    const AccessNode *button = wait_for("Go now");
    CHECK(test, button != NULL);
    if (button == NULL) {
        return;
    }
    uint32_t frames = client_report().frames;
    clock_now += idle_hour_micros;
    (void)client_step(clock_now, idle_hour_wall);
    CHECK_EQ_U64(test, client_report().frames, frames);
    pointer(records_pointer_down, button);
    pointer(records_pointer_up, button);
    CHECK(test, wait_for("pressed") != NULL);
    CHECK(test, strstr(server.last, "POST /g/actions") != NULL && strstr(server.last, "\"timestamp\":\"2023-11-14T23:13:20.000Z\"") != NULL);
    client_close();
    close(server.listener);
}

static void toast_expires_on_its_wake_without_input_or_message(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_for(toast_body));
    const AccessNode *toast = wait_for("Saved");
    CHECK(test, toast != NULL);
    if (toast == NULL) {
        return;
    }
    CHECK(test, rests_after_easing());
    uint64_t due = client_next_at(true);
    CHECK(test, due != UINT64_MAX && due > clock_now);
    static AccessNode place;
    place = *toast;
    place.top += place.height * 3;
    (void)still_after_a_move(&place);
    (void)client_frame(clock_now, wall_now(), true);
    CHECK(test, still_after_a_move(&place));
    CHECK(test, still_after_a_move(&place));
    CHECK_EQ_U64(test, client_next_at(true), due);
    uint32_t frames = frame_count();
    clock_now = due - 1;
    CHECK(test, !client_step(clock_now, wall_now()));
    CHECK_EQ_U64(test, frame_count(), frames);
    CHECK_EQ_U64(test, client_next_at(true), due);
    clock_now = due;
    CHECK(test, client_step(clock_now, wall_now()));
    CHECK_EQ_U64(test, client_next_at(true), UINT64_MAX);
    CHECK(test, !client_still(clock_now, wall_now()));
    (void)client_frame(clock_now, wall_now(), true);
    take_access();
    CHECK(test, access_named(&tree, "Saved", false) == NULL);
    CHECK_EQ_U64(test, frame_count(), frames + 1);
    client_close();
    close(server.listener);
}

static void long_press_fires_at_its_wake_without_input(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_for(context_body));
    const AccessNode *target = wait_for("Table 7");
    CHECK(test, target != NULL);
    if (target == NULL) {
        return;
    }
    AccessNode pressed = *target;
    press_at(&pressed);
    uint64_t due = clock_now + jui_long_press_us;
    CHECK_EQ_U64(test, client_next_at(true), due);
    if (client_next_at(true) != due) {
        client_close();
        close(server.listener);
        return;
    }
    clock_now = due - 1;
    CHECK(test, !client_step(clock_now, wall_now()));
    (void)client_frame(clock_now, wall_now(), true);
    take_access();
    CHECK(test, access_named(&tree, "Move table", false) == NULL);
    clock_now = due;
    CHECK(test, client_step(clock_now, wall_now()));
    CHECK(test, !client_still(clock_now, wall_now()));
    (void)client_frame(clock_now, wall_now(), true);
    take_access();
    CHECK(test, access_named(&tree, "Move table", false) != NULL);
    CHECK(test, rests_after_easing());
    CHECK_EQ_U64(test, client_next_at(true), UINT64_MAX);
    CHECK(test, !client_step(clock_now, wall_now()));
    client_close();
    close(server.listener);
}

static void a_release_read_late_but_sent_soon_is_a_tap(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_for(context_body));
    const AccessNode *target = wait_for("Table 7");
    CHECK(test, target != NULL);
    if (target == NULL) {
        return;
    }
    static AccessNode pressed;
    pressed = *target;
    uint64_t down = clock_now;
    press_at(&pressed);
    clock_now = down + jui_long_press_us + 200000;
    pointer_at(&pressed, records_pointer_up, down + 80000);
    (void)client_step(clock_now, wall_now());
    (void)client_frame(clock_now, wall_now(), true);
    take_access();
    CHECK(test, access_named(&tree, "Move table", false) == NULL);
    for (int turn = 0; turn < 200 && client_report().transport.actions_sent == 0; turn++) {
        round_trip();
    }
    CHECK_EQ_U64(test, client_report().transport.actions_sent, 1);
    client_close();
    close(server.listener);
}

static void an_overdue_long_press_wake_draws_one_frame(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_for(context_body));
    const AccessNode *target = wait_for("Table 7");
    CHECK(test, target != NULL);
    if (target == NULL) {
        return;
    }
    AccessNode pressed = *target;
    press_at(&pressed);
    uint64_t due = clock_now + jui_long_press_us;
    uint32_t frames = frame_count();
    clock_now = due + step_micros;
    CHECK(test, client_step(clock_now, wall_now()));
    CHECK(test, !client_still(clock_now, wall_now()));
    (void)client_frame(clock_now, wall_now(), true);
    take_access();
    CHECK(test, access_named(&tree, "Move table", false) != NULL);
    CHECK_EQ_U64(test, frame_count(), frames + 1);
    CHECK(test, rests_after_easing());
    CHECK_EQ_U64(test, client_next_at(true), UINT64_MAX);
    frames = frame_count();
    CHECK(test, !client_step(clock_now, wall_now()));
    CHECK_EQ_U64(test, frame_count(), frames);
    client_close();
    close(server.listener);
}

static bool link_waits(void) {
    JuiBytes link = client_link();
    return link.length == sizeof link_url - 1 && memcmp(link.bytes, link_url, link.length) == 0;
}

static void a_press_keeps_its_link_for_the_window(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_for(link_body));
    const AccessNode *button = wait_for("Open it");
    CHECK(test, button != NULL);
    if (button == NULL) {
        return;
    }
    static AccessNode pressed;
    pressed = *button;
    uint32_t served = server.served;
    CHECK_EQ_U64(test, client_link().length, 0);
    for (uint32_t press = 0; press < 3; press++) {
        pointer(records_pointer_down, &pressed);
        pointer(records_pointer_up, &pressed);
        round_trip();
        round_trip();
    }
    CHECK(test, link_waits());
    client_link_taken();
    CHECK(test, link_waits());
    client_link_taken();
    CHECK_EQ_U64(test, client_link().length, 0);
    client_link_taken();
    CHECK_EQ_U64(test, client_link().length, 0);
    CHECK_EQ_U64(test, server.served, served);
    CHECK_EQ_U64(test, client_report().transport.actions_sent, 0);
    client_close();
    close(server.listener);
}

static void a_refused_scheme_emits_an_error_and_queues_no_link(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_for(bad_link_body));
    const AccessNode *button = wait_for("Open bad");
    CHECK(test, button != NULL);
    if (button == NULL) {
        return;
    }
    static AccessNode pressed;
    pressed = *button;
    uint32_t served = server.served;
    server.last[0] = 0;
    pointer(records_pointer_down, &pressed);
    pointer(records_pointer_up, &pressed);
    for (uint32_t round = 0; round < rounds && server.served == served; round++) {
        round_trip();
    }
    CHECK_EQ_U64(test, client_link().length, 0);
    CHECK(test, server.served > served);
    CHECK(test, strstr(server.last, "EXPRESSION_ERROR") != NULL);
    CHECK(test, strstr(server.last, "Unsupported URL scheme") != NULL);
    client_close();
    close(server.listener);
}

static void press_named(const char *name) {
    static AccessNode copy;
    const AccessNode *node = access_named(&tree, name, false);
    if (node != NULL) {
        copy = *node;
        pointer(records_pointer_down, &copy);
        pointer(records_pointer_up, &copy);
    }
}

static bool open_session_with(const char *actions) {
    static char stream[url_bytes];
    server.stream = stream_body;
    (void)snprintf(stream, sizeof stream, "http://127.0.0.1:%u/g.jsonl", server.port);
    ClientConfig config = {stream, actions, {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE}};
    access_reset(&tree);
    return client_open(&config) && client_atlas(texels) && client_font(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len) &&
           viewport();
}

static ClientReport report_now(void) {
    static ClientReport kept;
    kept = client_report();
    return kept;
}

static void check_lost_counts(ctest_t *test, uint32_t sent, uint32_t failed) {
    ClientReport report = report_now();
    CHECK_EQ_U64(test, report.transport.actions_sent, sent);
    CHECK_EQ_U64(test, report.transport.actions_failed, failed);
    CHECK_EQ_U64(test, report.driver.refused, 0);
}

static void spin_rounds(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        round_trip();
    }
}

static void a_closed_post_says_the_last_step_may_be_lost(ctest_t *test) {
    CHECK(test, server_open());
    server.close_post = true;
    CHECK(test, open_session());
    CHECK(test, wait_for("Go now") != NULL);
    CHECK(test, access_named(&tree, "nothing yet", false) != NULL);
    press_named("Go now");
    CHECK(test, wait_for("The last step may be lost") != NULL);
    CHECK(test, access_named(&tree, "nothing yet", false) != NULL);
    check_lost_counts(test, 0, 1);
    server.close_post = false;
    spin_rounds(eased_rounds);
    press_named("Go now");
    CHECK(test, wait_for("pressed") != NULL);
    CHECK(test, access_named(&tree, "The last step may be lost", false) == NULL);
    check_lost_counts(test, 1, 1);
    client_close();
    close(server.listener);
}

static uint32_t count_named(const char *name) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < tree.count; i++) {
        if (strcmp(access_name(&tree, &tree.nodes[i]), name) == 0) {
            count++;
        }
    }
    return count;
}

static void two_closed_posts_show_the_word_once(ctest_t *test) {
    CHECK(test, server_open());
    server.close_post = true;
    CHECK(test, open_session());
    CHECK(test, wait_for("Go now") != NULL);
    press_named("Go now");
    CHECK(test, wait_for("The last step may be lost") != NULL);
    spin_rounds(eased_rounds);
    press_named("Go now");
    for (uint32_t i = 0; i < rounds && report_now().transport.actions_failed < 2; i++) {
        round_trip();
    }
    check_lost_counts(test, 0, 2);
    CHECK_EQ_U64(test, count_named("The last step may be lost"), 1);
    CHECK(test, access_named(&tree, "nothing yet", false) != NULL);
    client_close();
    close(server.listener);
}

static void without_an_action_url_a_press_says_nothing(ctest_t *test) {
    CHECK(test, server_open());
    CHECK(test, open_session_with(NULL));
    CHECK(test, wait_for("Go now") != NULL);
    press_named("Go now");
    spin_rounds(eased_rounds);
    CHECK(test, access_named(&tree, "The last step may be lost", false) == NULL);
    CHECK(test, access_named(&tree, "nothing yet", false) != NULL);
    check_lost_counts(test, 0, 0);
    client_close();
    close(server.listener);
}

CTEST_SUITE("linux_client",
            {"agent_session_draws_and_answers_a_press", agent_session_draws_and_answers_a_press},
            {"action_after_an_idle_hour_has_the_press_time", action_after_an_idle_hour_has_the_press_time},
            {"toast_expires_on_its_wake_without_input_or_message", toast_expires_on_its_wake_without_input_or_message},
            {"long_press_fires_at_its_wake_without_input", long_press_fires_at_its_wake_without_input},
            {"a_release_read_late_but_sent_soon_is_a_tap", a_release_read_late_but_sent_soon_is_a_tap},
            {"an_overdue_long_press_wake_draws_one_frame", an_overdue_long_press_wake_draws_one_frame},
            {"a_press_keeps_its_link_for_the_window", a_press_keeps_its_link_for_the_window},
            {"a_refused_scheme_emits_an_error_and_queues_no_link", a_refused_scheme_emits_an_error_and_queues_no_link},
            {"a_closed_post_says_the_last_step_may_be_lost", a_closed_post_says_the_last_step_may_be_lost},
            {"two_closed_posts_show_the_word_once", two_closed_posts_show_the_word_once},
            {"without_an_action_url_a_press_says_nothing", without_an_action_url_a_press_says_nothing})
