#include <string.h>

#include "core/draw/draw.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_picture,
    picture_catalog = 1,
    picture_hash = 0x2468ace,
    picture_width = 120,
    picture_height = 80,
    atlas_side = 512,
    instance_cap = 256,
    half_shift = 16,
    half_mask = 65535
};

static JuiEngine engine;
static JuiDrawing drawing;
static struct text_atlas atlas;
static struct render_instance storage[instance_cap];

static SdkSize picture_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(picture_width, picture_height) : 0;
}

static void picture_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_image(node, sdk_model(0), point, size);
}

static const SdkComponent picture_components[] = {{0, picture_measure, picture_paint, 0}};
static const char *const picture_texts[] = {"/image"};
static const SdkPackage pictures = {.abi_hash = sdk_abi_hash, .catalog_hash = picture_hash, .component_count = 1,
                                    .components = picture_components, .text_count = 1, .texts = picture_texts};

static void screen(void) {
    static const uint32_t root[] = {slot_picture};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, picture_catalog, "https://example.org/pictures.json", picture_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_picture, picture_catalog, 0);
    kit_data_text(&engine, "/image", "photo.png");
    jui_engine_register(&engine, &pictures);
    text_atlas_reset(&atlas, NULL, atlas_side);
    jui_draw_open(&drawing, &atlas);
}

static uint32_t image_instances(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < drawing.list.count; i++) {
        count += storage[i].params[render_param_kind] == (float)render_kind_image ? 1 : 0;
    }
    return count;
}

static void paint(void) {
    jui_engine_frame(&engine);
    jui_draw_frame(&drawing, &engine, storage, instance_cap);
}

static void an_image_is_asked_for_once_at_its_drawn_size(ctest_t *test) {
    screen();
    paint();
    JuiImageRequest request;
    CHECK(test, jui_draw_image_request(&drawing, &engine, &request));
    CHECK(test, kit_text_is(request.url, "photo.png"));
    SdkSize drawn = engine.frame.size[kit_node_of(&engine, slot_picture)];
    CHECK_EQ_U64(test, request.size, sdk_width(drawn) | sdk_height(drawn) << half_shift);
    CHECK_EQ_U64(test, sdk_height(drawn), picture_height);
    CHECK(test, (request.origin >> half_shift) >= atlas_side - atlas_side / jui_draw_image_band_share);
    CHECK(test, !jui_draw_image_request(&drawing, &engine, &request));
    CHECK_EQ_U64(test, image_instances(), 0);
    paint();
    CHECK(test, !jui_draw_image_request(&drawing, &engine, &request));
}

static void a_loaded_image_replaces_its_placeholder(ctest_t *test) {
    screen();
    paint();
    JuiImageRequest request;
    CHECK(test, jui_draw_image_request(&drawing, &engine, &request));
    CHECK(test, !jui_draw_image_ready(&drawing, request.origin + 1, request.size, 1));
    CHECK(test, jui_draw_image_ready(&drawing, request.origin, request.size, 1));
    paint();
    CHECK_EQ_U64(test, image_instances(), 1);
    CHECK(test, !jui_draw_image_ready(&drawing, request.origin, request.size, 1));
}

static void a_failed_image_keeps_its_placeholder(ctest_t *test) {
    screen();
    paint();
    JuiImageRequest request;
    CHECK(test, jui_draw_image_request(&drawing, &engine, &request));
    CHECK(test, jui_draw_image_ready(&drawing, request.origin, request.size, 0));
    paint();
    CHECK_EQ_U64(test, image_instances(), 0);
    CHECK(test, !jui_draw_image_request(&drawing, &engine, &request));
}

static void a_new_url_is_a_new_image(ctest_t *test) {
    screen();
    paint();
    JuiImageRequest request;
    CHECK(test, jui_draw_image_request(&drawing, &engine, &request));
    CHECK(test, !jui_draw_image_request(&drawing, &engine, &request));
    kit_data_text(&engine, "/image", "other.png");
    paint();
    CHECK(test, jui_draw_image_request(&drawing, &engine, &request));
    CHECK(test, kit_text_is(request.url, "other.png"));
}

CTEST_SUITE("images",
            { "an_image_is_asked_for_once_at_its_drawn_size", an_image_is_asked_for_once_at_its_drawn_size },
            { "a_loaded_image_replaces_its_placeholder", a_loaded_image_replaces_its_placeholder },
            { "a_failed_image_keeps_its_placeholder", a_failed_image_keeps_its_placeholder },
            { "a_new_url_is_a_new_image", a_new_url_is_a_new_image })
