#include <string.h>

#include "core/engine/engine.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "records/records.h"
#include "theme/theme.h"

enum {
    buffer_bytes = 512,
    program_bytes = 128,
    view_width = 600,
    view_height = 600,
    slot_root = 0,
    slot_text = 1
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program[program_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static RecordsSpan tail_text(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static void *open_record(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, buffer, buffer_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static void finish_record(ctest_t *test) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer)};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, bytes), jui_apply_ok);
}

static void add_part(ctest_t *test, uint32_t slot, const char *name, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = tail_text(name);
    record->type_name = tail_text(type);
    finish_record(test);
}

static void set_text(ctest_t *test, uint32_t slot, const char *key, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = tail_text(key);
    record->text = tail_text(text);
    finish_record(test);
}

static void set_flag(ctest_t *test, uint32_t slot, const char *key, bool value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->key_name = tail_text(key);
    record->number = value ? 1 : 0;
    finish_record(test);
}

static void bind_path(ctest_t *test, uint32_t slot, const char *key, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, program_bytes);
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_program;
    record->key_name = tail_text(key);
    record->text = records_writer_tail(&writer, program, length);
    finish_record(test);
}

static void set_data(ctest_t *test, const char *path, const char *text) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_string;
    record->path = tail_text(path);
    record->text = tail_text(text);
    finish_record(test);
}

static void set_children(ctest_t *test, uint32_t slot, uint32_t child) {
    RecordsChildren *record = open_record(records_kind_children);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = tail_text("children");
    record->list = records_writer_tail(&writer, &child, sizeof child);
    finish_record(test);
}

static void start_text(ctest_t *test, const char *text, uint32_t width) {
    jui_engine_init(&engine);
    sequence = 0;
    RecordsCatalog *catalog = open_record(records_kind_catalog);
    catalog->catalog = 0;
    catalog->catalog_id = tail_text(basic_id);
    finish_record(test);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = 0;
    surface->surface_id = tail_text("main");
    finish_record(test);
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    finish_record(test);
    add_part(test, slot_root, "root", "Column");
    add_part(test, slot_text, "words", "Text");
    set_text(test, slot_text, "text", text);
    set_children(test, slot_root, slot_text);
}

static const JuiDraw *text_draw(void) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_text) {
            return &engine.frame.draws[i];
        }
    }
    return 0;
}

static SdkNode kit_node_of_node(void) {
    uint32_t row = jui_component_row(&engine.tables, slot_text);
    for (uint32_t i = 0; i < engine.frame.nodes; i++) {
        if (engine.frame.row[i] == row) {
            return i;
        }
    }
    return 0;
}

static uint32_t text_style(void) {
    const JuiDraw *draw = text_draw();
    return draw != 0 ? draw->style & 0xFF : 0xFF;
}

static const JuiA11y *text_a11y(void) {
    uint32_t row = jui_component_row(&engine.tables, slot_text);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.row[engine.frame.a11y[i].node] == row) {
            return &engine.frame.a11y[i];
        }
    }
    return 0;
}

static void use_theme(uint32_t density, uint32_t scale) {
    (void)jui_host_theme(JUI_THEME_ID_WORK, JUI_THEME_MODE_LIGHT, density);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, records_motion_full, scale);
}

static void sized_text(ctest_t *test, const char *words, const char *size, bool verbatim) {
    start_text(test, words, view_width);
    set_text(test, slot_text, "juiSize", size);
    if (verbatim) {
        set_flag(test, slot_text, "juiVerbatim", true);
    }
    jui_engine_frame(&engine);
}

static void title_and_figure_keep_the_text_role(ctest_t *test) {
    use_theme(JUI_THEME_DENSITY_TOUCH, 100);
    sized_text(test, "12", "title", false);
    CHECK_EQ_U64(test, text_style(), sdk_style_title);
    CHECK(test, text_a11y() != 0 && text_a11y()->role == sdk_role_text);
    sized_text(test, "# 12", "figure", true);
    CHECK_EQ_U64(test, text_style(), sdk_style_figure);
    CHECK(test, text_a11y() != 0 && text_a11y()->role == sdk_role_text);
    sized_text(test, "# 12\nnext", "figure", false);
    CHECK_EQ_U64(test, text_style(), sdk_style_figure);
    CHECK(test, text_a11y() != 0 && text_a11y()->role == sdk_role_text);
}

static void a_heading_ignores_the_size_and_unknown_is_body(ctest_t *test) {
    use_theme(JUI_THEME_DENSITY_TOUCH, 100);
    sized_text(test, "# 12", "figure", false);
    CHECK_EQ_U64(test, text_style(), sdk_style_title);
    CHECK(test, text_a11y() != 0 && text_a11y()->role == sdk_role_heading);
    sized_text(test, "12", "huge", false);
    CHECK_EQ_U64(test, text_style(), sdk_style_body);
    CHECK(test, text_a11y() != 0 && text_a11y()->role == sdk_role_text);
}

