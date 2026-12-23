#ifndef JUI_PLATFORM_LINUX_ATSPI_DBUS_H
#define JUI_PLATFORM_LINUX_ATSPI_DBUS_H

#include <stdbool.h>
#include <stdint.h>

enum dbus_limits { dbus_message_bytes = 32768, dbus_wire_bytes = 134217728, dbus_wire_array_bytes = 67108864, dbus_depth = 8, dbus_fixed_bytes = 16 };

enum dbus_kind { dbus_call = 1, dbus_return = 2, dbus_error = 3, dbus_signal = 4 };

enum dbus_field {
    dbus_field_path = 1,
    dbus_field_interface = 2,
    dbus_field_member = 3,
    dbus_field_error = 4,
    dbus_field_reply = 5,
    dbus_field_destination = 6,
    dbus_field_sender = 7,
    dbus_field_signature = 8
};

typedef struct {
    const char *text;
    uint32_t length;
} DbusText;

typedef struct {
    uint32_t kind;
    uint32_t serial;
    uint32_t reply_serial;
    const char *path;
    const char *interface;
    const char *member;
    const char *destination;
    const char *error;
    const char *signature;
} DbusMessage;

typedef struct {
    uint8_t bytes[dbus_message_bytes];
    uint32_t length;
    uint32_t body_at;
    uint32_t marks[dbus_depth];
    uint32_t starts[dbus_depth];
    uint32_t depth;
    bool overflow;
} DbusOut;

typedef struct {
    uint32_t kind;
    uint32_t serial;
    uint32_t reply_serial;
    DbusText path;
    DbusText interface;
    DbusText member;
    DbusText error;
    DbusText sender;
    DbusText signature;
    uint32_t body_at;
    uint32_t total;
} DbusHeader;

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
    uint32_t offset;
    bool bad;
} DbusIn;

void dbus_begin(DbusOut *out, const DbusMessage *message);
bool dbus_end(DbusOut *out);
void dbus_byte(DbusOut *out, uint8_t value);
void dbus_u32(DbusOut *out, uint32_t value);
void dbus_span(DbusOut *out, const char *text, uint32_t length);
void dbus_text(DbusOut *out, const char *text);
void dbus_signature(DbusOut *out, const char *text);
void dbus_struct(DbusOut *out);
void dbus_open(DbusOut *out, uint32_t alignment);
void dbus_close(DbusOut *out);
void dbus_object(DbusOut *out, const char *name, const char *path);

uint32_t dbus_size(const uint8_t *bytes, uint32_t length);
bool dbus_parse(const uint8_t *bytes, uint32_t length, DbusHeader *header);
DbusIn dbus_body(const uint8_t *bytes, const DbusHeader *header);
uint32_t dbus_in_u32(DbusIn *reader);
DbusText dbus_in_text(DbusIn *reader);
bool dbus_equal(DbusText text, const char *wanted);

#endif
