#ifndef JUI_RENDER_RASTER_RASTER_H
#define JUI_RENDER_RASTER_RASTER_H

#include "render/render.h"

enum raster_constants { raster_pixel_bytes = 4, raster_strip_rows = 4, raster_width_limit = 3840 };

struct raster_rows {
    uint8_t *pixels;
    uint32_t width;
    uint32_t first;
    uint32_t count;
};

void raster_rows(const struct render_list *list, const struct render_atlas *atlas, struct raster_rows *rows);
void raster_over(const struct render_list *list, const struct render_atlas *atlas, struct raster_rows *rows);
__attribute__((warn_unused_result)) uint64_t raster_frame_digest(const struct render_list *list, const struct render_atlas *atlas);

#endif
