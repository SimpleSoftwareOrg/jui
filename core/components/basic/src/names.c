#include "core/components/basic/basic.h"
#include <stdbool.h>

enum { word_bytes = 16 };

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

const char jui_basic_catalog_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

static const char *const text_variants[] = {"body", "caption"};
static const char *const justify_values[] = {"start", "center", "end", "spaceBetween", "spaceAround", "spaceEvenly", "stretch"};
static const char *const align_values[] = {"start", "center", "end", "stretch"};
static const char *const direction_values[] = {"vertical", "horizontal"};
static const char *const axis_values[] = {"horizontal", "vertical"};
static const char *const button_variants[] = {"default", "primary", "borderless"};
static const char *const field_variants[] = {"shortText", "longText", "number", "obscured"};
const char *const jui_basic_icon_names[jui_basic_icon_name_count] = {
    "accountCircle", "add", "arrowBack", "arrowForward", "attachFile", "calendarToday", "call", "camera", "check", "close",
    "delete", "download", "edit", "event", "error", "fastForward", "favorite", "favoriteOff", "folder", "help",
    "home", "info", "locationOn", "lock", "lockOpen", "mail", "menu", "moreVert", "moreHoriz", "notificationsOff",
    "notifications", "pause", "payment", "person", "phone", "photo", "play", "print", "refresh", "rewind",
    "search", "send", "settings", "share", "shoppingCart", "skipNext", "skipPrevious", "star", "starHalf", "starOff",
    "stop", "upload", "visibility", "visibilityOff", "volumeDown", "volumeMute", "volumeOff", "volumeUp", "warning",
};

const char *const jui_basic_tone_names[jui_basic_tone_count] = {"quiet", "accent", "success", "warning", "error"};

const JuiBasicWords jui_basic_icon_words = {jui_basic_icon_names, jui_basic_icon_name_count};
const JuiBasicWords jui_basic_tones = {jui_basic_tone_names, jui_basic_tone_count};

static const JuiBasicProperty text_properties[] = {
    {"text", jui_basic_text_text, 0, 0},
    {"variant", jui_basic_text_variant, text_variants, COUNT_OF(text_variants)},
    {"juiVerbatim", jui_basic_text_verbatim, 0, 0},
    {"juiTone", jui_basic_text_tone, jui_basic_tone_names, jui_basic_tone_count},
    {"juiStrong", jui_basic_text_strong, 0, 0},
};

static const JuiBasicProperty stack_properties[] = {
    {"justify", jui_basic_stack_justify, justify_values, COUNT_OF(justify_values)},
    {"align", jui_basic_stack_align, align_values, COUNT_OF(align_values)},
};

static const JuiBasicProperty list_properties[] = {
    {"direction", jui_basic_list_direction, direction_values, COUNT_OF(direction_values)},
    {"align", jui_basic_list_align, align_values, COUNT_OF(align_values)},
};

static const JuiBasicProperty divider_properties[] = {
    {"axis", jui_basic_divider_axis, axis_values, COUNT_OF(axis_values)},
};

static const JuiBasicProperty button_properties[] = {
    {"variant", jui_basic_button_variant, button_variants, COUNT_OF(button_variants)},
    {"action", jui_basic_button_action, 0, 0},
    {"@checks", jui_basic_button_checks, 0, 0},
    {"juiBusy", jui_basic_button_busy, 0, 0},
    {"juiTone", jui_basic_button_tone, jui_basic_tone_names, jui_basic_tone_count},
};

static const JuiBasicProperty field_properties[] = {
    {"label", jui_basic_field_label, 0, 0},
    {"value", jui_basic_field_value, 0, 0},
    {"placeholder", jui_basic_field_placeholder, 0, 0},
    {"variant", jui_basic_field_variant, field_variants, COUNT_OF(field_variants)},
    {"readOnly", jui_basic_field_read_only, 0, 0},
    {"maxLength", jui_basic_field_max_length, 0, 0},
    {"disabled", jui_basic_field_disabled, 0, 0},
    {"@checks", jui_basic_field_checks, 0, 0},
};

static const JuiBasicProperty check_properties[] = {
    {"label", jui_basic_check_label, 0, 0},
    {"value", jui_basic_check_value, 0, 0},
    {"disabled", jui_basic_check_disabled, 0, 0},
    {"@checks", jui_basic_check_checks, 0, 0},
};

static const JuiBasicProperty icon_properties[] = {
    {"name", jui_basic_icon_name, jui_basic_icon_names, jui_basic_icon_name_count},
    {"juiTone", jui_basic_icon_tone, jui_basic_tone_names, jui_basic_tone_count},
};

static const char *const fit_values[] = {"contain", "cover", "fill", "none", "scaleDown"};
static const char *const image_variants[] = {"icon", "avatar", "smallFeature", "mediumFeature", "largeFeature", "header"};

static const JuiBasicProperty image_properties[] = {
    {"url", jui_basic_image_url, 0, 0},
    {"description", jui_basic_image_description, 0, 0},
    {"fit", jui_basic_image_fit, fit_values, COUNT_OF(fit_values)},
    {"variant", jui_basic_image_variant, image_variants, COUNT_OF(image_variants)},
};

