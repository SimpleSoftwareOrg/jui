#include <string.h>

#include "core/draw/draw.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum {
    side = 400,
    step = 7,
    popup_every = 5,
    layer_every = 11,
    clip_every = 3,
    whole_cap = 2048,
    batch_cap = 16,
    odd_cap = 13,
    text_batch_cap = 48,
    small_page = 40,
    large_page = 500,
    work_limit = 3,
    atlas_side = 512,
    page_width = 160,
    line_height = 20,
    long_lines = 40,
    long_text = 700,
    short_text = 20,
    short_texts = 4,
    line_letters = 3,
    word_letters = 3,
    narrow = 60,
    wide = 90,
    fewest_lines = 60,
    most_lines = 200
};

static JuiEngine engine;
static struct text_atlas atlas;
static uint8_t texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static JuiDrawing drawing;
static JuiDrawing halfway;
static struct render_instance whole[whole_cap];
static struct render_instance storage[text_batch_cap];

static JuiDraw draw_at(uint32_t index) {
    uint32_t box = index % popup_every == 0 ? sdk_box_popup : sdk_box_button;
    uint32_t clip = index % clip_every == 0 ? 1 : 0;
    clip = index % layer_every == 0 ? jui_clip_layer : clip;
    SdkPoint point = sdk_point(index * step % side, index * step / side * step);
    return (JuiDraw){jui_draw_rect, point, sdk_size(step + index % step, step), box, 0, 0, clip, 1};
}

static void page(uint32_t draws) {
    memset(&engine, 0, sizeof engine);
    engine.viewport = sdk_size(side, side);
    JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < draws; i++) {
        frame->draws[i] = draw_at(i);
    }
    frame->draw_count = draws;
    frame->clips[0] = (JuiRect){sdk_point(step, step), sdk_size(side / 2, side / 2)};
    frame->clip_count = 1;
    frame->parent[0] = sdk_node_none;
    frame->parent[1] = 0;
    frame->inner[1] = 1;
    frame->nodes = 2;
    frame->scrolls[0] = (JuiScroll){.rect = {0, sdk_size(side, side)}, .content = side * 2, .axis = sdk_axis_vertical};
    frame->scrolls[1] = (JuiScroll){.rect = {0, sdk_size(side, side)}, .content = side * 2, .axis = sdk_axis_horizontal};
    frame->scroll_count = 2;
    frame->digest = draws;
    jui_draw_open(&drawing, NULL);
}

static uint32_t add_text(uint32_t top, uint32_t lines, uint32_t length) {
    JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < length; i++) {
        frame->text[frame->text_used + i] = i % step == step - 1 ? ' ' : (uint8_t)('a' + i % popup_every);
    }
    frame->draws[frame->draw_count] = (JuiDraw){jui_draw_text, sdk_point(0, top), sdk_size(page_width, lines * line_height), sdk_style_body,
                                                frame->text_used, length, 0, 1};
    frame->draw_count++;
    frame->text_used += length;
    return top + lines * line_height;
}

static bool page_of_text(void) {
    page(0);
    uint32_t top = add_text(0, long_lines, long_text);
    for (uint32_t i = 0; i < short_texts; i++) {
        top = add_text(top, 1, short_text);
    }
    engine.frame.digest = top;
    bool ready = jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE) &&
                 text_atlas_reset(&atlas, texels, atlas_side);
    jui_fonts_reset(&atlas);
    jui_draw_open(&drawing, &atlas);
    return ready && jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len) &&
           jui_draw_settle(&drawing, &engine, whole, whole_cap);
}

static uint32_t paint_whole(void) {
    return jui_draw_frame(&drawing, &engine, whole, whole_cap) ? drawing.total : 0;
}

static bool batch_is_right(uint32_t batch) {
    uint32_t first = batch * drawing.capacity;
    uint32_t left = drawing.total - first;
    uint32_t count = left < drawing.capacity ? left : drawing.capacity;
    return drawing.list.first == first && drawing.list.count == count && memcmp(storage, whole + first, count * sizeof storage[0]) == 0;
}

