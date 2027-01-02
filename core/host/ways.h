#ifndef JUI_CORE_HOST_WAYS_H
#define JUI_CORE_HOST_WAYS_H

#include <stdint.h>

#include "theme/theme_ways.h"

enum { jui_way_end = 256 };

__attribute__((warn_unused_result)) uint32_t jui_host_way(uint32_t kind, uint32_t step);

#endif
