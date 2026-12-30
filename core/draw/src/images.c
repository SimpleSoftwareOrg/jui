#include "core/draw/draw.h"

#include <string.h>

enum {
    state_free,
    state_wanted,
    state_asked,
    state_ready,
    state_failed,
    half_shift = 16,
    half_mask = 65535,
    side_most = 4096,
    fnv_prime = 16777619u,
    byte_bits = 8,
    byte_mask = 255
};

void draw_images_open(JuiDrawing *drawing) {
    memset(&drawing->images, 0, sizeof drawing->images);
}

static void let_go(JuiPicture *picture) {
    picture->gone = picture->number;
    picture->state = state_free;
}

void jui_draw_images_lost(JuiDrawing *drawing) {
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        if (drawing->images.pictures[i].state != state_free) {
            let_go(&drawing->images.pictures[i]);
        }
    }
}

static uint32_t mix(uint32_t hash, uint32_t byte) {
    return (hash ^ (byte & byte_mask)) * fnv_prime;
}

static uint32_t key_of(JuiBytes url, uint32_t size, uint32_t fit) {
    uint32_t hash = mix(jui_bytes_hash(url), fit);
    for (uint32_t shift = 0; shift < sizeof size * byte_bits; shift += byte_bits) {
        hash = mix(hash, size >> shift);
    }
    return hash;
}

static uint32_t size_of(const JuiDraw *draw, int32_t scale) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, scale);
    uint32_t width = (uint32_t)area.width / render_subpixels;
    uint32_t height = (uint32_t)area.height / render_subpixels;
    uint32_t longer = width > height ? width : height;
    if (longer > side_most) {
        width = width * side_most / longer;
        height = height * side_most / longer;
    }
    return width > 0 && height > 0 ? width | height << half_shift : 0;
}

static uint64_t texels_of(uint32_t size) {
    return (uint64_t)(size & half_mask) * (size >> half_shift);
}

static uint64_t texels_held(const JuiImages *images) {
    uint64_t held = 0;
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        const JuiPicture *picture = &images->pictures[i];
        held += picture->state != state_free && picture->state != state_failed ? texels_of(picture->size) : 0;
    }
    return held;
}

__attribute__((noinline)) static JuiPicture *known(JuiImages *images, uint32_t key) {
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        if (images->pictures[i].state != state_free && images->pictures[i].key == key) {
            return &images->pictures[i];
        }
    }
    return NULL;
}

static JuiPicture *longest_away(JuiImages *images) {
    JuiPicture *found = NULL;
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        JuiPicture *picture = &images->pictures[i];
        bool away = picture->state != state_free && picture->seen != images->frame;
        found = away && (found == NULL || picture->seen < found->seen) ? picture : found;
    }
    return found;
}

static JuiPicture *free_place(JuiImages *images) {
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        if (images->pictures[i].state == state_free) {
            return &images->pictures[i];
        }
    }
    return NULL;
}

static JuiPicture *place_for(JuiImages *images, uint64_t room) {
    JuiPicture *place = free_place(images);
    while (place == NULL || texels_held(images) > room) {
        JuiPicture *away = longest_away(images);
        if (away == NULL) {
            return NULL;
        }
        let_go(away);
        place = away;
    }
    return place;
}

static uint64_t room_beside(const struct render_surface *surface, uint32_t size) {
    uint64_t room = (uint64_t)surface->width * surface->height * jui_draw_picture_windows;
    uint64_t most = room > jui_draw_picture_texels ? room : jui_draw_picture_texels;
    return texels_of(size) < most ? most - texels_of(size) : 0;
}

static JuiPicture *admit(JuiImages *images, uint32_t key, uint32_t size, const struct render_surface *surface) {
    JuiPicture *place = place_for(images, room_beside(surface, size));
    if (place != NULL) {
        images->numbered = images->numbered % jui_draw_picture_numbers + 1;
        place->key = key;
        place->number = images->numbered;
        place->size = size;
        place->state = state_wanted;
    }
    return place;
}

static uint32_t key_at(const JuiEngine *engine, const JuiDraw *draw, int32_t scale) {
    JuiBytes url = draw->kind == jui_draw_image ? jui_engine_draw_text(engine, draw) : (JuiBytes){NULL, 0};
    uint32_t size = url.length > 0 ? size_of(draw, scale) : 0;
    return size > 0 ? key_of(url, size, draw->style) : 0;
}

static void leave(JuiImages *images, uint32_t draw) {
    images->left = images->left < draw ? images->left : draw;
}

