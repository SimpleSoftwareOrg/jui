#include "core.h"
#include "dispatch.h"
#include "records.h"
#include "sdk_abi.h"

__attribute__((import_module("host"), import_name("exchange"))) uint32_t host_exchange(uint32_t slot, uint32_t length);

static RecordsRequest request;
static RecordsAnswer answer;
static uint32_t loaded_count[core_slot_cap];
static uint32_t current_slot;

uint32_t dispatch_loaded(uint32_t slot) {
    return slot < core_slot_cap && loaded_count[slot] != 0;
}

RecordsRequest *core_request(void) {
    return &request;
}

RecordsAnswer *core_answer(void) {
    return &answer;
}

uint32_t core_answer_bytes(void) {
    return (uint32_t)sizeof answer;
}

static void begin_batch(uint32_t kind) {
    request.batch.kind = kind;
    request.batch.count = 0;
    request.batch.tail_words = 0;
    request.batch.reserved = 0;
}

static void push_tail(uint32_t word) {
    request.tail[request.batch.tail_words++] = word;
}

static uint32_t node_words(SdkNode node) {
    return 2 * sdk_child_count(node) + sdk_data_count(node);
}

static void fill_texts(RecordsEntry *entry, SdkNode node) {
    for (uint32_t slot = 0; slot < sdk_text_slots; slot++) {
        for (uint32_t style = 0; style < sdk_style_count; style++) {
            entry->text_sizes[slot * sdk_style_count + style] = sdk_text_size(node, slot, style);
        }
    }
}

static void fill_tail(RecordsEntry *entry, SdkNode node) {
    entry->child_first = request.batch.tail_words;
    entry->child_count = sdk_child_count(node);
    for (uint32_t i = 0; i < entry->child_count; i++) {
        SdkNode child = sdk_child(node, i);
        push_tail(child);
        push_tail(sdk_child_size(child));
    }
    entry->data_first = request.batch.tail_words;
    entry->data_count = sdk_data_count(node);
    for (uint32_t i = 0; i < entry->data_count; i++) {
        push_tail((uint32_t)sdk_data_value(node, i));
    }
}

static void fill_entry(RecordsEntry *entry, SdkNode node) {
    entry->node = node;
    entry->type = core_node_type(node);
    entry->point = core_node_point(node);
    entry->size = core_node_size(node);
    for (uint32_t slot = 0; slot < sdk_number_slots; slot++) {
        entry->numbers[slot] = sdk_number(node, slot);
    }
    fill_texts(entry, node);
    fill_tail(entry, node);
}

static uint32_t compact(void) {
    uint32_t *target = (uint32_t *)&request.entries[request.batch.count];
    for (uint32_t i = 0; i < request.batch.tail_words; i++) {
        target[i] = request.tail[i];
    }
    return (uint32_t)(sizeof request.batch + request.batch.count * sizeof(RecordsEntry) + request.batch.tail_words * 4);
}

static void apply_reply(const RecordsReply *reply) {
    switch (reply->kind) {
    case reply_size:
        if (core_node_slot(reply->first) == current_slot) {
            core_node_set_size(reply->first, reply->second);
        }
        break;
    case reply_place:
        sdk_place(reply->first, reply->second, reply->third);
        break;
    case reply_rect:
        sdk_rect(reply->first, reply->second, reply->third);
        break;
    case reply_text:
        sdk_text_draw(reply->first, reply->second / sdk_style_count, reply->third, reply->second % sdk_style_count);
        break;
    case reply_focus:
        sdk_focus(reply->first, reply->second, reply->third);
        break;
    case reply_a11y:
        sdk_a11y(reply->first, reply->second, reply->third);
        break;
    default:
        break;
    }
}

static uint32_t exchange(void) {
    uint32_t bytes = host_exchange(current_slot, compact());
    uint32_t count = bytes / (uint32_t)sizeof(RecordsReply);
    return count < records_reply_cap ? count : records_reply_cap;
}

static void flush(void) {
    if (request.batch.count == 0) {
        return;
    }
    uint32_t count = exchange();
    for (uint32_t i = 0; i < count; i++) {
        apply_reply(&answer.replies[i]);
    }
    begin_batch(request.batch.kind);
}

static void add_node(SdkNode node) {
    uint32_t words = node_words(node);
    if (request.batch.count == records_entry_cap || request.batch.tail_words + words > records_tail_cap) {
        flush();
    }
    if (core_node_type(node) >= loaded_count[current_slot] || words > records_tail_cap) {
        return;
    }
    fill_entry(&request.entries[request.batch.count++], node);
    core_count_call();
}

static void run_level(uint32_t kind, uint32_t first, uint32_t end) {
    for (uint32_t slot = 0; slot < core_slot_cap; slot++) {
        if (!dispatch_loaded(slot)) {
            continue;
        }
        current_slot = slot;
        begin_batch(kind);
        for (SdkNode node = first; node < end; node++) {
            if (core_node_slot(node) == slot && (kind == records_measure || core_node_placed(node))) {
                add_node(node);
            }
        }
        flush();
    }
}

void dispatch_measure(uint32_t first, uint32_t end) {
    run_level(records_measure, first, end);
}

void dispatch_paint(uint32_t first, uint32_t end) {
    run_level(records_paint, first, end);
}

static uint32_t check_describe(uint32_t slot, const RecordsReply *reply) {
    if (reply->kind != reply_describe || reply->first != sdk_abi_hash) {
        return core_register_abi;
    }
    if (reply->second != core_catalog_hash(slot)) {
        return core_register_catalog;
    }
    if (reply->third == 0 || reply->third > records_entry_cap) {
        return core_register_shape;
    }
    loaded_count[slot] = reply->third;
    return core_register_ok;
}

uint32_t core_connect(uint32_t slot) {
    if (slot >= core_slot_cap) {
        return core_register_slot;
    }
    current_slot = slot;
    begin_batch(records_hello);
    for (uint32_t token = 0; token < sdk_token_count; token++) {
        push_tail(sdk_token(token));
    }
    if (exchange() == 0) {
        return core_register_shape;
    }
    return check_describe(slot, &answer.replies[0]);
}
