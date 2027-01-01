#ifndef JUI_PACKAGES_DISPLAY_DISPLAY_H
#define JUI_PACKAGES_DISPLAY_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    display_qr_versions = 9,
    display_qr_side_cap = 53,
    display_qr_row_bytes = 7,
    display_qr_codeword_cap = 292,
    display_qr_ecc_cap = 30,
    display_qr_level_l = 0,
    display_qr_level_m = 1,
    display_qr_level_q = 2,
    display_qr_level_h = 3,
    display_qr_masks = 8,
    display_qr_mask_shift = 2
};

typedef struct {
    uint32_t side;
    uint32_t version;
    uint32_t mask;
    uint8_t dark[display_qr_side_cap][display_qr_row_bytes];
} DisplayQr;

extern const SdkPackage display_descriptor;
__attribute__((warn_unused_result)) const SdkPackage *display_package(void);
__attribute__((warn_unused_result)) bool display_qr_encode(const uint8_t *text, uint32_t length, uint32_t options, DisplayQr *code);
__attribute__((warn_unused_result)) bool display_qr_module(const DisplayQr *code, uint32_t column, uint32_t row);
__attribute__((warn_unused_result)) uint32_t display_qr_capacity(uint32_t version, uint32_t level);
void display_qr_reed_solomon(const uint8_t *data, uint32_t length, uint32_t degree, uint8_t *ecc);
__attribute__((warn_unused_result)) uint32_t display_qr_format_bits(uint32_t level, uint32_t mask);
__attribute__((warn_unused_result)) uint32_t display_qr_version_bits(uint32_t version);

#endif
