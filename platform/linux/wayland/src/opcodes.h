#ifndef JUI_PLATFORM_LINUX_WAYLAND_OPCODES_H
#define JUI_PLATFORM_LINUX_WAYLAND_OPCODES_H

enum { wl_display_version = 1 };
enum { wl_display_sync = 0, wl_display_get_registry = 1 };
enum { wl_display_error_event = 0, wl_display_delete_id_event = 1 };
enum { wl_registry_version = 1 };
enum { wl_registry_bind = 0 };
enum { wl_registry_global_event = 0, wl_registry_global_remove_event = 1 };
enum { wl_callback_version = 1 };
enum { wl_callback_done_event = 0 };
enum { wl_compositor_version = 6 };
enum { wl_compositor_create_surface = 0, wl_compositor_create_region = 1 };
enum { wl_shm_pool_version = 2 };
enum { wl_shm_pool_create_buffer = 0, wl_shm_pool_destroy = 1, wl_shm_pool_resize = 2 };
enum { wl_shm_version = 2 };
enum { wl_shm_create_pool = 0, wl_shm_release = 1 };
enum { wl_shm_format_event = 0 };
enum { wl_buffer_version = 1 };
enum { wl_buffer_destroy = 0 };
enum { wl_buffer_release_event = 0 };
enum { wl_data_offer_version = 3 };
enum { wl_data_offer_accept = 0, wl_data_offer_receive = 1, wl_data_offer_destroy = 2, wl_data_offer_finish = 3, wl_data_offer_set_actions = 4 };
enum { wl_data_offer_offer_event = 0, wl_data_offer_source_actions_event = 1, wl_data_offer_action_event = 2 };
enum { wl_data_source_version = 3 };
enum { wl_data_source_offer = 0, wl_data_source_destroy = 1, wl_data_source_set_actions = 2 };
enum { wl_data_source_target_event = 0, wl_data_source_send_event = 1, wl_data_source_cancelled_event = 2,
    wl_data_source_dnd_drop_performed_event = 3, wl_data_source_dnd_finished_event = 4, wl_data_source_action_event = 5 };
enum { wl_data_device_version = 3 };
enum { wl_data_device_start_drag = 0, wl_data_device_set_selection = 1, wl_data_device_release = 2 };
enum { wl_data_device_data_offer_event = 0, wl_data_device_enter_event = 1, wl_data_device_leave_event = 2, wl_data_device_motion_event = 3,
    wl_data_device_drop_event = 4, wl_data_device_selection_event = 5 };
enum { wl_data_device_manager_version = 3 };
enum { wl_data_device_manager_create_data_source = 0, wl_data_device_manager_get_data_device = 1 };
enum { wl_surface_version = 6 };
enum { wl_surface_destroy = 0, wl_surface_attach = 1, wl_surface_damage = 2, wl_surface_frame = 3, wl_surface_set_opaque_region = 4,
    wl_surface_set_input_region = 5, wl_surface_commit = 6, wl_surface_set_buffer_transform = 7, wl_surface_set_buffer_scale = 8,
    wl_surface_damage_buffer = 9, wl_surface_offset = 10 };
enum { wl_surface_enter_event = 0, wl_surface_leave_event = 1, wl_surface_preferred_buffer_scale_event = 2,
    wl_surface_preferred_buffer_transform_event = 3 };
enum { wl_seat_version = 10 };
enum { wl_seat_get_pointer = 0, wl_seat_get_keyboard = 1, wl_seat_get_touch = 2, wl_seat_release = 3 };
enum { wl_seat_capabilities_event = 0, wl_seat_name_event = 1 };
enum { wl_seat_capability_pointer = 1, wl_seat_capability_keyboard = 2, wl_seat_capability_touch = 4 };
enum { wl_pointer_version = 10 };
enum { wl_pointer_set_cursor = 0, wl_pointer_release = 1 };
enum { wl_pointer_enter_event = 0, wl_pointer_leave_event = 1, wl_pointer_motion_event = 2, wl_pointer_button_event = 3, wl_pointer_axis_event = 4,
    wl_pointer_frame_event = 5, wl_pointer_axis_source_event = 6, wl_pointer_axis_stop_event = 7, wl_pointer_axis_discrete_event = 8,
    wl_pointer_axis_value120_event = 9, wl_pointer_axis_relative_direction_event = 10 };
