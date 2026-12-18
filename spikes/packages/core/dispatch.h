#ifndef JUI_PACKAGES_DISPATCH_H
#define JUI_PACKAGES_DISPATCH_H

#include <stdint.h>

uint32_t dispatch_loaded(uint32_t slot);
void dispatch_measure(uint32_t first, uint32_t end);
void dispatch_paint(uint32_t first, uint32_t end);

#endif
