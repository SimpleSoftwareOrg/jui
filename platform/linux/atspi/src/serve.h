#ifndef JUI_PLATFORM_LINUX_ATSPI_SERVE_H
#define JUI_PLATFORM_LINUX_ATSPI_SERVE_H

#include "platform/linux/atspi/atspi.h"
#include "accessible.h"
#include "dbus.h"

typedef struct {
    const AccessTree *tree;
    AtspiPlace place;
    const char *own;
    const char *registry;
    uint32_t serial;
    AtspiRequest request;
    char request_text[atspi_request_bytes];
    AtspiReaches reaches;
} ServeContext;

void serve_call(ServeContext *context, const uint8_t *message, const DbusHeader *header, DbusOut *out);
void serve_object(DbusOut *out, const char *bus_name, AccessibleObject object);

#endif
