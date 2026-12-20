#ifndef JUI_PLATFORM_LINUX_ATSPI_BUS_H
#define JUI_PLATFORM_LINUX_ATSPI_BUS_H

#include <stdbool.h>
#include <stdint.h>

#include "dbus.h"

enum bus_limits { bus_name_bytes = 64, bus_address_bytes = 256, bus_inbox_bytes = 16384, bus_wait_ms = 2000 };

typedef struct {
    int socket;
    uint32_t serial;
    uint32_t inbox_used;
    uint32_t taken;
    char name[bus_name_bytes];
    uint8_t inbox[bus_inbox_bytes];
} Bus;

bool bus_connect(Bus *bus, const char *address, DbusOut *out);
void bus_close(Bus *bus);
uint32_t bus_next_serial(Bus *bus);
bool bus_send(Bus *bus, DbusOut *out);
bool bus_receive(Bus *bus, DbusHeader *header, bool wait);
const uint8_t *bus_message(const Bus *bus);
bool bus_call(Bus *bus, DbusOut *out, DbusHeader *reply);

#endif
