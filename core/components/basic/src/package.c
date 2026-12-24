#include "parts.h"

const SdkComponent jui_basic_components[jui_basic_kind_count] = {
    [jui_basic_text] = {0, basic_text_measure, basic_text_paint, 0, 0},
    [jui_basic_row] = {0, basic_row_measure, basic_row_paint, 0, 0},
    [jui_basic_column] = {0, basic_column_measure, basic_column_paint, 0, 0},
    [jui_basic_list] = {basic_list_constrain, basic_list_measure, basic_list_paint, 0, 0},
    [jui_basic_card] = {basic_card_constrain, basic_card_measure, basic_card_paint, 0, 0},
    [jui_basic_divider] = {0, basic_divider_measure, basic_divider_paint, 0, 0},
    [jui_basic_button] = {basic_button_constrain, basic_button_measure, basic_button_paint, basic_button_event, 0},
    [jui_basic_text_field] = {0, basic_field_measure, basic_field_paint, basic_field_event, sdk_value_slot + jui_basic_field_value},
    [jui_basic_check_box] = {0, basic_check_measure, basic_check_paint, basic_check_event, sdk_value_slot + jui_basic_check_value},
    [jui_basic_icon] = {0, basic_icon_measure, basic_icon_paint, 0, 0},
    [jui_basic_image] = {0, basic_image_measure, basic_image_paint, 0, 0},
    [jui_basic_slider] = {0, basic_slider_measure, basic_slider_paint, basic_slider_event, sdk_value_number + sdk_value_slot + jui_basic_slider_value},
    [jui_basic_date_time] = {0, basic_field_measure, basic_field_paint, basic_field_event, sdk_value_slot + jui_basic_date_value},
    [jui_basic_choice_picker] = {0, basic_choice_measure, basic_choice_paint, basic_choice_event, sdk_value_slot + jui_basic_choice_value},
    [jui_basic_tabs] = {basic_tabs_constrain, basic_tabs_measure, basic_tabs_paint, basic_tabs_event, 0},
    [jui_basic_modal] = {basic_modal_constrain, basic_modal_measure, basic_modal_paint, basic_modal_event, 0},
    [jui_basic_video] = {0, basic_video_measure, basic_video_paint, 0, 0},
    [jui_basic_audio] = {0, basic_audio_measure, basic_audio_paint, 0, 0},
};

const SdkPackage jui_basic_package = {.abi_hash = sdk_abi_hash, .component_count = jui_basic_kind_count, .components = jui_basic_components};
