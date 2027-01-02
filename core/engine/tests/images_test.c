#include <string.h>

#include "core/draw/draw.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_picture,
    picture_catalog = 1,
    picture_hash = 0x2468ace,
    picture_width = 366,
    picture_height = 240,
    atlas_side = 512,
    instance_cap = 256,
    half_shift = 16,
    url_count = 4,
    page_width = 400,
    page_height = 300,
    window_side = 1000,
    phone_scale = 2,
    large_scale = 3,
    wall_count = jui_draw_picture_cap + 6,
    wall_side = 40
};

static JuiEngine engine;
static JuiDrawing drawing;
static struct text_atlas atlas;
static struct render_instance storage[instance_cap];
static SdkSize picture_size;
static uint32_t picture_top;
static uint32_t first_top;
static uint32_t picture_count;
static JuiImageRequest request;

static SdkSize picture_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? picture_size : 0;
}

static void wall_paint(SdkNode node) {
    for (uint32_t i = 0; i < wall_count; i++) {
        sdk_image(node, sdk_model(0), sdk_point(i % 10 * wall_side, i / 10 * wall_side), sdk_size(wall_side, 1 + i));
    }
}

static void picture_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (picture_count == wall_count) {
        wall_paint(node);
        return;
    }
    for (uint32_t i = 0; i < picture_count; i++) {
        sdk_image(node, sdk_model(i), sdk_point(sdk_left(point), sdk_top(point) + picture_top + (i == 0 ? first_top : 0)), size);
    }
}

static const SdkComponent picture_components[] = {{0, picture_measure, picture_paint, 0, 0}};
static const char *const picture_texts[url_count] = {"/first", "/second", "/third", "/fourth"};
static const char *const picture_urls[url_count] = {"first.png", "second.png", "third.png", "fourth.png"};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = picture_hash, .component_count = 1,
                                   .components = picture_components, .text_count = url_count, .texts = picture_texts};

static void viewport(uint32_t width, uint32_t height, uint32_t scale) {
    kit_viewport(&engine, width, height);
    engine.scale = scale * jui_scale_unit;
}

static void screen(void) {
    static const uint32_t root[] = {slot_picture};
    picture_size = sdk_size(picture_width, picture_height);
    picture_top = 0;
    first_top = 0;
    picture_count = 1;
    jui_engine_init(&engine);
    kit_create(&engine);
    viewport(page_width, page_height, phone_scale);
    kit_catalog(&engine, picture_catalog, "https://example.org/pictures.json", picture_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_picture, picture_catalog, 0);
    for (uint32_t i = 0; i < url_count; i++) {
        kit_data_text(&engine, picture_texts[i], picture_urls[i]);
    }
    (void)jui_engine_register(&engine, &package);
    (void)text_atlas_reset(&atlas, NULL, atlas_side);
    jui_draw_open(&drawing, &atlas);
}