static uint32_t wrong_batches(uint32_t capacity) {
    uint32_t total = paint_whole();
    bool painted = total > 0 && jui_draw_frame(&drawing, &engine, storage, capacity) && drawing.total == total;
    uint32_t wrong = painted && batch_is_right(0) ? 0 : 1;
    for (uint32_t batch = 1; batch < jui_draw_batches(&drawing); batch++) {
        wrong += jui_draw_batch(&drawing, &engine, batch) && batch_is_right(batch) ? 0 : 1;
    }
    return wrong;
}

static void the_batches_are_the_frame_in_pieces(ctest_t *test) {
    for (uint32_t draws = 1; draws < small_page * 2; draws++) {
        page(draws);
        CHECK_EQ_U64(test, wrong_batches(batch_cap), 0);
        CHECK_EQ_U64(test, wrong_batches(odd_cap), 0);
    }
    page(large_page);
    CHECK_EQ_U64(test, wrong_batches(batch_cap), 0);
}

static uint32_t work_of_page(uint32_t capacity) {
    (void)jui_draw_frame(&drawing, &engine, storage, capacity);
    uint32_t work = drawing.list.total;
    for (uint32_t batch = 1; batch < jui_draw_batches(&drawing); batch++) {
        uint32_t before = drawing.list.next.before;
        (void)jui_draw_batch(&drawing, &engine, batch);
        work += drawing.list.total - before;
    }
    return work;
}

static uint32_t work_of(uint32_t draws) {
    page(draws);
    return work_of_page(batch_cap);
}

static void all_batches_together_cost_no_more_than_three_paintings(ctest_t *test) {
    CHECK(test, work_of(small_page) <= drawing.total * work_limit);
    CHECK(test, work_of(large_page) <= drawing.total * work_limit);
    CHECK(test, jui_draw_batches(&drawing) > batch_cap);
}

static void a_batch_asked_for_out_of_order_is_right(ctest_t *test) {
    page(large_page);
    paint_whole();
    (void)jui_draw_frame(&drawing, &engine, storage, batch_cap);
    static const uint32_t order[] = {4, 2, 3, 3, 0, 1};
    for (uint32_t i = 0; i < sizeof order / sizeof order[0]; i++) {
        CHECK(test, jui_draw_batch(&drawing, &engine, order[i]));
        CHECK(test, batch_is_right(order[i]));
    }
}

static void a_frame_that_changed_between_batches_is_painted_from_its_start(ctest_t *test) {
    page(large_page);
    CHECK(test, jui_draw_frame(&drawing, &engine, storage, batch_cap));
    halfway = drawing;
    memmove(engine.frame.draws, engine.frame.draws + 1, (large_page - 1) * sizeof engine.frame.draws[0]);
    engine.frame.draw_count--;
    engine.frame.digest++;
    CHECK(test, paint_whole() > 0);
    drawing = halfway;
    CHECK(test, jui_draw_batch(&drawing, &engine, 1));
    CHECK(test, batch_is_right(1));
}

static void a_text_longer_than_a_batch_goes_on_at_its_line(ctest_t *test) {
    CHECK(test, page_of_text());
    CHECK(test, drawing.total > long_text / 2 + short_text);
    CHECK_EQ_U64(test, wrong_batches(batch_cap), 0);
    CHECK_EQ_U64(test, wrong_batches(odd_cap), 0);
    CHECK_EQ_U64(test, wrong_batches(text_batch_cap), 0);
    CHECK(test, work_of_page(text_batch_cap) <= drawing.total * work_limit);
}

