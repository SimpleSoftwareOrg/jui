#include "render/paint/src/internal.h"

#include "core/frame/motion.h"
#include "core/host/host.h"

static struct render_colour feedback_colour(uint32_t style) {
    struct render_colour colour = paint_colour((style >> jui_feedback_ink_shift) & jui_feedback_byte);
    uint32_t alpha = (style >> jui_feedback_alpha_shift) & jui_feedback_byte;
    colour.alpha = paint_rgba(colour.alpha * alpha / jui_feedback_byte).alpha;
    return colour;
}

static struct render_box_style ripple_style(uint32_t style, int32_t round, int32_t corner, struct render_colour colour) {
    uint32_t owned = (style >> jui_feedback_corner_shift) & jui_feedback_corner_mask;
    struct render_box_style box = {{round, round, round, round}, 0, colour, paint_rgba(0)};
    for (uint32_t index = 0; index < render_corner_count; index++) {
        box.radii[index] = (owned >> index & 1u) != 0 ? corner : round;
    }
    return box;
}

void paint_feedback(struct paint_target *target, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    struct render_colour colour = feedback_colour(draw->style);
    int32_t shape = paint_scaled(draw->style >> jui_feedback_shape_shift, target->scale);
    int32_t corner = paint_scaled(jui_host_token(sdk_token_radius), target->scale);
    struct render_box_style style = ripple_style(draw->style, shape, corner, colour);
    if ((draw->style & jui_feedback_effect_mask) == jui_effect_wave) {
        style = (struct render_box_style){{corner + shape, corner + shape, corner + shape, corner + shape}, shape, paint_rgba(0), colour};
    }
    render_list_box(target->canvas.list, &area, &style);
}
