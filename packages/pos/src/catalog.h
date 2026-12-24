#ifndef JUI_PACKAGES_POS_SRC_CATALOG_H
#define JUI_PACKAGES_POS_SRC_CATALOG_H

#define pos_catalog_hash 0xb4ade21eu

enum {
    pos_keypad = 0,
    pos_product_grid = 1,
    pos_product_tile = 2,
    pos_cart_line = 3,
    pos_kind_count = 4
};

enum {
    pos_keypad_value = 0,
    pos_keypad_keys = 1,
    pos_keypad_max = 2,
    pos_keypad_action = 3,
    pos_keypad_label = 4,
    pos_keypad_currency = 5,
    pos_keypad_locale = 6,
    pos_product_grid_columns = 0,
    pos_product_tile_label = 0,
    pos_product_tile_price = 1,
    pos_product_tile_icon = 2,
    pos_product_tile_badge = 3,
    pos_product_tile_disabled = 4,
    pos_product_tile_action = 5,
    pos_cart_line_label = 0,
    pos_cart_line_quantity = 1,
    pos_cart_line_price = 2,
    pos_cart_line_note = 3,
    pos_cart_line_min = 4,
    pos_cart_line_action = 5,
};

#endif
