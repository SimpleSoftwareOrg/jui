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

enum { atspi_request_bytes = 2048, atspi_retry_micros = 10000000 };

typedef bool (*AtspiReaches)(uint32_t identity);

typedef struct {
    uint32_t action;
    uint32_t identity;
    const char *text;
    uint32_t text_length;
    uint32_t length;
} AtspiRequest;

bool atspi_open(const char *session_address);
void atspi_watch(const char *session_address);
void atspi_reopen(uint64_t now);
uint64_t atspi_deadline(void);
int atspi_descriptor(void);
void atspi_reaches(AtspiReaches reaches);
AtspiRequest atspi_step(const AccessTree *tree, AtspiPlace place, bool listening);
void atspi_close(void);

#endif
