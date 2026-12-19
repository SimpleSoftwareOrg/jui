#include <stddef.h>

#include "core/components/basic/basic.h"
#include "platform/native/packages/packages.h"

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",
    [jui_basic_row] = "Row",
    [jui_basic_column] = "Column",
    [jui_basic_list] = "List",
    [jui_basic_card] = "Card",
    [jui_basic_divider] = "Divider",
    [jui_basic_button] = "Button",
    [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox",
    [jui_basic_icon] = "Icon",
    [jui_basic_image] = "Image",
    [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
    [jui_basic_choice_picker] = "ChoicePicker",
    [jui_basic_tabs] = "Tabs",
    [jui_basic_modal] = "Modal",
    [jui_basic_video] = "Video",
    [jui_basic_audio] = "AudioPlayer",
};

static const PackagesEntry gallery_entries[] = {
    {jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL},
};

const PackagesList packages_of_app = {gallery_entries, sizeof gallery_entries / sizeof gallery_entries[0]};
