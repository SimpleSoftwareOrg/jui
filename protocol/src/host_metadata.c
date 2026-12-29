#include <stddef.h>

#include "protocol/src/internal.h"

enum { metadata_root_depth = 1, metadata_member_depth = 2 };

typedef struct {
    ProtocolWriter writer;
    uint32_t depth;
    bool comma;
    bool pending;
    bool seen;
    bool done;
    bool failed;
} MetadataWalk;

static void walk_separate(MetadataWalk *walk) {
    if (walk->comma) {
        writer_raw(&walk->writer, ",", 1);
    }
}

static void walk_open(MetadataWalk *walk, uint32_t kind) {
    bool object = kind == json_event_object_begin;
    if (walk->depth < metadata_member_depth) {
        walk->failed = walk->failed || !object || (walk->depth == metadata_root_depth && !walk->pending);
        walk->pending = false;
        walk->depth++;
        return;
    }
    walk_separate(walk);
    writer_raw(&walk->writer, object ? "{" : "[", 1);
    walk->comma = false;
    walk->depth++;
}

static void walk_close(MetadataWalk *walk, uint32_t kind) {
    walk->depth--;
    if (walk->depth < metadata_member_depth) {
        walk->done = walk->depth == 0;
        return;
    }
    writer_raw(&walk->writer, kind == json_event_object_end ? "}" : "]", 1);
    walk->comma = true;
}

static bool extension_name(const ProtocolText *key) {
    return text_identifier(key) && !text_is(key, extension_digest_key) && !text_is(key, extension_press_key);
}

static void walk_key(MetadataWalk *walk, const ProtocolText *key) {
    if (walk->depth == metadata_root_depth) {
        walk->failed = walk->failed || walk->seen || !text_is(key, "extensions");
        walk->pending = true;
        walk->seen = true;
        return;
    }
    bool named = walk->depth > metadata_member_depth || extension_name(key);
    walk->failed = walk->failed || !named;
    walk_separate(walk);
    writer_string(&walk->writer, key->bytes, key->length);
    writer_raw(&walk->writer, ":", 1);
    walk->comma = false;
}

static void walk_scalar(MetadataWalk *walk, const JsonEvent *event) {
    walk->failed = walk->failed || walk->depth < metadata_member_depth;
    walk_separate(walk);
    if (event->kind == json_event_string) {
        writer_string(&walk->writer, event->text, event->length);
    } else if (event->kind == json_event_number) {
        writer_raw(&walk->writer, event->text, event->length);
    } else {
        writer_text(&walk->writer, event->kind == json_event_true ? "true" : event->kind == json_event_false ? "false" : "null");
    }
    walk->comma = true;
}

static void walk_event(MetadataWalk *walk, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    if (event->kind == json_event_object_begin || event->kind == json_event_array_begin) {
        walk_open(walk, event->kind);
    } else if (event->kind == json_event_object_end || event->kind == json_event_array_end) {
        walk_close(walk, event->kind);
    } else if (event->kind == json_event_key) {
        walk_key(walk, &text);
    } else if (event->kind >= json_event_string && event->kind <= json_event_null) {
        walk_scalar(walk, event);
    }
    walk->failed = walk->failed || event->kind == json_event_error;
}

static bool only_space(const uint8_t *bytes, uint32_t length) {
    bool space = true;
    for (uint32_t i = 0; i < length; i++) {
        space = space && (bytes[i] == ' ' || bytes[i] == '\t' || bytes[i] == '\n' || bytes[i] == '\r');
    }
    return space;
}

static void walk_bytes(ProtocolActionMetadata *metadata, MetadataWalk *walk, const uint8_t *bytes, uint32_t length) {
    uint32_t used = 0;
    bool ended = false;
    JsonEvent event = {json_event_start, 0, NULL, 0};
    json_open(&metadata->tokenizer);
    while (!walk->failed && event.kind != json_event_end) {
        used += json_next(&metadata->tokenizer, bytes + used, length - used, &event);
        walk_event(walk, &event);
        if (event.kind == json_event_none) {
            walk->failed = ended;
            json_end_of_input(&metadata->tokenizer);
            ended = true;
        }
    }
    walk->failed = walk->failed || !walk->done || !only_space(bytes + used, length - used);
}

__attribute__((minsize)) uint32_t protocol_action_metadata(Protocol *protocol, uint32_t cause, const uint8_t *bytes, uint32_t length) {
    ProtocolActionMetadata *metadata = &protocol->action_metadata;
    MetadataWalk walk = {{metadata->bytes, protocol_action_metadata_cap, 0, false}, 0, false, false, false, false, false};
    metadata->held = false;
    if (bytes == NULL || length == 0) {
        return 0;
    }
    walk_bytes(metadata, &walk, bytes, length);
    if (walk.failed || walk.writer.failed) {
        return records_code_validation_failed;
    }
    metadata->cause = cause;
    metadata->length = walk.writer.used;
    metadata->held = true;
    return 0;
}
