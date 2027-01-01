#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "core/eval/eval.h"

enum {
    depth_most = 6,
    kinds = 12,
    list_most = 5,
    paths = 6,
    digits_most = 18
};

typedef struct {
    const char *name;
    const char *arguments;
} Callable;

static const Callable callables[] = {
    {"juiAdd", "a\0b\0"},
    {"juiSubtract", "a\0b\0"},
    {"juiMultiply", "a\0b\0"},
    {"juiDivide", "a\0b\0decimals\0"},
    {"juiShare", "part\0whole\0decimals\0"},
    {"juiEqual", "a\0b\0"},
    {"juiLess", "a\0b\0"},
    {"juiGreater", "a\0b\0"},
    {"juiAtLeast", "a\0b\0"},
    {"juiAtMost", "a\0b\0"},
    {"juiSum", "values\0field\0where\0is\0"},
    {"juiCount", "values\0where\0is\0"},
    {"juiSmallest", "values\0field\0where\0is\0"},
    {"juiLargest", "values\0field\0"},
    {"juiChoose", "if\0then\0else\0unknown\0"},
    {"juiPick", "value\0from\0otherwise\0"},
    {"juiKnown", "value\0otherwise\0"},
    {"juiMoney", "value\0currency\0"},
    {"juiNumber", "value\0decimals\0grouping\0"}
};

static const char *const words[] = {"/list", "/list/0/cents", "/word", "/gone", "/large", "/least"};
static const char *const texts[] = {"cents", "state", "EUR", "", "-12.50", "9223372036854775807"};

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[24576];
static const uint8_t *next_byte;
static const uint8_t *last_byte;

int LLVMFuzzerTestOneInput(const uint8_t *bytes, size_t size);

static uint32_t take(uint32_t most) {
    return next_byte < last_byte ? *next_byte++ % most : 0;
}

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void number_op(void) {
    double number = (double)take(256) - 128;
    uint32_t digits = take(digits_most);
    for (uint32_t i = 0; i < digits; i++) {
        number *= take(2) == 0 ? 10 : 0.1;
    }
    records_program_number(&writer, number);
}

static void value_op(uint32_t depth);

static void call_op(uint32_t depth) {
    const Callable *callable = &callables[take(sizeof callables / sizeof callables[0])];
    uint32_t count = 0;
    for (const char *name = callable->arguments; *name != 0; name += strlen(name) + 1) {
        text_op(records_op_string, name);
        value_op(depth + 1);
        count++;
    }
    records_program_emit(&writer, records_op_object, count, 0);
    text_op(records_op_call, callable->name);
}

static void value_op(uint32_t depth) {
    uint32_t kind = depth < depth_most ? take(kinds) : take(5);
    if (kind == 0) {
        number_op();
    } else if (kind == 1) {
        text_op(records_op_string, texts[take(paths)]);
    } else if (kind == 2) {
        text_op(records_op_path, words[take(paths)]);
    } else if (kind == 3) {
        records_program_emit(&writer, take(2) == 0 ? records_op_true : records_op_false, 0, 0);
    } else if (kind == 4) {
        records_program_emit(&writer, records_op_null, 0, 0);
    } else if (kind == 5) {
        uint32_t count = take(list_most);
        for (uint32_t i = 0; i < count; i++) {
            value_op(depth + 1);
        }
        records_program_emit(&writer, records_op_list, count, 0);
    } else {
        call_op(depth);
    }
}

static void put(const char *path, JuiKind kind, int64_t mantissa, const char *text) {
    JuiScalar value = {kind, false, {mantissa, 0}, {(const uint8_t *)text, (uint32_t)strlen(text)}};
    (void)jui_data_put(&data, 0, (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)}, &value);
}

static void prepare(void) {
    jui_data_init(&data);
    (void)jui_data_open(&data, 0);
    put("/list", jui_kind_array, 0, "");
    put("/list/0/cents", jui_kind_number, 1250, "");
    put("/list/0/state", jui_kind_string, 0, "paid");
    put("/list/1/cents", jui_kind_number, -7, "");
    put("/list/1/state", jui_kind_string, 0, "open");
    put("/word", jui_kind_string, 0, "paid");
    put("/large", jui_kind_number, INT64_MAX, "");
    put("/least", jui_kind_number, INT64_MIN, "");
}

int LLVMFuzzerTestOneInput(const uint8_t *bytes, size_t size) {
    JuiValue result;
    JuiBytes text;
    prepare();
    next_byte = bytes;
    last_byte = bytes + size;
    records_program_reset(&writer);
    call_op(0);
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), 0};
    if (length > 0 && jui_eval(&expr, input, &result) == jui_expr_ok) {
        (void)jui_expr_text(&expr, result, &text);
        if (result.type == jui_type_number && result.number.scale > jui_data_scale_cap) {
            __builtin_trap();
        }
    }
    return 0;
}
