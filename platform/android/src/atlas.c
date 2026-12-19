#include "internal.h"

static uint8_t texels[(size_t)android_atlas_side * android_atlas_side * text_atlas_texel_bytes];

struct atlas_state {
    struct text_atlas atlas;
    struct render_atlas view;
    bool opened;
};

static struct atlas_state shared;

struct text_atlas *android_atlas(void) {
    if (!shared.opened) {
        shared.opened = text_atlas_reset(&shared.atlas, texels, android_atlas_side);
        shared.view = text_atlas_view(&shared.atlas);
    }
    return &shared.atlas;
}

bool android_atlas_renew(void) {
    shared.opened = false;
    return android_atlas_open();
}

bool android_atlas_open(void) {
    (void)android_atlas();
    return shared.opened;
}

const struct render_atlas *android_atlas_view(void) {
    (void)android_atlas();
    return &shared.view;
}
