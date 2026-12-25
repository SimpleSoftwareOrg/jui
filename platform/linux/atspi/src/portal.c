#include "platform/linux/atspi/portal.h"

#include <poll.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"
#include "dbus.h"
#include "shared.h"

enum portal_sizes {
    portal_inbox_bytes = 1024,
    portal_handle_bytes = 192,
    portal_token_bytes = 16,
    portal_succeeded = 0,
    portal_cancelled = 1,
    portal_https_letters = 5,
    portal_scheme_end_bytes = 3,
    portal_https_prefix_bytes = portal_https_letters + portal_scheme_end_bytes,
    portal_case_bit = 0x20
};

enum portal_stage { portal_idle, portal_opening, portal_sending, portal_calling, portal_waiting };

enum portal_part { portal_match, portal_uri };

static const char portal_name[] = "org.freedesktop.portal.Desktop";
static const char https_prefix[] = "https://";
static const char request_interface[] = "org.freedesktop.portal.Request";
static const char response_rule[] =
    "type='signal',sender='org.freedesktop.portal.Desktop',interface='org.freedesktop.portal.Request',member='Response'";

static struct {
    Bus bus;
    const char *address;
    uint64_t deadline;
    uint32_t stage;
    uint32_t part;
    uint32_t sent;
    uint32_t serial;
    bool matched;
    char owner[bus_name_bytes];
    char handle[portal_handle_bytes];
    uint8_t inbox[portal_inbox_bytes];
} portal = {.bus = {.socket = -1}};

static void say(const char *reason) {
    fprintf(stderr, "jui: a link was not opened: %s\n", reason);
}

static void rest(void) {
    portal.stage = portal_idle;
    portal.deadline = 0;
}

static void drop_connection(void) {
    bus_close(&portal.bus);
    portal.matched = false;
    rest();
}

void portal_open(const char *session_address) {
    portal_close();
    portal.address = session_address;
}

void portal_close(void) {
    bus_close(&portal.bus);
    bus_init(&portal.bus, portal.inbox, sizeof portal.inbox);
    portal.matched = false;
    rest();
}

int portal_descriptor(void) {
    return portal.bus.socket;
}

short portal_events(void) {
    if (portal.bus.socket < 0) {
        return 0;
    }
    return portal.stage == portal_sending ? POLLIN | POLLOUT : POLLIN;
}

uint64_t portal_deadline(void) {
    return portal.deadline;
}

static void compose_match(DbusOut *out) {
    DbusMessage message = {dbus_call, portal.serial, 0, "/org/freedesktop/DBus", "org.freedesktop.DBus", "AddMatch", "org.freedesktop.DBus", NULL, "s"};
    dbus_begin(out, &message);
    dbus_text(out, response_rule);
}

static void compose_uri(DbusOut *out, JuiBytes link) {
    DbusMessage message = {dbus_call, portal.serial, 0, "/org/freedesktop/portal/desktop", "org.freedesktop.portal.OpenURI", "OpenURI",
                           portal_name, NULL, "ssa{sv}"};
    char token[portal_token_bytes];
    (void)snprintf(token, sizeof token, "jui%u", (unsigned)portal.serial);
    dbus_begin(out, &message);
    dbus_text(out, "");
    dbus_span(out, (const char *)link.bytes, link.length);
    dbus_open(out, sizeof(uint64_t));
    dbus_struct(out);
    dbus_text(out, "handle_token");
    dbus_signature(out, "s");
    dbus_text(out, token);
    dbus_close(out);
}

static void start_part(uint32_t part) {
    portal.part = part;
    portal.sent = 0;
    portal.serial = bus_next_serial(&portal.bus);
}

static bool send_part(JuiBytes link) {
    DbusOut *out = atspi_buffer();
    if (portal.part == portal_match) {
        compose_match(out);
    } else {
        compose_uri(out, link);
    }
    if (!dbus_end(out)) {
        return false;
    }
    portal.sent = bus_write_some(&portal.bus, out, portal.sent);
    return portal.sent == out->length;
}

static bool send_on(JuiBytes link) {
    while (send_part(link)) {
        if (portal.part == portal_uri) {
            portal.stage = portal_calling;
            return true;
        }
        portal.matched = true;
        start_part(portal_uri);
    }
    return false;
}

static void begin_sending(uint64_t now) {
    portal.stage = portal_sending;
    portal.deadline = now + portal_wait_micros;
    start_part(portal.matched ? portal_uri : portal_match);
}

