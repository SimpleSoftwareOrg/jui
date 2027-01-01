#ifndef JUI_PACKAGES_DISPLAY_SRC_QR_H
#define JUI_PACKAGES_DISPLAY_SRC_QR_H

#include "packages/display/display.h"

typedef uint8_t QrGrid[display_qr_side_cap][display_qr_row_bytes];

enum {
    qr_byte_bits = 8,
    qr_byte_mask = 255,
    qr_finder = 7,
    qr_timing = 6,
    qr_top_bit = 7
};

__attribute__((warn_unused_result)) uint8_t qr_byte(uint32_t value);
__attribute__((warn_unused_result)) bool qr_get(const QrGrid grid, uint32_t column, uint32_t row);
void qr_set(QrGrid grid, uint32_t column, uint32_t row, bool dark);
__attribute__((warn_unused_result)) uint32_t qr_build(const uint8_t *text, uint32_t length, uint32_t version, uint32_t level);
__attribute__((warn_unused_result)) const uint8_t *qr_codewords(void);
void qr_draw_functions(DisplayQr *code, QrGrid functions, uint32_t level);
void qr_place(DisplayQr *code, const QrGrid functions, const uint8_t *codewords, uint32_t count);
void qr_apply_mask(DisplayQr *code, const QrGrid functions, uint32_t mask);
void qr_draw_format(DisplayQr *code, QrGrid functions, uint32_t level, uint32_t mask);
__attribute__((warn_unused_result)) uint32_t qr_penalty(const DisplayQr *code);

#endif
