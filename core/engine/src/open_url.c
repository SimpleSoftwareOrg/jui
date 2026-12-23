#include "parts.h"

#include <stddef.h>

static void open_flush(JuiEngine *engine) {
    JuiBytes url = {0, 0};
    if (!jui_eval_route_take_open(&engine->routing, &url)) {
        return;
    }
    RecordsOpenUrl *record = records_writer_start(&engine->writer, records_kind_open_url, engine->input_cause);
    if (record == NULL) {
        return;
    }
    record->url = records_writer_tail(&engine->writer, url.bytes, url.length);
    (void)records_writer_finish(&engine->writer);
}

void route_flush(JuiEngine *engine) {
    JuiRouteError error;
    open_flush(engine);
    jui_eval_route_send(&engine->routing, &engine->writer, engine->protocol_sequence);
    while (jui_eval_route_error(&engine->routing, &error)) {
        RecordsError *record = records_writer_start(&engine->writer, records_kind_error, engine->protocol_sequence);
        if (record == 0) {
            return;
        }
        record->code = error.code;
        record->surface = error.surface;
        record->component = RECORDS_NONE;
        record->message = records_writer_tail(&engine->writer, error.message, error.message_length);
        records_writer_finish(&engine->writer);
    }
}
