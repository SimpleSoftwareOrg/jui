#ifndef JUI_PACKAGES_OVERLAY_SRC_CATALOG_H
#define JUI_PACKAGES_OVERLAY_SRC_CATALOG_H

enum {
    overlay_catalog_hash = 431973513
};

enum {
    overlay_dialog = 0,
    overlay_sheet = 1,
    overlay_popover = 2,
    overlay_tooltip = 3,
    overlay_toast = 4,
    overlay_menu = 5,
    overlay_menu_item = 6,
    overlay_context_menu = 7,
    overlay_kind_count = 8
};

enum {
    overlay_dialog_title = 0,
    overlay_dialog_open = 1,
    overlay_dialog_persistent = 2,
    overlay_sheet_title = 0,
    overlay_sheet_open = 1,
    overlay_sheet_side = 2,
    overlay_popover_open = 0,
    overlay_popover_placement = 1,
    overlay_tooltip_text = 0,
    overlay_tooltip_placement = 1,
    overlay_toast_message = 0,
    overlay_toast_variant = 1,
    overlay_toast_open = 2,
    overlay_toast_duration = 3,
    overlay_toast_action_label = 4,
    overlay_toast_action = 5,
    overlay_menu_open = 0,
    overlay_menu_placement = 1,
    overlay_menu_item_label = 0,
    overlay_menu_item_icon = 1,
    overlay_menu_item_shortcut = 2,
    overlay_menu_item_destructive = 3,
    overlay_menu_item_action = 4,
};

enum {
    overlay_sheet_side_bottom = 1,
    overlay_sheet_side_end = 2,
    overlay_popover_placement_below = 1,
    overlay_popover_placement_above = 2,
    overlay_popover_placement_start = 3,
    overlay_popover_placement_end = 4,
    overlay_tooltip_placement_below = 1,
    overlay_tooltip_placement_above = 2,
    overlay_tooltip_placement_start = 3,
    overlay_tooltip_placement_end = 4,
    overlay_toast_variant_info = 1,
    overlay_toast_variant_success = 2,
    overlay_toast_variant_warning = 3,
    overlay_toast_variant_error = 4,
    overlay_menu_placement_below = 1,
    overlay_menu_placement_above = 2,
    overlay_menu_placement_start = 3,
    overlay_menu_placement_end = 4,
};

#endif
