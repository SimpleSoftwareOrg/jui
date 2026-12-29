#include <stdio.h>
#include <string.h>

#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "platform/linux/atspi/src/serve.h"
#include "platform/linux/atspi/src/dbus.h"
#include "records/records.h"

enum { raw_words = 13, raw_text = 64, top = 10, pay = 11, mail = 12, hidden = 13, send = 14, caption = 15, cell = 16, branch = 17, choices = 18 };
enum { secret = 19, locked = 20, disabled = 21, editable_state_bit = 7 };
enum { attribute_text = 96, state_active_bit = 1, state_enabled_bit = 8, state_focusable_bit = 11, state_sensitive_bit = 24 };

static AccessTree tree;
static DbusOut call;
static DbusOut answer;
static DbusHeader header;
static ServeContext context;
static bool is_covered;
static _Alignas(4) uint8_t raw[raw_words * 4 + raw_text];

static void add_described(uint32_t identity, uint32_t parent, uint32_t role, uint32_t flags, const char *name, const char *value,
                          const char *description) {
    uint32_t name_length = (uint32_t)strlen(name);
    uint32_t value_length = (uint32_t)strlen(value);
    uint32_t description_length = (uint32_t)strlen(description);
    uint32_t words[raw_words] = {1, identity, parent, identity, role, flags, 10, 20, 100, 40, name_length, value_length, description_length};
    memset(raw, 0, sizeof raw);
    memcpy(raw, words, sizeof words);
    memcpy(raw + sizeof words, name, name_length);
    memcpy(raw + sizeof words + name_length, value, value_length);
    memcpy(raw + sizeof words + name_length + value_length, description, description_length);
    (void)access_apply(&tree, raw, (uint32_t)sizeof words + (name_length + value_length + description_length + 3u) / 4u * 4u);
}

static void add_value(uint32_t identity, uint32_t parent, uint32_t role, uint32_t flags, const char *name, const char *value) {
    add_described(identity, parent, role, flags, name, value, "");
}

static void add(uint32_t identity, uint32_t parent, uint32_t role, uint32_t flags) {
    const char *name = identity == pay ? "Pay" : identity == mail ? "Mail" : identity == caption ? "Send" : "";
    const char *value = identity == mail ? "a@\xc3\xa9z" : "";
    add_value(identity, parent, role, flags, name, value);
}

static void add_positioned(uint32_t identity, uint32_t role, const uint32_t *position) {
    uint32_t words[raw_words + access_positions] = {1, identity, top, identity, role, sdk_a11y_positioned | sdk_a11y_active, 10, 20, 100, 40};
    memcpy(words + raw_words, position, access_positions * sizeof *position);
    (void)access_apply(&tree, (const uint8_t *)words, (uint32_t)sizeof words);
}

static void screen(void) {
    access_reset(&tree);
    add(top, 0, sdk_role_group, 0);
    add(pay, top, sdk_role_button, sdk_a11y_focusable | sdk_a11y_focused);
    add(mail, top, sdk_role_textbox, sdk_a11y_focusable);
    add(hidden, top, sdk_role_text, sdk_a11y_hidden);
    context = (ServeContext){&tree, {0, 72, 240, "Demo"}, ":1.7", ":1.2", 100, {0, 0, NULL, 0, 0}, {0}, NULL};
}

static void begin_call(const char *path, const char *interface, const char *member, const char *signature) {
    DbusMessage message = {dbus_call, 5, 0, path, interface, member, ":1.7", NULL, signature};
    dbus_begin(&call, &message);
}

static DbusIn serve(void) {
    DbusHeader reply;
    if (!dbus_end(&call) || !dbus_parse(call.bytes, call.length, &header)) {
        return (DbusIn){NULL, 0, 0, true};
    }
    serve_call(&context, call.bytes, &header, &answer);
    bool parsed = dbus_end(&answer) && dbus_parse(answer.bytes, answer.length, &reply);
    DbusIn reader = dbus_body(answer.bytes, &reply);
    reader.bad = !parsed || reply.kind != dbus_return || reply.reply_serial != 5;
    return reader;
}

