#include "ctest/ctest.h"
#include "packages/display/display.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    display_slot = 1,
    display_components = 6,
    display_tree_item_kind = 1,
    display_tree_item_label_slot = 0,
    display_tree_item_icon_slot = 2,
    icon_account_index = 0,
    icon_warning_index = 58,
    icon_local_bar_index = 62,
    icon_warning_enum = 59,
    icon_local_bar_enum = 60,
    icon_unknown_enum = 61,
    buffer_bytes = 256,
    side_one = 21,
    codewords_one = 26,
    data_one = 16,
    ecc_one = 10
};

static const char display_id[] = "io.github.simplesoftwareorg.jui.display.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static DisplayQr symbol;
static uint8_t payload[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = display_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, display_id, (uint32_t)strlen(display_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = display_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, display_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_display_to_its_catalog(ctest_t *test) {
    announce(display_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, display_package()), jui_package_ok);
    CHECK(test, engine.packages[display_slot] == display_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(display_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, display_package()), jui_package_catalog);
    CHECK(test, engine.packages[display_slot] == 0);
}

static void reed_solomon_matches_the_hello_world_example(ctest_t *test) {
    const uint8_t data[data_one] = {0x20, 0x5B, 0x0B, 0x78, 0xD1, 0x72, 0xDC, 0x4D, 0x43, 0x40, 0xEC, 0x11, 0xEC, 0x11, 0xEC, 0x11};
    const uint8_t expected[ecc_one] = {0xC4, 0x23, 0x27, 0x77, 0xEB, 0xD7, 0xE7, 0xE2, 0x5D, 0x17};
    uint8_t ecc[display_qr_ecc_cap];
    display_qr_reed_solomon(data, data_one, ecc_one, ecc);
    CHECK_EQ_MEM(test, ecc, ecc_one, expected, ecc_one);
}

static void format_and_version_bits_match_the_tables(ctest_t *test) {
    CHECK_EQ_U64(test, display_qr_format_bits(display_qr_level_l, 0), 0x77C4);
    CHECK_EQ_U64(test, display_qr_format_bits(display_qr_level_m, 0), 0x5412);
    CHECK_EQ_U64(test, display_qr_format_bits(display_qr_level_q, 0), 0x355F);
    CHECK_EQ_U64(test, display_qr_format_bits(display_qr_level_h, 0), 0x1689);
    CHECK_EQ_U64(test, display_qr_version_bits(7), 0x07C94);
}

static void capacities_follow_the_standard(ctest_t *test) {
    CHECK_EQ_U64(test, display_qr_capacity(1, display_qr_level_l), 19);
    CHECK_EQ_U64(test, display_qr_capacity(1, display_qr_level_m), 16);
    CHECK_EQ_U64(test, display_qr_capacity(1, display_qr_level_h), 9);
    CHECK_EQ_U64(test, display_qr_capacity(7, display_qr_level_l), 156);
    CHECK_EQ_U64(test, display_qr_capacity(9, display_qr_level_m), 182);
    CHECK_EQ_U64(test, display_qr_capacity(10, display_qr_level_m), 0);
}

static bool function_one(uint32_t column, uint32_t row) {
    bool corners = (row < 9 && column < 9) || (row < 9 && column >= 13) || (row >= 13 && column < 9);
    return corners || row == 6 || column == 6;
}

static bool mask_rule(uint32_t mask, uint32_t column, uint32_t row) {
    uint32_t product = column * row;
    switch (mask) {
    case 0: return (column + row) % 2 == 0;
    case 1: return row % 2 == 0;
    case 2: return column % 3 == 0;
    case 3: return (column + row) % 3 == 0;
    case 4: return (column / 3 + row / 2) % 2 == 0;
    case 5: return product % 2 + product % 3 == 0;
    case 6: return (product % 2 + product % 3) % 2 == 0;
    default: return ((column + row) % 2 + product % 3) % 2 == 0;
    }
}

static void read_module(uint32_t column, uint32_t row, uint8_t *codewords, uint32_t *bit) {
    if (function_one(column, row) || *bit >= codewords_one * 8) {
        return;
    }
    bool dark = display_qr_module(&symbol, column, row) != mask_rule(symbol.mask, column, row);
    codewords[*bit / 8] = (uint8_t)(codewords[*bit / 8] | (dark ? 0x80u >> (*bit % 8) : 0));
    *bit += 1;
}

static void read_codewords(uint8_t *codewords) {
    uint32_t bit = 0;
    memset(codewords, 0, codewords_one);
    for (uint32_t right = side_one - 1; right >= 1 && right < side_one; right -= 2) {
        right = right == 6 ? 5 : right;
        for (uint32_t step = 0; step < side_one * 2; step++) {
            uint32_t row = ((right + 1) & 2) == 0 ? side_one - 1 - step / 2 : step / 2;
            read_module(right - step % 2, row, codewords, &bit);
        }
    }
}

static uint32_t format_read(void) {
    uint32_t bits = 0;
    for (uint32_t i = 0; i < 15; i++) {
        uint32_t column = i < 8 ? side_one - 1 - i : 8;
        uint32_t row = i < 8 ? 8 : side_one - 15 + i;
        bits |= display_qr_module(&symbol, column, row) ? 1u << i : 0;
    }
    return bits;
}

static void a_symbol_reads_back(ctest_t *test) {
    uint8_t codewords[codewords_one];
    uint8_t ecc[display_qr_ecc_cap];
    const uint8_t start[4] = {0x40, 0x14, 0x10, 0xEC};
    CHECK(test, display_qr_encode((const uint8_t *)"A", 1, display_qr_level_m, &symbol));
    CHECK_EQ_U64(test, format_read(), display_qr_format_bits(display_qr_level_m, symbol.mask));
    read_codewords(codewords);
    CHECK_EQ_MEM(test, codewords, 4, start, 4);
    display_qr_reed_solomon(codewords, data_one, ecc_one, ecc);
    CHECK_EQ_MEM(test, codewords + data_one, ecc_one, ecc, ecc_one);
}

static void the_function_patterns_are_placed(ctest_t *test) {
    CHECK(test, display_qr_encode((const uint8_t *)"A", 1, display_qr_level_m, &symbol));
    CHECK(test, symbol.version == 1 && symbol.side == side_one && symbol.mask < display_qr_masks);
}

static void the_finder_corners_are_dark(ctest_t *test) {
    CHECK(test, display_qr_encode((const uint8_t *)"A", 1, display_qr_level_m, &symbol));
    CHECK(test, display_qr_module(&symbol, 0, 0) && display_qr_module(&symbol, 20, 0) && display_qr_module(&symbol, 0, 20));
    CHECK(test, !display_qr_module(&symbol, 7, 7) && display_qr_module(&symbol, 8, 13) && display_qr_module(&symbol, 8, 6));
}

static void every_mask_reads_back(ctest_t *test) {
    uint8_t codewords[codewords_one];
    for (uint32_t mask = 0; mask < display_qr_masks; mask++) {
        CHECK(test, display_qr_encode((const uint8_t *)"A", 1, display_qr_level_m | (mask + 1) << display_qr_mask_shift, &symbol));
        CHECK_EQ_U64(test, symbol.mask, mask);
        read_codewords(codewords);
        CHECK_EQ_U64(test, codewords[1], 0x14);
    }
}

static void the_largest_symbols_stop(ctest_t *test) {
    memset(payload, 'x', buffer_bytes);
    CHECK(test, display_qr_encode(payload, 180, display_qr_level_m, &symbol) && symbol.side == 53 && symbol.version == 9);
    CHECK(test, !display_qr_encode(payload, 181, display_qr_level_m, &symbol));
}

static void sizes_grow(ctest_t *test) {
    memset(payload, 'x', buffer_bytes);
    CHECK(test, display_qr_encode(payload, 17, display_qr_level_l, &symbol) && symbol.version == 1);
    CHECK(test, display_qr_encode(payload, 18, display_qr_level_l, &symbol) && symbol.version == 2);
}

static void level_h_grows_later(ctest_t *test) {
    memset(payload, 'x', buffer_bytes);
    CHECK(test, display_qr_encode(payload, 84, display_qr_level_h, &symbol) && symbol.version == 8);
    CHECK(test, display_qr_module(&symbol, 44, 4) && !display_qr_module(&symbol, 53, 0));
    CHECK(test, display_qr_encode(payload, 85, display_qr_level_h, &symbol) && symbol.version == 9);
}

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void text_property(uint32_t component, uint32_t key, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = component;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void open_surface(void) {
    RecordsWriter writer;
    announce(display_package()->catalog_hash);
    (void)jui_engine_register(&engine, display_package());
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = display_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
}

static void open_qrcode(const char *value) {
    RecordsWriter writer;
    open_surface();
    records_writer_open(&writer, buffer, buffer_bytes, 3);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = 0;
    component->catalog = display_slot;
    component->type = 4;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
    text_property(0, 0, value);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static uint32_t measure_qrcode_evals(const char *sample) {
    open_qrcode(sample);
    uint32_t before = engine.frame.text_evals;
    display_package()->components[4].paint(0, sdk_point(0, 0), sdk_size(160, 160));
    return engine.frame.text_evals - before;
}

static void qrcode_text_evals_do_not_grow_with_length(ctest_t *test) {
    static const char sample[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    uint32_t short_evals = measure_qrcode_evals("a");
    uint32_t long_evals = measure_qrcode_evals(sample);
    CHECK(test, engine.frame.nodes > 0);
    CHECK_EQ_U64(test, long_evals, short_evals);
}

static void send_viewport(uint32_t seq) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 400;
    viewport->height = 300;
    viewport->scale = jui_scale_unit;
    apply(&writer);
}

static void send_icon(uint32_t seq, int32_t icon) {
    if (icon < 0) {
        return;
    }
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *mark = records_writer_start(&writer, records_kind_property, 0);
    mark->key = display_tree_item_icon_slot;
    mark->value = records_value_number;
    mark->number = icon;
    apply(&writer);
}

static void send_item_label(uint32_t seq, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = display_tree_item_label_slot;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void paint_tree_item(int32_t icon) {
    RecordsWriter writer;
    open_surface();
    send_viewport(3);
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->catalog = display_slot;
    component->type = display_tree_item_kind;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
    send_item_label(5, "Bar");
    send_icon(6, icon);
    jui_engine_frame(&engine);
}

static void check_drawn_icon(ctest_t *test, int32_t icon, bool expects, uint32_t expected) {
    paint_tree_item(icon);
    uint32_t found = 0;
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_icon) {
            found++;
            drawn = engine.frame.draws[i].style >> sdk_pack_shift;
        }
    }
    CHECK_EQ_U64(test, found, expects ? 1 : 0);
    CHECK(test, !expects || drawn == expected);
}

static void tree_item_signs_map_to_the_icon_font(ctest_t *test) {
    check_drawn_icon(test, icon_local_bar_enum, true, icon_local_bar_index);
    check_drawn_icon(test, icon_warning_enum, true, icon_warning_index);
    check_drawn_icon(test, 1, true, icon_account_index);
    check_drawn_icon(test, -1, false, 0);
    check_drawn_icon(test, 0, false, 0);
    check_drawn_icon(test, icon_unknown_enum, false, 0);
}

static void send_tree_node(uint32_t seq, uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->catalog = display_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void send_item_name(uint32_t seq, uint32_t slot, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = slot;
    record->key = display_tree_item_label_slot;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void send_tree_kids(uint32_t seq) {
    const uint32_t kids[] = {1, 2};
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, seq);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, (uint32_t)sizeof kids);
    apply(&writer);
}

static void tree_item_letter_skips_space_and_moves(ctest_t *test) {
    open_surface();
    send_viewport(3);
    send_tree_node(4, 0, 0, "root");
    send_tree_node(5, 1, display_tree_item_kind, "a");
    send_tree_node(6, 2, display_tree_item_kind, "b");
    send_item_name(7, 1, "Alpha");
    send_item_name(8, 2, " Beta");
    send_tree_kids(9);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    const SdkComponent *item = &display_package()->components[display_tree_item_kind];
    CHECK_EQ_U64(test, item->event(1, sdk_event_text, ' '), 0);
    CHECK_EQ_U64(test, item->event(1, sdk_event_text, 0), 0);
    CHECK_EQ_U64(test, item->event(1, sdk_event_text, 'z'), 0);
    CHECK_EQ_U64(test, item->event(1, sdk_event_text, 'a'), 0);
    CHECK_EQ_U64(test, item->event(2, sdk_event_text, 'a'), 1);
    CHECK_EQ_U64(test, engine.focus.row, 1);
}

CTEST_SUITE("display",
            { "tree_item_letter_skips_space_and_moves", tree_item_letter_skips_space_and_moves },
            { "tree_item_signs_map_to_the_icon_font", tree_item_signs_map_to_the_icon_font },
            { "qrcode_text_evals_do_not_grow_with_length", qrcode_text_evals_do_not_grow_with_length },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_display_to_its_catalog", the_core_binds_display_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "reed_solomon_matches_the_hello_world_example", reed_solomon_matches_the_hello_world_example },
            { "format_and_version_bits_match_the_tables", format_and_version_bits_match_the_tables },
            { "capacities_follow_the_standard", capacities_follow_the_standard },
            { "a_symbol_reads_back", a_symbol_reads_back },
            { "every_mask_reads_back", every_mask_reads_back },
            { "the_function_patterns_are_placed", the_function_patterns_are_placed },
            { "the_finder_corners_are_dark", the_finder_corners_are_dark },
            { "level_h_grows_later", level_h_grows_later },
            { "the_largest_symbols_stop", the_largest_symbols_stop },
            { "sizes_grow", sizes_grow })
