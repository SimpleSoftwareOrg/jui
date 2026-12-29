#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static bool surface_synced(const Protocol *protocol, uint32_t slot) {
    return protocol->surfaces.active[slot] && protocol->surfaces.send_data_model[slot];
}

__attribute__((noinline, minsize)) static bool any_synced(const Protocol *protocol) {
    for (uint32_t slot = 0; slot < records_cap_surface; slot++) {
        if (surface_synced(protocol, slot)) {
            return true;
        }
    }
    return false;
}

void line_open(ProtocolWriter *writer, const Protocol *protocol) {
    writer_text(writer, any_synced(protocol) ? "{\"message\":" : "");
}

static void write_surface(ProtocolWriter *writer, const Protocol *protocol, uint32_t slot, bool first) {
    ProtocolText ident = surface_id(protocol, slot);
    writer_raw(writer, ",", first ? 0 : 1);
    writer_string(writer, ident.bytes, ident.length);
    writer_raw(writer, ":", 1);
    if (writer->failed) {
        return;
    }
    uint32_t length = protocol_data_model(protocol, slot, writer->bytes + writer->used, writer->capacity - writer->used);
    writer->failed = length == 0;
    writer->used += length;
}

static void write_models(ProtocolWriter *writer, const Protocol *protocol) {
    bool first = true;
    writer_text(writer, ",\"metadata\":{\"a2uiRendererDataModel\":{\"version\":\"1.0\",\"surfaces\":{");
    for (uint32_t slot = 0; slot < records_cap_surface; slot++) {
        if (surface_synced(protocol, slot)) {
            write_surface(writer, protocol, slot, first);
            first = false;
        }
    }
    writer_text(writer, "}}}}");
}

__attribute__((minsize)) void line_close(ProtocolWriter *writer, const Protocol *protocol) {
    if (any_synced(protocol)) {
        write_models(writer, protocol);
    }
    writer_text(writer, "\n");
}
