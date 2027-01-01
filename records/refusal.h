#ifndef JUI_RECORDS_REFUSAL_H
#define JUI_RECORDS_REFUSAL_H

#include "records/records.h"

__attribute__((warn_unused_result)) uint32_t records_refusal(RecordsWriter *writer, const uint8_t *record, uint32_t length, uint32_t code);

#endif
