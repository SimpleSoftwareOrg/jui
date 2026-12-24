#include "kit.h"

#include <string.h>

bool kit_read(DockLayout *layout, const char *text, uint32_t length) {
    memcpy(layout->text, text, length < dock_text_most ? length : dock_text_most);
    return dock_read(layout, length);
}

void kit_know_all(DockLayout *layout, uint32_t left_out) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        if ((left_out >> i & 1) == 0) {
            dock_know(layout, i, &layout->text[panel->name], panel->length);
        }
    }
}

void kit_know_letters(DockLayout *layout) {
    for (uint8_t letter = 'a'; letter < 'a' + dock_panels_most; letter++) {
        dock_know(layout, letter - (uint32_t)'a', &letter, 1);
    }
}

void kit_keys(DockLayout *layout, uint32_t known, uint32_t seed) {
    layout->known = known & dock_byte_mask;
    for (uint32_t i = 0; i < known; i++) {
        layout->keys[i] = (seed + i + 1) * 2246822519u;
    }
}

static bool seen(const DockNode *node) {
    return node->kind == dock_group && node->parts > 0;
}

static uint32_t right_of(const DockNode *node) {
    return sdk_left(node->point) + sdk_width(node->size);
}

static uint32_t bottom_of(const DockNode *node) {
    return sdk_top(node->point) + sdk_height(node->size);
}

bool kit_inside(const DockLayout *layout) {
    const DockNode *dock = &layout->nodes[0];
    bool inside = true;
    for (uint32_t i = 0; i < layout->node_count; i++) {
        const DockNode *node = &layout->nodes[i];
        bool within = sdk_left(node->point) >= sdk_left(dock->point) && sdk_top(node->point) >= sdk_top(dock->point) &&
                      right_of(node) <= right_of(dock) && bottom_of(node) <= bottom_of(dock);
        inside = inside && (!seen(node) || within);
    }
    return inside;
}

static bool pair_apart(const DockNode *first, const DockNode *second) {
    return right_of(first) <= sdk_left(second->point) || right_of(second) <= sdk_left(first->point) ||
           bottom_of(first) <= sdk_top(second->point) || bottom_of(second) <= sdk_top(first->point);
}

bool kit_apart(const DockLayout *layout) {
    bool apart = true;
    for (uint32_t i = 0; i < layout->node_count; i++) {
        for (uint32_t j = 0; j < i; j++) {
            const DockNode *first = &layout->nodes[i];
            const DockNode *second = &layout->nodes[j];
            apart = apart && (!seen(first) || !seen(second) || pair_apart(first, second));
        }
    }
    return apart;
}

bool kit_least(const DockLayout *layout) {
    bool least = true;
    for (uint32_t i = 0; i < layout->node_count; i++) {
        const DockNode *node = &layout->nodes[i];
        bool enough = sdk_width(node->size) >= dock_least_width && sdk_height(node->size) >= dock_least_height;
        least = least && (!seen(node) || enough);
    }
    return least;
}

bool kit_in_group(const DockLayout *layout, const DockPanel *panel) {
    const DockNode *group = &layout->nodes[panel->group];
    bool beside = sdk_left(panel->point) >= sdk_left(group->point) && sdk_left(panel->point) + panel->width <= right_of(group);
    bool within = layout->stacked || sdk_top(panel->point) + layout->bar <= bottom_of(group);
    return beside && within && sdk_top(panel->point) >= sdk_top(group->point);
}