static bool copy_name(char *place, uint32_t room, DbusText name) {
    if (name.length == 0 || name.length >= room) {
        return false;
    }
    memcpy(place, name.text, name.length);
    place[name.length] = 0;
    return true;
}

static void take_reply(const DbusHeader *header) {
    DbusIn reader = dbus_body(bus_message(&portal.bus), header);
    bool typed = header->kind == dbus_return && dbus_equal(header->signature, "o");
    DbusText handle = typed ? dbus_in_text(&reader) : (DbusText){NULL, 0};
    rest();
    if (header->kind == dbus_error) {
        say("the desktop portal refused it");
    } else if (reader.bad || !copy_name(portal.handle, sizeof portal.handle, handle) ||
               !copy_name(portal.owner, sizeof portal.owner, header->sender)) {
        say("the desktop portal gave no request");
    } else {
        portal.stage = portal_waiting;
    }
}

static bool ours(const DbusHeader *header) {
    return header->kind == dbus_signal && dbus_equal(header->sender, portal.owner) && dbus_equal(header->path, portal.handle) &&
           dbus_equal(header->interface, request_interface) && dbus_equal(header->member, "Response");
}

static void take_response(const DbusHeader *header) {
    DbusIn reader = dbus_body(bus_message(&portal.bus), header);
    uint32_t code = dbus_in_u32(&reader);
    rest();
    if (reader.bad || (code != portal_succeeded && code != portal_cancelled)) {
        say("the desktop portal could not open it");
    }
}

static void handle(const DbusHeader *header) {
    bool answer = (header->kind == dbus_return || header->kind == dbus_error) && header->reply_serial == portal.serial;
    if (portal.stage == portal_calling && answer) {
        take_reply(header);
    } else if (portal.stage == portal_waiting && ours(header)) {
        take_response(header);
    }
}

static bool fail(const char *reason) {
    bool holding = portal.stage == portal_opening || portal.stage == portal_sending;
    say(reason);
    drop_connection();
    return holding;
}

static void listen_to_bus(void) {
    if (portal.stage == portal_opening) {
        if (bus_open_step(&portal.bus, atspi_buffer()) == bus_ready) {
            rest();
        }
        return;
    }
    DbusHeader header;
    while (bus_receive(&portal.bus, &header, false)) {
        handle(&header);
    }
}

static bool advance(uint64_t now) {
    if (portal.bus.socket >= 0) {
        bus_new_step(&portal.bus);
        listen_to_bus();
    }
    bool busy = portal.stage != portal_idle && portal.stage != portal_waiting;
    if (portal.bus.socket < 0 && busy) {
        return fail("the session bus closed");
    }
    if (portal.bus.socket < 0) {
        drop_connection();
    } else if (portal.deadline != 0 && now >= portal.deadline) {
        return fail("the desktop portal did not answer in 10 s");
    }
    return false;
}

static bool connect_for(uint64_t now) {
    if (portal.address == NULL || !bus_open_start(&portal.bus, portal.address)) {
        say("there is no session bus");
        return true;
    }
    portal.stage = portal_opening;
    portal.deadline = now + portal_wait_micros;
    return false;
}

static bool is_https(JuiBytes link) {
    if (link.length <= portal_https_prefix_bytes) {
        return false;
    }
    for (uint32_t i = 0; i < portal_https_letters; i++) {
        if ((link.bytes[i] | portal_case_bit) != (uint8_t)https_prefix[i]) {
            return false;
        }
    }
    return memcmp(link.bytes + portal_https_letters, https_prefix + portal_https_letters, portal_scheme_end_bytes) == 0;
}

static bool take_link(uint64_t now, JuiBytes link) {
    if (!is_https(link)) {
        say("only https links are opened");
        return true;
    }
    if (portal.bus.socket < 0) {
        return connect_for(now);
    }
    if (portal.stage == portal_idle || portal.stage == portal_waiting) {
        begin_sending(now);
    }
    if (portal.stage != portal_sending) {
        return false;
    }
    if (send_on(link)) {
        return true;
    }
    return portal.bus.socket < 0 && fail("the session bus closed");
}

bool portal_step(uint64_t now, JuiBytes link) {
    bool taken = advance(now);
    if (taken || link.length == 0) {
        return taken;
    }
    return take_link(now, link);
}

void portal_drain(uint64_t now, PortalQueue queue) {
    while (portal_step(now, queue.next())) {
        queue.taken();
    }
}
