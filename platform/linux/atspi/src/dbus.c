#include "dbus.h"

#include <string.h>

enum { word = 4, quad = 8, little = 'l', protocol_version = 1, no_reply = 1, body_length_at = 4, serial_at = 8, fields_at = 12 };

static uint32_t aligned(uint32_t offset, uint32_t alignment) {
    return (offset + alignment - 1) / alignment * alignment;
}

static bool room(DbusOut *out, uint32_t count) {
    out->overflow = out->overflow || out->length + count > dbus_message_bytes;
    return !out->overflow;
}

static void pad(DbusOut *out, uint32_t alignment) {
    uint32_t target = aligned(out->length, alignment);
    if (room(out, target - out->length)) {
        memset(out->bytes + out->length, 0, target - out->length);
        out->length = target;
    }
}

static void put(DbusOut *out, const void *data, uint32_t count) {
    if (room(out, count)) {
        memcpy(out->bytes + out->length, data, count);
        out->length += count;
    }
}

void dbus_byte(DbusOut *out, uint8_t value) {
    put(out, &value, 1);
}

void dbus_u32(DbusOut *out, uint32_t value) {
    pad(out, word);
    put(out, &value, word);
}

void dbus_span(DbusOut *out, const char *text, uint32_t length) {
    uint8_t end = 0;
    dbus_u32(out, length);
    put(out, text, length);
    put(out, &end, 1);
}

void dbus_text(DbusOut *out, const char *text) {
    dbus_span(out, text, (uint32_t)strlen(text));
}

void dbus_signature(DbusOut *out, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    dbus_byte(out, (uint8_t)length);
    put(out, text, length + 1);
}

void dbus_struct(DbusOut *out) {
    pad(out, quad);
}

void dbus_open(DbusOut *out, uint32_t alignment) {
    dbus_u32(out, 0);
    uint32_t mark = out->length - word;
    pad(out, alignment);
    if (out->depth < dbus_depth) {
        out->marks[out->depth] = mark;
        out->starts[out->depth] = out->length;
    }
    out->depth++;
}

void dbus_close(DbusOut *out) {
    out->overflow = out->overflow || out->depth == 0 || out->depth > dbus_depth;
    if (out->overflow) {
        return;
    }
    out->depth--;
    uint32_t length = out->length - out->starts[out->depth];
    memcpy(out->bytes + out->marks[out->depth], &length, word);
}

void dbus_object(DbusOut *out, const char *name, const char *path) {
    dbus_struct(out);
    dbus_text(out, name);
    dbus_text(out, path);
}

static void field_text(DbusOut *out, uint8_t code, const char *type, const char *value) {
    if (value == NULL) {
        return;
    }
    dbus_struct(out);
    dbus_byte(out, code);
    dbus_signature(out, type);
    if (type[0] == 'g') {
        dbus_signature(out, value);
    } else {
        dbus_text(out, value);
    }
}

static void field_reply(DbusOut *out, uint32_t serial) {
    if (serial == 0) {
        return;
    }
    dbus_struct(out);
    dbus_byte(out, dbus_field_reply);
    dbus_signature(out, "u");
    dbus_u32(out, serial);
}

void dbus_begin(DbusOut *out, const DbusMessage *message) {
    out->length = 0;
    out->depth = 0;
    out->overflow = false;
    uint8_t fixed[word] = {little, (uint8_t)message->kind, message->kind == dbus_call ? 0u : no_reply, protocol_version};
    put(out, fixed, word);
    dbus_u32(out, 0);
    dbus_u32(out, message->serial);
    dbus_open(out, quad);
    field_text(out, dbus_field_path, "o", message->path);
    field_text(out, dbus_field_interface, "s", message->interface);
    field_text(out, dbus_field_member, "s", message->member);
    field_text(out, dbus_field_error, "s", message->error);
    field_text(out, dbus_field_destination, "s", message->destination);
    field_text(out, dbus_field_signature, "g", message->signature != NULL && message->signature[0] != 0 ? message->signature : NULL);
    field_reply(out, message->reply_serial);
    dbus_close(out);
    pad(out, quad);
    out->body_at = out->length;
}

bool dbus_end(DbusOut *out) {
    uint32_t length = out->length - out->body_at;
    memcpy(out->bytes + body_length_at, &length, word);
    return !out->overflow && out->depth == 0;
}

