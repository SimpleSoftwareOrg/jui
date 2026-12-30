#include "serve.h"

#include <stdio.h>
#include <string.h>

#include "core/sdk/sdk.h"
#include "records/records.h"

enum { attribute_digits = 12, struct_alignment = 8, word_alignment = 4, box_words = 4, layer_widget = 3, scale_unit = 120, utf8_follow = 0xc0, utf8_continuation = 0x80 };

typedef bool (*ServeMethod)(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out);

static const char accessible_interface[] = "org.a11y.atspi.Accessible";
static const char registry_root[] = "/org/a11y/atspi/accessible/root";
static const char toolkit[] = "JUI";

static bool named_by_content(uint32_t role) {
    static const uint32_t roles[] = {sdk_role_button, sdk_role_checkbox, sdk_role_listitem, sdk_role_tab, sdk_role_menuitem, sdk_role_heading,
                                     sdk_role_link, sdk_role_radio, sdk_role_switch};
    for (size_t index = 0; index < sizeof roles / sizeof roles[0]; index++) {
        if (roles[index] == role) {
            return true;
        }
    }
    return false;
}

static const char *first_named_child(const ServeContext *context, AccessibleObject object) {
    uint32_t count = accessible_child_count(context->tree, object);
    for (uint32_t index = 0; index < count; index++) {
        AccessibleObject child = accessible_child_at(context->tree, object, index);
        const char *name = child.node != NULL ? access_name(context->tree, child.node) : "";
        if (name[0] != 0) {
            return name;
        }
    }
    return "";
}

static const char *content_name(const ServeContext *context, AccessibleObject object) {
    const char *name = access_name(context->tree, object.node);
    name = name[0] != 0 ? name : first_named_child(context, object);
    uint32_t count = name[0] == 0 ? accessible_child_count(context->tree, object) : 0u;
    for (uint32_t index = 0; index < count && name[0] == 0; index++) {
        name = first_named_child(context, accessible_child_at(context->tree, object, index));
    }
    return name;
}

static const char *name_of(const ServeContext *context, AccessibleObject object) {
    if (object.kind == accessible_node) {
        return named_by_content(object.node->role) ? content_name(context, object) : access_name(context->tree, object.node);
    }
    return object.kind == accessible_window && context->place.title != NULL ? context->place.title : toolkit;
}

static uint32_t characters(const char *text, uint32_t bytes) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < bytes && text[index] != 0; index++) {
        count += ((uint8_t)text[index] & utf8_follow) != utf8_continuation ? 1u : 0u;
    }
    return count;
}

static uint32_t byte_offset(const char *text, uint32_t wanted) {
    uint32_t index = 0;
    for (uint32_t seen = 0; text[index] != 0; index++) {
        bool start = ((uint8_t)text[index] & utf8_follow) != utf8_continuation;
        if (start && seen++ == wanted) {
            return index;
        }
    }
    return index;
}

static bool editable_field(AccessibleObject object) {
    return object.kind == accessible_node && object.node->role == sdk_role_textbox &&
           (object.node->flags & (sdk_a11y_read_only | sdk_a11y_disabled)) == 0;
}

static DbusText readable_value(const ServeContext *context, AccessibleObject object) {
    if (object.kind != accessible_node || (object.node->flags & sdk_a11y_protected) != 0) {
        return (DbusText){"", 0};
    }
    return (DbusText){access_value(context->tree, object.node), object.node->value_length};
}

void serve_object(DbusOut *out, const char *bus_name, AccessibleObject object) {
    char path[accessible_path_bytes];
    accessible_path(object, path);
    dbus_object(out, bus_name, path);
}

static void write_parent(ServeContext *context, AccessibleObject object, DbusOut *out) {
    AccessibleObject parent = accessible_parent(context->tree, object);
    if (parent.kind == accessible_unknown) {
        dbus_object(out, context->registry != NULL ? context->registry : "", registry_root);
    } else {
        serve_object(out, context->own, parent);
    }
}

static void variant_text(DbusOut *out, const char *text) {
    dbus_signature(out, "s");
    dbus_text(out, text);
}

static void variant_number(DbusOut *out, uint32_t value) {
    dbus_signature(out, "i");
    dbus_u32(out, value);
}

static uint32_t value_characters(const ServeContext *context, AccessibleObject object) {
    DbusText value = readable_value(context, object);
    return characters(value.text, value.length);
}

