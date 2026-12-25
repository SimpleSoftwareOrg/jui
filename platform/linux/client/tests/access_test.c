#define _GNU_SOURCE 1

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/linux/access/access.h"
#include "platform/linux/client/client.h"
#include "platform/linux/input/input.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { request_bytes = 8192, url_bytes = 96, rounds = 200, wait_ms = 20, step_micros = 20000, texel_bytes = 4, scratch_bytes = 256, missing_id = 999999 };

static const char modal_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"save\",\"modal\"]},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"save\"}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save\"},"
    "{\"id\":\"modal\",\"component\":\"Modal\",\"trigger\":\"open\",\"content\":\"pay\"},"
    "{\"id\":\"open\",\"component\":\"Button\",\"child\":\"open_t\",\"action\":{\"event\":{\"name\":\"open\"}}},"
    "{\"id\":\"open_t\",\"component\":\"Text\",\"text\":\"Open\"},"
    "{\"id\":\"pay\",\"component\":\"Button\",\"child\":\"pay_t\",\"action\":{\"event\":{\"name\":\"pay\"}}},"
    "{\"id\":\"pay_t\",\"component\":\"Text\",\"text\":\"Pay\"}]}}\n";

static const char popover_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{\"pop\":true}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"pop\",\"send\"]},"
    "{\"id\":\"pop\",\"component\":\"Popover\",\"open\":{\"@path\":\"/pop\"},\"children\":[\"more\",\"card\"],"
    "\"@catalogId\":\"io.github.simplesoftwareorg.jui.overlay.v1\"},"
    "{\"id\":\"more\",\"component\":\"Button\",\"child\":\"more_t\",\"action\":{\"event\":{\"name\":\"more\"}}},"
    "{\"id\":\"more_t\",\"component\":\"Text\",\"text\":\"More\"},"
    "{\"id\":\"card\",\"component\":\"Column\",\"children\":[\"first\",\"second\",\"third\"]},"
    "{\"id\":\"first\",\"component\":\"Text\",\"text\":\"Table 7, two guests\"},"
    "{\"id\":\"second\",\"component\":\"Text\",\"text\":\"One birthday cake at nine, two chairs from the terrace, no nuts, the window seat\"},"
    "{\"id\":\"third\",\"component\":\"Text\",\"text\":\"Booked by Maria\"},"
    "{\"id\":\"send\",\"component\":\"Button\",\"child\":\"send_t\",\"action\":{\"event\":{\"name\":\"send\"}}},"
    "{\"id\":\"send_t\",\"component\":\"Text\",\"text\":\"Send\"}]}}\n";

static const char grid_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"value\":{\"rows\":["
    "{\"id\":\"r0\",\"name\":\"Item 0\",\"qty\":0},{\"id\":\"r1\",\"name\":\"Item 1\",\"qty\":10}],"
    "\"grid\":{\"selection\":[]}}}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"grid\"]},"
    "{\"id\":\"grid\",\"component\":\"DataGrid\",\"rows\":{\"@path\":\"/rows\"},\"rowKey\":\"id\","
    "\"selection\":{\"@path\":\"/grid/selection\"},\"selectionMode\":\"single\",\"children\":[\"name\",\"qty\"],"
    "\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\"},"
    "{\"id\":\"name\",\"component\":\"DataColumn\",\"field\":\"name\",\"title\":\"Item\",\"width\":160,"
    "\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\"},"
    "{\"id\":\"qty\",\"component\":\"DataColumn\",\"field\":\"qty\",\"title\":\"Count\",\"type\":\"number\",\"width\":100,"
    "\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\"}]}}\n";

static const char log_body[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"out\"]},"
    "{\"id\":\"out\",\"component\":\"LogView\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.log.v1\",\"label\":\"Build output\"}]}}\n"
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"g\",\"componentId\":\"out\",\"lines\":[\"line 0\",\"line 1\",\"line 2\"]}}\n";

struct server {
    int listener;
    int peer;
    uint16_t port;
    uint32_t used;
    const char *stream;
    char request[request_bytes];
    char last[request_bytes];
};

static struct server server;
static AccessTree tree;
static LinuxInput input;
static uint64_t clock_now;
static uint8_t texels[(size_t)client_atlas_side * client_atlas_side * texel_bytes];
static _Alignas(8) uint8_t scratch[scratch_bytes];

static bool server_open(void) {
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
    const char *field = end != NULL ? memmem(server.request, server.used, "Content-Length: ", 16) : NULL;
    unsigned long body = 0;
    if (end == NULL || (field != NULL && sscanf(field + 16, "%lu", &body) != 1)) {
        return 0;
    }
    return (uint32_t)(end + 4 - server.request) + (uint32_t)body;
}

static void answer(void) {
    const char *body = strncmp(server.request, "GET ", 4) == 0 ? server.stream : "";
    char head[128];
    int written = snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", strlen(body));
    bool sent = written > 0 && send(server.peer, head, (size_t)written, MSG_NOSIGNAL) == written;
    sent = sent && send(server.peer, body, strlen(body), MSG_NOSIGNAL) == (ssize_t)strlen(body);
    memcpy(server.last, server.request, server.used);
    server.last[server.used] = 0;
    (void)sent;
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

static void round_trip(void) {
    struct pollfd watched[1 + client_poll_count] = {{server.peer >= 0 ? server.peer : server.listener, POLLIN, 0}};
    (void)poll(watched, 1 + client_descriptors(watched + 1, client_poll_count), wait_ms);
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

static bool open_session(const char *body) {
    static char stream[url_bytes];
    static char actions[url_bytes];
    server.stream = body;
    server.last[0] = 0;
    (void)snprintf(stream, sizeof stream, "http://127.0.0.1:%u/g.jsonl", server.port);
    (void)snprintf(actions, sizeof actions, "http://127.0.0.1:%u/g/actions", server.port);
    ClientConfig config = {stream, actions, {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE}};
    access_reset(&tree);
    linux_input_open(&input);
    bool opened = client_open(&config) && client_atlas(texels) &&
                  client_font(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len);
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    if (opened && viewport != NULL) {
        *viewport = (RecordsViewport){viewport->header, 0, 480, 320, 1024, 0};
        client_input(scratch, records_writer_finish(&writer));
    }
    return opened;
}

static const AccessNode *wait_for(const char *name) {
    for (uint32_t i = 0; i < rounds && access_named(&tree, name, false) == NULL; i++) {
        round_trip();
    }
    return access_named(&tree, name, false);
}

static void wait_gone(const char *name) {
    for (uint32_t i = 0; i < rounds && access_named(&tree, name, false) != NULL; i++) {
        round_trip();
    }
}

static void send_a11y(uint32_t identity, uint32_t action) {
    uint32_t length = linux_input_a11y_action(&input, identity, action, clock_now);
    client_input(linux_input_records(&input), length);
    for (uint32_t i = 0; i < 6; i++) {
        round_trip();
    }
}

static void close_session(void) {
    client_close();
    close(server.listener);
}

static bool pressed_in(const char *place, uint32_t identity) {
    const AccessNode *node = access_named(&tree, place, false);
    return node != NULL && client_access_pressed(identity, node->left + node->width / 2, node->top + node->height / 2);
}

static void modal_blocks_covered_button(ctest_t *test) {
    CHECK(test, server_open() && open_session(modal_body));
    const AccessNode *save = wait_for("Save");
    const AccessNode *open = access_named(&tree, "Open", false);
    CHECK(test, save != NULL && open != NULL);
    if (save == NULL || open == NULL) {
        close_session();
        return;
    }
    uint32_t save_id = save->identity;
    CHECK(test, client_access_reaches(save_id) && !client_access_reaches(missing_id));
    CHECK(test, pressed_in("Save", save_id) && !pressed_in("Open", save_id) && !pressed_in("Save", missing_id));
    send_a11y(open->identity, records_a11y_activate);
    const AccessNode *pay = wait_for("Pay");
    CHECK(test, pay != NULL);
    if (pay == NULL) {
        close_session();
        return;
    }
    uint32_t pay_id = pay->identity;
    CHECK(test, !client_access_reaches(save_id) && client_access_reaches(pay_id));
    CHECK(test, !pressed_in("Save", save_id) && pressed_in("Pay", pay_id));
    uint32_t before = client_report().transport.actions_sent;
    send_a11y(save_id, records_a11y_activate);
    CHECK_EQ_U64(test, client_report().transport.actions_sent, before);
    CHECK(test, access_named(&tree, "Pay", false) != NULL);
    send_a11y(pay_id, records_a11y_activate);
    CHECK(test, strstr(server.last, "\"name\":\"pay\"") != NULL);
    send_a11y(pay_id, records_a11y_dismiss);
    wait_gone("Pay");
    CHECK(test, client_access_reaches(save_id));
    send_a11y(save_id, records_a11y_activate);
    CHECK(test, strstr(server.last, "\"name\":\"save\"") != NULL);
    close_session();
}

static void a_popover_takes_the_press_of_the_button_under_it(ctest_t *test) {
    CHECK(test, server_open() && open_session(popover_body));
    const AccessNode *send = wait_for("Send");
    const AccessNode *more = access_named(&tree, "More", false);
    CHECK(test, send != NULL && more != NULL && wait_for("Booked by Maria") != NULL);
    if (send != NULL && more != NULL) {
        CHECK(test, client_access_reaches(send->identity) && !pressed_in("Send", send->identity));
        CHECK(test, pressed_in("More", more->identity));
    }
    close_session();
}

static void datagrid_cell_is_reachable_and_selectable(ctest_t *test) {
    CHECK(test, server_open() && open_session(grid_body));
    const AccessNode *cell = wait_for("Item 1");
    CHECK(test, cell != NULL && cell->role == sdk_role_cell);
    if (cell == NULL) {
        close_session();
        return;
    }
    uint32_t cell_id = cell->identity;
    uint32_t row_id = cell->parent;
    CHECK(test, client_access_reaches(cell_id) && pressed_in("Item 1", cell_id));
    send_a11y(cell_id, records_a11y_activate);
    const AccessNode *row = access_node(&tree, row_id);
    CHECK(test, row != NULL && (row->flags & sdk_a11y_selected) != 0);
    CHECK_EQ_U64(test, client_report().driver.refused, 0);
    close_session();
}

static void logview_line_is_reachable_and_accepted(ctest_t *test) {
    CHECK(test, server_open() && open_session(log_body));
    const AccessNode *line = wait_for("line 1");
    CHECK(test, line != NULL && line->role == sdk_role_listitem);
    if (line == NULL) {
        close_session();
        return;
    }
    CHECK(test, client_access_reaches(line->identity) && pressed_in("line 1", line->identity));
    send_a11y(line->identity, records_a11y_activate);
    CHECK_EQ_U64(test, client_report().driver.refused, 0);
    close_session();
}

CTEST_SUITE("linux_client_access",
            {"modal_blocks_covered_button", modal_blocks_covered_button},
            {"a_popover_takes_the_press_of_the_button_under_it", a_popover_takes_the_press_of_the_button_under_it},
            {"datagrid_cell_is_reachable_and_selectable", datagrid_cell_is_reachable_and_selectable},
            {"logview_line_is_reachable_and_accepted", logview_line_is_reachable_and_accepted})
