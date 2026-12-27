#ifndef JUI_PACKAGES_NAV_SRC_CATALOG_H
#define JUI_PACKAGES_NAV_SRC_CATALOG_H

#define nav_catalog_hash 0x5c5cd26bu

enum {
    nav_nav_host = 0,
    nav_nav_item = 1,
    nav_nav_bar = 2,
    nav_navigation_rail = 3,
    nav_drawer = 4,
    nav_breadcrumb = 5,
    nav_steps = 6,
    nav_list_detail = 7,
    nav_kind_count = 8
};

enum {
    nav_nav_host_route = 0,
    nav_nav_host_routes = 1,
    nav_nav_host_stack = 2,
    nav_nav_item_label = 0,
    nav_nav_item_icon = 1,
    nav_nav_item_route = 2,
    nav_nav_item_badge = 3,
    nav_nav_item_action = 4,
    nav_nav_item_mark = 5,
    nav_nav_item_foot = 6,
    nav_nav_bar_route = 0,
    nav_navigation_rail_route = 0,
    nav_drawer_route = 0,
    nav_drawer_variant = 1,
    nav_drawer_open = 2,
    nav_drawer_dense = 3,
    nav_drawer_note = 4,
    nav_breadcrumb_separator = 0,
    nav_steps_current = 0,
    nav_steps_direction = 1,
    nav_steps_status = 2,
    nav_list_detail_chosen = 0,
    nav_list_detail_list_width = 1,
};

enum {
    nav_nav_item_mark_none = 1,
    nav_nav_item_mark_warning = 2,
    nav_nav_item_mark_error = 3,
    nav_drawer_variant_permanent = 1,
    nav_drawer_variant_modal = 2,
    nav_breadcrumb_separator_slash = 1,
    nav_breadcrumb_separator_chevron = 2,
    nav_steps_direction_horizontal = 1,
    nav_steps_direction_vertical = 2,
    nav_steps_status_process = 1,
    nav_steps_status_error = 2,
    nav_steps_status_finish = 3,
};

#endif
