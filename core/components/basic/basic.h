#ifndef JUI_CORE_COMPONENTS_BASIC_BASIC_H
#define JUI_CORE_COMPONENTS_BASIC_BASIC_H

#include "core/sdk/sdk.h"

enum {
    jui_basic_text = 0,
    jui_basic_row = 1,
    jui_basic_column = 2,
    jui_basic_list = 3,
    jui_basic_card = 4,
    jui_basic_divider = 5,
    jui_basic_button = 6,
    jui_basic_text_field = 7,
    jui_basic_check_box = 8,
    jui_basic_icon = 9,
    jui_basic_image = 10,
    jui_basic_slider = 11,
    jui_basic_date_time = 12,
    jui_basic_choice_picker = 13,
    jui_basic_tabs = 14,
    jui_basic_modal = 15,
    jui_basic_video = 16,
    jui_basic_audio = 17,
    jui_basic_kind_count = 18
};

enum {
    jui_basic_text_text = 0,
    jui_basic_text_variant = 1,
    jui_basic_text_verbatim = 2,
    jui_basic_text_tone = 3,
    jui_basic_text_strong = 4,
    jui_basic_text_size = 5,
    jui_basic_stack_justify = 0,
    jui_basic_stack_align = 1,
    jui_basic_column_rows = 2,
    jui_basic_column_row_lines = 3,
    jui_basic_column_shown = 4,
    jui_basic_list_direction = 0,
    jui_basic_list_align = 1,
    jui_basic_list_rows = 2,
    jui_basic_list_row_lines = 3,
    jui_basic_card_tone = 0,
    jui_basic_divider_axis = 0,
    jui_basic_button_variant = 0,
    jui_basic_button_action = 1,
    jui_basic_button_checks = 2,
    jui_basic_button_busy = 3,
    jui_basic_button_busy_on_press = 4,
    jui_basic_button_tone = 5,
    jui_basic_field_label = 0,
    jui_basic_field_value = 1,
    jui_basic_field_placeholder = 2,
    jui_basic_field_variant = 3,
    jui_basic_field_read_only = 4,
    jui_basic_field_max_length = 5,
    jui_basic_field_disabled = 6,
    jui_basic_field_checks = 8,
    jui_basic_check_label = 0,
    jui_basic_check_value = 1,
    jui_basic_check_disabled = 2,
    jui_basic_check_checks = 3,
    jui_basic_icon_name = 0,
    jui_basic_icon_tone = 1,
    jui_basic_divider_vertical = 2,
    jui_basic_image_url = 0,
    jui_basic_image_description = 1,
    jui_basic_image_fit = 2,
    jui_basic_image_variant = 3,
    jui_basic_slider_label = 0,
    jui_basic_slider_min = 1,
    jui_basic_slider_max = 2,
    jui_basic_slider_value = 3,
    jui_basic_slider_steps = 4,
    jui_basic_slider_disabled = 5,
    jui_basic_slider_checks = 6,
    jui_basic_date_value = 0,
    jui_basic_date_enable_date = 1,
    jui_basic_date_enable_time = 2,
    jui_basic_date_min = 3,
    jui_basic_date_max = 4,
    jui_basic_date_label = 5,
    jui_basic_date_disabled = 6,
    jui_basic_date_checks = 8,
    jui_basic_choice_label = 0,
    jui_basic_choice_variant = 1,
    jui_basic_choice_options = 2,
    jui_basic_choice_value = 3,
    jui_basic_choice_display = 4,
    jui_basic_choice_filterable = 5,
    jui_basic_choice_checks = 6,
    jui_basic_choice_disabled = 8,
    jui_basic_tabs_tabs = 0,
    jui_basic_media_url = 0,
    jui_basic_video_poster = 1,
    jui_basic_audio_description = 1
};

enum {
    jui_basic_variant_default = 1,
    jui_basic_variant_primary = 2,
    jui_basic_variant_borderless = 3,
    jui_basic_field_short = 1,
    jui_basic_field_long = 2,
    jui_basic_field_number = 3,
    jui_basic_field_obscured = 4,
    jui_basic_text_body = 1,
    jui_basic_text_caption = 2,
    jui_basic_image_contain = 1,
    jui_basic_image_cover = 2,
    jui_basic_image_fill = 3,
    jui_basic_image_none = 4,
    jui_basic_image_scale_down = 5,
    jui_basic_image_icon = 1,
    jui_basic_image_avatar = 2,
    jui_basic_image_small = 3,
    jui_basic_image_medium = 4,
    jui_basic_image_large = 5,
    jui_basic_image_header = 6,
    jui_basic_choice_multiple = 1,
    jui_basic_choice_exclusive = 2,
    jui_basic_choice_checkbox = 1,
    jui_basic_choice_chips = 2
};

typedef struct {
    uint16_t name;
    uint8_t slot;
    uint8_t value_count;
    uint16_t values;
} JuiBasicProperty;

typedef struct {
    uint16_t name;
    uint8_t first;
    uint8_t count;
} JuiBasicType;

enum {
    jui_basic_icon_name_count = 59,
    jui_basic_tone_count = 5,
    jui_basic_size_count = 2,
    jui_basic_icon_values = 0,
    jui_basic_tone_values = 492,
    jui_basic_size_values = 527
};
extern const char jui_basic_names_text[];
extern const char jui_basic_catalog_id[];
extern const JuiBasicProperty jui_basic_properties[];
extern const JuiBasicType jui_basic_types[jui_basic_kind_count];
extern const SdkComponent jui_basic_components[jui_basic_kind_count];
extern const SdkPackage jui_basic_package;

#endif
