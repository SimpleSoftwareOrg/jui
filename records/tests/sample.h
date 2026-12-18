#ifndef JUI_RECORDS_TESTS_SAMPLE_H
#define JUI_RECORDS_TESTS_SAMPLE_H

#include <stdint.h>

#include "records/records.h"

uint32_t sample_program(uint8_t *out, uint32_t capacity, bool constant_only);
uint32_t sample_stream(uint8_t *buffer, uint32_t capacity);

#endif
