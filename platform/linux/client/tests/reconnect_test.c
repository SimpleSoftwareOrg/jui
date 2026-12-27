#define _GNU_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/linux/access/access.h"
#include "platform/linux/client/client.h"
#include "platform/linux/transport/tests/server.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum {
    url_bytes = 128,
    path_bytes = 96,
    rounds = 200,
    wait_ms = 10,
    step_micros = 20000,
    texel_bytes = 4,
    scratch_bytes = 256,
    large_rows = 180,
    large_bytes = 32768,
    partial_bytes = 24
};

static const char first_session[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s1\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"First session\"}]}}\n";

static const char second_session[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s1\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Second session\"}]}}\n";

static const char button_session[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s1\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\",\"action\":{\"event\":{\"name\":\"press\",\"context\":{\"which\":\"go\"}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Press me\"}]}}\n";

static char large_message[large_bytes];

static TestServer server;
static AccessTree tree;
static ClientReport snapshot;
static uint64_t clock_now;
static char socket_path[path_bytes];
static char stream_url[url_bytes];
static uint8_t texels[(size_t)client_atlas_side * client_atlas_side * texel_bytes];
static _Alignas(8) uint8_t scratch[scratch_bytes];

static bool send_viewport(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    if (record == NULL) {
        return false;
    }
    *record = (RecordsViewport){record->header, 0, width, height, 1024, 0};
    client_input(scratch, records_writer_finish(&writer));
    return true;
}

static void pump_once(void) {
    struct pollfd watched[client_poll_count];
    uint32_t count = client_descriptors(watched, client_poll_count);
    if (count > 0) {
        (void)poll(watched, count, wait_ms);
    }
    server_poll(&server);
    clock_now += step_micros;
    (void)client_step(clock_now, 1700000000000u + clock_now / 1000);
    (void)client_frame(clock_now, 1700000000000u + clock_now / 1000, true);
    uint32_t length = 0;
    const uint8_t *update = client_access(&length);
    if (length > 0) {
        (void)access_apply(&tree, update, length);
    }
}

static bool wait_accepted_count(uint32_t count) {
    for (uint32_t i = 0; i < rounds && server.accepted < count; i++) {
        pump_once();
    }
    return server.accepted >= count;
}

static bool wait_accepted(void) {
    return wait_accepted_count(1);
}

static bool wait_request(void) {
    for (uint32_t i = 0; i < rounds && server.used == 0; i++) {
        pump_once();
    }
    return server.used > 0;
}

static ClientReport *report_now(void) {
    snapshot = client_report();
    return &snapshot;
}

static bool wait_open(void) {
    for (uint32_t i = 0; i < rounds && report_now()->transport.state != transport_state_open; i++) {
        pump_once();
    }
    return report_now()->transport.state == transport_state_open;
}

static bool wait_named(const char *name) {
    for (uint32_t i = 0; i < rounds && access_named(&tree, name, false) == NULL; i++) {
        pump_once();
    }
    return access_named(&tree, name, false) != NULL;
}

static bool wait_disconnected(void) {
    for (uint32_t i = 0; i < rounds && !client_disconnected(); i++) {
        pump_once();
    }
    return client_disconnected();
}

static bool step_until_down(void) {
    for (uint32_t i = 0; i < rounds && !client_disconnected(); i++) {
        struct pollfd watched[client_poll_count];
        uint32_t count = client_descriptors(watched, client_poll_count);
        if (count > 0) {
            (void)poll(watched, count, wait_ms);
        }
        clock_now += step_micros;
        (void)client_step(clock_now, 1700000000000u + clock_now / 1000);
    }
    return client_disconnected();
}

static bool build_large_message(void) {
    int used = snprintf(large_message, sizeof large_message,
                        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s1\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Large session\"}");
    for (uint32_t i = 0; i < large_rows && used > 0 && (size_t)used < sizeof large_message; i++) {
        int added = snprintf(large_message + used, sizeof large_message - (size_t)used,
                             ",{\"id\":\"row%u\",\"component\":\"Text\",\"text\":\"Row %u\"}", i, i);
        if (added <= 0) {
            return false;
        }
        used += added;
    }
    int tail = snprintf(large_message + used, sizeof large_message - (size_t)used, "]}}\n");
    return tail > 0 && (size_t)(used + tail) < sizeof large_message;
}

static bool pointer_record(uint32_t phase, const AccessNode *node) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    if (record == NULL) {
        return false;
    }
    *record = (RecordsPointer){record->header, clock_now, phase, 0, (node->left + node->width / 2) * 64,
                              (node->top + node->height / 2) * 64, 0, 0, 1, 0};
    client_input(scratch, records_writer_finish(&writer));
    return true;
}

static void make_socket_path(const char *label) {
    const char *tmpdir = getenv("TMPDIR");
    const char *base = tmpdir != NULL && tmpdir[0] != 0 ? tmpdir : "/tmp";
    int written = snprintf(socket_path, sizeof socket_path, "%s/jui-%s-%ld.sock", base, label, (long)getpid());
    if (written <= 0 || (size_t)written >= sizeof socket_path || written > transport_unix_path_max) {
        written = snprintf(socket_path, sizeof socket_path, "/tmp/jui-%s-%ld.sock", label, (long)getpid());
    }
    (void)unlink(socket_path);
    (void)snprintf(stream_url, sizeof stream_url, "unix:%s", socket_path);
}

static bool open_http_client(void) {
    if (!server_open(&server)) {
        return false;
    }
    int written = snprintf(stream_url, sizeof stream_url, "http://127.0.0.1:%u/stream", server.port);
    ClientConfig config = {stream_url, NULL, {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE}};
    access_reset(&tree);
    clock_now = 1000000;
    return written > 0 && (size_t)written < sizeof stream_url && client_open(&config) && client_atlas(texels) &&
           client_font(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len) && send_viewport(480, 320);
}

static bool http_head_say(void) {
    return server_say(&server, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
}

static bool http_chunk_say(const char *text) {
    char size[32];
    int written = snprintf(size, sizeof size, "%zx\r\n", strlen(text));
    return written > 0 && (size_t)written < sizeof size && server_say(&server, size) && server_say(&server, text) && server_say(&server, "\r\n");
}

static bool open_unix_client(const char *label) {
    make_socket_path(label);
    ClientConfig config = {stream_url, NULL, {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE}};
    access_reset(&tree);
    clock_now = 1000000;
    return server_open_unix(&server, socket_path) && client_open(&config) && client_atlas(texels) &&
           client_font(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len) && send_viewport(480, 320);
}

static void check_reconnected(ctest_t *test) {
    ClientReport *report = report_now();
    CHECK(test, report->transport.state == transport_state_open);
    CHECK_EQ_U64(test, report->transport.sessions, 2);
    CHECK_EQ_U64(test, report->transport.failures, 0);
    CHECK_EQ_U64(test, report->driver.refused, 0);
    CHECK(test, !client_disconnected());
    CHECK_EQ_U64(test, client_retry_seconds(clock_now), 0);
    CHECK_EQ_U64(test, client_retry_interval_seconds(), 0);
    CHECK(test, access_named(&tree, "First session", false) == NULL);
}

static uint64_t check_disconnected_named(ctest_t *test, const char *name) {
    CHECK(test, wait_disconnected());
    ClientReport *dropped = report_now();
    CHECK(test, dropped->transport.state == transport_state_waiting);
    CHECK(test, dropped->transport.failures >= 1);
    CHECK(test, dropped->transport.retry_at > clock_now);
    CHECK(test, client_retry_seconds(clock_now) >= 1);
    CHECK(test, client_retry_interval_seconds() >= 1);
    CHECK(test, access_named(&tree, name, false) != NULL);
    return dropped->transport.retry_at;
}

static uint64_t check_disconnected(ctest_t *test) {
    return check_disconnected_named(test, "First session");
}

static void reconnect_keeps_content_and_replaces_surface_on_new_session(ctest_t *test) {
    CHECK(test, open_unix_client("reconnect"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, first_session));
    CHECK(test, wait_named("First session"));
    CHECK(test, !client_disconnected());
    CHECK_EQ_U64(test, client_retry_seconds(clock_now), 0);
    CHECK_EQ_U64(test, client_retry_interval_seconds(), 0);
    server_close(&server);
    uint64_t retry_at = check_disconnected(test);
    CHECK(test, send_viewport(640, 480));
    pump_once();
    CHECK(test, access_named(&tree, "First session", false) != NULL);
    const struct render_list *kept = client_frame(clock_now, 1700000000000u + clock_now / 1000, true);
    CHECK(test, kept->count > 1);
    CHECK(test, server_open_unix(&server, socket_path));
    clock_now = retry_at;
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, second_session));
    CHECK(test, wait_named("Second session"));
    check_reconnected(test);
    client_close();
    server_close(&server);
    (void)unlink(socket_path);
}

static void close_with_deferred_delete_leaves_clean_state(ctest_t *test) {
    CHECK(test, open_unix_client("deferred"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, first_session));
    CHECK(test, wait_named("First session"));
    server_close(&server);
    (void)check_disconnected(test);
    client_close();
    CHECK(test, !client_disconnected());
    ClientReport *closed = report_now();
    CHECK(test, closed->transport.state == transport_state_ended);
    CHECK(test, open_unix_client("deferred2"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, second_session));
    CHECK(test, wait_named("Second session"));
    ClientReport *fresh = report_now();
    CHECK_EQ_U64(test, fresh->driver.refused, 0);
    client_close();
    server_close(&server);
    (void)unlink(socket_path);
}

static void http_reconnect_keeps_old_content_until_first_message(ctest_t *test) {
    CHECK(test, open_http_client());
    CHECK(test, wait_accepted());
    CHECK(test, wait_request());
    CHECK(test, http_head_say());
    CHECK(test, http_chunk_say(first_session));
    CHECK(test, wait_named("First session"));
    server_hang_up(&server);
    uint64_t retry_at = check_disconnected(test);
    clock_now = retry_at;
    CHECK(test, wait_accepted_count(2));
    CHECK(test, wait_request());
    CHECK(test, http_head_say());
    CHECK(test, wait_open());
    CHECK(test, access_named(&tree, "First session", false) != NULL);
    CHECK(test, http_chunk_say(second_session));
    CHECK(test, wait_named("Second session"));
    CHECK(test, access_named(&tree, "First session", false) == NULL);
    client_close();
    server_close(&server);
}

static void http_drop_during_first_message_reconnects_cleanly(ctest_t *test) {
    CHECK(test, open_http_client());
    CHECK(test, wait_accepted());
    CHECK(test, wait_request());
    CHECK(test, http_head_say());
    CHECK(test, http_chunk_say(first_session));
    CHECK(test, wait_named("First session"));
    server_hang_up(&server);
    uint64_t retry_at = check_disconnected(test);
    clock_now = retry_at;
    CHECK(test, wait_accepted_count(2));
    CHECK(test, wait_request());
    CHECK(test, http_head_say());
    CHECK(test, wait_open());
    CHECK(test, server_send(&server, "6\r\n{\"vers\r\n", 11));
    server_hang_up(&server);
    CHECK(test, wait_disconnected());
    CHECK(test, access_named(&tree, "First session", false) == NULL);
    uint64_t next_retry = report_now()->transport.retry_at;
    clock_now = next_retry;
    CHECK(test, wait_accepted_count(3));
    CHECK(test, wait_request());
    CHECK(test, http_head_say());
    CHECK(test, http_chunk_say(second_session));
    CHECK(test, wait_named("Second session"));
    CHECK(test, access_named(&tree, "First session", false) == NULL);
    client_close();
    server_close(&server);
}

static void large_message_then_drop_reconnects_and_keeps_last_message(ctest_t *test) {
    CHECK(test, open_unix_client("large"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, first_session));
    CHECK(test, wait_named("First session"));
    CHECK(test, build_large_message());
    CHECK(test, server_say(&server, large_message));
    server_close(&server);
    uint64_t retry_at = check_disconnected_named(test, "Large session");
    CHECK(test, access_named(&tree, "First session", false) == NULL);
    CHECK(test, server_open_unix(&server, socket_path));
    clock_now = retry_at;
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, second_session));
    CHECK(test, wait_named("Second session"));
    check_reconnected(test);
    CHECK(test, access_named(&tree, "Large session", false) == NULL);
    client_close();
    server_close(&server);
    (void)unlink(socket_path);
}

