#include "compute.h"

#include <string.h>

static const uint8_t order_marks[] = {
    compute_same, compute_less, compute_more, compute_same | compute_more, compute_same | compute_less
};

static uint32_t mark_of(int64_t left, int64_t right) {
    uint32_t apart = left < right ? compute_less : compute_more;
    return left == right ? compute_same : apart;
}

static uint32_t order_of_texts(JuiBytes left, JuiBytes right) {
    uint32_t length = left.length < right.length ? left.length : right.length;
    int found = length > 0 ? memcmp(left.bytes, right.bytes, length) : 0;
    return found == 0 ? mark_of(left.length, right.length) : mark_of(found, 0);
}

uint32_t compute_order(const JuiValue *left, const JuiValue *right, bool same_only) {
    JuiNumber first;
    JuiNumber second;
    bool texts = left->type == jui_type_string && right->type == jui_type_string;
    if (!(same_only && texts) && compute_amount(left, &first) && compute_amount(right, &second)) {
        return compute_aligned(&first, &second) ? mark_of(first.mantissa, second.mantissa) : compute_unknown;
    }
    if (texts) {
        return order_of_texts(left->text, right->text);
    }
    bool plain = left->type >= jui_type_bool && left->type <= jui_type_string && right->type >= jui_type_bool && right->type <= jui_type_string;
    if (!same_only || !plain) {
        return compute_unknown;
    }
    return left->type == right->type && left->flag == right->flag ? compute_same : compute_apart;
}

void compute_compare(const EvalCall *call, EvalFunction function, JuiValue *result) {
    JuiValue left;
    JuiValue right;
    eval_argument(call, "a", &left);
    eval_argument(call, "b", &right);
    uint32_t found = compute_order(&left, &right, function == eval_equal);
    if (found != compute_unknown) {
        eval_flag((found & order_marks[function - eval_equal]) != 0, result);
    }
}

typedef struct {
    const EvalCall *call;
    JuiValue field;
    JuiValue where;
    JuiValue wanted;
} Listing;

typedef struct {
    EvalFunction function;
    uint32_t taken;
    JuiValue best;
} Tally;

static void member_of(const Listing *listing, const JuiValue *item, const JuiValue *name, JuiValue *value) {
    JuiExprStore store = {listing->call->expr, listing->call->data};
    jui_expr_key_raw(&store, item, &name->text, value);
}

__attribute__((noinline)) static uint32_t matched(const Listing *listing, const JuiValue *item) {
    if (listing->where.type == jui_type_absent) {
        return compute_same;
    }
    JuiValue value;
    JuiValue truth;
    member_of(listing, item, &listing->where, &value);
    eval_flag(true, &truth);
    return compute_order(&value, listing->wanted.type == jui_type_absent ? &truth : &listing->wanted, true);
}

static bool counted(Tally *tally, const JuiValue *value) {
    JuiNumber number;
    if (tally->function == eval_sum) {
        return compute_amount(value, &number) && compute_added(&tally->best.number, number);
    }
    if (tally->function == eval_count || tally->taken == 0) {
        tally->best = *value;
        return tally->function == eval_count || value->type == jui_type_number || value->type == jui_type_string;
    }
    uint32_t found = compute_order(value, &tally->best, false);
    if (found == (tally->function == eval_smallest ? compute_less : compute_more)) {
        tally->best = *value;
    }
    return found != compute_unknown;
}

static void item_of(const Listing *listing, const JuiValue *values, uint32_t index, JuiValue *item) {
    const JuiData *data = listing->call->data;
    JuiExprStore store = {listing->call->expr, data};
    if (index == 0 || values->type != jui_type_node) {
        jui_expr_item_raw(&store, values, index, item);
        return;
    }
    uint32_t next = item->node != jui_data_none ? data->next[item->node] : jui_data_none;
    jui_expr_at(data, next != jui_data_none && data->slot[next] == index ? next : jui_data_none, item);
}

__attribute__((noinline)) static bool walked(const Listing *listing, const JuiValue *values, Tally *tally) {
    uint32_t count = jui_expr_length_raw(listing->call->data, values);
    JuiValue item;
    bool known = true;
    for (uint32_t i = 0; known && i < count; i++) {
        item_of(listing, values, i, &item);
        JuiValue value = item;
        uint32_t match = matched(listing, &item);
        if (listing->field.type != jui_type_absent) {
            member_of(listing, &item, &listing->field, &value);
        }
        known = match != compute_unknown && (match != compute_same || counted(tally, &value));
        tally->taken += match == compute_same ? 1 : 0;
    }
    return known;
}

void compute_list(const EvalCall *call, EvalFunction function, JuiValue *result) {
    Listing listing = {call, {0}, {0}, {0}};
    Tally tally = {function, 0, {0}};
    JuiValue values;
    eval_argument(call, "values", &values);
    eval_argument(call, "field", &listing.field);
    eval_argument(call, "where", &listing.where);
    eval_argument(call, "is", &listing.wanted);
    eval_blank(function == eval_sum ? jui_type_number : jui_type_null, &tally.best);
    if (!eval_listed_raw(call, &values) || !walked(&listing, &values, &tally)) {
        return;
    }
    *result = tally.best;
    if (function == eval_count) {
        eval_blank(jui_type_number, result);
        result->number.mantissa = tally.taken;
    }
}