static uint32_t letters_drawn(uint32_t lines) {
    JuiFrame *frame = &engine.frame;
    frame->text_used = lines * (line_letters + 1) - 1;
    for (uint32_t i = 0; i < frame->text_used; i++) {
        frame->text[i] = i % (line_letters + 1) == line_letters ? '\n' : 'a';
    }
    JuiBytes text = {frame->text, frame->text_used};
    SdkSize size = jui_host_text_size(text, sdk_style_body, page_width);
    frame->draws[0] = (JuiDraw){jui_draw_text, 0, size, sdk_style_body, 0, frame->text_used, 0, 1};
    frame->draw_count = 1;
    frame->digest = lines;
    engine.viewport = sdk_size(side, sdk_height(size));
    return sdk_height(size) == lines * line_height && jui_draw_settle(&drawing, &engine, whole, whole_cap) ? paint_whole() : 0;
}

static void a_text_of_any_length_has_its_height_and_all_its_letters(ctest_t *test) {
    CHECK(test, page_of_text());
    engine.frame.scroll_count = 0;
    for (uint32_t lines = fewest_lines; lines <= most_lines; lines++) {
        CHECK_EQ_U64(test, letters_drawn(lines), lines * line_letters);
    }
}

static uint32_t painted_lines(uint32_t letters) {
    uint32_t lines = letters > 0 ? 1 : 0;
    for (uint32_t i = 1; i < letters; i++) {
        lines += whole[i].rect[0] < whole[i - 1].rect[0] ? 1 : 0;
    }
    return lines;
}

static uint32_t measured_words(uint32_t words, uint32_t width) {
    JuiFrame *frame = &engine.frame;
    frame->text_used = words * (word_letters + 1) - 1;
    for (uint32_t i = 0; i < frame->text_used; i++) {
        frame->text[i] = i % (word_letters + 1) == word_letters ? ' ' : 'a';
    }
    JuiBytes text = {frame->text, frame->text_used};
    SdkSize size = sdk_size(width, sdk_height(jui_host_text_size(text, sdk_style_body, width)));
    frame->draws[0] = (JuiDraw){jui_draw_text, 0, size, sdk_style_body, 0, frame->text_used, 0, 1};
    frame->draw_count = 1;
    frame->digest = words * width;
    engine.viewport = sdk_size(side, sdk_height(size));
    return sdk_height(size) / line_height;
}

static uint32_t wrapped_wrong(uint32_t width) {
    uint32_t wrong = 0;
    uint32_t reached = 0;
    for (uint32_t words = 1; reached < most_lines; words++) {
        uint32_t lines = measured_words(words, width);
        uint32_t letters = jui_draw_settle(&drawing, &engine, whole, whole_cap) ? paint_whole() : 0;
        wrong += lines <= reached + 1 && letters == words * word_letters && painted_lines(letters) == lines ? 0 : 1;
        reached = lines;
    }
    return wrong;
}

static void a_text_that_wraps_paints_the_lines_it_measured(ctest_t *test) {
    CHECK(test, page_of_text());
    engine.frame.scroll_count = 0;
    CHECK_EQ_U64(test, wrapped_wrong(narrow), 0);
    CHECK_EQ_U64(test, wrapped_wrong(wide), 0);
}

CTEST_SUITE("draw_batches",
            {"a_text_that_wraps_paints_the_lines_it_measured", a_text_that_wraps_paints_the_lines_it_measured},
            {"a_text_of_any_length_has_its_height_and_all_its_letters", a_text_of_any_length_has_its_height_and_all_its_letters},
            {"a_text_longer_than_a_batch_goes_on_at_its_line", a_text_longer_than_a_batch_goes_on_at_its_line},
            {"the_batches_are_the_frame_in_pieces", the_batches_are_the_frame_in_pieces},
            {"all_batches_together_cost_no_more_than_three_paintings", all_batches_together_cost_no_more_than_three_paintings},
            {"a_batch_asked_for_out_of_order_is_right", a_batch_asked_for_out_of_order_is_right},
            {"a_frame_that_changed_between_batches_is_painted_from_its_start", a_frame_that_changed_between_batches_is_painted_from_its_start})
