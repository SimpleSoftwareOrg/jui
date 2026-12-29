#include "parts.h"

const char jui_basic_catalog_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

const char jui_basic_names_text[] =
    "accountCircle\0" "add\0" "arrowBack\0" "arrowForward\0" "attachFile\0" "calendarToday\0" "call\0" "camera\0" "check\0" "close\0" "delete\0"
    "download\0" "edit\0" "event\0" "error\0" "fastForward\0" "favorite\0" "favoriteOff\0" "folder\0" "help\0" "home\0" "info\0" "locationOn\0" "lock\0"
    "lockOpen\0" "mail\0" "menu\0" "moreVert\0" "moreHoriz\0" "notificationsOff\0" "notifications\0" "pause\0" "payment\0" "person\0" "phone\0" "photo\0"
    "play\0" "print\0" "refresh\0" "rewind\0" "search\0" "send\0" "settings\0" "share\0" "shoppingCart\0" "skipNext\0" "skipPrevious\0" "star\0"
    "starHalf\0" "starOff\0" "stop\0" "upload\0" "visibility\0" "visibilityOff\0" "volumeDown\0" "volumeMute\0" "volumeOff\0" "volumeUp\0" "warning\0"
    "quiet\0" "accent\0" "success\0" "warning\0" "error\0"
    "title\0" "figure\0"
    "body\0" "caption\0"
    "start\0" "center\0" "end\0" "spaceBetween\0" "spaceAround\0" "spaceEvenly\0" "stretch\0"
    "start\0" "center\0" "end\0" "stretch\0"
    "vertical\0" "horizontal\0"
    "horizontal\0" "vertical\0"
    "default\0" "primary\0" "borderless\0"
    "shortText\0" "longText\0" "number\0" "obscured\0"
    "contain\0" "cover\0" "fill\0" "none\0" "scaleDown\0"
    "icon\0" "avatar\0" "smallFeature\0" "mediumFeature\0" "largeFeature\0" "header\0"
    "multipleSelection\0" "mutuallyExclusive\0"
    "checkbox\0" "chips\0"
    "Text\0" "Row\0" "Column\0" "List\0" "Card\0" "Divider\0" "Button\0" "TextField\0" "CheckBox\0" "Icon\0" "Image\0" "Slider\0" "DateTimeInput\0"
    "ChoicePicker\0" "Tabs\0" "Modal\0" "Video\0" "AudioPlayer\0"
    "text\0" "variant\0" "juiVerbatim\0" "juiTone\0" "juiStrong\0" "justify\0" "align\0" "direction\0" "axis\0"
    "action\0" "@checks\0" "juiBusy\0" "juiBusyOnPress\0" "label\0" "value\0" "placeholder\0" "readOnly\0" "maxLength\0" "disabled\0" "name\0"
    "url\0" "description\0"
    "fit\0" "min\0" "max\0" "steps\0" "enableDate\0" "enableTime\0" "options\0" "displayStyle\0" "filterable\0" "tabs\0"
    "posterUrl\0" "juiRows\0" "juiRowLines\0" "juiSize\0" "juiShown\0";

