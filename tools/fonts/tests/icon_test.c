#include "ctest/ctest.h"
#include "tools/fonts/chunks/icons_material.h"
#include "icons/icons.h"
#include "text/glyph/glyph.h"
#include "tools/fonts/probe/probe.h"

enum { icon_chunk = 12, sheet_sample = 20, call_icon = 6, phone_icon = 34, em_texels = 32, range_texels = 4 };

static const double plane_margin = 0.1875;

static struct font_face face;
static struct glyph_job job;

static void every_icon_has_its_own_inked_glyph(ctest_t *test) {
    CHECK(test, font_open(&face, icons_material, (uint32_t)icons_material_len));
    glyph_open(&job, &face, em_texels, range_texels);
    for (uint32_t icon = 0; icon < icons_count; icon++) {
        uint32_t glyph = font_glyph(&face, icons_codepoint(icon));
        CHECK(test, glyph != 0);
        CHECK(test, glyph_measure(&job, glyph));
        CHECK(test, job.box.inked);
        CHECK(test, job.box.plane_left >= -plane_margin && job.box.plane_bottom >= -plane_margin);
        CHECK(test, job.box.plane_right <= 1.0 + plane_margin && job.box.plane_top <= 1.0 + plane_margin);
        CHECK(test, job.box.width <= em_texels + range_texels * 2);
    }
}

static void call_and_phone_share_one_glyph(ctest_t *test) {
    CHECK(test, font_open(&face, icons_material, (uint32_t)icons_material_len));
    CHECK_EQ_U64(test, font_glyph(&face, icons_codepoint(call_icon)), font_glyph(&face, icons_codepoint(phone_icon)));
    CHECK(test, font_glyph(&face, icons_codepoint(icons_count - 1) + 1) == 0);
}

static void tiles_and_sheet_match_their_goldens(ctest_t *test) {
    CHECK_EQ_U64(test, probe_digest(icon_chunk), probe_expected(icon_chunk));
    CHECK_EQ_U64(test, probe_digest(sheet_sample), probe_expected(sheet_sample));
}

CTEST_SUITE("icon", {"every_icon_has_its_own_inked_glyph", every_icon_has_its_own_inked_glyph},
            {"call_and_phone_share_one_glyph", call_and_phone_share_one_glyph},
            {"tiles_and_sheet_match_their_goldens", tiles_and_sheet_match_their_goldens})