static const char *description_of(const ServeContext *context, AccessibleObject object) {
    return object.kind == accessible_node ? access_description(context->tree, object.node) : "";
}

static bool text_property(ServeContext *context, AccessibleObject object, DbusText name, DbusOut *out) {
    bool empty = dbus_equal(name, "Locale") || dbus_equal(name, "AccessibleId") || dbus_equal(name, "HelpText");
    if (dbus_equal(name, "Description")) {
        variant_text(out, description_of(context, object));
        return true;
    }
    if (dbus_equal(name, "Name") || dbus_equal(name, "ToolkitName") || empty) {
        variant_text(out, empty ? "" : dbus_equal(name, "Name") ? name_of(context, object) : toolkit);
        return true;
    }
    if (dbus_equal(name, "Version") || dbus_equal(name, "AtspiVersion")) {
        variant_text(out, dbus_equal(name, "Version") ? "0" : "2.1");
        return true;
    }
    return false;
}

static bool number_property(ServeContext *context, AccessibleObject object, DbusText name, DbusOut *out) {
    bool actionable = object.kind == accessible_node && (object.node->flags & sdk_a11y_focusable) != 0;
    if (dbus_equal(name, "ChildCount")) {
        variant_number(out, accessible_child_count(context->tree, object));
    } else if (dbus_equal(name, "NActions") || dbus_equal(name, "Id")) {
        variant_number(out, dbus_equal(name, "NActions") && actionable ? 1u : 0u);
    } else if (dbus_equal(name, "CharacterCount") || dbus_equal(name, "CaretOffset")) {
        variant_number(out, value_characters(context, object));
    } else {
        return false;
    }
    return true;
}

static bool property(ServeContext *context, AccessibleObject object, DbusText name, DbusOut *out) {
    if (dbus_equal(name, "Parent")) {
        dbus_signature(out, "(so)");
        write_parent(context, object, out);
        return true;
    }
    return text_property(context, object, name, out) || number_property(context, object, name, out);
}

static const char *const accessible_properties[] = {"Name", "Description", "Parent", "ChildCount", "Locale", "AccessibleId", "HelpText", NULL};
static const char *const application_properties[] = {"ToolkitName", "Version", "AtspiVersion", "Id", NULL};
static const char *const action_properties[] = {"NActions", NULL};
static const char *const text_properties[] = {"CharacterCount", "CaretOffset", NULL};
static const char *const no_properties[] = {NULL};

static const char *const *properties_of(DbusText interface) {
    if (dbus_equal(interface, accessible_interface)) {
        return accessible_properties;
    }
    if (dbus_equal(interface, "org.a11y.atspi.Application")) {
        return application_properties;
    }
    if (dbus_equal(interface, "org.a11y.atspi.Action")) {
        return action_properties;
    }
    return dbus_equal(interface, "org.a11y.atspi.Text") ? text_properties : no_properties;
}

static bool get_property(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)dbus_in_text(reader);
    DbusText name = dbus_in_text(reader);
    return !reader->bad && property(context, object, name, out);
}

static bool get_all(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    const char *const *names = properties_of(dbus_in_text(reader));
    dbus_open(out, struct_alignment);
    for (uint32_t index = 0; names[index] != NULL; index++) {
        dbus_struct(out);
        dbus_text(out, names[index]);
        (void)property(context, object, (DbusText){names[index], (uint32_t)strlen(names[index])}, out);
    }
    dbus_close(out);
    return true;
}

static bool set_property(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)object;
    (void)reader;
    (void)out;
    return true;
}

static bool child_at_index(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    AccessibleObject child = accessible_child_at(context->tree, object, dbus_in_u32(reader));
    serve_object(out, context->own, child.kind == accessible_unknown ? object : child);
    return child.kind != accessible_unknown;
}

static bool children(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)reader;
    uint32_t count = accessible_child_count(context->tree, object);
    dbus_open(out, struct_alignment);
    for (uint32_t index = 0; index < count && !out->overflow; index++) {
        serve_object(out, context->own, accessible_child_at(context->tree, object, index));
    }
    dbus_close(out);
    return !out->overflow;
}

static bool index_in_parent(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)reader;
    dbus_u32(out, accessible_index(context->tree, object));
    return true;
}

static bool empty_array(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)object;
    (void)reader;
    dbus_open(out, struct_alignment);
    dbus_close(out);
    return true;
}