static void messages_round_trip(ctest_t *test) {
    begin_call("/org/freedesktop/DBus", "org.freedesktop.DBus", "Hello", "su");
    dbus_text(&call, "héllo");
    dbus_u32(&call, 42);
    CHECK(test, dbus_end(&call));
    CHECK(test, dbus_parse(call.bytes, call.length, &header));
    CHECK(test, header.kind == dbus_call && header.serial == 5 && dbus_equal(header.member, "Hello"));
    CHECK(test, dbus_equal(header.path, "/org/freedesktop/DBus") && dbus_equal(header.signature, "su"));
    DbusIn reader = dbus_body(call.bytes, &header);
    CHECK(test, dbus_equal(dbus_in_text(&reader), "héllo") && dbus_in_u32(&reader) == 42 && !reader.bad);
    CHECK_EQ_U64(test, dbus_size(call.bytes, call.length), call.length);
    CHECK_EQ_U64(test, dbus_size(call.bytes, 8), 0);
    CHECK(test, !dbus_parse(call.bytes, call.length - 1, &header));
}

static void roles_and_names_are_served(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/11", "org.a11y.atspi.Accessible", "GetRole", NULL);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 43 && !reader.bad);
    begin_call("/org/a11y/atspi/accessible/11", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "Name");
    reader = serve();
    DbusText signature = {(const char *)reader.bytes + reader.offset + 1, reader.bytes[reader.offset]};
    reader.offset += 3;
    CHECK(test, dbus_equal(signature, "s") && dbus_equal(dbus_in_text(&reader), "Pay") && !reader.bad);
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.Accessible", "GetRoleName", NULL);
    reader = serve();
    CHECK(test, dbus_equal(dbus_in_text(&reader), "entry") && !reader.bad);
}

static void radio_groups_are_groupings(ctest_t *test) {
    screen();
    add(choices, top, sdk_role_radiogroup, 0);
    begin_call("/org/a11y/atspi/accessible/18", "org.a11y.atspi.Accessible", "GetRole", NULL);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 99 && !reader.bad);
    begin_call("/org/a11y/atspi/accessible/18", "org.a11y.atspi.Accessible", "GetRoleName", NULL);
    reader = serve();
    CHECK(test, dbus_equal(dbus_in_text(&reader), "grouping") && !reader.bad);
}

static void protected_fields_are_password_text(ctest_t *test) {
    screen();
    add(caption, top, sdk_role_textbox, sdk_a11y_protected);
    begin_call("/org/a11y/atspi/accessible/15", "org.a11y.atspi.Accessible", "GetRole", NULL);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 40 && !reader.bad);
    begin_call("/org/a11y/atspi/accessible/15", "org.a11y.atspi.Accessible", "GetRoleName", NULL);
    reader = serve();
    CHECK(test, dbus_equal(dbus_in_text(&reader), "password text") && !reader.bad);
}

static void buttons_take_their_label(ctest_t *test) {
    screen();
    add(send, top, sdk_role_button, sdk_a11y_focusable);
    add(caption, send, sdk_role_text, 0);
    begin_call("/org/a11y/atspi/accessible/14", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "Name");
    DbusIn reader = serve();
    reader.offset += 4;
    CHECK(test, dbus_equal(dbus_in_text(&reader), "Send") && !reader.bad);
}

static void children_follow_the_order(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/window", "org.a11y.atspi.Accessible", "GetChildren", NULL);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) > 0);
    reader.offset = (reader.offset + 7u) / 8u * 8u;
    CHECK(test, dbus_equal(dbus_in_text(&reader), ":1.7") && dbus_equal(dbus_in_text(&reader), "/org/a11y/atspi/accessible/10"));
    begin_call("/org/a11y/atspi/accessible/10", "org.a11y.atspi.Accessible", "GetChildAtIndex", "i");
    dbus_u32(&call, 1);
    reader = serve();
    reader.offset = (reader.offset + 7u) / 8u * 8u;
    (void)dbus_in_text(&reader);
    CHECK(test, dbus_equal(dbus_in_text(&reader), "/org/a11y/atspi/accessible/12") && !reader.bad);
    begin_call("/org/a11y/atspi/accessible/10", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "ChildCount");
    reader = serve();
    reader.offset += 3;
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 2);
}

