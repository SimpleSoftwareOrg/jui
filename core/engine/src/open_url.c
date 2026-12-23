#include "parts.h"

#include <stddef.h>

static void open_record(JuiEngine *engine, JuiBytes url) {
    RecordsOpenUrl *record = records_writer_start(&engine->writer, records_kind_open_url, engine->input_cause);
    if (record == NULL) {
        return;
    }
    record->url = records_writer_tail(&engine->writer, url.bytes, url.length);
    (void)records_writer_finish(&engine->writer);
}

static void open_error(JuiEngine *engine, uint32_t surface, JuiBytes message) {
    RecordsError *record = records_writer_start(&engine->writer, records_kind_error, engine->protocol_sequence);
    if (record == NULL) {
        return;
    }
    record->code = records_code_expression_error;
    record->surface = surface;
    record->component = RECORDS_NONE;
    record->message = records_writer_tail(&engine->writer, message.bytes, message.length);
    (void)records_writer_finish(&engine->writer);
}

void route_open_flush(JuiEngine *engine) {
    JuiBytes text = {0, 0};
    if (jui_eval_route_take_open(&engine->routing, &text)) {
        open_record(engine, text);
    }
    uint32_t surface = RECORDS_NONE;
    text = (JuiBytes){0, 0};
    if (jui_eval_route_take_refusal(&engine->routing, &surface, &text)) {
        open_error(engine, surface, text);
    }
}