static bool attributes(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)reader;
    AccessibleAttribute list[accessible_attribute_cap];
    uint32_t count = accessible_attributes(context->tree, object, list);
    char number[attribute_digits];
    dbus_open(out, struct_alignment);
    for (uint32_t index = 0; index < count; index++) {
        dbus_struct(out);
        dbus_text(out, list[index].name);
        snprintf(number, sizeof number, "%u", (unsigned)list[index].value);
        dbus_text(out, number);
    }
    dbus_close(out);
    return true;
}

static bool role(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)reader;
    dbus_u32(out, accessible_role(object));
    return true;
}

static bool role_name(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)reader;
    dbus_text(out, accessible_role_name(object));
    return true;
}

static bool state(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)reader;
    uint32_t words[accessible_state_words];
    accessible_states(object, words);
    dbus_open(out, word_alignment);
    dbus_u32(out, words[0]);
    dbus_u32(out, words[1]);
    dbus_close(out);
    return true;
}

static bool application(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)object;
    (void)reader;
    serve_object(out, context->own, (AccessibleObject){accessible_application, NULL});
    return true;
}

static bool interfaces(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)reader;
    bool node = object.kind == accessible_node;
    dbus_open(out, word_alignment);
    dbus_text(out, accessible_interface);
    dbus_text(out, object.kind == accessible_application ? "org.a11y.atspi.Application" : "org.a11y.atspi.Component");
    if (node && (object.node->flags & sdk_a11y_focusable) != 0) {
        dbus_text(out, "org.a11y.atspi.Action");
    }
    if (node && object.node->role == sdk_role_textbox) {
        dbus_text(out, "org.a11y.atspi.Text");
        dbus_text(out, "org.a11y.atspi.EditableText");
    }
    dbus_close(out);
    return true;
}

static int32_t logical(const ServeContext *context, int32_t device) {
    uint32_t scale = context->place.scale > 0 ? context->place.scale : scale_unit;
    return (int32_t)((int64_t)device * scale_unit / scale);
}

static void box_of(const ServeContext *context, AccessibleObject object, int32_t *box) {
    const AccessNode *node = object.node;
    box[0] = node != NULL ? logical(context, node->left + context->place.left) : 0;
    box[1] = node != NULL ? logical(context, node->top + context->place.top) : 0;
    box[2] = node != NULL ? logical(context, node->width) : 0;
    box[3] = node != NULL ? logical(context, node->height) : 0;
}

static bool extents(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)dbus_in_u32(reader);
    int32_t box[box_words];
    box_of(context, object, box);
    dbus_struct(out);
    for (uint32_t index = 0; index < box_words; index++) {
        dbus_u32(out, (uint32_t)box[index]);
    }
    return true;
}

static bool layer(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)object;
    (void)reader;
    dbus_u32(out, layer_widget);
    return true;
}

static int32_t device_of(const ServeContext *context, int32_t logical_value, int32_t origin) {
    uint32_t scale = context->place.scale > 0 ? context->place.scale : scale_unit;
    return (int32_t)((int64_t)logical_value * scale / scale_unit) - origin;
}

static bool at_point(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)object;
    int32_t across = device_of(context, (int32_t)dbus_in_u32(reader), context->place.left);
    int32_t down = device_of(context, (int32_t)dbus_in_u32(reader), context->place.top);
    serve_object(out, context->own, accessible_at_point(context->tree, across, down));
    return true;
}

static bool request_from_buffer(ServeContext *context, AccessibleObject object, uint32_t length) {
    if (!editable_field(object) || length >= sizeof context->request_text) {
        return false;
    }
    context->request_text[length] = 0;
    context->request = (AtspiRequest){records_a11y_set_value, object.node->identity, context->request_text, length, length};
    return true;
}

static bool request_contents(ServeContext *context, AccessibleObject object, DbusText contents) {
    if (!editable_field(object) || contents.length >= sizeof context->request_text) {
        return false;
    }
    if (contents.length > 0) {
        memcpy(context->request_text, contents.text, contents.length);
    }
    return request_from_buffer(context, object, contents.length);
}

