#include "platform/linux/app/src/reach.h"

#include <stddef.h>

#include "core/sdk/sdk.h"

static bool within(const AccessTree *tree, const AccessNode *node, uint32_t identity) {
    for (uint32_t i = 0; i < tree->count && node != NULL; i++) {
        if (node->identity == identity) {
            return true;
        }
        node = access_node(tree, node->parent);
    }
    return false;
}

static bool disabled(const AccessTree *tree, const AccessNode *node) {
    for (uint32_t i = 0; i < tree->count && node != NULL; i++) {
        if ((node->flags & sdk_a11y_disabled) != 0) {
            return true;
        }
        node = access_node(tree, node->parent);
    }
    return false;
}

static bool under_dialog(const AccessTree *tree, const AccessNode *node) {
    for (uint32_t i = 0; i < tree->count; i++) {
        if (tree->nodes[i].role == sdk_role_dialog && !within(tree, node, tree->nodes[i].identity)) {
            return true;
        }
    }
    return false;
}

static enum app_reach refusal(const AccessTree *tree, const AccessNode *node) {
    if (disabled(tree, node)) {
        return app_reach_disabled;
    }
    return under_dialog(tree, node) ? app_reach_covered : app_reach_inert;
}

enum app_reach app_reach_of(const AccessTree *tree, const char *name, const AppReachAsk *ask) {
    const AccessNode *node = access_named(tree, name, false);
    if (node == NULL) {
        return app_reach_missing;
    }
    if (!ask->reaches(node->identity)) {
        return refusal(tree, node);
    }
    if (node->width <= 0 || node->height <= 0) {
        return app_reach_unseen;
    }
    bool pressed = ask->pressed(node->identity, node->left + node->width / 2, node->top + node->height / 2);
    return pressed ? app_reach_ready : app_reach_covered;
}

bool app_reach_rested(AppReachRest *rest, const AccessNode *node, enum app_reach reach, uint64_t now) {
    if (node == NULL || reach != app_reach_ready) {
        *rest = (AppReachRest){0};
        return false;
    }
    if (rest->identity != node->identity || rest->left != node->left || rest->top != node->top) {
        *rest = (AppReachRest){now, node->identity, node->left, node->top};
    }
    return now - rest->since >= app_reach_rest_micros;
}

const char *app_reach_why(enum app_reach reach) {
    switch (reach) {
    case app_reach_missing: return "is not there";
    case app_reach_disabled: return "is there but disabled";
    case app_reach_unseen: return "is there but scrolled out of view";
    case app_reach_covered: return "is there but covered";
    case app_reach_inert: return "is there but takes no press";
    default: return "is there but does not come to rest";
    }
}
