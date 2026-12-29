#include "compute.h"

#include <string.h>

__attribute__((minsize)) static int64_t text_distance(const JuiBytes *left, const JuiBytes *right) {
    uint32_t length = left->length < right->length ? left->length : right->length;
    int found = length > 0 ? memcmp(left->bytes, right->bytes, length) : 0;
    return found != 0 ? found : (int64_t)left->length - right->length;
}

__attribute__((minsize)) static bool plain(const JuiValue *value) {
    return value->type >= jui_type_bool && value->type <= jui_type_string;
}

typedef struct {
    JuiNumber left;
    JuiNumber right;
} Sides;

__attribute__((minsize)) static bool alike(const JuiValue *left, const JuiValue *right, bool same_only, Sides *sides) {
    if (left->type == jui_type_string && right->type == jui_type_string) {
        sides->left.mantissa = text_distance(&left->text, &right->text);
        sides->right.mantissa = 0;
        return true;
    }
    sides->left.mantissa = left->type == right->type && left->flag == right->flag ? 1 : 0;
    sides->right.mantissa = 1;
    bool sizes = left->type == jui_type_number && right->type == jui_type_number;
    return same_only && !sizes && plain(left) && plain(right);
}

__attribute__((minsize)) uint32_t compute_order(const JuiValue *left, const JuiValue *right, bool same_only) {
    Sides sides = {{0, 0}, {1, 0}};
    bool texts = left->type == jui_type_string && right->type == jui_type_string;
    bool sized = !texts && compute_amount(left, &sides.left) && compute_amount(right, &sides.right);
    if (!(sized ? compute_aligned(&sides.left, &sides.right) : alike(left, right, same_only, &sides))) {
        return compute_unknown;
    }
    if (sides.left.mantissa == sides.right.mantissa) {
        return compute_same;
    }
    return sides.left.mantissa < sides.right.mantissa ? compute_less : compute_more;
}

typedef struct {
    const EvalCall *call;
    EvalFunction function;
    uint32_t taken;
    JuiValue *given;
} Listing;

enum { given_values, given_field, given_where, given_wanted };

__attribute__((minsize)) static bool counted(const Listing *listing, const JuiValue *value, JuiValue *best) {
    JuiNumber number;
    if (listing->function == eval_count) {
        return true;
    }
    if (listing->function == eval_sum) {
        return compute_amount(value, &number) && compute_added(&best->number, &number);
    }
    uint32_t better = listing->function == eval_smallest ? compute_less : compute_more;
    uint32_t found = listing->taken == 0 && value->type != jui_type_bool && plain(value) ? better : compute_order(value, best, false);
    if (found == better) {
        *best = *value;
    }
    return found != compute_unknown;
}

__attribute__((minsize)) static void item_of(const EvalCall *call, const JuiValue *values, uint32_t index, JuiValue *item) {
    const JuiData *data = call->data;
    JuiExprStore store = {call->expr, data};
    if (index == 0 || values->type != jui_type_node) {
        jui_expr_item_raw(&store, values, index, item);
        return;
    }
    uint32_t next = item->node != jui_data_none ? data->next[item->node] : jui_data_none;
    jui_expr_at(data, next != jui_data_none && data->slot[next] == index ? next : jui_data_none, item);
}

__attribute__((minsize)) static bool taken(Listing *listing, const JuiValue *item, JuiValue *best) {
    JuiExprStore store = {listing->call->expr, listing->call->data};
    JuiValue value;
    if (listing->given[given_where].type != jui_type_absent) {
        jui_expr_key_raw(&store, item, &listing->given[given_where].text, &value);
        uint32_t found = compute_order(&value, &listing->given[given_wanted], true);
        if (found != compute_same) {
            return found != compute_unknown;
        }
    }
    if (listing->given[given_field].type != jui_type_absent) {
        jui_expr_key_raw(&store, item, &listing->given[given_field].text, &value);
    }
    bool known = counted(listing, listing->given[given_field].type != jui_type_absent ? &value : item, best);
    listing->taken++;
    return known;
}

__attribute__((minsize)) static bool walked(Listing *listing, JuiValue *result) {
    const JuiValue *values = &listing->given[given_values];
    uint32_t count = jui_expr_length_raw(listing->call->data, values);
    bool known = eval_listed_raw(listing->call, values);
    JuiValue item;
    for (uint32_t i = 0; known && i < count; i++) {
        item_of(listing->call, values, i, &item);
        known = taken(listing, &item, result);
    }
    return known;
}

__attribute__((minsize)) void compute_list(const EvalCall *call, EvalFunction function, JuiValue *given, JuiValue *result) {
    Listing listing = {call, function, 0, given};
    if (given[given_wanted].type == jui_type_absent) {
        eval_flag(true, &given[given_wanted]);
    }
    result->type = function <= eval_count ? jui_type_number : jui_type_null;
    if (!walked(&listing, result)) {
        eval_blank(jui_type_null, result);
    } else if (function == eval_count) {
        result->number.mantissa = listing.taken;
    }
}
