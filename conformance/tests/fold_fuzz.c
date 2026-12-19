#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "conformance/tests/model/model.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Model model;
static uint64_t aligned_input[records_cap_record_bytes / sizeof(uint64_t)];

enum { stall_limit = 8 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool drain(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&protocol, &length);
    bool folded = model_fold(&model, records, length) == length;
    protocol_records_drained(&protocol, length);
    const uint8_t *json = protocol_json(&protocol, &length);
    protocol_json_drained(&protocol, json != NULL ? length : 0);
    return folded;
}

static bool fold_messages(const uint8_t *data, uint32_t length) {
    ProtocolConfig config = protocol_config_default();
    protocol_open(&protocol, &config);
    bool folded = drain();
    uint32_t done = 0;
    for (uint32_t stalls = 0; done < length && stalls < stall_limit;) {
        uint32_t used = protocol_feed(&protocol, data + done, length - done);
        stalls = used == 0 ? stalls + 1 : 0;
        done += used;
        folded = drain() && folded;
    }
    for (uint32_t round = 0; round < stall_limit; round++) {
        protocol_finish(&protocol);
        folded = drain() && folded;
    }
    bool roomy = !model.tree.failed;
    return done == length && (!roomy || (folded && model.refused == 0));
}

static bool surfaces_hold(void) {
    bool held = true;
    for (uint32_t surface = 0; surface < records_cap_surface; surface++) {
        held = held && (!model.active[surface] || model_component_count(&model, surface) <= records_cap_component);
    }
    return held;
}

static bool fold_records(const uint8_t *data, uint32_t length) {
    memcpy(aligned_input, data, length);
    return model_fold(&model, (const uint8_t *)aligned_input, length) <= length;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t length = size > sizeof aligned_input ? (uint32_t)sizeof aligned_input : (uint32_t)size;
    bool messages = length > 0 && (data[0] == '{' || data[0] == '[');
    model_open(&model);
    bool kept = messages ? fold_messages(data, length) : fold_records(data, length);
    if (!kept || !surfaces_hold()) {
        __builtin_trap();
    }
    return 0;
}