static bool request(ServeContext *context, AccessibleObject object, uint32_t action, DbusOut *out) {
    bool possible = object.kind == accessible_node && ((object.node->flags & sdk_a11y_disabled) == 0 || (object.node->flags & sdk_a11y_focusable) != 0);
    if (possible && action == records_a11y_activate && context->reaches != NULL) {
        possible = context->reaches(object.node->identity);
    }
    if (possible) {
        context->request = (AtspiRequest){action, object.node->identity, NULL, 0, 0};
    }
    dbus_u32(out, possible ? 1u : 0u);
    return true;
}

static bool set_text_contents(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    DbusText contents = dbus_in_text(reader);
    bool accepted = !reader->bad && request_contents(context, object, contents);
    dbus_u32(out, accepted ? 1u : 0u);
    return true;
}

static uint32_t insert_length(DbusText text, int32_t length) {
    if (length < 0) {
        return text.length;
    }
    uint32_t points = characters(text.text, text.length);
    if ((uint32_t)length <= points) {
        return byte_offset(text.text, (uint32_t)length);
    }
    return (uint32_t)length < text.length ? (uint32_t)length : text.length;
}

static bool insert_text(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    int32_t position = (int32_t)dbus_in_u32(reader);
    DbusText contents = dbus_in_text(reader);
    int32_t length = (int32_t)dbus_in_u32(reader);
    bool accepted = !reader->bad && editable_field(object) && position >= 0 && (object.node->flags & sdk_a11y_protected) == 0;
    if (accepted) {
        DbusText base = readable_value(context, object);
        uint32_t points = characters(base.text, base.length);
        uint32_t room = sizeof context->request_text - 1;
        uint32_t amount = insert_length(contents, length);
        accepted = !object.node->clipped && base.length <= room && amount <= room - base.length && (uint32_t)position <= points;
        if (accepted) {
            uint32_t place = byte_offset(base.text, (uint32_t)position);
            memcpy(context->request_text, base.text, place);
            if (amount > 0) {
                memcpy(context->request_text + place, contents.text, amount);
            }
            memcpy(context->request_text + place + amount, base.text + place, base.length - place);
            accepted = request_from_buffer(context, object, base.length + amount);
        }
    }
    dbus_u32(out, accepted ? 1u : 0u);
    return true;
}

static bool delete_text(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    int32_t start = (int32_t)dbus_in_u32(reader);
    int32_t finish = (int32_t)dbus_in_u32(reader);
    bool accepted = !reader->bad && editable_field(object) && start >= 0 && (object.node->flags & sdk_a11y_protected) == 0;
    if (accepted) {
        DbusText base = readable_value(context, object);
        uint32_t points = characters(base.text, base.length);
        uint32_t last = finish < 0 || (uint32_t)finish > points ? points : (uint32_t)finish;
        accepted = !object.node->clipped && (uint32_t)start <= points && last >= (uint32_t)start && base.length < sizeof context->request_text;
        if (accepted) {
            uint32_t low = byte_offset(base.text, (uint32_t)start);
            uint32_t high = byte_offset(base.text, last);
            memcpy(context->request_text, base.text, low);
            memcpy(context->request_text + low, base.text + high, base.length - high);
            accepted = request_from_buffer(context, object, base.length - (high - low));
        }
    }
    dbus_u32(out, accepted ? 1u : 0u);
    return true;
}

static bool do_action(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    return dbus_in_u32(reader) == 0 && request(context, object, records_a11y_activate, out);
}

static bool grab_focus(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)object;
    (void)reader;
    dbus_u32(out, 0u);
    return true;
}

static bool action_name(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)object;
    dbus_text(out, dbus_in_u32(reader) == 0 ? "click" : "");
    return true;
}

static bool actions(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)reader;
    dbus_open(out, struct_alignment);
    if (object.kind == accessible_node && (object.node->flags & sdk_a11y_focusable) != 0) {
        dbus_struct(out);
        dbus_text(out, "click");
        dbus_text(out, "");
        dbus_text(out, "");
    }
    dbus_close(out);
    return true;
}

static bool text(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    DbusText value = readable_value(context, object);
    int32_t start = (int32_t)dbus_in_u32(reader);
    int32_t end = (int32_t)dbus_in_u32(reader);
    uint32_t from = byte_offset(value.text, start > 0 ? (uint32_t)start : 0u);
    uint32_t upto = end < 0 ? value.length : byte_offset(value.text, (uint32_t)end);
    uint32_t total = value.length;
    upto = upto > total ? total : upto;
    from = from > upto ? upto : from;
    dbus_span(out, value.text + from, upto > from ? upto - from : 0u);
    return true;
}

