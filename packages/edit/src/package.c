#include "parts.h"

enum {
    text_undo,
    text_redo,
    text_total
};

enum {
    call_total = 2
};

static const char *const edit_texts[text_total] = {"undo", "redo"};

uint32_t edit_step(SdkNode node, bool forward) {
    uint32_t wanted = forward ? sdk_history_can_redo : sdk_history_can_undo;
    if ((sdk_history(node) & wanted) == 0) {
        return 0;
    }
    return forward ? sdk_redo(node) : sdk_undo(node);
}

static uint32_t undo(SdkNode node) {
    return edit_step(node, false);
}

static uint32_t redo(SdkNode node) {
    return edit_step(node, true);
}

static const SdkFunction edit_calls[call_total] = {{text_undo, undo}, {text_redo, redo}};

static const SdkComponent edit_components[edit_kind_count] = {
    [edit_history_button] = {edit_button_constrain, edit_button_measure, edit_button_paint, edit_button_event},
};

static const SdkPackage edit_descriptor = {.abi_hash = sdk_abi_hash,
                                           .catalog_hash = edit_catalog_hash,
                                           .component_count = edit_kind_count,
                                           .components = edit_components,
                                           .function_count = call_total,
                                           .functions = edit_calls,
                                           .text_count = text_total,
                                           .texts = edit_texts};

const SdkPackage *edit_package(void) {
    return &edit_descriptor;
}