enum {
    values_icon_names = 0,
    values_tone_names = values_icon_names + 492,
    values_size_names = values_tone_names + 35,
    values_text_variants = values_size_names + 13,
    values_justify_values = values_text_variants + 13,
    values_align_values = values_justify_values + 62,
    values_direction_values = values_align_values + 25,
    values_axis_values = values_direction_values + 20,
    values_button_variants = values_axis_values + 20,
    values_field_variants = values_button_variants + 27,
    values_fit_values = values_field_variants + 35,
    values_image_variants = values_fit_values + 34,
    values_choice_variants = values_image_variants + 59,
    values_choice_styles = values_choice_variants + 36,
    type_text = values_choice_styles + 15,
    type_row = type_text + 5,
    type_column = type_row + 4,
    type_list = type_column + 7,
    type_card = type_list + 5,
    type_divider = type_card + 5,
    type_button = type_divider + 8,
    type_text_field = type_button + 7,
    type_check_box = type_text_field + 10,
    type_icon = type_check_box + 9,
    type_image = type_icon + 5,
    type_slider = type_image + 6,
    type_date_time_input = type_slider + 7,
    type_choice_picker = type_date_time_input + 14,
    type_tabs = type_choice_picker + 13,
    type_modal = type_tabs + 5,
    type_video = type_modal + 6,
    type_audio_player = type_video + 6,
    name_text = type_audio_player + 12,
    name_variant = name_text + 5,
    name_jui_verbatim = name_variant + 8,
    name_jui_tone = name_jui_verbatim + 12,
    name_jui_strong = name_jui_tone + 8,
    name_justify = name_jui_strong + 10,
    name_align = name_justify + 8,
    name_direction = name_align + 6,
    name_axis = name_direction + 10,
    name_action = name_axis + 5,
    name_at_checks = name_action + 7,
    name_jui_busy = name_at_checks + 8,
    name_jui_busy_on_press = name_jui_busy + 8,
    name_label = name_jui_busy_on_press + 15,
    name_value = name_label + 6,
    name_placeholder = name_value + 6,
    name_read_only = name_placeholder + 12,
    name_max_length = name_read_only + 9,
    name_disabled = name_max_length + 10,
    name_name = name_disabled + 9,
    name_url = name_name + 5,
    name_description = name_url + 4,
    name_fit = name_description + 12,
    name_min = name_fit + 4,
    name_max = name_min + 4,
    name_steps = name_max + 4,
    name_enable_date = name_steps + 6,
    name_enable_time = name_enable_date + 11,
    name_options = name_enable_time + 11,
    name_display_style = name_options + 8,
    name_filterable = name_display_style + 13,
    name_tabs = name_filterable + 11,
    name_poster_url = name_tabs + 5,
    name_jui_rows = name_poster_url + 10,
    name_jui_row_lines = name_jui_rows + 8,
    name_jui_size = name_jui_row_lines + 12,
    name_jui_shown = name_jui_size + 8,
    names_text_bytes = name_jui_shown + 8 + 1 + 1
};

_Static_assert(values_tone_names == jui_basic_tone_values, "jui_basic_tone_values offset");
_Static_assert(values_size_names == jui_basic_size_values, "jui_basic_size_values offset");
_Static_assert(sizeof jui_basic_names_text == names_text_bytes, "jui_basic_names_text size");

const JuiBasicProperty jui_basic_properties[] = {
    {name_text, jui_basic_text_text, 0, 0},
    {name_variant, jui_basic_text_variant, 2, values_text_variants},
    {name_jui_verbatim, jui_basic_text_verbatim, 0, 0},
    {name_jui_tone, jui_basic_text_tone, jui_basic_tone_count, values_tone_names},
    {name_jui_strong, jui_basic_text_strong, 0, 0},
    {name_jui_size, jui_basic_text_size, jui_basic_size_count, values_size_names},
    {name_justify, jui_basic_stack_justify, 7, values_justify_values},
    {name_align, jui_basic_stack_align, 4, values_align_values},
    {name_jui_rows, jui_basic_column_rows, 0, 0},
    {name_jui_row_lines, jui_basic_column_row_lines, 0, 0},
    {name_jui_shown, jui_basic_column_shown, 0, 0},
    {name_direction, jui_basic_list_direction, 2, values_direction_values},
    {name_align, jui_basic_list_align, 4, values_align_values},
    {name_jui_rows, jui_basic_list_rows, 0, 0},
    {name_jui_row_lines, jui_basic_list_row_lines, 0, 0},
    {name_jui_tone, jui_basic_card_tone, jui_basic_tone_count, values_tone_names},
    {name_axis, jui_basic_divider_axis, 2, values_axis_values},
    {name_variant, jui_basic_button_variant, 3, values_button_variants},
    {name_action, jui_basic_button_action, 0, 0},
    {name_at_checks, jui_basic_button_checks, 0, 0},
    {name_jui_busy, jui_basic_button_busy, 0, 0},
    {name_jui_busy_on_press, jui_basic_button_busy_on_press, 0, 0},
    {name_jui_tone, jui_basic_button_tone, jui_basic_tone_count, values_tone_names},
    {name_label, jui_basic_field_label, 0, 0},
    {name_value, jui_basic_field_value, 0, 0},
    {name_placeholder, jui_basic_field_placeholder, 0, 0},
    {name_variant, jui_basic_field_variant, 4, values_field_variants},
    {name_read_only, jui_basic_field_read_only, 0, 0},
    {name_max_length, jui_basic_field_max_length, 0, 0},
    {name_disabled, jui_basic_field_disabled, 0, 0},
    {name_at_checks, jui_basic_field_checks, 0, 0},
    {name_label, jui_basic_check_label, 0, 0},
    {name_value, jui_basic_check_value, 0, 0},
    {name_disabled, jui_basic_check_disabled, 0, 0},
    {name_at_checks, jui_basic_check_checks, 0, 0},
    {name_name, jui_basic_icon_name, jui_basic_icon_name_count, values_icon_names},
    {name_jui_tone, jui_basic_icon_tone, jui_basic_tone_count, values_tone_names},
    {name_url, jui_basic_image_url, 0, 0},
    {name_description, jui_basic_image_description, 0, 0},
    {name_fit, jui_basic_image_fit, 5, values_fit_values},
    {name_variant, jui_basic_image_variant, 6, values_image_variants},
    {name_label, jui_basic_slider_label, 0, 0},
    {name_min, jui_basic_slider_min, 0, 0},
    {name_max, jui_basic_slider_max, 0, 0},
    {name_value, jui_basic_slider_value, 0, 0},
    {name_steps, jui_basic_slider_steps, 0, 0},
    {name_disabled, jui_basic_slider_disabled, 0, 0},
    {name_at_checks, jui_basic_slider_checks, 0, 0},
    {name_value, jui_basic_date_value, 0, 0},
    {name_enable_date, jui_basic_date_enable_date, 0, 0},
    {name_enable_time, jui_basic_date_enable_time, 0, 0},
    {name_min, jui_basic_date_min, 0, 0},
    {name_max, jui_basic_date_max, 0, 0},
    {name_label, jui_basic_date_label, 0, 0},
    {name_disabled, jui_basic_date_disabled, 0, 0},
    {name_at_checks, jui_basic_date_checks, 0, 0},
    {name_label, jui_basic_choice_label, 0, 0},
    {name_variant, jui_basic_choice_variant, 2, values_choice_variants},
    {name_options, jui_basic_choice_options, 0, 0},
    {name_value, jui_basic_choice_value, 0, 0},
    {name_display_style, jui_basic_choice_display, 2, values_choice_styles},
    {name_filterable, jui_basic_choice_filterable, 0, 0},
    {name_at_checks, jui_basic_choice_checks, 0, 0},
    {name_disabled, jui_basic_choice_disabled, 0, 0},
    {name_tabs, jui_basic_tabs_tabs, 0, 0},
    {name_url, jui_basic_media_url, 0, 0},
    {name_poster_url, jui_basic_video_poster, 0, 0},
    {name_url, jui_basic_media_url, 0, 0},
    {name_description, jui_basic_audio_description, 0, 0},
};

