#ifndef JUI_PLATFORM_LINUX_TRANSPORT_TOOLS_DESCRIBE_H
#define JUI_PLATFORM_LINUX_TRANSPORT_TOOLS_DESCRIBE_H

#include <stdint.h>

enum { describe_line_bytes = 512 };

typedef struct {
    char text[describe_line_bytes];
    uint32_t length;
} DescribeLine;

uint32_t describe_record(const uint8_t *bytes, uint32_t available, DescribeLine *line);

#endif
