#ifndef JUI_RENDER_SCENES_SCENES_H
#define JUI_RENDER_SCENES_SCENES_H

#include "render/render.h"

enum scenes_name {
    scenes_button_primary,
    scenes_button_default,
    scenes_card,
    scenes_divider,
    scenes_text_field,
    scenes_check_box,
    scenes_row_column,
    scenes_list_clipped,
    scenes_corners,
    scenes_shadows,
    scenes_field_glyphs,
    scenes_fractional,
    scenes_images,
    scenes_strokes,
    scenes_fills,
    scenes_arcs,
    scenes_overlay,
    scenes_see_through,
    scenes_count
};

enum scenes_limits { scenes_instance_capacity = 256, scenes_atlas_size = 64 };

__attribute__((warn_unused_result)) const char *scenes_title(uint32_t name);
__attribute__((warn_unused_result)) struct render_surface scenes_surface(uint32_t name);
__attribute__((warn_unused_result)) bool scenes_build(uint32_t name, struct render_list *list);
__attribute__((warn_unused_result)) const struct render_atlas *scenes_atlas(void);

#endif