static uint32_t word_at(const uint8_t *bytes, uint32_t offset) {
    uint32_t value = 0;
    memcpy(&value, bytes + offset, word);
    return value;
}

uint32_t dbus_size(const uint8_t *bytes, uint32_t length) {
    if (length < dbus_fixed_bytes) {
        return 0;
    }
    uint32_t fields = word_at(bytes, fields_at);
    uint32_t body = word_at(bytes, body_length_at);
    bool readable = bytes[0] == little && bytes[3] == protocol_version && fields <= dbus_wire_array_bytes && body <= dbus_wire_bytes;
    uint32_t total = readable ? aligned(dbus_fixed_bytes + fields, quad) + body : 0u;
    return readable && total <= dbus_wire_bytes ? total : UINT32_MAX;
}

static void in_align(DbusIn *reader, uint32_t alignment) {
    reader->offset = aligned(reader->offset, alignment);
    reader->bad = reader->bad || reader->offset > reader->length;
}

static uint8_t in_byte(DbusIn *reader) {
    reader->bad = reader->bad || reader->offset >= reader->length;
    return reader->bad ? 0u : reader->bytes[reader->offset++];
}

uint32_t dbus_in_u32(DbusIn *reader) {
    in_align(reader, word);
    reader->bad = reader->bad || reader->length - reader->offset < word;
    uint32_t value = reader->bad ? 0u : word_at(reader->bytes, reader->offset);
    reader->offset += reader->bad ? 0u : word;
    return value;
}

static DbusText in_span(DbusIn *reader, uint32_t length) {
    reader->bad = reader->bad || length >= reader->length - reader->offset || reader->bytes[reader->offset + length] != 0;
    DbusText text = {reader->bad ? "" : (const char *)reader->bytes + reader->offset, reader->bad ? 0u : length};
    reader->offset += reader->bad ? 0u : length + 1;
    return text;
}

DbusText dbus_in_text(DbusIn *reader) {
    uint32_t length = dbus_in_u32(reader);
    return reader->bad ? (DbusText){"", 0} : in_span(reader, length);
}

static DbusText in_signature(DbusIn *reader) {
    uint32_t length = in_byte(reader);
    return reader->bad ? (DbusText){"", 0} : in_span(reader, length);
}

bool dbus_equal(DbusText text, const char *wanted) {
    size_t length = strlen(wanted);
    return text.length == length && memcmp(text.text, wanted, length) == 0;
}

static void read_field(DbusIn *reader, DbusHeader *header) {
    DbusText ignored = {"", 0};
    DbusText *slots[] = {&ignored, &header->path, &header->interface, &header->member, &header->error, &ignored, &ignored, &header->sender,
                         &header->signature};
    in_align(reader, quad);
    uint8_t code = in_byte(reader);
    DbusText type = in_signature(reader);
    DbusText *slot = code < sizeof slots / sizeof slots[0] ? slots[code] : &ignored;
    if (dbus_equal(type, "u")) {
        uint32_t value = dbus_in_u32(reader);
        header->reply_serial = code == dbus_field_reply ? value : header->reply_serial;
    } else if (dbus_equal(type, "g")) {
        *slot = in_signature(reader);
    } else {
        reader->bad = reader->bad || !(dbus_equal(type, "s") || dbus_equal(type, "o"));
        *slot = dbus_in_text(reader);
    }
}

bool dbus_parse(const uint8_t *bytes, uint32_t length, DbusHeader *header) {
    uint32_t total = dbus_size(bytes, length);
    if (total == 0 || total > length) {
        return false;
    }
    memset(header, 0, sizeof *header);
    header->kind = bytes[1];
    header->serial = word_at(bytes, serial_at);
    header->total = total;
    DbusIn reader = {bytes, total, fields_at, false};
    uint32_t end = dbus_in_u32(&reader) + reader.offset;
    reader.bad = reader.bad || end > total;
    while (!reader.bad && reader.offset < end) {
        read_field(&reader, header);
    }
    header->body_at = aligned(end, quad);
    return !reader.bad && header->body_at <= total;
}

DbusIn dbus_body(const uint8_t *bytes, const DbusHeader *header) {
    return (DbusIn){bytes, header->total, header->body_at, false};
}
