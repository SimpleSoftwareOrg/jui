#include "ctest/ctest.h"
#include "render/raster/raster.h"
#include "render/scenes/scenes.h"

static struct render_instance storage[scenes_instance_capacity];

struct scene_golden {
    uint32_t name;
    uint32_t count;
    uint64_t list;
    uint64_t frame;
};

static const struct scene_golden goldens[scenes_count] = {
    {scenes_button_primary, 3, 0x8fdc7effca2dd0e1u, 0x5a0850829191aab5u},
    {scenes_button_default, 2, 0x0671edc7e7fa8b2au, 0x03d19f69d24c7875u},
    {scenes_card, 4, 0x2f113ba89b0240bbu, 0x57df28781cd9894du},
    {scenes_divider, 3, 0x932bcb1cb3c4ff56u, 0x0a21657c7f43dd85u},
    {scenes_text_field, 4, 0x95d106f8f4fcabd7u, 0xd23e7e02a83d2535u},
    {scenes_check_box, 4, 0xd8090d6d53fb5639u, 0xd70eb12cac24f0b5u},
    {scenes_row_column, 7, 0x6ad775eb0ec1f417u, 0xe45195d584ec4055u},
    {scenes_list_clipped, 8, 0x576a3bfd207e2dc0u, 0x03a7ca5946842f55u},
    {scenes_corners, 3, 0xd6338a617b76c12bu, 0x5bbc387fcc26be55u},
    {scenes_shadows, 5, 0x75773b02e3b94c1au, 0xf05af806c35b82f5u},
    {scenes_field_glyphs, 3, 0x14f9c9c3fa045c81u, 0x8bb521badc50c255u},
    {scenes_fractional, 2, 0xcf9b146da55607cdu, 0xc6a03322577ef807u},
    {scenes_images, 4, 0x62d5ef0246157ee2u, 0x042f2a127ac53b2du},
    {scenes_strokes, 16, 0xdb4b3f7e7551db11u, 0xe0f652b65cea89e8u},
    {scenes_fills, 36, 0x5ed5d420b2c67a3eu, 0xc0cca5bea807cc4eu},
    {scenes_arcs, 9, 0xdc7c67a8ab52af69u, 0x2f0919fae489894cu},
    {scenes_overlay, 15, 0x2d2157e498430f00u, 0xdba8ad3e643854dcu},
    {scenes_see_through, 5, 0x0db8ca047a0af3d4u, 0xefb466eb07c6653du},
};

static void every_scene_matches_its_golden(ctest_t *test) {
    for (uint32_t index = 0; index < scenes_count; index++) {
        const struct scene_golden *golden = &goldens[index];
        struct render_surface surface = scenes_surface(golden->name);
        struct render_list list;
        render_list_reset(&list, storage, scenes_instance_capacity, &surface);
        CHECK(test, scenes_build(golden->name, &list));
        CHECK_EQ_U64(test, list.count, golden->count);
        CHECK_EQ_U64(test, render_list_digest(&list), golden->list);
        CHECK_EQ_U64(test, raster_frame_digest(&list, scenes_atlas()), golden->frame);
    }
}

static void unknown_scene_is_refused(ctest_t *test) {
    struct render_surface surface = scenes_surface(scenes_count);
    struct render_list list;
    render_list_reset(&list, storage, scenes_instance_capacity, &surface);
    CHECK(test, !scenes_build(scenes_count, &list));
    CHECK_EQ_U64(test, surface.width, 0);
    CHECK_EQ_STR(test, scenes_title(scenes_count), "");
    CHECK_EQ_STR(test, scenes_title(scenes_card), "card");
}

CTEST_SUITE("render_scenes",
            { "every_scene_matches_its_golden", every_scene_matches_its_golden },
            { "unknown_scene_is_refused", unknown_scene_is_refused })