static const JuiBasicProperty slider_properties[] = {
    {"label", jui_basic_slider_label, 0, 0},
    {"min", jui_basic_slider_min, 0, 0},
    {"max", jui_basic_slider_max, 0, 0},
    {"value", jui_basic_slider_value, 0, 0},
    {"steps", jui_basic_slider_steps, 0, 0},
    {"disabled", jui_basic_slider_disabled, 0, 0},
    {"@checks", jui_basic_slider_checks, 0, 0},
};

static const JuiBasicProperty date_properties[] = {
    {"value", jui_basic_date_value, 0, 0},
    {"enableDate", jui_basic_date_enable_date, 0, 0},
    {"enableTime", jui_basic_date_enable_time, 0, 0},
    {"min", jui_basic_date_min, 0, 0},
    {"max", jui_basic_date_max, 0, 0},
    {"label", jui_basic_date_label, 0, 0},
    {"disabled", jui_basic_date_disabled, 0, 0},
    {"@checks", jui_basic_date_checks, 0, 0},
};

static const char *const choice_variants[] = {"multipleSelection", "mutuallyExclusive"};
static const char *const choice_styles[] = {"checkbox", "chips"};

static const JuiBasicProperty choice_properties[] = {
    {"label", jui_basic_choice_label, 0, 0},
    {"variant", jui_basic_choice_variant, choice_variants, COUNT_OF(choice_variants)},
    {"options", jui_basic_choice_options, 0, 0},
    {"value", jui_basic_choice_value, 0, 0},
    {"displayStyle", jui_basic_choice_display, choice_styles, COUNT_OF(choice_styles)},
    {"filterable", jui_basic_choice_filterable, 0, 0},
    {"@checks", jui_basic_choice_checks, 0, 0},
    {"disabled", jui_basic_choice_disabled, 0, 0},
};

static const JuiBasicProperty tabs_properties[] = {
    {"tabs", jui_basic_tabs_tabs, 0, 0},
};

static const JuiBasicProperty video_properties[] = {
    {"url", jui_basic_media_url, 0, 0},
    {"posterUrl", jui_basic_video_poster, 0, 0},
};

static const JuiBasicProperty audio_properties[] = {
    {"url", jui_basic_media_url, 0, 0},
    {"description", jui_basic_audio_description, 0, 0},
};

const JuiBasicType jui_basic_types[jui_basic_kind_count] = {
    [jui_basic_text] = {"Text", text_properties, COUNT_OF(text_properties)},
    [jui_basic_row] = {"Row", stack_properties, COUNT_OF(stack_properties)},
    [jui_basic_column] = {"Column", stack_properties, COUNT_OF(stack_properties)},
    [jui_basic_list] = {"List", list_properties, COUNT_OF(list_properties)},
    [jui_basic_card] = {"Card", 0, 0},
    [jui_basic_divider] = {"Divider", divider_properties, COUNT_OF(divider_properties)},
    [jui_basic_button] = {"Button", button_properties, COUNT_OF(button_properties)},
    [jui_basic_text_field] = {"TextField", field_properties, COUNT_OF(field_properties)},
    [jui_basic_check_box] = {"CheckBox", check_properties, COUNT_OF(check_properties)},
    [jui_basic_icon] = {"Icon", icon_properties, COUNT_OF(icon_properties)},
    [jui_basic_image] = {"Image", image_properties, COUNT_OF(image_properties)},
    [jui_basic_slider] = {"Slider", slider_properties, COUNT_OF(slider_properties)},
    [jui_basic_date_time] = {"DateTimeInput", date_properties, COUNT_OF(date_properties)},
    [jui_basic_choice_picker] = {"ChoicePicker", choice_properties, COUNT_OF(choice_properties)},
    [jui_basic_tabs] = {"Tabs", tabs_properties, COUNT_OF(tabs_properties)},
    [jui_basic_modal] = {"Modal", 0, 0},
    [jui_basic_video] = {"Video", video_properties, COUNT_OF(video_properties)},
    [jui_basic_audio] = {"AudioPlayer", audio_properties, COUNT_OF(audio_properties)},
};

static bool word_matches(const char *word, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (word[i] == '\0' || (uint8_t)word[i] != bytes[i]) {
            return false;
        }
    }
    return word[length] == '\0';
}

uint32_t jui_basic_listed(SdkNode node, uint32_t slot, const JuiBasicWords *words) {
    int32_t number = sdk_number(node, slot);
    if (number != 0) {
        return number > 0 && (uint32_t)number <= words->count ? (uint32_t)number : 0;
    }
    uint8_t word[word_bytes];
    SdkTextSpan span = {word, sizeof word, 0};
    uint32_t length = sdk_text_copy(node, slot, &span);
    for (uint32_t i = 0; length > 0 && length <= sizeof word && i < words->count; i++) {
        if (word_matches(words->names[i], word, length)) {
            return i + 1;
        }
    }
    return 0;
}
