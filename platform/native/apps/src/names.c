#include "platform/native/apps/apps.h"

const char *const apps_basic_names[jui_basic_kind_count] = {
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

const char *const apps_nav_names[apps_nav_types] = {"NavHost", "NavItem", "NavBar", "NavigationRail", "Drawer", "Breadcrumb", "Steps"};

const char apps_nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";
