#include "compute.h"

#include <string.h>

static int64_t text_distance(const JuiBytes *left, const JuiBytes *right) {
    uint32_t length = left->length < right->length ? left->length : right->length;
    int found = length > 0 ? memcmp(left->bytes, right->bytes, length) : 0;
    return found != 0 ? found : (int64_t)left->length - right->length;
}

static bool plain(const JuiValue *value) {
    return value->type >= jui_type_bool && value->type <= jui_type_string;
}

uint32_t compute_order(const JuiValue *left, const JuiValue *right, bool same_only) {
    JuiNumber first = {0, 0};
    JuiNumber second = {1, 0};
    bool texts = left->type == jui_type_string && right->type == jui_type_string;
    if (!(same_only && texts) && compute_amount(left, &first) && compute_amount(right, &second)) {
        if (!compute_aligned(&first, &second)) {
            return compute_unknown;
        }
    } else if (texts) {
        first.mantissa = text_distance(&left->text, &right->text);
        second.mantissa = 0;
    } else if (!same_only || !plain(left) || !plain(right)) {
        return compute_unknown;
    } else {
        first.mantissa = left->type == right->type && left->flag == right->flag ? 1 : 0;
        second.mantissa = 1;
    }
    if (first.mantissa == second.mantissa) {
        return compute_same;
    }
    return first.mantissa < second.mantissa ? compute_less : compute_more;
}

typedef struct {
    const EvalCall *call;
    EvalFunction function;
    uint32_t taken;
    uint32_t total;
    JuiValue field;
    JuiValue where;
    JuiValue wanted;
} Listing;

static bool joined(const Listing *listing, const JuiValue *value) {
    const EvalCall *call = listing->call;
    JuiValue between;
    JuiBytes text;
    eval_argument(call, listing->taken + 1 == listing->total ? "last" : "separator", &between);
    if (eval_missing_raw(&between)) {
        eval_argument(call, "separator", &between);
    }
    bool fine = plain(value) && (listing->taken == 0 || eval_put(call->expr, between.text.bytes, between.text.length));
    return fine && eval_text_raw(call, value, &text) && (value->type == jui_type_number || eval_put(call->expr, text.bytes, text.length));
}

static bool counted(const Listing *listing, const JuiValue *value, JuiValue *best) {
    JuiNumber number;
    if (listing->function == eval_count) {
        return true;
    }
    if (listing->function == eval_join) {
        return joined(listing, value);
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

static void item_of(const EvalCall *call, const JuiValue *values, uint32_t index, JuiValue *item) {
    const JuiData *data = call->data;
    JuiExprStore store = {call->expr, data};
    if (index == 0 || values->type != jui_type_node) {
        jui_expr_item_raw(&store, values, index, item);
        return;
    }
    uint32_t next = item->node != jui_data_none ? data->next[item->node] : jui_data_none;
    jui_expr_at(data, next != jui_data_none && data->slot[next] == index ? next : jui_data_none, item);
}

static bool taken(Listing *listing, const JuiValue *item, JuiValue *best) {
    JuiExprStore store = {listing->call->expr, listing->call->data};
    JuiValue value;
    if (listing->where.type != jui_type_absent) {
        jui_expr_key_raw(&store, item, &listing->where.text, &value);
        uint32_t found = compute_order(&value, &listing->wanted, true);
        if (found != compute_same) {
            return found != compute_unknown;
        }
    }
    if (listing->field.type != jui_type_absent) {
        jui_expr_key_raw(&store, item, &listing->field.text, &value);
    }
    bool known = counted(listing, listing->field.type != jui_type_absent ? &value : item, best);
    listing->taken++;
    return known;
}

static bool walked(Listing *listing, const JuiValue *values, JuiValue *result) {
    uint32_t count = jui_expr_length_raw(listing->call->data, values);
    bool known = eval_listed_raw(listing->call, values);
    JuiValue item;
    for (uint32_t i = 0; known && i < count; i++) {
        item_of(listing->call, values, i, &item);
        known = taken(listing, &item, result);
    }
    return known;
}

void compute_list(const EvalCall *call, EvalFunction function, JuiValue *result) {
    Listing listing = {.call = call, .function = function};
    JuiValue values;
    eval_argument(call, "values", &values);
    eval_argument(call, "field", &listing.field);
    eval_argument(call, "where", &listing.where);
    eval_argument(call, "is", &listing.wanted);
    if (listing.wanted.type == jui_type_absent) {
        eval_flag(true, &listing.wanted);
    }
    eval_blank(function <= eval_count ? jui_type_number : jui_type_null, result);
    uint32_t start = call->expr->scratch_used;
    if (function == eval_join) {
        listing.function = eval_count;
        (void)walked(&listing, &values, result);
        listing.function = function;
        listing.total = listing.taken;
        listing.taken = 0;
    }
    if (!walked(&listing, &values, result)) {
        eval_blank(jui_type_null, result);
    } else if (function == eval_join) {
        eval_since(call->expr, start, result);
    } else if (function == eval_count) {
        result->number.mantissa = listing.taken;
    }
}
