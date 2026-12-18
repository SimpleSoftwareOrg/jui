#ifndef JUI_TOOLS_FONTS_PROBE_H
#define JUI_TOOLS_FONTS_PROBE_H

#include <stdint.h>

uint32_t probe_count(void);
uint64_t probe_digest(uint32_t index);
uint64_t probe_expected(uint32_t index);
uint32_t probe_failures(void);

#endif
