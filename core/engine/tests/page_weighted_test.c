#include <stdio.h>

#include "core/frame/scroll.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme_axes.h"

enum {
    slot_root,
    slot_desk,
    slot_menu,
    slot_list,
    slot_item,
    slot_head,
    slot_other,
    slot_tall,
    slot_body,
    slot_text_base = 10,
    menu_entries = 6,
    list_entries = 40,
    tall_entries = 40,
    desk_width = 1440,
    desk_height = 900,
    phone_width = 390,
    phone_height = 844,
    safe_height = 766,
    keyboard_height = 450,
    short_height = 400,
    path_bytes = 32
};

static JuiEngine engine;
static char path[path_bytes];

static void set_theme(uint32_t theme, uint32_t density) {
    (void)jui_host_theme(theme, JUI_THEME_MODE_LIGHT, density);
}

static void add_items(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/rows/%u/name", i);
        kit_data_text(&engine, path, "Entry");
    }
}

static void add_texts(uint32_t parent, uint32_t first_slot, uint32_t count) {
    uint32_t children[tall_entries];
    for (uint32_t i = 0; i < count; i++) {
        uint32_t slot = first_slot + i;
        kit_component(&engine, slot, "line", "Text");
        kit_text(&engine, slot, "text", "Entry");
        children[i] = slot;
    }
    kit_children(&engine, parent, children, count);
}

static void start_page(const char *root_kind, uint32_t width, uint32_t height, uint32_t device) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, height);
    engine.viewport_record.device |= device;
    jui_host_phone((device & records_device_phone) != 0);
    kit_component(&engine, slot_root, "root", root_kind);
}

static void add_list(uint32_t slot, bool weighted, uint32_t count) {
    kit_component(&engine, slot, "items", "List");
    if (weighted) {
        kit_number(&engine, slot, "weight", 1);
    }
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_template(&engine, slot, slot_item, "/rows");
    add_items(count);
}

enum Content { content_list, content_weighted_list, content_column };

typedef struct Desk {
    uint32_t width;
    uint32_t height;
    uint32_t device;
    enum Content content;
    uint32_t count;
    bool desktop;
} Desk;

static void add_content(const Desk *desk) {
    if (desk->content == content_column) {
        kit_component(&engine, slot_list, "items", "Column");
        add_texts(slot_list, slot_text_base + menu_entries, desk->count);
        return;
    }
    add_list(slot_list, desk->content == content_weighted_list, desk->count);
}

static void build_desk(Desk desk) {
    static const uint32_t root_children[] = {slot_desk};
    static const uint32_t desk_children[] = {slot_menu, slot_list};
    start_page("Column", desk.width, desk.height, desk.device);
    if (desk.desktop) {
        kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    }
    kit_component(&engine, slot_desk, "desk", "Row");
    kit_number(&engine, slot_desk, "weight", 1);
    kit_component(&engine, slot_menu, "menu", "Column");
    add_texts(slot_menu, slot_text_base, menu_entries);
    add_content(&desk);
    kit_children(&engine, slot_desk, desk_children, 2);
    kit_children(&engine, slot_root, root_children, 1);
    jui_engine_frame(&engine);
}

static void build_nested_desk(bool use_list) {
    static const uint32_t root_children[] = {slot_desk};
    static const uint32_t desk_children[] = {slot_menu, slot_body};
    static const uint32_t body_children[] = {slot_list};
    start_page("Column", desk_width, desk_height, records_device_window);
    kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    kit_component(&engine, slot_desk, "desk", "Row");
    kit_number(&engine, slot_desk, "weight", 1);
    kit_component(&engine, slot_menu, "menu", "Column");
    add_texts(slot_menu, slot_text_base, menu_entries);
    kit_component(&engine, slot_body, "body", "Column");
    kit_number(&engine, slot_body, "weight", 1);
    if (use_list) {
        add_list(slot_list, true, list_entries);
    } else {
        kit_component(&engine, slot_list, "items", "Column");
        add_texts(slot_list, slot_text_base + menu_entries, tall_entries);
    }
    kit_children(&engine, slot_body, body_children, 1);
    kit_children(&engine, slot_desk, desk_children, 2);
    kit_children(&engine, slot_root, root_children, 1);
    jui_engine_frame(&engine);
}

static uint32_t top_of(uint32_t slot) {
    return sdk_top(engine.frame.point[kit_node_of(&engine, slot)]);
}

static uint32_t left_of(uint32_t slot) {
    return sdk_left(engine.frame.point[kit_node_of(&engine, slot)]);
}

static uint32_t width_of(uint32_t slot) {
    return sdk_width(engine.frame.size[kit_node_of(&engine, slot)]);
}

static uint32_t height_of(uint32_t slot) {
    return sdk_height(engine.frame.size[kit_node_of(&engine, slot)]);
}

static const JuiScroll *scroll_of(uint32_t slot) {
    return jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot));
}