static void states_and_extents(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/11", "org.a11y.atspi.Accessible", "GetState", NULL);
    DbusIn reader = serve();
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 8);
    uint32_t low = dbus_in_u32(&reader);
    CHECK(test, (low & (1u << 11)) != 0 && (low & (1u << 12)) != 0 && (low & (1u << 8)) != 0);
    begin_call("/org/a11y/atspi/accessible/11", "org.a11y.atspi.Component", "GetExtents", "u");
    dbus_u32(&call, 1);
    reader = serve();
    reader.offset = (reader.offset + 7u) / 8u * 8u;
    int32_t box[4] = {(int32_t)dbus_in_u32(&reader), (int32_t)dbus_in_u32(&reader), (int32_t)dbus_in_u32(&reader), (int32_t)dbus_in_u32(&reader)};
    CHECK(test, box[0] == 5 && box[1] == 46 && box[2] == 50 && box[3] == 20);
}

static void actions_become_requests(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/11", "org.a11y.atspi.Action", "DoAction", "i");
    dbus_u32(&call, 0);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 1 && context.request.action == records_a11y_activate && context.request.identity == pay);
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.Text", "GetText", "ii");
    dbus_u32(&call, 1);
    dbus_u32(&call, UINT32_MAX);
    reader = serve();
    CHECK(test, dbus_equal(dbus_in_text(&reader), "@\xc3\xa9z") && !reader.bad);
}

static bool reaches_unless_covered(uint32_t identity) {
    return (identity == pay || identity == send) && !is_covered;
}

static DbusIn do_action_on(const char *path) {
    context.request = (AtspiRequest){0, 0, NULL, 0, 0};
    begin_call(path, "org.a11y.atspi.Action", "DoAction", "i");
    dbus_u32(&call, 0);
    return serve();
}

static void a_covered_element_is_not_pressed(ctest_t *test) {
    screen();
    add(send, top, sdk_role_button, sdk_a11y_disabled | sdk_a11y_focusable);
    context.reaches = reaches_unless_covered;
    is_covered = true;
    DbusIn reader = do_action_on("/org/a11y/atspi/accessible/11");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    reader = do_action_on("/org/a11y/atspi/accessible/14");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    is_covered = false;
    reader = do_action_on("/org/a11y/atspi/accessible/11");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad && context.request.action == records_a11y_activate && context.request.identity == pay);
    reader = do_action_on("/org/a11y/atspi/accessible/14");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad && context.request.action == records_a11y_activate && context.request.identity == send);
}

static void disabled_focusable_button_is_pressed(ctest_t *test) {
    screen();
    add_described(send, top, sdk_role_button, sdk_a11y_disabled | sdk_a11y_focusable, "Send", "", "A name is needed");
    add(choices, top, sdk_role_button, sdk_a11y_disabled);
    add(branch, top, sdk_role_option, sdk_a11y_disabled);
    DbusIn reader = do_action_on("/org/a11y/atspi/accessible/11");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad && context.request.action == records_a11y_activate && context.request.identity == pay);
    reader = do_action_on("/org/a11y/atspi/accessible/14");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad && context.request.action == records_a11y_activate && context.request.identity == send);
    reader = do_action_on("/org/a11y/atspi/accessible/18");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    reader = do_action_on("/org/a11y/atspi/accessible/17");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
}

