#ifndef JUI_PLATFORM_LINUX_ATSPI_ATSPI_H
#define JUI_PLATFORM_LINUX_ATSPI_ATSPI_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/access/access.h"

typedef struct {
    int32_t left;
    int32_t top;
    uint32_t scale;
    const char *title;
} AtspiPlace;

typedef struct {
    uint32_t action;
    uint32_t identity;
} AtspiRequest;

bool atspi_open(const char *session_address);
int atspi_descriptor(void);
AtspiRequest atspi_step(const AccessTree *tree, AtspiPlace place);
void atspi_close(void);

#endif
