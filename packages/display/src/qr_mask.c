#include "qr.h"

enum {
    format_data_bits = 10,
    format_generator = 1335,
    format_xor = 21522,
    format_bits = 15,
    format_split = 6,
    format_middle = 8,
    format_near = 7,
    format_corner = 14,
    version_data_bits = 12,
    version_generator = 7973,
    level_count = 4,
    mask_third = 3,
    mask_half = 2,
    run_start = 5,
    run_penalty = 3,
    block_penalty = 3,
    finder_penalty = 40,
    finder_window = 11,
    balance_penalty = 10,
    balance_scale = 20
};

static const uint8_t level_format[level_count] = {1, 0, 3, 2};
static const uint8_t finder_like[2][finder_window] = {
    {1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0},
    {0, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1},
};

uint32_t display_qr_format_bits(uint32_t level, uint32_t mask) {
    uint32_t data = (uint32_t)level_format[level % level_count] << mask_third | (mask % display_qr_masks);
    uint32_t remainder = data;
    for (uint32_t i = 0; i < format_data_bits; i++) {
        remainder = (remainder << 1) ^ ((remainder >> (format_data_bits - 1)) * format_generator);
    }
    return (data << format_data_bits | remainder) ^ format_xor;
}

uint32_t display_qr_version_bits(uint32_t version) {
    uint32_t remainder = version;
    for (uint32_t i = 0; i < version_data_bits; i++) {
        remainder = (remainder << 1) ^ ((remainder >> (version_data_bits - 1)) * version_generator);
    }
    return version << version_data_bits | remainder;
}

static void format_module(DisplayQr *code, QrGrid functions, uint32_t place, bool dark) {
    uint32_t column = place >> qr_byte_bits;
    uint32_t row = place & qr_byte_mask;
    qr_set(code->dark, column, row, dark);
    qr_set(functions, column, row, true);
}

static uint32_t first_copy(uint32_t i) {
    if (i < format_split) {
        return format_middle << qr_byte_bits | i;
    }
    if (i < format_middle) {
        return format_middle << qr_byte_bits | (i + 1);
    }
    return i == format_middle ? format_near << qr_byte_bits | format_middle : (format_corner - i) << qr_byte_bits | format_middle;
}

static uint32_t second_copy(uint32_t i, uint32_t side) {
    if (i < format_middle) {
        return (side - 1 - i) << qr_byte_bits | format_middle;
    }
    return format_middle << qr_byte_bits | (side - format_bits + i);
}

void qr_draw_format(DisplayQr *code, QrGrid functions, uint32_t level, uint32_t mask) {
    uint32_t bits = display_qr_format_bits(level, mask);
    for (uint32_t i = 0; i < format_bits; i++) {
        bool dark = ((bits >> i) & 1) != 0;
        format_module(code, functions, first_copy(i), dark);
        format_module(code, functions, second_copy(i, code->side), dark);
    }
    format_module(code, functions, format_middle << qr_byte_bits | (code->side - format_middle), true);
}

static bool masked(uint32_t mask, uint32_t column, uint32_t row) {
    uint32_t product = column * row;
    const bool patterns[display_qr_masks] = {
        (column + row) % mask_half == 0,
        row % mask_half == 0,
        column % mask_third == 0,
        (column + row) % mask_third == 0,
        (column / mask_third + row / mask_half) % mask_half == 0,
        product % mask_half + product % mask_third == 0,
        (product % mask_half + product % mask_third) % mask_half == 0,
        ((column + row) % mask_half + product % mask_third) % mask_half == 0,
    };
    return patterns[mask % display_qr_masks];
}

void qr_apply_mask(DisplayQr *code, const QrGrid functions, uint32_t mask) {
    for (uint32_t row = 0; row < code->side; row++) {
        for (uint32_t column = 0; column < code->side; column++) {
            bool flip = !qr_get(functions, column, row) && masked(mask, column, row);
            qr_set(code->dark, column, row, qr_get(code->dark, column, row) != flip);
        }
    }
}

static bool module_at(const DisplayQr *code, uint32_t line, uint32_t along, bool across) {
    return across ? qr_get(code->dark, line, along) : qr_get(code->dark, along, line);
}

static uint32_t run_score(const DisplayQr *code, uint32_t line, bool across) {
    uint32_t score = 0;
    uint32_t run = 1;
    for (uint32_t i = 1; i <= code->side; i++) {
        bool same = i < code->side && module_at(code, line, i, across) == module_at(code, line, i - 1, across);
        score += !same && run >= run_start ? run_penalty + run - run_start : 0;
        run = same ? run + 1 : 1;
    }
    return score;
}

static bool finder_at(const DisplayQr *code, uint32_t line, uint32_t start, bool across) {
    bool first = true;
    bool second = true;
    for (uint32_t i = 0; i < finder_window; i++) {
        bool dark = module_at(code, line, start + i, across);
        first = first && dark == (finder_like[0][i] != 0);
        second = second && dark == (finder_like[1][i] != 0);
    }
    return first || second;
}

static uint32_t line_score(const DisplayQr *code, uint32_t line, bool across) {
    uint32_t score = run_score(code, line, across);
    for (uint32_t start = 0; start + finder_window <= code->side; start++) {
        score += finder_at(code, line, start, across) ? finder_penalty : 0;
    }
    return score;
}

static uint32_t block_score(const DisplayQr *code, uint32_t row, uint32_t *dark) {
    uint32_t score = 0;
    for (uint32_t column = 0; column < code->side; column++) {
        bool here = qr_get(code->dark, column, row);
        *dark += here ? 1 : 0;
        bool block = column > 0 && row > 0 && here == qr_get(code->dark, column - 1, row) && here == qr_get(code->dark, column, row - 1) &&
                     here == qr_get(code->dark, column - 1, row - 1);
        score += block ? block_penalty : 0;
    }
    return score;
}

uint32_t qr_penalty(const DisplayQr *code) {
    uint32_t score = 0;
    uint32_t dark = 0;
    uint32_t total = code->side * code->side;
    for (uint32_t line = 0; line < code->side; line++) {
        score += line_score(code, line, false) + line_score(code, line, true) + block_score(code, line, &dark);
    }
    uint32_t scaled = dark * balance_scale;
    uint32_t even = total * balance_penalty;
    uint32_t twice = scaled > even ? scaled - even : even - scaled;
    uint32_t steps = (twice + total - 1) / total;
    return score + (steps > 0 ? steps - 1 : 0) * balance_penalty;
}
