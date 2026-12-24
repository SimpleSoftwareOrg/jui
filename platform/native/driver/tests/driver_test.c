#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "packages/form/form.h"
#include "packages/nav/nav.h"
#include "packages/pos/pos.h"
#include "platform/native/keys/keys.h"
#include "protocol/catalogs/catalogs.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { viewport_width = 480, viewport_height = 320, unit_scale = 1024, frame_limit = 64, texel_bytes = 4 };

static const char button_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"event\":{\"name\":\"button\",\"context\":{}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go now\"}]}}\n";
static const char other_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"https://example.org/other\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"x\"}]}}\n";
static const char field_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"f\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"f\",\"components\":[{\"id\":\"root\",\"component\":\"TextField\",\"label\":\"Name\","
    "\"value\":{\"@path\":\"/name\"}}]}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"f\",\"value\":{\"name\":\"\xd0\xbf\xd1\x80\"}}}\n";
static const char rows_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"r\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"r\",\"components\":[{\"id\":\"root\",\"component\":\"List\","
    "\"children\":{\"path\":\"/rows\",\"componentId\":\"row\"}},{\"id\":\"row\",\"component\":\"Text\",\"text\":{\"@path\":\"name\"}}]}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"r\",\"value\":{\"rows\":["
    "{\"name\":\"Row 00\"},{\"name\":\"Row 01\"},{\"name\":\"Row 02\"},{\"name\":\"Row 03\"},{\"name\":\"Row 04\"},{\"name\":\"Row 05\"},"
    "{\"name\":\"Row 06\"},{\"name\":\"Row 07\"},{\"name\":\"Row 08\"},{\"name\":\"Row 09\"},{\"name\":\"Row 10\"},{\"name\":\"Row 11\"},"
    "{\"name\":\"Row 12\"},{\"name\":\"Row 13\"},{\"name\":\"Row 14\"},{\"name\":\"Row 15\"},{\"name\":\"Row 16\"},{\"name\":\"Row 17\"},"
    "{\"name\":\"Row 18\"},{\"name\":\"Row 19\"},{\"name\":\"Row 20\"},{\"name\":\"Row 21\"},{\"name\":\"Row 22\"},{\"name\":\"\xe6\x9d\xb1\xe4\xba\xac\"}"
    "]}}}\n";
static const char money_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"m\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"m\",\"components\":[{\"id\":\"root\","
    "\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"component\":\"MoneyInput\",\"currency\":\"EUR\","
    "\"value\":{\"@path\":\"/sum\"}}]}}\n";
static const char keypad_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"k\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"k\",\"components\":[{\"id\":\"root\","
    "\"@catalogId\":\"io.github.simplesoftwareorg.jui.pos.v1\",\"component\":\"Keypad\",\"value\":{\"@path\":\"/sum\"}}]}}\n";
static const char *const form_names[] = {"Select", "SelectOption", "AutoComplete", "DateRangePicker", "Calendar", "MoneyInput", "Form", "FormItem"};
static const char *const pos_names[] = {"Keypad", "ProductGrid", "ProductTile", "CartLine"};
static PackagesEntry typed_entries[3];
static const PackagesList typed_list = {typed_entries, 3};
static const char other_id[] = "https://example.org/other";
static const char nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";
static const char nav_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"n\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"n\",\"components\":[{\"id\":\"root\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.nav.v1\","
    "\"component\":\"NavBar\",\"route\":\"inbox\",\"children\":[\"inbox\"]},{\"id\":\"inbox\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.nav.v1\","
    "\"component\":\"NavItem\",\"label\":\"Inbox\",\"icon\":\"mail\",\"route\":\"inbox\"}]}}\n";
static const char long_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"l\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"l\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\""
    "Pack my box with five dozen liquor jugs. Pack my box with five dozen liquor jugs. Pack my box with five dozen liquor jugs. "
    "Pack my box with five dozen liquor jugs. Pack my box with five dozen liquor jugs. Pack my box with five dozen liquor jugs. "
    "Pack my box with five dozen liquor jugs. Pack my box with five dozen liquor jugs. Pack my box with five dozen liquor jugs."
    "\"}]}}\n";