static void check_list_desk(ctest_t *test, uint32_t height, uint32_t pad) {
    const JuiScroll *list_scroll = scroll_of(slot_list);
    CHECK_EQ_U64(test, height_of(slot_root), height);
    CHECK_EQ_U64(test, top_of(slot_desk), pad);
    CHECK_EQ_U64(test, height_of(slot_desk), height - pad * 2);
    CHECK(test, scroll_of(slot_root) == 0);
    CHECK(test, scroll_of(slot_desk) == 0);
    CHECK(test, list_scroll != 0 && sdk_height(list_scroll->rect.size) == height - pad * 2);
}

static void check_desk_variants(ctest_t *test, uint32_t pad) {
    static const char *const justifies[] = {"start", "center", "end", "spaceBetween", "spaceAround", "spaceEvenly", "stretch"};
    build_desk((Desk){desk_width, desk_height, records_device_window, content_weighted_list, list_entries, false});
    check_list_desk(test, desk_height, pad);
    build_desk((Desk){desk_width, desk_height, records_device_window, content_weighted_list, list_entries, true});
    check_list_desk(test, desk_height, pad);
    build_desk((Desk){desk_width, desk_height, records_device_window, content_list, list_entries, false});
    check_list_desk(test, desk_height, pad);
    for (uint32_t i = 0; i < sizeof justifies / sizeof justifies[0]; i++) {
        kit_text(&engine, slot_root, "justify", justifies[i]);
        jui_engine_frame(&engine);
        check_list_desk(test, desk_height, pad);
    }
}

static void check_desk_scrolls(ctest_t *test, uint32_t pad) {
    const JuiScroll *desk_scroll = scroll_of(slot_desk);
    CHECK_EQ_U64(test, top_of(slot_desk), pad);
    CHECK(test, scroll_of(slot_root) == 0);
    CHECK(test, desk_scroll != 0 && sdk_height(desk_scroll->rect.size) == desk_height - pad * 2);
}

static void check_desk_stands(ctest_t *test, uint32_t pad) {
    CHECK_EQ_U64(test, top_of(slot_desk), pad);
    CHECK_EQ_U64(test, height_of(slot_desk), desk_height - pad * 2);
    CHECK(test, scroll_of(slot_root) == 0 && scroll_of(slot_desk) == 0);
}

static void check_desk_columns(ctest_t *test, uint32_t pad) {
    build_desk((Desk){desk_width, desk_height, records_device_window, content_column, tall_entries, false});
    check_desk_scrolls(test, pad);
    build_nested_desk(true);
    check_desk_stands(test, pad);
    build_nested_desk(false);
    check_desk_scrolls(test, pad);
    build_desk((Desk){desk_width, desk_height, records_device_window, content_column, menu_entries, false});
    check_desk_stands(test, pad);
}

static void a_weighted_row_gets_window_less_edges(ctest_t *test) {
    set_theme(JUI_THEME_ID_WORK, JUI_THEME_DENSITY_COMFORTABLE);
    uint32_t pad = jui_host_token(sdk_token_card_padding);
    CHECK_EQ_U64(test, pad, 16);
    check_desk_variants(test, pad);
    check_desk_columns(test, pad);
    set_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
    build_desk((Desk){desk_width, desk_height, records_device_window, content_weighted_list, list_entries, false});
    check_list_desk(test, desk_height, jui_host_token(sdk_token_card_padding));
    set_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_DENSITY_TOUCH);
    build_desk((Desk){phone_width, phone_height, records_device_window | records_device_phone, content_weighted_list, list_entries, false});
    check_list_desk(test, phone_height, jui_host_token(sdk_token_card_padding));
    set_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
}

static void build_shared(void) {
    static const uint32_t children[] = {slot_head, slot_desk, slot_other};
    static const uint32_t first_child[] = {slot_menu};
    static const uint32_t second_child[] = {slot_list};
    start_page("Column", desk_width, desk_height, records_device_window);
    kit_component(&engine, slot_head, "head", "Text");
    kit_text(&engine, slot_head, "text", "Header");
    kit_component(&engine, slot_desk, "first", "Row");
    kit_number(&engine, slot_desk, "weight", 1);
    kit_component(&engine, slot_menu, "menu", "Text");
    kit_text(&engine, slot_menu, "text", "One");
    kit_children(&engine, slot_desk, first_child, 1);
    kit_component(&engine, slot_other, "second", "Row");
    kit_number(&engine, slot_other, "weight", 2);
    add_list(slot_list, true, list_entries);
    kit_children(&engine, slot_other, second_child, 1);
    kit_children(&engine, slot_root, children, 3);
    jui_engine_frame(&engine);
}

