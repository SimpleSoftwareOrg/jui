#ifndef JUI_PLATFORM_LINUX_ATSPI_PORTAL_H
#define JUI_PLATFORM_LINUX_ATSPI_PORTAL_H

#include <stdbool.h>
#include <stdint.h>

#include "core/bytes/bytes.h"

enum portal_limits { portal_wait_micros = 10000000 };

typedef struct {
    JuiBytes (*next)(void);
    void (*taken)(void);
} PortalQueue;

void portal_open(const char *session_address);
int portal_descriptor(void);
short portal_events(void);
uint64_t portal_deadline(void);
bool portal_step(uint64_t now, JuiBytes link);
void portal_drain(uint64_t now, PortalQueue queue);
void portal_close(void);

#endif