static const char signs_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"u\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"u\",\"components\":[{\"id\":\"root\",\"component\":\"Text\","
    "\"text\":\"Beer \xF0\x9F\x8E\x89 \xE2\x94\x81 \xF4\x8F\xBF\xBD\"}]}}\n";

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",       [jui_basic_row] = "Row",         [jui_basic_column] = "Column",       [jui_basic_list] = "List",
    [jui_basic_card] = "Card",       [jui_basic_divider] = "Divider", [jui_basic_button] = "Button",       [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox", [jui_basic_icon] = "Icon",     [jui_basic_image] = "Image",     [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
};
static const PackagesEntry app_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}};
static const PackagesList app_list = {app_entries, 1};
static const char *const other_names[] = {"Text"};
static const PackagesEntry known_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}, {other_id, NULL, other_names, 1, NULL}};
static const PackagesList known_list = {known_entries, 2};
static const char *const nav_names[] = {"NavHost", "NavItem", "NavBar", "NavigationRail", "Drawer", "Breadcrumb", "Steps"};
static PackagesEntry nav_entries[2];
static const PackagesList nav_list = {nav_entries, 2};

static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};
static Protocol protocol;
static PackagesProtocol linked;
enum { pointer_unit = 64 };

static _Alignas(8) uint8_t scratch[1024];
static uint8_t texels[(size_t)driver_atlas_side * driver_atlas_side * texel_bytes];

static bool show_with(const PackagesList *protocol_list, const PackagesList *app, const char *jsonl) {
    if (!packages_protocol(protocol_list, &linked) || !driver_start(app, material)) {
        return false;
    }
    protocol_open(&protocol, &linked.config);
    uint32_t length = (uint32_t)strlen(jsonl);
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)jsonl, length);
    protocol_finish(&protocol);
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    uint32_t used = driver_records(records, size);
    protocol_records_drained(&protocol, used);
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    viewport->width = viewport_width;
    viewport->height = viewport_height;
    viewport->scale = unit_scale;
    driver_input(scratch, records_writer_finish(&writer));
    return fed == length && used == size && size > 0;
}

static bool show(const char *jsonl) {
    return show_with(&known_list, &app_list, jsonl);
}

static bool with_font(uint8_t *atlas_texels) {
    bool reset = driver_atlas(atlas_texels, driver_atlas_side);
    return reset && jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
}

static bool with_family(void) {
    bool added = driver_atlas(texels, driver_atlas_side);
    for (uint32_t file = jui_font_roboto_regular; file < jui_font_icons; file++) {
        added = jui_fonts_add(file, roboto_regular_latin, (uint32_t)roboto_regular_latin_len) && added;
    }
    return added;
}

static uint32_t signs_told(void) {
    static const char wanted[] = "Signs no font has: 3, first U+1F389 U+2501 U+10FFFD";
    JuiBytes sent = driver_outgoing();
    uint32_t found = 0;
    for (uint32_t i = 0; i + sizeof wanted <= sent.length + 1; i++) {
        found += memcmp(sent.bytes + i, wanted, sizeof wanted - 1) == 0 ? 1u : 0u;
    }
    return found;
}

static void signs_no_font_has_are_told_once_in_the_next_turn(ctest_t *test) {
    CHECK(test, show(signs_surface) && with_family());
    driver_begin(0, 0);
    driver_frame();
    (void)driver_paint(true);
    CHECK_EQ_U64(test, signs_told(), 0);
    CHECK(test, driver_next_at(true) < UINT64_MAX);
    for (uint32_t turn = 1; turn < frame_limit; turn++) {
        driver_begin(turn, turn);
        driver_frame();
        (void)driver_paint(true);
    }
    CHECK_EQ_U64(test, signs_told(), 1);
    CHECK_EQ_U64(test, driver_next_at(true), UINT64_MAX);
}

static void signs_are_not_told_before_the_family_is_whole(ctest_t *test) {
    CHECK(test, show(signs_surface) && with_font(texels));
    for (uint32_t turn = 0; turn < frame_limit; turn++) {
        driver_begin(turn, turn);
        driver_frame();
        (void)driver_paint(true);
    }
    CHECK_EQ_U64(test, signs_told(), 0);
}

