#ifndef JUI_PLATFORM_LINUX_ATSPI_PORTAL_H
#define JUI_PLATFORM_LINUX_ATSPI_PORTAL_H

#include <stdbool.h>
#include <stdint.h>

bool portal_open_url(const char *session_address, const char *url, uint32_t url_length);

#endif
