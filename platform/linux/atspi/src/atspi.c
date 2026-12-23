#include "platform/linux/atspi/atspi.h"

#include <string.h>

#include "bus.h"
#include "core/sdk/sdk.h"
#include "serve.h"
#include "accessible.h"
#include "dbus.h"
#include "shared.h"

enum { event_cap = 64, hash_prime = 16777619 };

static const uint32_t hash_seed = 2166136261u;

typedef struct {
    uint32_t identity;
    uint32_t parent;
    uint32_t text;
} AtspiSeen;

typedef struct {
    AccessibleObject object;
    const char *interface;
    const char *member;
    const char *detail;
    uint32_t detail1;
} AtspiEvent;

static struct {
    Bus bus;
    DbusOut out;
    uint8_t inbox[bus_inbox_bytes];
    ServeContext context;
    char registry[bus_name_bytes];
    char address[bus_address_bytes];
    uint32_t embed_serial;
    AtspiSeen seen[access_node_cap];
    uint32_t seen_count;
    uint32_t updates;
    uint32_t focused;
    uint32_t events;
    bool open;
    bool activated;
} atspi = {.bus = {.socket = -1}};

static const char object_events[] = "org.a11y.atspi.Event.Object";
static const char root_path[] = "/org/a11y/atspi/accessible/root";

static DbusMessage call_of(const char *destination, const char *path, const char *interface, const char *member) {
    return (DbusMessage){dbus_call, bus_next_serial(&atspi.bus), 0, path, interface, member, destination, NULL, NULL};
}

static bool read_address(void) {
    DbusMessage message = call_of("org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress");
    DbusHeader reply;
    dbus_begin(&atspi.out, &message);
    if (!bus_call(&atspi.bus, &atspi.out, &reply)) {
        return false;
    }
    DbusIn reader = dbus_body(bus_message(&atspi.bus), &reply);
    DbusText address = dbus_in_text(&reader);
    if (reader.bad || address.length >= bus_address_bytes) {
        return false;
    }
    memcpy(atspi.address, address.text, address.length);
    atspi.address[address.length] = 0;
    return true;
}

static bool embed(void) {
    DbusMessage message = call_of("org.a11y.atspi.Registry", root_path, "org.a11y.atspi.Socket", "Embed");
    message.signature = "(so)";
    atspi.embed_serial = message.serial;
    dbus_begin(&atspi.out, &message);
    dbus_object(&atspi.out, atspi.bus.name, root_path);
    return bus_send(&atspi.bus, &atspi.out);
}

bool atspi_open(const char *session_address) {
    atspi.open = false;
    bus_close(&atspi.bus);
    bus_init(&atspi.bus, atspi.inbox, sizeof atspi.inbox);
    if (session_address == NULL || !bus_connect(&atspi.bus, session_address, &atspi.out)) {
        return false;
    }
    bool found = read_address();
    bus_close(&atspi.bus);
    atspi.open = found && bus_connect(&atspi.bus, atspi.address, &atspi.out) && embed();
    atspi.context.own = atspi.bus.name;
    atspi.context.registry = atspi.registry;
    atspi.seen_count = 0;
    atspi.focused = access_none;
    atspi.activated = false;
    return atspi.open;
}

DbusOut *atspi_buffer(void) {
    return &atspi.out;
}

int atspi_descriptor(void) {
    return atspi.open ? atspi.bus.socket : -1;
}

static void take_registry(const DbusHeader *header) {
    DbusIn reader = dbus_body(bus_message(&atspi.bus), header);
    DbusText name = dbus_in_text(&reader);
    if (!reader.bad && name.length < bus_name_bytes) {
        memcpy(atspi.registry, name.text, name.length);
        atspi.registry[name.length] = 0;
    }
}

static void handle(const DbusHeader *header) {
    if (header->kind == dbus_return && header->reply_serial == atspi.embed_serial) {
        take_registry(header);
    }
    if (header->kind != dbus_call) {
        return;
    }
    atspi.context.serial = atspi.bus.serial;
    serve_call(&atspi.context, bus_message(&atspi.bus), header, &atspi.out);
    atspi.bus.serial = atspi.context.serial;
    (void)bus_send(&atspi.bus, &atspi.out);
}

static void event_begin(const AtspiEvent *event) {
    char path[accessible_path_bytes];
    accessible_path(event->object, path);
    DbusMessage message = {dbus_signal, bus_next_serial(&atspi.bus), 0, path, event->interface, event->member, NULL, NULL, "siiva{sv}"};
    dbus_begin(&atspi.out, &message);
    dbus_text(&atspi.out, event->detail);
    dbus_u32(&atspi.out, event->detail1);
    dbus_u32(&atspi.out, 0);
}

static void event_end(void) {
    dbus_open(&atspi.out, sizeof(uint64_t));
    dbus_close(&atspi.out);
    atspi.events++;
    (void)bus_send(&atspi.bus, &atspi.out);
}

static void event_plain(const AtspiEvent *event) {
    event_begin(event);
    dbus_signature(&atspi.out, "i");
    dbus_u32(&atspi.out, 0);
    event_end();
}