static void unknown_objects_are_errors(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/99", "org.a11y.atspi.Accessible", "GetRole", NULL);
    CHECK(test, dbus_end(&call) && dbus_parse(call.bytes, call.length, &header));
    serve_call(&context, call.bytes, &header, &answer);
    DbusHeader reply;
    CHECK(test, dbus_end(&answer) && dbus_parse(answer.bytes, answer.length, &reply));
    CHECK(test, reply.kind == dbus_error && dbus_equal(reply.error, "org.freedesktop.DBus.Error.UnknownObject"));
    CHECK(test, reply.serial == 101 && reply.reply_serial == 5);
}

static void attributes_of(const char *path, char *text) {
    begin_call(path, "org.a11y.atspi.Accessible", "GetAttributes", NULL);
    DbusIn reader = serve();
    uint32_t end = dbus_in_u32(&reader);
    reader.offset = (reader.offset + 7u) / 8u * 8u;
    end += reader.offset;
    text[0] = 0;
    while (!reader.bad && reader.offset < end) {
        reader.offset = (reader.offset + 7u) / 8u * 8u;
        DbusText name = dbus_in_text(&reader);
        DbusText value = dbus_in_text(&reader);
        size_t used = strlen(text);
        snprintf(text + used, attribute_text - used, "%.*s=%.*s ", (int)name.length, name.text, (int)value.length, value.text);
    }
}

static void positions_become_attributes(ctest_t *test) {
    screen();
    const uint32_t cell_position[access_positions] = {3, 40, 2, 5, 0};
    const uint32_t branch_position[access_positions] = {2, 7, 0, 0, 3};
    add_positioned(cell, sdk_role_cell, cell_position);
    add_positioned(branch, sdk_role_treeitem, branch_position);
    char text[attribute_text];
    attributes_of("/org/a11y/atspi/accessible/16", text);
    CHECK(test, strcmp(text, "rowindex=3 rowcount=40 colindex=2 colcount=5 ") == 0);
    attributes_of("/org/a11y/atspi/accessible/17", text);
    CHECK(test, strcmp(text, "posinset=2 setsize=7 level=3 ") == 0);
    attributes_of("/org/a11y/atspi/accessible/11", text);
    CHECK(test, text[0] == 0);
    begin_call("/org/a11y/atspi/accessible/17", "org.a11y.atspi.Accessible", "GetState", NULL);
    DbusIn reader = serve();
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 8);
    CHECK(test, (dbus_in_u32(&reader) & (1u << state_active_bit)) != 0);
}

static void single_line_fields_offer_editable_text(ctest_t *test) {
    screen();
    char path[accessible_path_bytes];
    accessible_node_path(mail, path);
    begin_call(path, "org.a11y.atspi.Accessible", "GetInterfaces", NULL);
    DbusIn reader = serve();
    uint32_t bytes = dbus_in_u32(&reader);
    uint32_t end = reader.offset + bytes;
    bool reading = false;
    bool editing = false;
    while (!reader.bad && reader.offset < end) {
        DbusText item = dbus_in_text(&reader);
        reading = reading || dbus_equal(item, "org.a11y.atspi.Text");
        editing = editing || dbus_equal(item, "org.a11y.atspi.EditableText");
    }
    CHECK(test, reading && editing && !reader.bad);
}

static DbusIn set_contents(const char *path, const char *text) {
    begin_call(path, "org.a11y.atspi.EditableText", "SetTextContents", "s");
    dbus_text(&call, text);
    return serve();
}

static void set_text_contents_sets_request(ctest_t *test) {
    screen();
    DbusIn reader = set_contents("/org/a11y/atspi/accessible/12", "Paid");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK(test, context.request.action == records_a11y_set_value && context.request.identity == mail);
    CHECK(test, context.request.text_length == 4 && context.request.length == 4);
    CHECK(test, context.request.text != NULL && memcmp(context.request.text, "Paid", 4) == 0);
    reader = set_contents("/org/a11y/atspi/accessible/12", "h\xc3\xa9");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK(test, context.request.text_length == 3 && memcmp(context.request.text, "h\xc3\xa9", 3) == 0);
}