static void note(JuiDrawing *drawing, const JuiEngine *engine, uint32_t index, int32_t scale) {
    uint32_t key = key_at(engine, &engine->frame.draws[index], scale);
    if (key == 0) {
        return;
    }
    if (drawing->picture_count == jui_draw_picture_cap) {
        leave(&drawing->images, index);
        return;
    }
    JuiPicture *picture = known(&drawing->images, key);
    if (picture != NULL) {
        picture->seen = drawing->images.frame;
    }
    drawing->pictures[drawing->picture_count] = (struct paint_image){index, key};
    drawing->picture_count++;
}

static void settle(JuiDrawing *drawing, const JuiEngine *engine, struct paint_image *image, int32_t scale) {
    JuiImages *images = &drawing->images;
    struct render_surface surface = jui_draw_surface(engine, 1);
    JuiPicture *picture = known(images, image->picture);
    if (picture == NULL) {
        picture = admit(images, image->picture, size_of(&engine->frame.draws[image->draw], scale), &surface);
    }
    image->picture = 0;
    if (picture == NULL) {
        leave(images, image->draw);
        return;
    }
    images->shown++;
    picture->seen = images->frame;
    picture->draw = image->draw;
    image->picture = picture->state == state_ready ? picture->number : 0;
}

static void begin(JuiImages *images) {
    images->frame++;
    images->shown = 0;
    images->left = jui_row_none;
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        images->pictures[i].state = images->pictures[i].state == state_wanted ? state_free : images->pictures[i].state;
    }
}

static void look_ahead(JuiImages *images, const JuiEngine *engine, uint32_t index, int32_t scale) {
    const JuiDraw *draw = &engine->frame.draws[index];
    struct render_surface surface = jui_draw_surface(engine, 1);
    uint32_t key = key_at(engine, draw, scale);
    if (key == 0 || known(images, key) != NULL || texels_held(images) > room_beside(&surface, size_of(draw, scale))) {
        return;
    }
    JuiPicture *picture = admit(images, key, size_of(draw, scale), &surface);
    if (picture != NULL) {
        picture->seen = images->frame - 1;
        picture->draw = index;
    }
}

void draw_images_resolve(JuiDrawing *drawing, const JuiEngine *engine, int32_t scale) {
    const JuiFrame *frame = &engine->frame;
    struct render_surface surface = jui_draw_surface(engine, 1);
    uint32_t count = frame->draw_count < jui_draw_cap ? frame->draw_count : jui_draw_cap;
    drawing->picture_count = 0;
    begin(&drawing->images);
    for (uint32_t i = 0; i < count; i++) {
        if (frame->draws[i].kind == jui_draw_image && paint_in_view(frame, &frame->draws[i], &surface, scale)) {
            note(drawing, engine, i, scale);
        }
    }
    for (uint32_t i = 0; i < drawing->picture_count; i++) {
        settle(drawing, engine, &drawing->pictures[i], scale);
    }
    for (uint32_t i = 0; i < count && free_place(&drawing->images) != NULL; i++) {
        look_ahead(&drawing->images, engine, i, scale);
    }
}

static bool forgotten(JuiPicture *picture, JuiImageRequest *request) {
    *request = (JuiImageRequest){{NULL, 0}, picture->gone, 0, 0, 0};
    picture->gone = 0;
    return request->picture != 0;
}

static void ask(const JuiEngine *engine, JuiPicture *picture, JuiImageRequest *request) {
    const JuiDraw *draw = &engine->frame.draws[picture->draw];
    *request = (JuiImageRequest){jui_engine_draw_text(engine, draw), picture->number, picture->size, draw->style, sdk_width(draw->size)};
    picture->state = state_asked;
}

bool jui_draw_image_request(JuiDrawing *drawing, const JuiEngine *engine, JuiImageRequest *request) {
    JuiPicture *next = NULL;
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        JuiPicture *picture = &drawing->images.pictures[i];
        if (forgotten(picture, request)) {
            return true;
        }
        next = picture->state == state_wanted && (next == NULL || picture->number < next->number) ? picture : next;
    }
    if (next != NULL) {
        ask(engine, next, request);
    }
    return next != NULL;
}

static bool told(JuiPicture *picture, uint32_t loaded) {
    if (picture->state == state_asked) {
        picture->state = loaded == jui_draw_image_loaded ? state_ready : state_failed;
        return true;
    }
    if (picture->state != state_failed || loaded != jui_draw_image_again) {
        return false;
    }
    let_go(picture);
    return true;
}

__attribute__((minsize)) bool jui_draw_image_ready(JuiDrawing *drawing, uint32_t number, uint32_t loaded) {
    for (uint32_t i = 0; i < jui_draw_picture_cap; i++) {
        if (drawing->images.pictures[i].number == number) {
            return told(&drawing->images.pictures[i], loaded);
        }
    }
    return false;
}
