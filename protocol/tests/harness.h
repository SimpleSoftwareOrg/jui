#ifndef JUI_PROTOCOL_TESTS_HARNESS_H
#define JUI_PROTOCOL_TESTS_HARNESS_H

#include <stdbool.h>
#include <stdint.h>

#include "protocol/protocol.h"

enum { capture_record_words = 262144, capture_json_bytes = 1048576, capture_text_bytes = 1048576 };

typedef struct {
    uint64_t records[capture_record_words];
    uint32_t records_used;
    uint8_t json[capture_json_bytes];
    uint32_t json_used;
    char text[capture_text_bytes];
    uint32_t text_used;
    uint32_t short_feeds;
    bool stalled;
} Capture;

void harness_open(Protocol *protocol, bool strict, const ProtocolCatalog *const *catalogs, uint32_t count);
void harness_reset(Capture *capture);
void harness_drain(Protocol *protocol, Capture *capture);
void harness_feed(Protocol *protocol, const uint8_t *input, uint32_t length, Capture *capture);
void harness_lazy(Protocol *protocol, const uint8_t *input, uint32_t length, Capture *capture);
void harness_run(Protocol *protocol, const char *input, uint32_t piece, Capture *capture);
void harness_finish(Protocol *protocol, Capture *capture);
const char *harness_describe(Capture *capture);
const uint8_t *harness_records(const Capture *capture);

#endif
