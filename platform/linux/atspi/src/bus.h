#ifndef JUI_PLATFORM_LINUX_ATSPI_BUS_H
#define JUI_PLATFORM_LINUX_ATSPI_BUS_H

#include <stdbool.h>
#include <stdint.h>

#include "dbus.h"

enum bus_limits { bus_name_bytes = 64, bus_address_bytes = 256, bus_inbox_bytes = 16384, bus_wait_ms = 2000, bus_step_reads = 8 };

enum bus_opening { bus_closed, bus_authenticating, bus_greeting, bus_ready };

typedef struct {
    int socket;
    uint32_t opening;
    uint32_t hello_serial;
    uint32_t skip;
    uint32_t serial;
    uint32_t inbox_used;
    uint32_t taken;
    uint32_t reads_left;
    char name[bus_name_bytes];
    uint8_t *inbox;
    uint32_t capacity;
} Bus;

void bus_init(Bus *bus, uint8_t *inbox, uint32_t capacity);
bool bus_connect(Bus *bus, const char *address, DbusOut *out);
bool bus_open_start(Bus *bus, const char *address);
enum bus_opening bus_open_step(Bus *bus, DbusOut *out);
void bus_close(Bus *bus);
void bus_new_step(Bus *bus);
bool bus_block(const Bus *bus);
uint32_t bus_next_serial(Bus *bus);
bool bus_send(Bus *bus, DbusOut *out);
uint32_t bus_write_some(Bus *bus, const DbusOut *out, uint32_t sent);
bool bus_receive(Bus *bus, DbusHeader *header, bool wait);
const uint8_t *bus_message(const Bus *bus);
bool bus_call(Bus *bus, DbusOut *out, DbusHeader *reply);

#endif