const JuiBasicType jui_basic_types[jui_basic_kind_count] = {
    [jui_basic_text] = {type_text, 0, 6},
    [jui_basic_row] = {type_row, 6, 2},
    [jui_basic_column] = {type_column, 6, 5},
    [jui_basic_list] = {type_list, 11, 4},
    [jui_basic_card] = {type_card, 15, 1},
    [jui_basic_divider] = {type_divider, 16, 1},
    [jui_basic_button] = {type_button, 17, 6},
    [jui_basic_text_field] = {type_text_field, 23, 8},
    [jui_basic_check_box] = {type_check_box, 31, 4},
    [jui_basic_icon] = {type_icon, 35, 2},
    [jui_basic_image] = {type_image, 37, 4},
    [jui_basic_slider] = {type_slider, 41, 7},
    [jui_basic_date_time] = {type_date_time_input, 48, 8},
    [jui_basic_choice_picker] = {type_choice_picker, 56, 8},
    [jui_basic_tabs] = {type_tabs, 64, 1},
    [jui_basic_modal] = {type_modal, 0, 0},
    [jui_basic_video] = {type_video, 65, 2},
    [jui_basic_audio] = {type_audio_player, 67, 2},
};

static bool word_matches(const char *word, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (word[i] == '\0' || (uint8_t)word[i] != bytes[i]) {
            return false;
        }
    }
    return word[length] == '\0';
}

static const char *next_word(const char *entry) {
    while (*entry != '\0') {
        entry++;
    }
    return entry + 1;
}

uint32_t basic_listed(SdkNode node, uint32_t slot, uint32_t values, uint32_t count) {
    uint8_t word[basic_word_bytes];
    SdkTextSpan span = {word, sizeof word, 0};
    uint32_t length = sdk_text_copy(node, slot, &span);
    if (length == 0) {
        return 0;
    }
    int32_t number = sdk_number(node, slot);
    if (number != 0) {
        return number > 0 && (uint32_t)number <= count ? (uint32_t)number : 0;
    }
    const char *entry = jui_basic_names_text + values;
    for (uint32_t i = 0; length <= sizeof word && i < count; i++) {
        if (word_matches(entry, word, length)) {
            return i + 1;
        }
        entry = next_word(entry);
    }
    return 0;
}