enum { wl_pointer_button_state_released = 0, wl_pointer_button_state_pressed = 1 };
enum { wl_pointer_axis_vertical_scroll = 0, wl_pointer_axis_horizontal_scroll = 1 };
enum { wl_keyboard_version = 10 };
enum { wl_keyboard_release = 0 };
enum { wl_keyboard_keymap_event = 0, wl_keyboard_enter_event = 1, wl_keyboard_leave_event = 2, wl_keyboard_key_event = 3,
    wl_keyboard_modifiers_event = 4, wl_keyboard_repeat_info_event = 5 };
enum { wl_keyboard_keymap_format_no_keymap = 0, wl_keyboard_keymap_format_xkb_v1 = 1 };
enum { wl_keyboard_key_state_released = 0, wl_keyboard_key_state_pressed = 1, wl_keyboard_key_state_repeated = 2 };
enum { xdg_wm_base_version = 7 };
enum { xdg_wm_base_destroy = 0, xdg_wm_base_create_positioner = 1, xdg_wm_base_get_xdg_surface = 2, xdg_wm_base_pong = 3 };
enum { xdg_wm_base_ping_event = 0 };
enum { xdg_surface_version = 7 };
enum { xdg_surface_destroy = 0, xdg_surface_get_toplevel = 1, xdg_surface_get_popup = 2, xdg_surface_set_window_geometry = 3,
    xdg_surface_ack_configure = 4 };
enum { xdg_surface_configure_event = 0 };
enum { xdg_toplevel_version = 7 };
enum { xdg_toplevel_destroy = 0, xdg_toplevel_set_parent = 1, xdg_toplevel_set_title = 2, xdg_toplevel_set_app_id = 3,
    xdg_toplevel_show_window_menu = 4, xdg_toplevel_move = 5, xdg_toplevel_resize = 6, xdg_toplevel_set_max_size = 7, xdg_toplevel_set_min_size = 8,
    xdg_toplevel_set_maximized = 9, xdg_toplevel_unset_maximized = 10, xdg_toplevel_set_fullscreen = 11, xdg_toplevel_unset_fullscreen = 12,
    xdg_toplevel_set_minimized = 13 };
enum { xdg_toplevel_configure_event = 0, xdg_toplevel_close_event = 1, xdg_toplevel_configure_bounds_event = 2,
    xdg_toplevel_wm_capabilities_event = 3 };
enum { xdg_toplevel_resize_edge_none = 0, xdg_toplevel_resize_edge_top = 1, xdg_toplevel_resize_edge_bottom = 2, xdg_toplevel_resize_edge_left = 4,
    xdg_toplevel_resize_edge_top_left = 5, xdg_toplevel_resize_edge_bottom_left = 6, xdg_toplevel_resize_edge_right = 8,
    xdg_toplevel_resize_edge_top_right = 9, xdg_toplevel_resize_edge_bottom_right = 10 };
enum { xdg_toplevel_state_maximized = 1, xdg_toplevel_state_fullscreen = 2, xdg_toplevel_state_resizing = 3, xdg_toplevel_state_activated = 4,
    xdg_toplevel_state_tiled_left = 5, xdg_toplevel_state_tiled_right = 6, xdg_toplevel_state_tiled_top = 7, xdg_toplevel_state_tiled_bottom = 8,
    xdg_toplevel_state_suspended = 9, xdg_toplevel_state_constrained_left = 10, xdg_toplevel_state_constrained_right = 11,
    xdg_toplevel_state_constrained_top = 12, xdg_toplevel_state_constrained_bottom = 13 };
enum { wp_viewporter_version = 1 };
enum { wp_viewporter_destroy = 0, wp_viewporter_get_viewport = 1 };
enum { wp_viewport_version = 1 };
enum { wp_viewport_destroy = 0, wp_viewport_set_source = 1, wp_viewport_set_destination = 2 };
enum { wp_fractional_scale_manager_v1_version = 1 };
enum { wp_fractional_scale_manager_v1_destroy = 0, wp_fractional_scale_manager_v1_get_fractional_scale = 1 };
enum { wp_fractional_scale_v1_version = 1 };
enum { wp_fractional_scale_v1_destroy = 0 };
enum { wp_fractional_scale_v1_preferred_scale_event = 0 };
enum { zwp_text_input_v3_version = 1 };
enum { zwp_text_input_v3_destroy = 0, zwp_text_input_v3_enable = 1, zwp_text_input_v3_disable = 2, zwp_text_input_v3_set_surrounding_text = 3,
    zwp_text_input_v3_set_text_change_cause = 4, zwp_text_input_v3_set_content_type = 5, zwp_text_input_v3_set_cursor_rectangle = 6,
    zwp_text_input_v3_commit = 7 };