static void insert_and_delete_rewrite_value(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.EditableText", "InsertText", "isi");
    dbus_u32(&call, 2);
    dbus_text(&call, "X");
    dbus_u32(&call, 1);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK(test, context.request.action == records_a11y_set_value && context.request.identity == mail);
    CHECK(test, context.request.text_length == 6 && memcmp(context.request.text, "a@X\xc3\xa9z", 6) == 0);
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.EditableText", "DeleteText", "ii");
    dbus_u32(&call, 1);
    dbus_u32(&call, 3);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK(test, context.request.action == records_a11y_set_value && context.request.identity == mail);
    CHECK(test, context.request.text_length == 2 && memcmp(context.request.text, "az", 2) == 0);
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.EditableText", "DeleteText", "ii");
    dbus_u32(&call, 3);
    dbus_u32(&call, 1);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad);
}

static void read_only_and_disabled_refuse_edits(ctest_t *test) {
    screen();
    add_value(locked, top, sdk_role_textbox, sdk_a11y_read_only, "Locked", "fixed");
    add_value(disabled, top, sdk_role_textbox, sdk_a11y_disabled, "Disabled", "gone");
    char path[accessible_path_bytes];
    accessible_node_path(locked, path);
    DbusIn reader = set_contents(path, "new");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    accessible_node_path(disabled, path);
    reader = set_contents(path, "new");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/20", "org.a11y.atspi.EditableText", "InsertText", "isi");
    dbus_u32(&call, 0);
    dbus_text(&call, "x");
    dbus_u32(&call, 1);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/20", "org.a11y.atspi.EditableText", "DeleteText", "ii");
    dbus_u32(&call, 0);
    dbus_u32(&call, 1);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/20", "org.a11y.atspi.Accessible", "GetState", NULL);
    reader = serve();
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 8);
    CHECK(test, (dbus_in_u32(&reader) & (1u << editable_state_bit)) == 0);
    begin_call("/org/a11y/atspi/accessible/21", "org.a11y.atspi.Accessible", "GetState", NULL);
    reader = serve();
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 8);
    CHECK(test, (dbus_in_u32(&reader) & (1u << editable_state_bit)) == 0);
}

static DbusIn insert_at_start(const char *path, const char *text) {
    begin_call(path, "org.a11y.atspi.EditableText", "InsertText", "isi");
    dbus_u32(&call, 0);
    dbus_text(&call, text);
    dbus_u32(&call, UINT32_MAX);
    return serve();
}

static void text_that_does_not_fit_is_refused(ctest_t *test) {
    screen();
    static char long_text[atspi_request_bytes + 1];
    memset(long_text, 'a', atspi_request_bytes);
    DbusIn reader = set_contents("/org/a11y/atspi/accessible/12", long_text);
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    reader = insert_at_start("/org/a11y/atspi/accessible/12", long_text);
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    long_text[atspi_request_bytes - 1] = 0;
    reader = set_contents("/org/a11y/atspi/accessible/12", long_text);
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK_EQ_U64(test, context.request.text_length, atspi_request_bytes - 1);
}

static void check_not_editable(ctest_t *test, const char *path) {
    begin_call(path, "org.a11y.atspi.Accessible", "GetState", NULL);
    DbusIn reader = serve();
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 8);
    uint32_t low = dbus_in_u32(&reader);
    CHECK(test, (low & (1u << editable_state_bit)) == 0);
}

static void a_clipped_value_is_not_edited(ctest_t *test) {
    screen();
    tree.nodes[2].clipped = true;
    check_not_editable(test, "/org/a11y/atspi/accessible/12");
    DbusIn reader = insert_at_start("/org/a11y/atspi/accessible/12", "x");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.EditableText", "DeleteText", "ii");
    dbus_u32(&call, 0);
    dbus_u32(&call, 1);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
}