static bool introspect(ServeContext *context, AccessibleObject object, DbusIn *reader, DbusOut *out) {
    (void)context;
    (void)object;
    (void)reader;
    dbus_text(out, "<node/>");
    return true;
}

static const struct {
    const char *interface;
    const char *member;
    const char *reply;
    ServeMethod method;
} methods[] = {
    {"org.freedesktop.DBus.Properties", "Get", "v", get_property},
    {"org.freedesktop.DBus.Properties", "GetAll", "a{sv}", get_all},
    {"org.freedesktop.DBus.Properties", "Set", "", set_property},
    {"org.freedesktop.DBus.Introspectable", "Introspect", "s", introspect},
    {accessible_interface, "GetChildAtIndex", "(so)", child_at_index},
    {accessible_interface, "GetChildren", "a(so)", children},
    {accessible_interface, "GetIndexInParent", "i", index_in_parent},
    {accessible_interface, "GetRelationSet", "a(ua(so))", empty_array},
    {accessible_interface, "GetRole", "u", role},
    {accessible_interface, "GetRoleName", "s", role_name},
    {accessible_interface, "GetLocalizedRoleName", "s", role_name},
    {accessible_interface, "GetState", "au", state},
    {accessible_interface, "GetAttributes", "a{ss}", attributes},
    {accessible_interface, "GetApplication", "(so)", application},
    {accessible_interface, "GetInterfaces", "as", interfaces},
    {"org.a11y.atspi.Component", "GetExtents", "(iiii)", extents},
    {"org.a11y.atspi.Component", "GetLayer", "u", layer},
    {"org.a11y.atspi.Component", "GetAccessibleAtPoint", "(so)", at_point},
    {"org.a11y.atspi.Component", "GrabFocus", "b", grab_focus},
    {"org.a11y.atspi.Action", "DoAction", "b", do_action},
    {"org.a11y.atspi.Action", "GetName", "s", action_name},
    {"org.a11y.atspi.Action", "GetLocalizedName", "s", action_name},
    {"org.a11y.atspi.Action", "GetActions", "a(sss)", actions},
    {"org.a11y.atspi.Text", "GetText", "s", text},
    {"org.a11y.atspi.EditableText", "SetTextContents", "b", set_text_contents},
    {"org.a11y.atspi.EditableText", "InsertText", "b", insert_text},
    {"org.a11y.atspi.EditableText", "DeleteText", "b", delete_text},
    {"org.a11y.atspi.Cache", "GetItems", "a((so)(so)(so)iiassusau)", empty_array},
};

static size_t method_of(const DbusHeader *header) {
    size_t count = sizeof methods / sizeof methods[0];
    for (size_t index = 0; index < count; index++) {
        if (dbus_equal(header->interface, methods[index].interface) && dbus_equal(header->member, methods[index].member)) {
            return index;
        }
    }
    return count;
}

static void reply(ServeContext *context, const DbusHeader *header, DbusOut *out, const char *signature) {
    DbusMessage message = {dbus_return, ++context->serial, header->serial, NULL, NULL, NULL, header->sender.text, NULL, signature};
    dbus_begin(out, &message);
}

static void error(ServeContext *context, const DbusHeader *header, DbusOut *out, const char *name) {
    DbusMessage message = {dbus_error, ++context->serial, header->serial, NULL, NULL, NULL, header->sender.text, name, NULL};
    dbus_begin(out, &message);
}

void serve_call(ServeContext *context, const uint8_t *message, const DbusHeader *header, DbusOut *out) {
    AccessibleObject object = accessible_object(context->tree, header->path);
    object.kind = dbus_equal(header->path, "/org/a11y/atspi/cache") ? accessible_application : object.kind;
    size_t found = method_of(header);
    if (object.kind == accessible_unknown || found == sizeof methods / sizeof methods[0]) {
        error(context, header, out, object.kind == accessible_unknown ? "org.freedesktop.DBus.Error.UnknownObject" : "org.freedesktop.DBus.Error.UnknownMethod");
        return;
    }
    DbusIn reader = dbus_body(message, header);
    reply(context, header, out, methods[found].reply);
    if (!methods[found].method(context, object, &reader, out) || reader.bad || out->overflow) {
        error(context, header, out, "org.freedesktop.DBus.Error.InvalidArgs");
    }
}
