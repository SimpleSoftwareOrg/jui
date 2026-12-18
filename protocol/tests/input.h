#ifndef JUI_PROTOCOL_TESTS_INPUT_H
#define JUI_PROTOCOL_TESTS_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "harness.h"

void input_start(void);
void input_put(const char *text);
void input_repeat(const char *text, uint32_t count);
void input_number(uint32_t value);
const char *input_text(void);
uint32_t input_length(void);
bool capture_has(const Capture *from, const char *needle);

#endif
