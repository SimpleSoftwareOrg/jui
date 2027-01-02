#include "ctest/ctest.h"
#include "text/atlas/atlas.h"
#include "tools/fonts/probe/probe.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { side = 256, texel_bytes = 4, letters = 6, gutters = 2 };

static struct font_face face;
static struct text_atlas cpu_atlas;
static struct text_atlas gpu_atlas;
static uint8_t cpu_texels[side * side * texel_bytes];
static uint8_t gpu_texture[side * side * texel_bytes];
static const uint32_t codepoints[letters] = {'A', 'g', 'W', ' ', '.', 'A'};

static bool open_both(void) {
    bool opened = font_open(&face, noto_regular_latin, (uint32_t)noto_regular_latin_len);
    opened = text_atlas_reset(&cpu_atlas, cpu_texels, side) && text_atlas_reset(&gpu_atlas, NULL, side) && opened;
    return opened && text_atlas_add_face(&cpu_atlas, &face) == 0 && text_atlas_add_face(&gpu_atlas, &face) == 0;
}

static void write_upload(const struct text_atlas_upload *upload) {
    for (int32_t row = 0; row < upload->area.height; row++) {
        for (int32_t byte = 0; byte < upload->area.width * texel_bytes; byte++) {
            size_t target = ((size_t)(upload->area.top + row) * side + (size_t)upload->area.left) * texel_bytes + (size_t)byte;
            gpu_texture[target] = upload->texels[(size_t)row * (size_t)upload->stride + (size_t)byte];
        }
    }
}

static uint32_t drain_gpu(void) {
    uint32_t uploads = 0;
    struct text_atlas_upload upload;
    while (text_atlas_step(&gpu_atlas, letters) > 0) {
        if (text_atlas_take_upload(&gpu_atlas, &upload)) {
            write_upload(&upload);
            uploads++;
        }
    }
    return uploads;
}

static void request_all(void) {
    for (uint32_t index = 0; index < letters; index++) {
        (void)text_atlas_lookup(&cpu_atlas, 0, font_glyph(&face, codepoints[index]));
        (void)text_atlas_lookup(&gpu_atlas, 0, font_glyph(&face, codepoints[index]));
    }
}

static void gpu_form_uploads_what_the_cpu_form_keeps(ctest_t *test) {
    CHECK(test, open_both());
    request_all();
    CHECK_EQ_U64(test, text_atlas_step(&cpu_atlas, letters), 5);
    CHECK_EQ_U64(test, drain_gpu(), 4);
    uint32_t differing = 0;
    for (size_t index = 0; index < sizeof cpu_texels; index++) {
        differing += cpu_texels[index] != gpu_texture[index] ? 1 : 0;
    }
    CHECK_EQ_U64(test, differing, 0);
    const struct text_atlas_glyph *letter = text_atlas_lookup(&gpu_atlas, 0, font_glyph(&face, 'g'));
    CHECK(test, letter != NULL && letter->state == text_atlas_ready);
    CHECK(test, text_atlas_view(&gpu_atlas).texels == NULL);
}

static void gpu_upload_carries_the_left_and_right_gutter_and_waits_for_each(ctest_t *test) {
    CHECK(test, open_both());
    request_all();
    CHECK_EQ_U64(test, text_atlas_step(&gpu_atlas, letters), 1);
    CHECK_EQ_U64(test, text_atlas_step(&gpu_atlas, letters), 0);
    struct text_atlas_upload upload;
    CHECK(test, text_atlas_take_upload(&gpu_atlas, &upload));
    CHECK(test, !text_atlas_take_upload(&gpu_atlas, &upload));
    const struct text_atlas_glyph *letter = text_atlas_lookup(&gpu_atlas, 0, font_glyph(&face, 'A'));
    CHECK(test, letter != NULL);
    CHECK_EQ_U64(test, (uint64_t)upload.area.width, (uint64_t)letter->texels.width + gutters);
    CHECK_EQ_U64(test, (uint64_t)upload.area.left, 0);
    CHECK_EQ_U64(test, (uint64_t)upload.stride, ((uint64_t)letter->texels.width + gutters) * texel_bytes);
    struct render_area dirty;
    CHECK(test, !text_atlas_take_dirty(&gpu_atlas, &dirty));
}

static void atlas_fits_a_small_budget(ctest_t *test) {
    CHECK(test, sizeof(struct text_atlas) < 72000);
    CHECK(test, text_atlas_staging_bytes <= 16384);
}

static void probe_sheet_is_the_same_list_in_both_forms(ctest_t *test) {
    uint32_t gpu_count = probe_sheet(1);
    uint64_t gpu_list = render_digest(0, (const uint8_t *)probe_sheet_instances(), (size_t)gpu_count * sizeof(struct render_instance));
    CHECK(test, gpu_count > 100);
    CHECK(test, probe_sheet_tile_bytes() > 0);
    uint32_t cpu_count = probe_sheet(0);
    uint64_t cpu_list = render_digest(0, (const uint8_t *)probe_sheet_instances(), (size_t)cpu_count * sizeof(struct render_instance));
    CHECK_EQ_U64(test, cpu_count, gpu_count);
    CHECK_EQ_U64(test, cpu_list, gpu_list);
    CHECK_EQ_U64(test, probe_sheet_tile_bytes(), 0);
}

CTEST_SUITE("atlas_forms",
            {"gpu_form_uploads_what_the_cpu_form_keeps", gpu_form_uploads_what_the_cpu_form_keeps},
            {"gpu_upload_carries_the_left_and_right_gutter_and_waits_for_each", gpu_upload_carries_the_left_and_right_gutter_and_waits_for_each},
            {"atlas_fits_a_small_budget", atlas_fits_a_small_budget},
            {"probe_sheet_is_the_same_list_in_both_forms", probe_sheet_is_the_same_list_in_both_forms})
