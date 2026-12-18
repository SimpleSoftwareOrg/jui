#include "internal.h"
#include "render/scenes/scenes.h"

enum demo_constants { demo_gap = 24, demo_marker = 48, demo_subpixels = 64 };

static const struct render_colour page_colour = {240, 242, 245, 255};
static const struct render_colour marker_idle = {140, 140, 140, 160};
static const struct render_colour marker_pressed = {22, 119, 255, 200};

static struct render_instance scratch_storage[scenes_instance_capacity];

struct demo_cursor {
    uint32_t across;
    uint32_t down;
    uint32_t row_height;
};

static void shift_instance(struct render_instance *instance, float across, float down) {
    instance->rect[render_left] += across;
    instance->rect[render_top] += down;
    instance->clip[render_left] += across;
    instance->clip[render_top] += down;
    instance->clip[render_right] += across;
    instance->clip[render_bottom] += down;
    if (instance->params[render_param_kind] == (float)render_kind_shadow) {
        instance->extra[render_left] += across;
        instance->extra[render_top] += down;
    }
}

static void place_scene(struct render_list *list, uint32_t name, const struct demo_cursor *cursor) {
    struct render_surface surface = scenes_surface(name);
    struct render_list scratch;
    render_list_reset(&scratch, scratch_storage, scenes_instance_capacity, &surface);
    if (!scenes_build(name, &scratch)) {
        return;
    }
    uint32_t copied = 0;
    for (; copied < scratch.count && list->count < list->capacity; copied++) {
        struct render_instance instance = scratch.items[copied];
        shift_instance(&instance, (float)cursor->across, (float)cursor->down);
        list->items[list->count] = instance;
        list->count++;
    }
    list->refused += scratch.count - copied;
}

static bool advance(struct demo_cursor *cursor, struct render_surface size, uint32_t width) {
    if (cursor->across > demo_gap && cursor->across + size.width + demo_gap > width) {
        cursor->across = demo_gap;
        cursor->down += cursor->row_height + demo_gap;
        cursor->row_height = 0;
    }
    return cursor->across + size.width <= width;
}

static void page(struct render_list *list) {
    struct render_area whole = {0, 0, (int32_t)list->surface.width * demo_subpixels, (int32_t)list->surface.height * demo_subpixels};
    struct render_box_style style = {{0, 0, 0, 0}, 0, page_colour, page_colour};
    (void)render_list_box(list, &whole, &style);
}

static void marker(struct render_list *list, const struct android_touch *touch) {
    int32_t left = (int32_t)(touch->across * (float)demo_subpixels) - demo_marker * demo_subpixels / 2;
    int32_t top = (int32_t)(touch->down * (float)demo_subpixels) - demo_marker * demo_subpixels / 2;
    struct render_area area = {left, top, demo_marker * demo_subpixels, demo_marker * demo_subpixels};
    struct render_colour colour = touch->pressed ? marker_pressed : marker_idle;
    int32_t radius = demo_marker * demo_subpixels / 2;
    struct render_box_style style = {{radius, radius, radius, radius}, 0, colour, colour};
    (void)render_list_box(list, &area, &style);
}

void demo_build(struct render_list *list, const struct android_touch *touch) {
    page(list);
    struct demo_cursor cursor = {demo_gap, demo_gap, 0};
    for (uint32_t name = 0; name < scenes_count; name++) {
        struct render_surface size = scenes_surface(name);
        if (advance(&cursor, size, list->surface.width) && cursor.down + size.height <= list->surface.height) {
            place_scene(list, name, &cursor);
            cursor.across += size.width + demo_gap;
            cursor.row_height = size.height > cursor.row_height ? size.height : cursor.row_height;
        }
    }
    if (touch->seen) {
        marker(list, touch);
    }
}

const struct render_atlas *demo_atlas(void) {
    return scenes_atlas();
}
