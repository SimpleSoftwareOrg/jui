#include "parts.h"

#include <stddef.h>

static void open_flush(JuiEngine *engine) {
    JuiBytes url = {0, 0};
    if (!jui_eval_route_take_open(&engine->routing, &url)) {
        return;
    }
    RecordsOpenUrl *record = records_writer_start(&engine->writer, records_kind_open_url, engine->input_cause);
    if (record != NULL) {
        record->url = records_writer_tail(&engine->writer, url.bytes, url.length);
    }
    engine->lost_acts += record != NULL && records_writer_finish(&engine->writer) > 0 ? 0 : 1;
}

void route_flush(JuiEngine *engine) {
    JuiRouteError error;
    open_flush(engine);
    (void)jui_eval_route_send(&engine->routing, &engine->writer, engine->protocol_sequence);
    while (jui_eval_route_error(&engine->routing, &error)) {
        ErrorPlace place = {error.code, error.surface, RECORDS_NONE};
        if (!parts_error(engine, place, (JuiBytes){error.message, error.message_length})) {
            return;
        }
    }
}