static void large_screen(void) {
    screen();
    viewport(window_side, window_side, large_scale);
    picture_size = sdk_size(window_side, window_side);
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
    (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
}

static bool asked(void) {
    return jui_draw_image_request(&drawing, &engine, &request);
}

static bool load(uint32_t which) {
    return asked() && kit_text_is(request.url, picture_urls[which]) && jui_draw_image_ready(&drawing, request.picture, 1);
}

static void a_picture_is_asked_for_once_at_its_drawn_size(ctest_t *test) {
    screen();
    paint();
    CHECK(test, asked());
    CHECK(test, kit_text_is(request.url, "first.png"));
    CHECK_EQ_U64(test, request.size, page_width * phone_scale | (picture_height * phone_scale) << half_shift);
    CHECK(test, !asked());
    CHECK_EQ_U64(test, image_instances(), 0);
    paint();
    CHECK(test, !asked());
}

static void a_loaded_picture_replaces_its_placeholder(ctest_t *test) {
    screen();
    paint();
    CHECK(test, asked());
    CHECK(test, !jui_draw_image_ready(&drawing, request.picture + 1, 1));
    CHECK(test, jui_draw_image_ready(&drawing, request.picture, 1));
    paint();
    CHECK_EQ_U64(test, image_instances(), 1);
    CHECK(test, storage[0].params[render_param_picture] == (float)request.picture);
    CHECK(test, !jui_draw_image_ready(&drawing, request.picture, 1));
}

static void a_failed_picture_keeps_its_placeholder(ctest_t *test) {
    screen();
    paint();
    CHECK(test, asked());
    CHECK(test, jui_draw_image_ready(&drawing, request.picture, 0));
    paint();
    CHECK_EQ_U64(test, image_instances(), 0);
    CHECK(test, !asked());
}

static void a_failed_picture_is_asked_for_again_when_the_person_comes_back(ctest_t *test) {
    screen();
    paint();
    CHECK(test, asked());
    uint32_t first = request.picture;
    CHECK(test, jui_draw_image_ready(&drawing, first, jui_draw_image_failed));
    CHECK(test, jui_draw_image_ready(&drawing, first, jui_draw_image_again));
    CHECK(test, !jui_draw_image_ready(&drawing, first, jui_draw_image_again));
    paint();
    CHECK(test, asked() && request.picture == first && request.url.length == 0);
    CHECK(test, load(0));
    CHECK(test, !jui_draw_image_ready(&drawing, request.picture, jui_draw_image_again));
    paint();
    CHECK_EQ_U64(test, image_instances(), 1);
}

static uint32_t loaded_then_lost(void) {
    screen();
    paint();
    uint32_t number = load(0) ? request.picture : 0;
    paint();
    jui_draw_images_lost(&drawing);
    paint();
    return number;
}

static void a_lost_device_brings_every_picture_anew(ctest_t *test) {
    uint32_t first = loaded_then_lost();
    CHECK_EQ_U64(test, image_instances(), 0);
    CHECK(test, asked());
    CHECK_EQ_U64(test, request.picture, first);
    CHECK_EQ_U64(test, request.url.length, 0);
    CHECK(test, !jui_draw_image_ready(&drawing, first, 1));
    CHECK(test, load(0));
    CHECK(test, request.picture != first);
    CHECK(test, !asked());
    paint();
    CHECK_EQ_U64(test, image_instances(), 1);
}

static void a_new_url_is_a_new_picture(ctest_t *test) {
    screen();
    paint();
    CHECK(test, load(0));
    uint32_t first = request.picture;
    kit_data_text(&engine, "/first", "other.png");
    paint();
    CHECK(test, asked());
    CHECK(test, kit_text_is(request.url, "other.png"));
    CHECK(test, request.picture != first);
    CHECK(test, !asked());
}

static void a_picture_out_of_view_is_asked_for_after_those_in_view(ctest_t *test) {
    screen();
    picture_count = 2;
    first_top = page_height;
    paint();
    CHECK(test, load(1) && load(0));
    CHECK(test, !asked());
    paint();
    CHECK_EQ_U64(test, image_instances(), 1);
    first_top = 0;
    paint();
    CHECK(test, !asked());
    CHECK_EQ_U64(test, image_instances(), 2);
}

static void a_picture_out_of_view_waits_when_there_is_no_room(ctest_t *test) {
    large_screen();
    picture_count = url_count;
    first_top = window_side;
    paint();
    CHECK(test, load(1) && load(2) && load(3));
    CHECK(test, !asked());
    paint();
    CHECK(test, !asked());
    CHECK_EQ_U64(test, image_instances(), url_count - 1);
}

static void the_picture_longest_out_of_view_makes_room(ctest_t *test) {
    large_screen();
    uint32_t numbers[url_count];
    for (uint32_t i = 0; i < url_count; i++) {
        kit_data_text(&engine, "/first", picture_urls[i]);
        paint();
        if (i == url_count - 1) {
            CHECK(test, asked());
            CHECK_EQ_U64(test, request.url.length, 0);
            CHECK_EQ_U64(test, request.picture, numbers[0]);
        }
        CHECK(test, load(i));
        numbers[i] = request.picture;
    }
    kit_data_text(&engine, "/first", picture_urls[1]);
    paint();
    CHECK(test, !asked());
    CHECK_EQ_U64(test, image_instances(), 1);
}

static void a_picture_in_view_never_makes_room(ctest_t *test) {
    large_screen();
    picture_count = url_count;
    paint();
    CHECK(test, load(0) && load(1) && load(2));
    CHECK(test, !asked());
    paint();
    CHECK(test, !asked());
    CHECK_EQ_U64(test, image_instances(), url_count - 1);
    picture_top = window_side;
    paint();
    CHECK(test, !asked());
    kit_data_text(&engine, "/first", picture_urls[3]);
    picture_top = 0;
    picture_count = 1;
    paint();
    CHECK(test, asked());
    CHECK_EQ_U64(test, request.url.length, 0);
    CHECK(test, load(3));
}

static uint32_t load_all(void) {
    uint32_t count = 0;
    while (asked()) {
        count += jui_draw_image_ready(&drawing, request.picture, 1) ? 1 : 0;
    }
    return count;
}

static void a_wall_with_more_pictures_than_places_stands_still(ctest_t *test) {
    screen();
    viewport(window_side, window_side, 1);
    picture_count = wall_count;
    paint();
    CHECK_EQ_U64(test, load_all(), jui_draw_picture_cap);
    paint();
    uint64_t first = render_list_digest(&drawing.list);
    CHECK_EQ_U64(test, image_instances(), jui_draw_picture_cap);
    for (uint32_t frame = 0; frame < url_count; frame++) {
        paint();
        CHECK(test, !asked());
        CHECK_EQ_U64(test, render_list_digest(&drawing.list), first);
    }
}

static bool told(JuiBytes bytes, uint32_t from, const char *words) {
    uint32_t length = (uint32_t)strlen(words);
    for (uint32_t i = from; i + length <= bytes.length; i++) {
        if (memcmp(bytes.bytes + i, words, length) == 0) {
            return true;
        }
    }
    return false;
}

static void the_agent_is_told_once_how_many_pictures_have_room(ctest_t *test) {
    screen();
    viewport(window_side, window_side, 1);
    paint();
    CHECK_EQ_U64(test, drawing.images.left, jui_row_none);
    picture_count = wall_count;
    paint();
    CHECK_EQ_U64(test, drawing.images.shown, jui_draw_picture_cap);
    CHECK_EQ_U64(test, drawing.images.left, jui_draw_picture_cap);
    uint32_t before = jui_engine_outbox(&engine).length;
    jui_engine_pictures_left(&engine, drawing.images.left, drawing.images.shown);
    JuiBytes outbox = jui_engine_outbox(&engine);
    CHECK(test, told(outbox, before, "At most 64 pictures in a frame; the rest is left out"));
    paint();
    jui_engine_pictures_left(&engine, drawing.images.left, drawing.images.shown);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, outbox.length);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

CTEST_SUITE("images",
            { "a_picture_is_asked_for_once_at_its_drawn_size", a_picture_is_asked_for_once_at_its_drawn_size },
            { "a_loaded_picture_replaces_its_placeholder", a_loaded_picture_replaces_its_placeholder },
            { "a_failed_picture_keeps_its_placeholder", a_failed_picture_keeps_its_placeholder },
            { "a_failed_picture_is_asked_for_again_when_the_person_comes_back",
              a_failed_picture_is_asked_for_again_when_the_person_comes_back },
            { "a_lost_device_brings_every_picture_anew", a_lost_device_brings_every_picture_anew },
            { "a_new_url_is_a_new_picture", a_new_url_is_a_new_picture },
            { "a_picture_out_of_view_is_asked_for_after_those_in_view", a_picture_out_of_view_is_asked_for_after_those_in_view },
            { "a_picture_out_of_view_waits_when_there_is_no_room", a_picture_out_of_view_waits_when_there_is_no_room },
            { "the_picture_longest_out_of_view_makes_room", the_picture_longest_out_of_view_makes_room },
            { "a_picture_in_view_never_makes_room", a_picture_in_view_never_makes_room },
            { "a_wall_with_more_pictures_than_places_stands_still", a_wall_with_more_pictures_than_places_stands_still },
            { "the_agent_is_told_once_how_many_pictures_have_room", the_agent_is_told_once_how_many_pictures_have_room })