static void reconnect_keeps_old_content_until_first_message(ctest_t *test) {
    CHECK(test, open_unix_client("until"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, first_session));
    CHECK(test, wait_named("First session"));
    server_close(&server);
    uint64_t retry_at = check_disconnected(test);
    CHECK(test, server_open_unix(&server, socket_path));
    clock_now = retry_at;
    CHECK(test, wait_accepted());
    CHECK(test, wait_open());
    CHECK(test, !client_disconnected());
    CHECK(test, access_named(&tree, "First session", false) != NULL);
    for (uint32_t i = 0; i < 10; i++) {
        pump_once();
    }
    CHECK(test, access_named(&tree, "First session", false) != NULL);
    CHECK(test, server_send(&server, second_session, partial_bytes));
    server_close(&server);
    CHECK(test, wait_disconnected());
    CHECK(test, access_named(&tree, "First session", false) == NULL);
    CHECK(test, report_now()->transport.failures >= 1);
    CHECK(test, server_open_unix(&server, socket_path));
    clock_now = report_now()->transport.retry_at;
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, second_session));
    CHECK(test, wait_named("Second session"));
    CHECK(test, access_named(&tree, "First session", false) == NULL);
    CHECK_EQ_U64(test, report_now()->transport.sessions, 3);
    client_close();
    server_close(&server);
    (void)unlink(socket_path);
}

