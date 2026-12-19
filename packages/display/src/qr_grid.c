#include "qr.h"

enum {
    finder_reach = 4,
    finder_span = 9,
    finder_ring = 2,
    align_reach = 2,
    align_span = 5,
    align_first = 6,
    align_cap = 7,
    align_from = 2,
    align_step = 7,
    align_width = 8,
    align_gaps = 3,
    align_round = 5,
    late_version = 7,
    version_bits = 18,
    version_rows = 3,
    version_offset = 11,
    side_base = 17,
    side_step = 4,
    period = 2,
    qr_spot_mask = 65535
};

bool qr_get(const QrGrid grid, uint32_t column, uint32_t row) {
    return ((grid[row][column / qr_byte_bits] >> (column % qr_byte_bits)) & 1) != 0;
}

void qr_set(QrGrid grid, uint32_t column, uint32_t row, bool dark) {
    uint32_t bit = 1u << (column % qr_byte_bits);
    uint32_t cell = grid[row][column / qr_byte_bits];
    grid[row][column / qr_byte_bits] = qr_byte(dark ? cell | bit : cell & ~bit);
}

static uint32_t spot(uint32_t column, uint32_t row) {
    return column << qr_byte_bits * period | row;
}

static void mark(DisplayQr *code, QrGrid functions, uint32_t where, bool dark) {
    uint32_t column = where >> qr_byte_bits * period;
    uint32_t row = where & qr_spot_mask;
    if (column < code->side && row < code->side) {
        qr_set(code->dark, column, row, dark);
        qr_set(functions, column, row, true);
    }
}

static uint32_t apart(uint32_t first, uint32_t second) {
    return first > second ? first - second : second - first;
}

static void square(DisplayQr *code, QrGrid functions, uint32_t center, uint32_t reach) {
    uint32_t column = center >> qr_byte_bits * period;
    uint32_t row = center & qr_byte_mask;
    for (uint32_t i = 0; i <= reach * period; i++) {
        for (uint32_t j = 0; j <= reach * period; j++) {
            uint32_t ring = apart(i, reach) > apart(j, reach) ? apart(i, reach) : apart(j, reach);
            bool dark = reach == finder_reach ? ring != finder_ring && ring != finder_reach : ring != 1;
            mark(code, functions, spot(column + j - reach, row + i - reach), dark);
        }
    }
}

static uint32_t aligns(uint32_t version, uint32_t *positions) {
    uint32_t count = version / align_step + align_from;
    uint32_t step = (version * align_width + count * align_gaps + align_round) / (count * side_step - side_step) * period;
    uint32_t side = side_base + side_step * version;
    positions[0] = align_first;
    for (uint32_t i = 1; i < count; i++) {
        positions[i] = side - qr_finder - (count - 1 - i) * step;
    }
    return version >= align_from ? count : 0;
}

static void draw_aligns(DisplayQr *code, QrGrid functions) {
    uint32_t positions[align_cap];
    uint32_t count = aligns(code->version, positions);
    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t j = 0; j < count; j++) {
            bool corner = (i == 0 && j == 0) || (i == 0 && j == count - 1) || (i == count - 1 && j == 0);
            if (!corner) {
                square(code, functions, positions[j] << qr_byte_bits * period | positions[i], align_reach);
            }
        }
    }
}

static void draw_version(DisplayQr *code, QrGrid functions) {
    uint32_t bits = display_qr_version_bits(code->version);
    for (uint32_t i = 0; i < version_bits && code->version >= late_version; i++) {
        uint32_t near = code->side - version_offset + i % version_rows;
        bool dark = ((bits >> i) & 1) != 0;
        mark(code, functions, spot(near, i / version_rows), dark);
        mark(code, functions, spot(i / version_rows, near), dark);
    }
}

void qr_draw_functions(DisplayQr *code, QrGrid functions, uint32_t level) {
    uint32_t far = code->side - finder_reach;
    uint32_t near = finder_reach - 1;
    for (uint32_t i = 0; i < code->side; i++) {
        mark(code, functions, spot(qr_timing, i), i % period == 0);
        mark(code, functions, spot(i, qr_timing), i % period == 0);
    }
    square(code, functions, near << qr_byte_bits * period | near, finder_reach);
    square(code, functions, far << qr_byte_bits * period | near, finder_reach);
    square(code, functions, near << qr_byte_bits * period | far, finder_reach);
    draw_aligns(code, functions);
    qr_draw_format(code, functions, level, 0);
    draw_version(code, functions);
}

void qr_place(DisplayQr *code, const QrGrid functions, const uint8_t *codewords, uint32_t count) {
    uint32_t bit = 0;
    for (uint32_t right = code->side - 1; right >= 1 && right < code->side; right -= period) {
        right = right == qr_timing ? right - 1 : right;
        bool upward = ((right + 1) & period) == 0;
        for (uint32_t step = 0; step < code->side * period; step++) {
            uint32_t column = right - step % period;
            uint32_t row = upward ? code->side - 1 - step / period : step / period;
            if (!qr_get(functions, column, row) && bit < count * qr_byte_bits) {
                qr_set(code->dark, column, row, ((codewords[bit / qr_byte_bits] >> (qr_top_bit - bit % qr_byte_bits)) & 1) != 0);
                bit++;
            }
        }
    }
}
