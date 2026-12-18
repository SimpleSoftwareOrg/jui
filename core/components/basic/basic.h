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
    jui_basic_kind_count = 10
};

enum {
    jui_basic_text_text = 0,
    jui_basic_text_variant = 1,
    jui_basic_stack_justify = 0,
    jui_basic_stack_align = 1,
    jui_basic_list_direction = 0,
    jui_basic_list_align = 1,
    jui_basic_divider_axis = 0,
    jui_basic_button_variant = 0,
    jui_basic_button_action = 1,
    jui_basic_field_label = 0,
    jui_basic_field_value = 1,
    jui_basic_field_placeholder = 2,
    jui_basic_field_variant = 3,
    jui_basic_check_label = 0,
    jui_basic_check_value = 1,
    jui_basic_icon_name = 0,
    jui_basic_divider_vertical = 2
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
    jui_basic_text_caption = 2
};

typedef struct {
    const char *name;
    uint32_t slot;
    const char *const *values;
    uint32_t value_count;
} JuiBasicProperty;

typedef struct {
    const char *name;
    const JuiBasicProperty *properties;
    uint32_t property_count;
} JuiBasicType;

extern const char jui_basic_catalog_id[];
extern const JuiBasicType jui_basic_types[jui_basic_kind_count];
extern const SdkComponent jui_basic_components[jui_basic_kind_count];
extern const SdkPackage jui_basic_package;

#endif