static void event_child(const AtspiEvent *event, AccessibleObject child) {
    event_begin(event);
    dbus_signature(&atspi.out, "(so)");
    serve_object(&atspi.out, atspi.bus.name, child);
    event_end();
}

static void event_gone(const AtspiEvent *event, uint32_t identity) {
    char path[accessible_path_bytes];
    accessible_node_path(identity, path);
    event_begin(event);
    dbus_signature(&atspi.out, "(so)");
    dbus_object(&atspi.out, atspi.bus.name, path);
    event_end();
}

static void event_name(const AtspiEvent *event, const char *name) {
    event_begin(event);
    dbus_signature(&atspi.out, "s");
    dbus_text(&atspi.out, name);
    event_end();
}

static uint32_t hash_text(const AccessTree *tree, const AccessNode *node) {
    uint32_t hash = hash_seed;
    const char *text = access_name(tree, node);
    uint32_t length = node->name_length + 1 + node->value_length;
    for (uint32_t index = 0; index < length; index++) {
        hash = (hash ^ (uint8_t)text[index]) * hash_prime;
    }
    return hash;
}

static const AtspiSeen *seen_of(uint32_t identity) {
    for (uint32_t index = 0; index < atspi.seen_count; index++) {
        if (atspi.seen[index].identity == identity) {
            return &atspi.seen[index];
        }
    }
    return NULL;
}

static AccessibleObject object_of(const AccessTree *tree, uint32_t identity) {
    const AccessNode *node = access_node(tree, identity);
    return (AccessibleObject){node != NULL ? accessible_node : accessible_window, node};
}

static void announce_focus(const AccessTree *tree) {
    const AccessNode *focused = access_focused(tree);
    uint32_t identity = focused != NULL ? focused->identity : access_none;
    if (identity == atspi.focused) {
        return;
    }
    if (access_node(tree, atspi.focused) != NULL) {
        event_plain(&(AtspiEvent){object_of(tree, atspi.focused), object_events, "StateChanged", "focused", 0});
    }
    if (focused != NULL) {
        event_plain(&(AtspiEvent){object_of(tree, identity), object_events, "StateChanged", "focused", 1});
    }
    atspi.focused = identity;
}

static bool spoken(const AccessNode *node) {
    return (node->flags & (sdk_a11y_focused | sdk_a11y_live_polite | sdk_a11y_live_assertive)) != 0;
}

static void announce_node(const AccessTree *tree, const AccessNode *node) {
    const AtspiSeen *before = seen_of(node->identity);
    AccessibleObject object = {accessible_node, node};
    if (before == NULL && atspi.events < event_cap) {
        AccessibleObject parent = accessible_parent(tree, object);
        event_child(&(AtspiEvent){parent, object_events, "ChildrenChanged", "add", accessible_index(tree, object)}, object);
    } else if (before != NULL && before->text != hash_text(tree, node) && spoken(node) && atspi.events < event_cap) {
        event_name(&(AtspiEvent){object, object_events, "PropertyChange", "accessible-name", 0}, access_name(tree, node));
    }
}

static void announce_removed(const AccessTree *tree) {
    for (uint32_t index = 0; index < atspi.seen_count && atspi.events < event_cap; index++) {
        const AtspiSeen *before = &atspi.seen[index];
        if (access_node(tree, before->identity) == NULL) {
            event_gone(&(AtspiEvent){object_of(tree, before->parent), object_events, "ChildrenChanged", "remove", 0}, before->identity);
        }
    }
}

static void remember(const AccessTree *tree) {
    atspi.seen_count = tree->count;
    for (uint32_t index = 0; index < tree->count; index++) {
        const AccessNode *node = &tree->nodes[index];
        atspi.seen[index] = (AtspiSeen){node->identity, node->parent, hash_text(tree, node)};
    }
}

static void announce(const AccessTree *tree) {
    atspi.events = 0;
    if (!atspi.activated) {
        event_plain(&(AtspiEvent){{accessible_window, NULL}, "org.a11y.atspi.Event.Window", "Activate", "", 0});
        atspi.activated = true;
    }
    announce_removed(tree);
    for (uint32_t index = 0; index < tree->count; index++) {
        announce_node(tree, &tree->nodes[index]);
    }
    announce_focus(tree);
    remember(tree);
}

AtspiRequest atspi_step(const AccessTree *tree, AtspiPlace place, bool listening) {
    atspi.context.tree = tree;
    atspi.context.place = place;
    if (atspi.context.request.action == 0) {
        bus_new_step(&atspi.bus);
    }
    atspi.context.request = (AtspiRequest){0, 0, NULL, 0, 0};
    memset(atspi.context.request_text, 0, sizeof atspi.context.request_text);
    if (!atspi.open) {
        return atspi.context.request;
    }
    DbusHeader header;
    while (listening && atspi.context.request.action == 0 && bus_receive(&atspi.bus, &header, false)) {
        handle(&header);
    }
    if (tree->updates != atspi.updates) {
        atspi.updates = tree->updates;
        announce(tree);
    }
    atspi.open = atspi.bus.socket >= 0;
    return atspi.context.request;
}

void atspi_close(void) {
    bus_close(&atspi.bus);
    atspi.open = false;
}