static bool tile_inside(const struct text_atlas_upload *tile) {
    struct render_area area = tile->area;
    bool placed = area.left >= 0 && area.top >= 0 && area.width > 0 && area.height > 0;
    bool fits = area.left + area.width <= driver_atlas_side && area.top + area.height <= driver_atlas_side;
    return placed && fits && tile->texels != NULL && (uint32_t)(area.width * area.height * texel_bytes) <= text_atlas_staging_bytes;
}

static void gpu_atlas_streams_tiles(ctest_t *test) {
    CHECK(test, show(button_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    uint32_t frames = 0;
    uint32_t outside = 0;
    struct text_atlas_upload tile;
    for (const struct render_list *list = driver_paint(false); driver_report().missing > 0 && frames < frame_limit; frames++) {
        CHECK(test, list->count > 0);
        while (driver_tile(&tile)) {
            outside += tile_inside(&tile) ? 0u : 1u;
        }
        CHECK(test, driver_tiles_done());
        list = driver_paint(false);
    }
    CHECK(test, frames > 0 && frames < frame_limit);
    CHECK_EQ_U64(test, outside, 0);
    CHECK(test, driver_report().tiles > 0);
    CHECK(test, driver_text_atlas()->texels == NULL);
}

static uint32_t uploads;
static uint32_t uploads_outside;

static bool count_upload(const struct text_atlas_upload *tile) {
    uploads++;
    uploads_outside += tile_inside(tile) ? 0u : 1u;
    return true;
}

static void whole_frame_has_its_glyphs(ctest_t *test, const char *jsonl) {
    struct text_atlas_upload tile;
    uploads = 0;
    CHECK(test, show(jsonl));
    driver_frame();
    const struct render_list *list = driver_paint_whole(count_upload);
    CHECK(test, list->count > 0);
    CHECK(test, uploads > 0);
    CHECK_EQ_U64(test, uploads_outside, 0);
    CHECK_EQ_U64(test, driver_report().missing, 0);
    CHECK(test, !driver_tile(&tile));
    CHECK(test, !driver_tiles_done());
}

static void gpu_frame_draws_after_its_glyphs(ctest_t *test) {
    CHECK(test, with_font(NULL));
    whole_frame_has_its_glyphs(test, button_surface);
    whole_frame_has_its_glyphs(test, long_surface);
    CHECK(test, driver_text_atlas()->texels == NULL);
}

static void cpu_atlas_settles_in_one_frame(ctest_t *test) {
    CHECK(test, show(button_surface));
    CHECK(test, with_font(texels));
    driver_frame();
    const struct render_list *list = driver_paint(true);
    struct text_atlas_upload tile;
    CHECK(test, list->count > 0);
    CHECK_EQ_U64(test, driver_report().missing, 0);
    CHECK(test, !driver_tile(&tile));
    CHECK(test, list->surface.width == viewport_width && list->surface.height == viewport_height);
}

static uint32_t parts_drawn(ctest_t *test, uint32_t parts) {
    uint32_t drawn = 0;
    for (uint32_t part = 1; part < parts; part++) {
        const struct render_list *piece = driver_part(part);
        CHECK(test, piece != NULL);
        if (piece == NULL) {
            return drawn;
        }
        CHECK_EQ_U64(test, piece->first, part * driver_part_capacity);
        drawn += piece->count;
    }
    return drawn;
}

static void long_frames_draw_in_parts(ctest_t *test) {
    CHECK(test, show(long_surface));
    CHECK(test, with_font(texels));
    driver_frame();
    const struct render_list *list = driver_paint(true);
    uint32_t total = list->total;
    uint32_t first = list->count;
    uint32_t parts = driver_parts();
    CHECK(test, total > driver_part_capacity);
    CHECK_EQ_U64(test, parts, (total + driver_part_capacity - 1u) / driver_part_capacity);
    CHECK_EQ_U64(test, first + parts_drawn(test, parts), total);
    CHECK(test, driver_part(parts) == NULL);
    CHECK_EQ_U64(test, driver_report().dropped, 0);
    const struct render_list *again = driver_part(0);
    CHECK(test, again != NULL && again->first == 0 && again->count == first);
}

static void press(uint32_t code, uint32_t modifiers) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, RECORDS_NONE);
    key->phase = records_key_down;
    key->code = code;
    key->modifiers = modifiers;
    driver_input(scratch, records_writer_finish(&writer));
    driver_frame();
    (void)driver_paint(false);
}