enum { zwp_text_input_v3_enter_event = 0, zwp_text_input_v3_leave_event = 1, zwp_text_input_v3_preedit_string_event = 2,
    zwp_text_input_v3_commit_string_event = 3, zwp_text_input_v3_delete_surrounding_text_event = 4, zwp_text_input_v3_done_event = 5 };
enum { zwp_text_input_v3_change_cause_input_method = 0, zwp_text_input_v3_change_cause_other = 1 };
enum { zwp_text_input_v3_content_purpose_normal = 0, zwp_text_input_v3_content_purpose_alpha = 1, zwp_text_input_v3_content_purpose_digits = 2,
    zwp_text_input_v3_content_purpose_number = 3, zwp_text_input_v3_content_purpose_phone = 4, zwp_text_input_v3_content_purpose_url = 5,
    zwp_text_input_v3_content_purpose_email = 6, zwp_text_input_v3_content_purpose_name = 7, zwp_text_input_v3_content_purpose_password = 8,
    zwp_text_input_v3_content_purpose_pin = 9, zwp_text_input_v3_content_purpose_date = 10, zwp_text_input_v3_content_purpose_time = 11,
    zwp_text_input_v3_content_purpose_datetime = 12, zwp_text_input_v3_content_purpose_terminal = 13 };
enum { zwp_text_input_manager_v3_version = 1 };
enum { zwp_text_input_manager_v3_destroy = 0, zwp_text_input_manager_v3_get_text_input = 1 };
enum { wp_cursor_shape_manager_v1_version = 2 };
enum { wp_cursor_shape_manager_v1_destroy = 0, wp_cursor_shape_manager_v1_get_pointer = 1, wp_cursor_shape_manager_v1_get_tablet_tool_v2 = 2 };
enum { wp_cursor_shape_device_v1_version = 2 };
enum { wp_cursor_shape_device_v1_destroy = 0, wp_cursor_shape_device_v1_set_shape = 1 };
enum { wp_cursor_shape_device_v1_shape_default = 1, wp_cursor_shape_device_v1_shape_context_menu = 2, wp_cursor_shape_device_v1_shape_help = 3,
    wp_cursor_shape_device_v1_shape_pointer = 4, wp_cursor_shape_device_v1_shape_progress = 5, wp_cursor_shape_device_v1_shape_wait = 6,
    wp_cursor_shape_device_v1_shape_cell = 7, wp_cursor_shape_device_v1_shape_crosshair = 8, wp_cursor_shape_device_v1_shape_text = 9,
    wp_cursor_shape_device_v1_shape_vertical_text = 10, wp_cursor_shape_device_v1_shape_alias = 11, wp_cursor_shape_device_v1_shape_copy = 12,
    wp_cursor_shape_device_v1_shape_move = 13, wp_cursor_shape_device_v1_shape_no_drop = 14, wp_cursor_shape_device_v1_shape_not_allowed = 15,
    wp_cursor_shape_device_v1_shape_grab = 16, wp_cursor_shape_device_v1_shape_grabbing = 17, wp_cursor_shape_device_v1_shape_e_resize = 18,
    wp_cursor_shape_device_v1_shape_n_resize = 19, wp_cursor_shape_device_v1_shape_ne_resize = 20, wp_cursor_shape_device_v1_shape_nw_resize = 21,
    wp_cursor_shape_device_v1_shape_s_resize = 22, wp_cursor_shape_device_v1_shape_se_resize = 23, wp_cursor_shape_device_v1_shape_sw_resize = 24,
    wp_cursor_shape_device_v1_shape_w_resize = 25, wp_cursor_shape_device_v1_shape_ew_resize = 26, wp_cursor_shape_device_v1_shape_ns_resize = 27,
    wp_cursor_shape_device_v1_shape_nesw_resize = 28, wp_cursor_shape_device_v1_shape_nwse_resize = 29,
    wp_cursor_shape_device_v1_shape_col_resize = 30, wp_cursor_shape_device_v1_shape_row_resize = 31,
    wp_cursor_shape_device_v1_shape_all_scroll = 32, wp_cursor_shape_device_v1_shape_zoom_in = 33, wp_cursor_shape_device_v1_shape_zoom_out = 34,
    wp_cursor_shape_device_v1_shape_dnd_ask = 35, wp_cursor_shape_device_v1_shape_all_resize = 36 };

#endif