static void two_weighted_children_share_the_window_less_edges(ctest_t *test) {
    set_theme(JUI_THEME_ID_WORK, JUI_THEME_DENSITY_COMFORTABLE);
    uint32_t pad = jui_host_token(sdk_token_card_padding);
    uint32_t gap = jui_host_token(sdk_token_gap);
    build_shared();
    uint32_t head_height = jui_host_token(sdk_token_line_height_body);
    uint32_t room = desk_height - pad * 2 - head_height - gap * 2;
    uint32_t first_height = room / 3;
    uint32_t second_height = (room * 2) / 3;
    CHECK_EQ_U64(test, top_of(slot_head), pad);
    CHECK_EQ_U64(test, height_of(slot_head), head_height);
    CHECK_EQ_U64(test, height_of(slot_desk), first_height);
    CHECK_EQ_U64(test, height_of(slot_other), second_height);
    CHECK(test, scroll_of(slot_root) == 0 && scroll_of(slot_desk) == 0 && scroll_of(slot_other) == 0);
    CHECK(test, scroll_of(slot_list) != 0 && sdk_height(scroll_of(slot_list)->rect.size) == second_height);
    set_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
}

static void tall_unweighted_children_scroll_the_page(ctest_t *test) {
    static const uint32_t children[] = {slot_tall, slot_desk};
    static const uint32_t desk_children[] = {slot_list};
    set_theme(JUI_THEME_ID_WORK, JUI_THEME_DENSITY_COMFORTABLE);
    uint32_t pad = jui_host_token(sdk_token_card_padding);
    uint32_t gap = jui_host_token(sdk_token_gap);
    uint32_t least = jui_host_token(sdk_token_control_height) * jui_weight_floor;
    start_page("Column", phone_width, short_height, records_device_window);
    kit_component(&engine, slot_tall, "tall", "Column");
    add_texts(slot_tall, slot_text_base, tall_entries);
    kit_component(&engine, slot_desk, "desk", "Row");
    kit_number(&engine, slot_desk, "weight", 1);
    add_list(slot_list, true, list_entries);
    kit_children(&engine, slot_desk, desk_children, 1);
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);

    const JuiScroll *root_scroll = scroll_of(slot_root);
    CHECK(test, root_scroll != 0);
    CHECK(test, height_of(slot_tall) > short_height);
    CHECK_EQ_U64(test, height_of(slot_desk), least);
    CHECK_EQ_U64(test, root_scroll->content, height_of(slot_tall) + gap + least + pad * 2);
    set_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
}

static void a_root_row_has_side_room_and_no_edges(ctest_t *test) {
    static const uint32_t children[] = {slot_menu, slot_list};
    set_theme(JUI_THEME_ID_WORK, JUI_THEME_DENSITY_COMFORTABLE);
    uint32_t pad = jui_host_token(sdk_token_card_padding);
    start_page("Row", desk_width, desk_height, records_device_window);
    kit_component(&engine, slot_menu, "menu", "Column");
    add_texts(slot_menu, slot_text_base, menu_entries);
    add_list(slot_list, true, list_entries);
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);

    uint32_t first_item = kit_first_item(&engine, kit_node_of(&engine, slot_list));
    CHECK_EQ_U64(test, top_of(slot_menu), 0);
    CHECK_EQ_U64(test, top_of(slot_list), 0);
    CHECK_EQ_U64(test, left_of(slot_menu), 0);
    CHECK_EQ_U64(test, left_of(slot_text_base), pad);
    CHECK_EQ_U64(test, left_of(slot_list) + width_of(slot_list), desk_width);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[first_item]) + sdk_width(engine.frame.size[first_item]), desk_width - pad);
    CHECK(test, scroll_of(slot_root) == 0);
    set_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
}

static void resize_phone(uint32_t height) {
    kit_viewport(&engine, phone_width, height);
    engine.viewport_record.device |= records_device_window | records_device_phone;
    jui_host_phone(true);
    jui_engine_frame(&engine);
}

static void without_page_and_with_safe_area_or_keyboard(ctest_t *test) {
    set_theme(JUI_THEME_ID_WORK, JUI_THEME_DENSITY_COMFORTABLE);
    build_desk((Desk){desk_width, desk_height, 0, content_weighted_list, list_entries, false});
    check_list_desk(test, desk_height, 0);

    build_desk((Desk){phone_width, phone_height, records_device_window | records_device_phone, content_weighted_list, list_entries, false});
    uint32_t phone_pad = jui_host_token(sdk_token_card_padding);
    check_list_desk(test, phone_height, phone_pad);

    resize_phone(safe_height);
    check_list_desk(test, safe_height, phone_pad);

    resize_phone(keyboard_height);
    check_list_desk(test, keyboard_height, phone_pad);

    resize_phone(phone_height);
    check_list_desk(test, phone_height, phone_pad);
    set_theme(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE);
}

CTEST_SUITE("page_weighted",
            { "a_weighted_row_gets_window_less_edges", a_weighted_row_gets_window_less_edges },
            { "two_weighted_children_share_the_window_less_edges", two_weighted_children_share_the_window_less_edges },
            { "tall_unweighted_children_scroll_the_page", tall_unweighted_children_scroll_the_page },
            { "a_root_row_has_side_room_and_no_edges", a_root_row_has_side_room_and_no_edges },
            { "without_page_and_with_safe_area_or_keyboard", without_page_and_with_safe_area_or_keyboard })