static void tone_works_and_strong_changes_nothing(ctest_t *test) {
    use_theme(JUI_THEME_DENSITY_TOUCH, 100);
    sized_text(test, "12", "figure", false);
    uint64_t plain = engine.frame.digest;
    start_text(test, "12", view_width);
    set_text(test, slot_text, "juiSize", "figure");
    set_flag(test, slot_text, "juiStrong", true);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.digest, plain);
    start_text(test, "12", view_width);
    set_text(test, slot_text, "juiSize", "figure");
    set_text(test, slot_text, "juiTone", "warning");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style(), sdk_style_figure);
    const JuiDraw *draw = text_draw();
    CHECK(test, draw != 0 && ((draw->style >> sdk_text_tone_shift) & 7) == sdk_tone_warning);
    CHECK(test, text_a11y() != 0 && text_a11y()->role == sdk_role_text);
}

static void sizes_take_their_line_heights_in_all_densities(ctest_t *test) {
    static const uint32_t sizes[JUI_THEME_DENSITY_COUNT] = {44, 36, 32};
    static const uint32_t heights[JUI_THEME_DENSITY_COUNT] = {56, 46, 40};
    for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
        use_theme(density, 100);
        start_text(test, "12", view_width);
        set_text(test, slot_text, "juiSize", "figure");
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, jui_host_token(sdk_token_font_size_figure), sizes[density]);
        CHECK_EQ_U64(test, jui_host_token(sdk_token_line_height_figure), heights[density]);
        CHECK_EQ_U64(test, text_style(), sdk_style_figure);
        const JuiDraw *draw = text_draw();
        CHECK(test, draw != 0 && sdk_height(draw->size) == sdk_height(jui_host_text_size((JuiBytes){(const uint8_t *)"12", 2}, sdk_style_figure, 0)));
        start_text(test, "12", view_width);
        set_text(test, slot_text, "juiSize", "title");
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, text_style(), sdk_style_title);
        draw = text_draw();
        CHECK(test, draw != 0 && sdk_height(draw->size) == sdk_height(jui_host_text_size((JuiBytes){(const uint8_t *)"12", 2}, sdk_style_title, 0)));
    }
    use_theme(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void figure_steps_down_at_the_exact_pixel(ctest_t *test) {
    const char *words = "about 12,345.67";
    use_theme(JUI_THEME_DENSITY_TOUCH, 100);
    JuiBytes text = {(const uint8_t *)words, (uint32_t)strlen(words)};
    uint32_t full = sdk_width(jui_host_text_size(text, sdk_style_figure, 0));
    start_text(test, words, full);
    set_text(test, slot_text, "juiSize", "figure");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style(), sdk_style_figure);
    uint32_t figure_height = sdk_height(text_draw()->size);
    start_text(test, words, full - 1);
    set_text(test, slot_text, "juiSize", "figure");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style(), sdk_style_title);
    uint32_t title_height = sdk_height(text_draw()->size);
    CHECK_EQ_U64(test, title_height, sdk_height(jui_host_text_size(text, sdk_style_title, full - 1)));
    CHECK_EQ_U64(test, figure_height, sdk_height(jui_host_text_size(text, sdk_style_figure, 0)));
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[kit_node_of_node()]), title_height);
    use_theme(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void figure_follows_a_bound_path_to_another_word(ctest_t *test) {
    use_theme(JUI_THEME_DENSITY_COMFORTABLE, 100);
    start_text(test, "12", view_width);
    bind_path(test, slot_text, "juiSize", "/size");
    set_data(test, "/size", "figure");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style(), sdk_style_figure);
    set_data(test, "/size", "title");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style(), sdk_style_title);
    set_data(test, "/size", "loud");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style(), sdk_style_body);
}

CTEST_SUITE("text_size",
            { "title_and_figure_keep_the_text_role", title_and_figure_keep_the_text_role },
            { "a_heading_ignores_the_size_and_unknown_is_body", a_heading_ignores_the_size_and_unknown_is_body },
            { "tone_works_and_strong_changes_nothing", tone_works_and_strong_changes_nothing },
            { "sizes_take_their_line_heights_in_all_densities", sizes_take_their_line_heights_in_all_densities },
            { "figure_steps_down_at_the_exact_pixel", figure_steps_down_at_the_exact_pixel },
            { "figure_follows_a_bound_path_to_another_word", figure_follows_a_bound_path_to_another_word })
