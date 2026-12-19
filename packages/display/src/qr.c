#include "qr.h"

enum {
    header_bits = 12,
    side_base = 17,
    side_step = 4,
    level_mask = 3
};

static QrGrid functions;

static uint32_t version_for(uint32_t length, uint32_t level) {
    uint32_t version = 1;
    while (version <= display_qr_versions && display_qr_capacity(version, level) * qr_byte_bits < header_bits + length * qr_byte_bits) {
        version++;
    }
    return version;
}

static void clear(DisplayQr *code, uint32_t version) {
    code->version = version;
    code->side = side_base + side_step * version;
    code->mask = 0;
    for (uint32_t row = 0; row < display_qr_side_cap; row++) {
        for (uint32_t i = 0; i < display_qr_row_bytes; i++) {
            code->dark[row][i] = 0;
            functions[row][i] = 0;
        }
    }
}

static uint32_t best_mask(DisplayQr *code, uint32_t level) {
    uint32_t best = 0;
    uint32_t lowest = UINT32_MAX;
    for (uint32_t mask = 0; mask < display_qr_masks; mask++) {
        qr_apply_mask(code, functions, mask);
        qr_draw_format(code, functions, level, mask);
        uint32_t penalty = qr_penalty(code);
        best = penalty < lowest ? mask : best;
        lowest = penalty < lowest ? penalty : lowest;
        qr_apply_mask(code, functions, mask);
    }
    return best;
}

bool display_qr_encode(const uint8_t *text, uint32_t length, uint32_t options, DisplayQr *code) {
    uint32_t level = options & level_mask;
    uint32_t chosen = options >> display_qr_mask_shift;
    uint32_t version = version_for(length, level);
    if (version > display_qr_versions || chosen > display_qr_masks) {
        return false;
    }
    clear(code, version);
    uint32_t count = qr_build(text, length, version, level);
    qr_draw_functions(code, functions, level);
    qr_place(code, functions, qr_codewords(), count);
    code->mask = chosen == 0 ? best_mask(code, level) : chosen - 1;
    qr_apply_mask(code, functions, code->mask);
    qr_draw_format(code, functions, level, code->mask);
    return true;
}

bool display_qr_module(const DisplayQr *code, uint32_t column, uint32_t row) {
    return column < code->side && row < code->side && qr_get(code->dark, column, row);
}