static uint32_t keyboard_after_tab(const char *jsonl) {
    typed_entries[0] = app_entries[0];
    typed_entries[1] = (PackagesEntry){"io.github.simplesoftwareorg.jui.form.v1", form_package(), form_names, 8, &protocol_catalog_form};
    typed_entries[2] = (PackagesEntry){"io.github.simplesoftwareorg.jui.pos.v1", pos_package(), pos_names, 4, &protocol_catalog_pos};
    if (!show_with(&typed_list, &typed_list, jsonl) || !with_font(NULL)) {
        return driver_keyboard_keep;
    }
    driver_frame();
    (void)driver_keyboard();
    press(records_key_named_base + platform_key_tab, 0);
    return driver_keyboard();
}

static void a_field_without_keys_of_its_own_asks_for_the_keyboard(ctest_t *test) {
    CHECK_EQ_U64(test, keyboard_after_tab(money_surface), driver_keyboard_show);
    CHECK_EQ_U64(test, keyboard_after_tab(keypad_surface), driver_keyboard_keep);
}

static void refusals_leave_before_the_outbox(ctest_t *test) {
    CHECK(test, show(other_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    DriverReport report = driver_report();
    CHECK_EQ_U64(test, report.unlinked, 1);
    CHECK_EQ_STR(test, report.catalog, other_id);
    JuiBytes errors = driver_outgoing();
    CHECK(test, errors.length > 0);
    RecordsHeader header;
    memcpy(&header, errors.bytes, sizeof header);
    CHECK_EQ_U64(test, header.kind, records_kind_error);
    driver_sent(errors.length);
    CHECK_EQ_U64(test, driver_outgoing().length, 0);
    CHECK_EQ_U64(test, driver_keyboard(), driver_keyboard_keep);
}

static bool nav_opened(const ProtocolCatalog *table) {
    nav_entries[0] = app_entries[0];
    nav_entries[1] = (PackagesEntry){nav_id, nav_package(), nav_names, sizeof nav_names / sizeof nav_names[0], table};
    return show_with(&nav_list, &nav_list, nav_surface) && with_font(NULL);
}

static DriverReport nav_shown(const ProtocolCatalog *table) {
    bool shown = nav_opened(table);
    driver_frame();
    DriverReport report = driver_report();
    report.registered = shown ? report.registered : 0;
    return report;
}

static void linked_package_binds_and_draws(ctest_t *test) {
    DriverReport report = nav_shown(&protocol_catalog_nav);
    CHECK_EQ_U64(test, report.registered, 1);
    CHECK_EQ_U64(test, report.unlinked, 0);
    CHECK_EQ_U64(test, report.refused, 0);
    CHECK_EQ_U64(test, driver_outgoing().length, 0);
    CHECK(test, driver_paint(false)->count > 0);
    CHECK(test, nav_shown(NULL).registered == 0);
}

static _Alignas(8) uint8_t ring_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static uint32_t noted_packages(void) {
    JuiBytes log = {ring_bytes, jui_replay_export(driver_replay(), ring_bytes, sizeof ring_bytes)};
    uint32_t offset = 0;
    JuiReplayEntry entry;
    JuiReplayPackages packages = {0, 0};
    while (jui_replay_next(log, &offset, &entry)) {
        if (entry.kind == jui_replay_package) {
            memcpy(&packages, entry.bytes.bytes, sizeof packages);
        }
    }
    return packages.bound;
}

static void a_bound_package_is_noted_in_the_ring(ctest_t *test) {
    CHECK_EQ_U64(test, nav_shown(&protocol_catalog_nav).registered, 1);
    CHECK(test, noted_packages() != 0);
}

static void a_replay_binds_only_the_noted_packages(ctest_t *test) {
    CHECK(test, nav_opened(&protocol_catalog_nav));
    driver_bind(0);
    driver_frame();
    CHECK_EQ_U64(test, driver_report().registered, 0);
    CHECK_EQ_U64(test, noted_packages(), 0);
    driver_bind(UINT32_MAX);
    CHECK(test, noted_packages() != 0);
}

static void accessibility_mirror_lists_the_nodes(ctest_t *test) {
    CHECK(test, show(button_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    (void)driver_paint(false);
    uint32_t length = 0;
    const uint8_t *bytes = driver_access(&length);
    uint32_t count = 0;
    CHECK(test, length > sizeof count);
    memcpy(&count, bytes, sizeof count);
    CHECK(test, count >= 2);
    CHECK_EQ_U64(test, driver_report().nodes, count);
}

static uint32_t text_length(void) {
    uint32_t length = 0;
    for (uint32_t index = 0; index < driver_texts(); index++) {
        length += driver_text(index).length;
    }
    return length;
}

static bool holds(JuiBytes text, const char *wanted, uint32_t length) {
    for (uint32_t offset = 0; offset + length <= text.length; offset++) {
        if (memcmp(text.bytes + offset, wanted, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool text_holds(const char *wanted, uint32_t length) {
    bool found = false;
    for (uint32_t index = 0; index < driver_texts() && !found; index++) {
        found = holds(driver_text(index), wanted, length);
    }
    return found;
}

static void frame_text_holds_the_labels(ctest_t *test) {
    static const char label[] = "Go now";
    CHECK(test, show(button_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    CHECK(test, text_holds(label, sizeof label - 1));
}

static void scroll_down(uint32_t pixels) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *scroll = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    scroll->phase = records_pointer_scroll;
    scroll->pos_x = 10 * pointer_unit;
    scroll->pos_y = 10 * pointer_unit;
    scroll->delta_y = (int32_t)(pixels * pointer_unit);
    driver_input(scratch, records_writer_finish(&writer));
    driver_frame();
}

static void a_row_scrolled_into_view_is_new_text(ctest_t *test) {
    static const char capital[] = "\xe6\x9d\xb1\xe4\xba\xac";
    CHECK(test, show(rows_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    CHECK(test, driver_text_new());
    driver_frame();
    CHECK(test, !driver_text_new());
    CHECK(test, !text_holds(capital, sizeof capital - 1));
    uint32_t length = text_length();
    uint32_t applied = driver_report().applied;
    scroll_down(4000);
    CHECK(test, text_holds(capital, sizeof capital - 1));
    CHECK_EQ_U64(test, text_length(), length);
    CHECK_EQ_U64(test, driver_report().applied, applied);
    CHECK(test, driver_text_new());
}

static void commit(const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsText *record = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    record->phase = records_text_commit;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    driver_input(scratch, records_writer_finish(&writer));
    driver_frame();
    (void)driver_paint(false);
}

static bool focus_field(void) {
    bool shown = show(field_surface) && with_font(NULL);
    driver_frame();
    (void)driver_paint(false);
    press(records_key_named_base + platform_key_tab, 0);
    return shown;
}

static void edit_state_follows_the_focused_field(ctest_t *test) {
    JuiEditState state;
    uint32_t field = 0;
    CHECK(test, show(field_surface));
    CHECK(test, !driver_edit_state(&state, &field));
    CHECK_EQ_U64(test, field, jui_row_none);
    CHECK(test, focus_field());
    press(records_key_named_base + platform_key_end, 0);
    commit("\xd0\xb8");
    CHECK(test, driver_edit_state(&state, &field));
    CHECK(test, field != jui_row_none);
    static const char word[] = "\xd0\xbf\xd1\x80\xd0\xb8";
    CHECK_EQ_U64(test, state.text.length, sizeof word - 1u);
    CHECK(test, memcmp(state.text.bytes, word, sizeof word - 1u) == 0);
    CHECK(test, state.selection_start == sizeof word - 1u && state.selection_end == sizeof word - 1u);
    CHECK(test, state.compose_start == state.compose_end);
}

static void copy_and_paste_raise_requests(ctest_t *test) {
    CHECK(test, focus_field());
    (void)driver_requests();
    press('a', records_modifier_control);
    press('c', records_modifier_control);
    CHECK_EQ_U64(test, driver_requests() & jui_request_copy, jui_request_copy);
    JuiBytes clip = driver_clip();
    CHECK(test, clip.length == 4 && memcmp(clip.bytes, "\xd0\xbf\xd1\x80", 4) == 0);
    press('v', records_modifier_control);
    CHECK_EQ_U64(test, driver_requests() & jui_request_paste, jui_request_paste);
    CHECK_EQ_U64(test, driver_requests(), 0);
}

static void point_at(uint32_t left, uint32_t top) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    RecordsPointer *move = records_writer_start(&writer, records_kind_pointer, RECORDS_NONE);
    move->phase = records_pointer_move;
    move->pos_x = (int32_t)(left * pointer_unit);
    move->pos_y = (int32_t)(top * pointer_unit);
    driver_input(scratch, records_writer_finish(&writer));
    driver_frame();
}

static void a_frame_is_still_only_when_its_picture_was_painted(ctest_t *test) {
    CHECK(test, show(button_surface));
    CHECK(test, with_font(texels));
    driver_frame();
    CHECK(test, !driver_still());
    (void)driver_paint(true);
    CHECK(test, driver_still());
    CHECK_EQ_U64(test, driver_cursor(), jui_cursor_default);
    point_at(20, 10);
    CHECK_EQ_U64(test, driver_cursor(), jui_cursor_pointer);
    CHECK(test, !driver_still());
    (void)driver_paint(true);
    point_at(24, 12);
    CHECK(test, driver_still());
    CHECK(test, with_font(texels));
    CHECK(test, !driver_still());
    (void)driver_paint(true);
    CHECK(test, driver_still());
    CHECK(test, driver_start(&app_list, material));
    CHECK(test, !driver_still());
}

static void a_frame_with_missing_glyphs_is_not_still(ctest_t *test) {
    CHECK(test, show(button_surface));
    CHECK(test, with_font(NULL));
    driver_frame();
    (void)driver_paint(false);
    CHECK(test, driver_report().missing > 0);
    CHECK(test, !driver_still());
}

CTEST_SUITE("driver", {"a_field_without_keys_of_its_own_asks_for_the_keyboard", a_field_without_keys_of_its_own_asks_for_the_keyboard}, {"a_frame_is_still_only_when_its_picture_was_painted", a_frame_is_still_only_when_its_picture_was_painted},
            {"a_frame_with_missing_glyphs_is_not_still", a_frame_with_missing_glyphs_is_not_still},
            {"gpu_atlas_streams_tiles", gpu_atlas_streams_tiles}, {"gpu_frame_draws_after_its_glyphs", gpu_frame_draws_after_its_glyphs},
            {"cpu_atlas_settles_in_one_frame", cpu_atlas_settles_in_one_frame},
            {"long_frames_draw_in_parts", long_frames_draw_in_parts},
            {"refusals_leave_before_the_outbox", refusals_leave_before_the_outbox},
            {"linked_package_binds_and_draws", linked_package_binds_and_draws},
            {"a_bound_package_is_noted_in_the_ring", a_bound_package_is_noted_in_the_ring},
            {"a_replay_binds_only_the_noted_packages", a_replay_binds_only_the_noted_packages},
            {"accessibility_mirror_lists_the_nodes", accessibility_mirror_lists_the_nodes}, {"frame_text_holds_the_labels", frame_text_holds_the_labels},
            {"signs_no_font_has_are_told_once_in_the_next_turn", signs_no_font_has_are_told_once_in_the_next_turn},
            {"signs_are_not_told_before_the_family_is_whole", signs_are_not_told_before_the_family_is_whole},
            {"a_row_scrolled_into_view_is_new_text", a_row_scrolled_into_view_is_new_text},
            {"edit_state_follows_the_focused_field", edit_state_follows_the_focused_field}, {"copy_and_paste_raise_requests", copy_and_paste_raise_requests})