static void tap_after_open_before_first_message_sends_no_action(ctest_t *test) {
    CHECK(test, open_unix_client("tap-open"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, button_session));
    CHECK(test, wait_named("Press me"));
    const AccessNode *button = access_named(&tree, "Press me", false);
    CHECK(test, button != NULL);
    if (button == NULL) {
        return;
    }
    AccessNode pressed = *button;
    server_close(&server);
    uint64_t retry_at = check_disconnected_named(test, "Press me");
    CHECK(test, server_open_unix(&server, socket_path));
    clock_now = retry_at;
    CHECK(test, wait_accepted());
    CHECK(test, wait_open());
    CHECK(test, access_named(&tree, "Press me", false) != NULL);
    CHECK(test, pointer_record(records_pointer_down, &pressed));
    CHECK(test, pointer_record(records_pointer_up, &pressed));
    pump_once();
    CHECK(test, server_say(&server, second_session));
    CHECK(test, wait_named("Second session"));
    CHECK(test, access_named(&tree, "Press me", false) == NULL);
    CHECK_EQ_U64(test, report_now()->driver.refused, 0);
    CHECK_EQ_U64(test, report_now()->transport.failures, 0);
    CHECK(test, !server_has(&server, "\"action\""));
    CHECK_EQ_U64(test, server.used, 0);
    client_close();
    server_close(&server);
    (void)unlink(socket_path);
}

