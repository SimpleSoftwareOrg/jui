#include <stddef.h>

#include "protocol/src/internal.h"

static void write_inline(ProtocolWriter *writer, const ProtocolConfig *config) {
    bool first = true;
    for (uint32_t i = 0; i < config->catalog_count; i++) {
        const char *definition = config->catalogs[i]->definition;
        if (definition != NULL) {
            writer_text(writer, first ? ",\"inlineCatalogs\":[" : ",");
            writer_text(writer, definition);
            first = false;
        }
    }
    writer_text(writer, first ? "" : "]");
}

static void write_catalogs(ProtocolWriter *writer, const ProtocolConfig *config) {
    writer_text(writer, "{\"1.0\":{\"supportedCatalogIds\":[");
    for (uint32_t i = 0; i < config->catalog_count; i++) {
        const char *name = config->catalogs[i]->catalog_id;
        writer_text(writer, i == 0 ? "" : ",");
        writer_string(writer, (const uint8_t *)name, text_size(name));
    }
    writer_text(writer, "]");
    write_inline(writer, config);
    writer_text(writer, "}");
}

static void write_limits(ProtocolWriter *writer) {
    writer_member(writer, protocol_limits_key, false);
    writer_text(writer, "{");
    for (uint32_t i = 0; i < protocol_limit_count; i++) {
        writer_member(writer, protocol_limits[i].name, i == 0);
        writer_unsigned(writer, protocol_limits[i].value, 1);
    }
    writer_text(writer, "}");
}

static bool holds_basic(const ProtocolConfig *config) {
    for (uint32_t i = 0; i < config->catalog_count; i++) {
        if (config->catalogs[i] == &protocol_catalog_basic) {
            return true;
        }
    }
    return false;
}

static void write_extensions(ProtocolWriter *writer, const ProtocolConfig *config) {
    writer_member(writer, extension_window_key, false);
    writer_text(writer, "{}");
    writer_member(writer, extension_log_key, false);
    writer_text(writer, "{}");
    writer_member(writer, extension_answered_key, false);
    writer_text(writer, "{}");
    if (holds_basic(config)) {
        writer_member(writer, extension_basic_key, false);
        writer_text(writer, protocol_catalog_basic_extensions);
    }
    writer_text(writer, "}\n");
}

uint32_t protocol_capabilities(const ProtocolConfig *config, uint8_t *out, uint32_t capacity) {
    ProtocolWriter writer = {out, capacity, 0, false};
    write_catalogs(&writer, config);
    write_limits(&writer);
    write_extensions(&writer, config);
    return writer.failed ? 0 : writer.used;
}
