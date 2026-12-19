#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

void response_open(ProtocolWriter *writer, const ProtocolText *call_id) {
    writer_text(writer, "{\"version\":\"1.0\",\"rendererFunctionResponse\":{\"functionCallId\":");
    writer_string(writer, call_id->bytes, call_id->length);
}

void response_error(ProtocolWriter *writer, uint32_t code, const ProtocolText *message) {
    writer_text(writer, ",\"error\":{\"code\":");
    writer_string(writer, (const uint8_t *)records_code_names[code], text_size(records_code_names[code]));
    writer_member(writer, "message", false);
    writer_string(writer, message->bytes, message->length);
    writer_text(writer, "}}}");
}

static bool result_valid(Protocol *protocol, const uint8_t *record, const RecordsFunctionResult *result, ConstantTree *tree) {
    if (result->call_id.length > protocol_id_cap) {
        return false;
    }
    if (result->code != 0) {
        return result->code < records_code_count;
    }
    return constant_tree(protocol, record + result->value.offset, result->value.length, tree);
}

static void write_result(ProtocolWriter *writer, const uint8_t *record, const RecordsFunctionResult *result, const ConstantTree *tree) {
    ProtocolText call_id = {record + result->call_id.offset, result->call_id.length};
    ProtocolText message = {record + result->message.offset, result->message.length};
    response_open(writer, &call_id);
    if (result->code != 0) {
        response_error(writer, result->code, &message);
        return;
    }
    writer_member(writer, "value", false);
    constant_write(writer, tree, tree->count - 1);
    writer_text(writer, "}}");
}

bool result_json(Protocol *protocol, const uint8_t *record, bool *valid) {
    RecordsFunctionResult result;
    ConstantTree tree;
    memcpy(&result, record, sizeof result);
    *valid = result_valid(protocol, record, &result, &tree);
    if (!*valid) {
        return false;
    }
    ProtocolWriter writer = json_writer(protocol);
    line_open(&writer, protocol);
    write_result(&writer, record, &result, &tree);
    line_close(&writer, protocol);
    json_commit(protocol, &writer);
    return !writer.failed;
}
