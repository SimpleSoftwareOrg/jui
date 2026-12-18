#ifndef JUI_TOOLS_FONTS_PROBE_H
#define JUI_TOOLS_FONTS_PROBE_H

#include <stdint.h>

#include "render/render.h"

uint32_t probe_count(void);
uint64_t probe_digest(uint32_t index);
uint64_t probe_expected(uint32_t index);
uint32_t probe_failures(void);
uint32_t probe_sheet(uint32_t gpu_form);
const struct render_instance *probe_sheet_instances(void);
const uint8_t *probe_sheet_tiles(void);
uint32_t probe_sheet_tile_bytes(void);
const uint8_t *probe_sheet_pixels(void);
uint32_t probe_sheet_size(void);
uint32_t probe_sheet_atlas_side(void);

#endif