static void a_shortened_value_is_not_edited(ctest_t *test) {
    screen();
    add_value(mail, top, sdk_role_textbox, sdk_a11y_focusable | sdk_a11y_shortened, "Mail", "");
    const AccessNode *node = access_node(&tree, mail);
    CHECK(test, node != NULL && node->clipped);
    check_not_editable(test, "/org/a11y/atspi/accessible/12");
    DbusIn reader = insert_at_start("/org/a11y/atspi/accessible/12", "x");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.EditableText", "DeleteText", "ii");
    dbus_u32(&call, 0);
    dbus_u32(&call, 1);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
}

static void password_fields_do_not_reveal_text(ctest_t *test) {
    screen();
    add_value(secret, top, sdk_role_textbox, sdk_a11y_protected, "Password", "hunter2");
    begin_call("/org/a11y/atspi/accessible/19", "org.a11y.atspi.Text", "GetText", "ii");
    dbus_u32(&call, 0);
    dbus_u32(&call, UINT32_MAX);
    DbusIn reader = serve();
    CHECK(test, dbus_equal(dbus_in_text(&reader), "") && !reader.bad);
    begin_call("/org/a11y/atspi/accessible/19", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Text");
    dbus_text(&call, "CharacterCount");
    reader = serve();
    reader.offset += 3;
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad);
    reader = set_contents("/org/a11y/atspi/accessible/19", "newpass");
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK(test, context.request.action == records_a11y_set_value && context.request.identity == secret);
    CHECK(test, context.request.text_length == 7 && memcmp(context.request.text, "newpass", 7) == 0);
}

static void grab_focus_answers_false_without_request(ctest_t *test) {
    screen();
    begin_call("/org/a11y/atspi/accessible/12", "org.a11y.atspi.Component", "GrabFocus", NULL);
    DbusIn reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad);
    CHECK(test, context.request.action == 0 && context.request.identity == 0);
    begin_call("/org/a11y/atspi/accessible/11", "org.a11y.atspi.Action", "DoAction", "i");
    dbus_u32(&call, 0);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 1 && !reader.bad);
    CHECK(test, context.request.action == records_a11y_activate && context.request.identity == pay);
}

static bool get_all_description(const char *path, DbusText *found) {
    begin_call(path, "org.freedesktop.DBus.Properties", "GetAll", "s");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    DbusIn reader = serve();
    uint32_t bytes = dbus_in_u32(&reader);
    reader.offset = (reader.offset + 7u) / 8u * 8u;
    uint32_t end = reader.offset + bytes;
    while (!reader.bad && reader.offset < end) {
        reader.offset = (reader.offset + 7u) / 8u * 8u;
        DbusText key = dbus_in_text(&reader);
        if (reader.bad || reader.offset >= reader.length) {
            return false;
        }
        uint32_t sig_length = reader.bytes[reader.offset];
        if (reader.offset + 2u + sig_length > reader.length) {
            return false;
        }
        DbusText signature = {(const char *)reader.bytes + reader.offset + 1, sig_length};
        reader.offset += 2u + sig_length;
        if (dbus_equal(signature, "s")) {
            DbusText value = dbus_in_text(&reader);
            if (dbus_equal(key, "Description")) {
                *found = value;
                return !reader.bad;
            }
        } else if (dbus_equal(signature, "i")) {
            (void)dbus_in_u32(&reader);
        } else if (dbus_equal(signature, "(so)")) {
            reader.offset = (reader.offset + 7u) / 8u * 8u;
            (void)dbus_in_text(&reader);
            (void)dbus_in_text(&reader);
        } else {
            return false;
        }
    }
    return false;
}

