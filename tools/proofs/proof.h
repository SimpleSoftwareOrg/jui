#ifndef JUI_TOOLS_PROOFS_PROOF_H
#define JUI_TOOLS_PROOFS_PROOF_H

#include <stdbool.h>
#include <stdint.h>

uint8_t proof_any_byte(void);
uint32_t proof_any_word(void);
uint32_t proof_any_below(uint32_t limit);
uint32_t proof_bytes(uint8_t *bytes, uint32_t capacity);

#endif
