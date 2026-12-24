#ifndef JUI_PACKAGES_DISPLAY_SRC_CATALOG_H
#define JUI_PACKAGES_DISPLAY_SRC_CATALOG_H

#define display_catalog_hash 0x9c00e847u

enum {
    display_tree = 0,
    display_tree_item = 1,
    display_timeline = 2,
    display_timeline_item = 3,
    display_qrcode = 4,
    display_picture = 5,
    display_kind_count = 6
};

enum {
    display_tree_selection = 0,
    display_tree_lines = 1,
    display_tree_action = 2,
    display_tree_item_label = 0,
    display_tree_item_key = 1,
    display_tree_item_icon = 2,
    display_tree_item_expanded = 3,
    display_timeline_mode = 0,
    display_timeline_pending = 1,
    display_timeline_reverse = 2,
    display_timeline_item_time = 0,
    display_timeline_item_title = 1,
    display_timeline_item_variant = 2,
    display_qrcode_value = 0,
    display_qrcode_level = 1,
    display_qrcode_size = 2,
    display_qrcode_label = 3,
    display_picture_url = 0,
    display_picture_description = 1,
    display_picture_ratio = 2,
    display_picture_fit = 3,
};

enum {
    display_timeline_mode_start = 1,
    display_timeline_mode_alternate = 2,
    display_timeline_item_variant_default = 1,
    display_timeline_item_variant_success = 2,
    display_timeline_item_variant_warning = 3,
    display_timeline_item_variant_error = 4,
    display_qrcode_level_l = 1,
    display_qrcode_level_m = 2,
    display_qrcode_level_q = 3,
    display_qrcode_level_h = 4,
    display_picture_fit_contain = 1,
    display_picture_fit_cover = 2,
    display_picture_fit_fill = 3,
    display_picture_fit_none = 4,
    display_picture_fit_scale_down = 5,
};

#endif