static void description_is_served_by_get_and_get_all(ctest_t *test) {
    screen();
    add_described(choices, top, sdk_role_button, sdk_a11y_focusable, "Inbox", "", "3 unread");
    begin_call("/org/a11y/atspi/accessible/18", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "Description");
    DbusIn reader = serve();
    DbusText signature = {(const char *)reader.bytes + reader.offset + 1, reader.bytes[reader.offset]};
    reader.offset += 3;
    CHECK(test, dbus_equal(signature, "s") && dbus_equal(dbus_in_text(&reader), "3 unread") && !reader.bad);
    DbusText all_value = {"", 0};
    CHECK(test, get_all_description("/org/a11y/atspi/accessible/18", &all_value) && dbus_equal(all_value, "3 unread"));
    begin_call("/org/a11y/atspi/accessible/11", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "Description");
    reader = serve();
    reader.offset += 3;
    CHECK(test, dbus_equal(dbus_in_text(&reader), "") && !reader.bad);
    CHECK(test, get_all_description("/org/a11y/atspi/accessible/11", &all_value) && dbus_equal(all_value, ""));
    begin_call("/org/a11y/atspi/accessible/window", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "Description");
    reader = serve();
    reader.offset += 3;
    CHECK(test, dbus_equal(dbus_in_text(&reader), "") && !reader.bad);
}

static void disabled_focusable_cases(ctest_t *test) {
    screen();
    add_described(send, top, sdk_role_button, sdk_a11y_disabled | sdk_a11y_focusable, "Send", "", "A name is needed");
    add_value(disabled, top, sdk_role_textbox, sdk_a11y_disabled | sdk_a11y_focusable, "Disabled", "gone");
    DbusIn reader = set_contents("/org/a11y/atspi/accessible/21", "new");
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/14", "org.a11y.atspi.Component", "GrabFocus", NULL);
    reader = serve();
    CHECK(test, dbus_in_u32(&reader) == 0 && !reader.bad && context.request.action == 0);
    begin_call("/org/a11y/atspi/accessible/14", "org.a11y.atspi.Accessible", "GetState", NULL);
    reader = serve();
    CHECK_EQ_U64(test, dbus_in_u32(&reader), 8);
    uint32_t low = dbus_in_u32(&reader);
    CHECK(test, (low & (1u << state_enabled_bit)) == 0 && (low & (1u << state_sensitive_bit)) == 0 && (low & (1u << state_focusable_bit)) != 0);
    begin_call("/org/a11y/atspi/accessible/14", "org.freedesktop.DBus.Properties", "Get", "ss");
    dbus_text(&call, "org.a11y.atspi.Accessible");
    dbus_text(&call, "Description");
    reader = serve();
    reader.offset += 3;
    CHECK(test, dbus_equal(dbus_in_text(&reader), "A name is needed") && !reader.bad);
}

CTEST_SUITE("linux_atspi", {"messages_round_trip", messages_round_trip}, {"roles_and_names_are_served", roles_and_names_are_served},
            {"radio_groups_are_groupings", radio_groups_are_groupings},
            {"children_follow_the_order", children_follow_the_order}, {"states_and_extents", states_and_extents},
            {"actions_become_requests", actions_become_requests}, {"a_covered_element_is_not_pressed", a_covered_element_is_not_pressed},
            {"disabled_focusable_button_is_pressed", disabled_focusable_button_is_pressed},
            {"disabled_focusable_cases", disabled_focusable_cases},
            {"unknown_objects_are_errors", unknown_objects_are_errors},
            {"buttons_take_their_label", buttons_take_their_label}, {"positions_become_attributes", positions_become_attributes},
            {"protected_fields_are_password_text", protected_fields_are_password_text},
            {"single_line_fields_offer_editable_text", single_line_fields_offer_editable_text},
            {"set_text_contents_sets_request", set_text_contents_sets_request},
            {"insert_and_delete_rewrite_value", insert_and_delete_rewrite_value},
            {"read_only_and_disabled_refuse_edits", read_only_and_disabled_refuse_edits},
            {"text_that_does_not_fit_is_refused", text_that_does_not_fit_is_refused},
            {"a_clipped_value_is_not_edited", a_clipped_value_is_not_edited},
            {"a_shortened_value_is_not_edited", a_shortened_value_is_not_edited},
            {"password_fields_do_not_reveal_text", password_fields_do_not_reveal_text},
            {"grab_focus_answers_false_without_request", grab_focus_answers_false_without_request},
            {"description_is_served_by_get_and_get_all", description_is_served_by_get_and_get_all})
