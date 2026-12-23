#include "render/paint/src/internal.h"

static const struct paint_image *picture_of(const struct paint_images *images, uint32_t index) {
    for (uint32_t i = 0; i < images->count; i++) {
        if (images->entries[i].draw == index) {
            return &images->entries[i];
        }
    }
    return NULL;
}

void paint_picture(struct paint_target *target, const JuiDraw *draw, uint32_t index) {
    static const uint8_t opaque = 255;
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    const struct paint_image *image = picture_of(&target->images, index);
    if (image != NULL && image->picture != 0) {
        const struct render_surface *surface = &target->canvas.list->surface;
        struct render_area whole = {0, 0, (int32_t)surface->atlas_width, (int32_t)surface->atlas_height};
        struct render_image_style style = {image->picture, whole, {0, 0, 0, 0}, opaque};
        render_list_image(target->canvas.list, &area, &style);
        return;
    }
    struct render_box_style style = paint_box_style(sdk_box_placeholder, target->scale);
    render_list_box(target->canvas.list, &area, &style);
}

void paint_scrim(struct paint_target *target) {
    render_list_scrim(target->canvas.list, paint_colour(sdk_token_color_mask));
}