static void reconnect_hears_no_action(ctest_t *test, uint64_t retry_at) {
    CHECK(test, server_open_unix(&server, socket_path));
    clock_now = retry_at;
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, second_session));
    CHECK(test, wait_named("Second session"));
    CHECK(test, !server_has(&server, "\"action\""));
    CHECK_EQ_U64(test, server.used, 0);
    CHECK_EQ_U64(test, report_now()->transport.actions_sent, 0);
    client_close();
    server_close(&server);
    (void)unlink(socket_path);
}

static void tap_while_down_sends_no_action(ctest_t *test) {
    CHECK(test, open_unix_client("tap"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, button_session));
    CHECK(test, wait_named("Press me"));
    const AccessNode *button = access_named(&tree, "Press me", false);
    CHECK(test, button != NULL);
    if (button == NULL) {
        return;
    }
    AccessNode pressed = *button;
    server_close(&server);
    uint64_t retry_at = check_disconnected_named(test, "Press me");
    CHECK(test, pointer_record(records_pointer_down, &pressed));
    CHECK(test, pointer_record(records_pointer_up, &pressed));
    pump_once();
    reconnect_hears_no_action(test, retry_at);
}

static void tap_then_drop_before_frame_drops_the_action(ctest_t *test) {
    CHECK(test, open_unix_client("drop"));
    CHECK(test, wait_accepted());
    CHECK(test, server_say(&server, button_session));
    CHECK(test, wait_named("Press me"));
    const AccessNode *button = access_named(&tree, "Press me", false);
    CHECK(test, button != NULL);
    if (button == NULL) {
        return;
    }
    AccessNode pressed = *button;
    uint32_t sent_before = report_now()->driver.sent;
    CHECK(test, pointer_record(records_pointer_down, &pressed));
    CHECK(test, pointer_record(records_pointer_up, &pressed));
    server_close(&server);
    CHECK(test, step_until_down());
    (void)client_frame(clock_now, 1700000000000u + clock_now / 1000, true);
    CHECK(test, report_now()->driver.sent > sent_before);
    CHECK_EQ_U64(test, report_now()->transport.actions_sent, 0);
    reconnect_hears_no_action(test, report_now()->transport.retry_at);
}

CTEST_SUITE("linux_client_reconnect",
            {"reconnect_keeps_content_and_replaces_surface_on_new_session", reconnect_keeps_content_and_replaces_surface_on_new_session},
            {"close_with_deferred_delete_leaves_clean_state", close_with_deferred_delete_leaves_clean_state},
            {"http_reconnect_keeps_old_content_until_first_message", http_reconnect_keeps_old_content_until_first_message},
            {"http_drop_during_first_message_reconnects_cleanly", http_drop_during_first_message_reconnects_cleanly},
            {"large_message_then_drop_reconnects_and_keeps_last_message", large_message_then_drop_reconnects_and_keeps_last_message},
            {"reconnect_keeps_old_content_until_first_message", reconnect_keeps_old_content_until_first_message},
            {"tap_after_open_before_first_message_sends_no_action", tap_after_open_before_first_message_sends_no_action},
            {"tap_while_down_sends_no_action", tap_while_down_sends_no_action},
            {"tap_then_drop_before_frame_drops_the_action", tap_then_drop_before_frame_drops_the_action})
