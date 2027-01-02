#ifndef JUI_PACKAGES_TABLE_TABLE_H
#define JUI_PACKAGES_TABLE_TABLE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    table_sort_cap = 256,
    table_fixed_bytes = 32,
    table_text_cap = 256,
    table_elapsed_bytes = 10
};

enum {
    table_sort_none = 0,
    table_sort_up = 1,
    table_sort_down = 2,
    table_sort_states = 3,
    table_sort_asked = 3
};

enum {
    table_filter_contains = 0,
    table_filter_equal = 1,
    table_filter_at_least = 2,
    table_filter_at_most = 3,
    table_filter_kinds = 4
};

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} TableBytes;

typedef struct {
    uint8_t *bytes;
    uint32_t length;
    uint32_t capacity;
} TableText;

typedef struct {
    uint32_t start;
    uint32_t length;
    uint32_t mark;
    uint32_t value_start;
    uint32_t value_length;
} TableClause;

typedef struct {
    TableBytes field;
    uint32_t state;
    bool adds;
} TableSortEdit;

typedef struct {
    const TableBytes *texts;
    SdkNode grid;
    SdkNode column;
    uint8_t *first;
    uint8_t *second;
    uint32_t capacity;
    bool descending;
} TableTextSort;

extern const SdkPackage table_descriptor;
__attribute__((warn_unused_result)) const SdkPackage *table_package(void);
__attribute__((warn_unused_result)) uint32_t table_format_fixed(int64_t value, uint32_t precision, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t table_format_elapsed(uint32_t elapsed, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) bool table_csv_special(uint32_t byte);
void table_sort(const int64_t *keys, uint16_t *order, uint32_t count, bool descending);
void table_sort_order(int64_t *keys, uint8_t *order, uint32_t count, bool descending);
void table_sort_texts(int64_t *keys, uint8_t *order, uint32_t count, const TableTextSort *sort);
__attribute__((warn_unused_result)) bool table_number_passes(int64_t value, uint32_t operation, int64_t bound);
__attribute__((warn_unused_result)) bool table_sort_clause(TableBytes text, uint32_t start, TableClause *clause);
__attribute__((warn_unused_result)) bool table_filter_clause(TableBytes text, uint32_t start, TableClause *clause);
__attribute__((warn_unused_result)) uint32_t table_clause_end(const TableClause *clause);
__attribute__((warn_unused_result)) uint32_t table_sort_state(TableBytes text, TableBytes field);
__attribute__((warn_unused_result)) bool table_sort_edit(TableBytes old, TableSortEdit edit, TableText *out);
__attribute__((warn_unused_result)) bool table_text_passes(TableBytes value, uint32_t operation, TableBytes bound);
__attribute__((warn_unused_result)) int32_t table_text_compare(TableBytes first, TableBytes second);
__attribute__((warn_unused_result)) bool table_parse_fixed(TableBytes text, uint32_t precision, int64_t *value);
__attribute__((warn_unused_result)) int64_t table_text_key(TableBytes text);
__attribute__((warn_unused_result)) int64_t table_digits_key(TableBytes text);

#endif
