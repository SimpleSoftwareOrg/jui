#include <string.h>

#include "ctest/ctest.h"
#include "records/records.h"
#include "sample.h"
#include "walk.h"

static uint64_t program_words[1024];
static RecordsProgramWriter writer;

static uint8_t *program_bytes(void) {
    return (uint8_t *)program_words;
}

static void op_at(uint32_t length, uint32_t position, RecordsOp *instruction) {
    memset(instruction, 0, sizeof *instruction);
    (void)records_program_op(program_bytes(), length, position, instruction);
}

static void store_op(uint32_t position, const RecordsOp *instruction) {
    memcpy(program_bytes() + records_program_header_bytes + position * sizeof *instruction, instruction, sizeof *instruction);
}

static void template_program_checks(ctest_t *test) {
    uint32_t length = sample_program(program_bytes(), sizeof program_words, false);
    RecordsOp instruction;
    CHECK(test, length > 0);
    CHECK(test, records_program_check(program_bytes(), length, false));
    CHECK(test, !records_program_check(program_bytes(), length, true));
    op_at(length, 1, &instruction);
    CHECK_EQ_U64(test, instruction.code, records_op_path);
    CHECK(test, memcmp(program_bytes() + instruction.offset, "/user/name", 10) == 0);
    op_at(length, 5, &instruction);
    CHECK_EQ_U64(test, instruction.code, records_op_call);
    CHECK_EQ_U64(test, instruction.count, 0);
    CHECK_EQ_U64(test, instruction.index, 1);
    CHECK(test, !records_program_op(program_bytes(), length, 7, &instruction));
}

static void numbers_read_back(ctest_t *test) {
    uint32_t length = sample_program(program_bytes(), sizeof program_words, false);
    RecordsOp instruction;
    double value = 0.0;
    op_at(length, 3, &instruction);
    CHECK_EQ_U64(test, instruction.code, records_op_number);
    memcpy(&value, program_bytes() + instruction.offset, sizeof value);
    CHECK(test, value == 2.5);
}

static void constant_program_checks(ctest_t *test) {
    uint32_t length = sample_program(program_bytes(), sizeof program_words, true);
    CHECK(test, records_program_check(program_bytes(), length, true));
    CHECK(test, !records_program_check(program_bytes(), length - 1, true));
    CHECK(test, !records_program_check(program_bytes(), length + 8, true));
}

static void bad_ops_are_refused(ctest_t *test) {
    uint32_t length = sample_program(program_bytes(), sizeof program_words, false);
    RecordsOp good;
    op_at(length, 0, &good);
    RecordsOp bad = good;
    uint32_t codes[] = {0, records_op_count};
    for (uint32_t i = 0; i < 2; i++) {
        bad.code = codes[i];
        store_op(0, &bad);
        CHECK(test, !records_program_check(program_bytes(), length, false));
    }
    bad = good;
    bad.offset = 8;
    store_op(0, &bad);
    CHECK(test, !records_program_check(program_bytes(), length, false));
    bad.offset = length - 2;
    store_op(0, &bad);
    CHECK(test, !records_program_check(program_bytes(), length, false));
    store_op(0, &good);
    CHECK(test, records_program_check(program_bytes(), length, false));
}

static uint32_t finish_two_strings(uint32_t extra) {
    records_program_reset(&writer);
    records_program_text(&writer, records_op_string, (const uint8_t *)"a", 1);
    records_program_text(&writer, records_op_string, (const uint8_t *)"b", 1);
    if (extra != 0) {
        records_program_emit(&writer, extra, 2, 0);
    }
    return records_program_finish(&writer, program_bytes(), sizeof program_words);
}

static void stack_must_end_with_one_value(ctest_t *test) {
    CHECK(test, !records_program_check(program_bytes(), finish_two_strings(0), false));
    CHECK(test, records_program_check(program_bytes(), finish_two_strings(records_op_list), false));
    CHECK(test, records_program_check(program_bytes(), finish_two_strings(records_op_concat), false));
    CHECK(test, !records_program_check(program_bytes(), finish_two_strings(records_op_object), false));
}

static void every_op_may_wait_for_the_last(ctest_t *test) {
    static const uint32_t values = records_cap_program_ops - 1;
    records_program_reset(&writer);
    for (uint32_t i = 0; i < values; i++) {
        records_program_emit(&writer, records_op_null, 0, 0);
    }
    records_program_emit(&writer, records_op_list, values, 0);
    uint32_t length = records_program_finish(&writer, program_bytes(), sizeof program_words);
    CHECK(test, records_program_check(program_bytes(), length, false));
}

static void writer_refuses_overflow(ctest_t *test) {
    records_program_reset(&writer);
    for (uint32_t i = 0; i <= (uint32_t)records_cap_program_ops; i++) {
        records_program_emit(&writer, records_op_null, 0, 0);
    }
    CHECK(test, writer.failed);
    CHECK_EQ_U64(test, records_program_finish(&writer, program_bytes(), sizeof program_words), 0);
    records_program_reset(&writer);
    records_program_emit(&writer, records_op_null, 0, 0);
    CHECK_EQ_U64(test, records_program_finish(&writer, program_bytes(), 8), 0);
    records_program_resolve(&writer, 0, 0);
    CHECK(test, writer.failed);
}

static void components_are_capped(ctest_t *test) {
    records_program_reset(&writer);
    records_program_emit(&writer, records_op_component, 0, records_cap_component - 1);
    uint32_t length = records_program_finish(&writer, program_bytes(), sizeof program_words);
    CHECK(test, records_program_check(program_bytes(), length, false));
    records_program_reset(&writer);
    records_program_emit(&writer, records_op_component, 0, records_cap_component);
    length = records_program_finish(&writer, program_bytes(), sizeof program_words);
    CHECK(test, !records_program_check(program_bytes(), length, false));
}

static void mutated_programs_stay_inside(ctest_t *test) {
    static uint64_t copy[512];
    uint32_t length = sample_program(program_bytes(), sizeof program_words, false);
    for (uint32_t position = 0; position < length; position++) {
        for (uint32_t value = 0; value < 256; value += 51) {
            WalkCounts counts = {0, 0, 0, 0};
            memcpy(copy, program_words, length);
            ((uint8_t *)copy)[position] = (uint8_t)value;
            CHECK(test, walk_program((const uint8_t *)copy, length, false, &counts));
        }
    }
}

CTEST_SUITE("program",
            {"template_program_checks", template_program_checks},
            {"numbers_read_back", numbers_read_back},
            {"constant_program_checks", constant_program_checks},
            {"bad_ops_are_refused", bad_ops_are_refused},
            {"stack_must_end_with_one_value", stack_must_end_with_one_value},
            {"every_op_may_wait_for_the_last", every_op_may_wait_for_the_last},
            {"writer_refuses_overflow", writer_refuses_overflow},
            {"components_are_capped", components_are_capped},
            {"mutated_programs_stay_inside", mutated_programs_stay_inside})
