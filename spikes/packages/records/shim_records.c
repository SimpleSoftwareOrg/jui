#include "records.h"
#include "sdk_abi.h"

const SdkPackage *SHIM_PACKAGE(void);

enum {
    node_none = 0xffffffffu
};

static RecordsRequest inbox;
static RecordsAnswer outbox;
static uint32_t reply_used;
static uint32_t theme_tokens[sdk_token_count];
static const RecordsEntry *current;
static const uint32_t *tail;
static uint32_t tail_words;

RecordsRequest *pkg_inbox(void) {
    return &inbox;
}

RecordsAnswer *pkg_outbox(void) {
    return &outbox;
}

uint32_t pkg_inbox_bytes(void) {
    return (uint32_t)sizeof inbox;
}

static void reply(uint32_t kind, uint32_t first, uint32_t second, uint32_t third) {
    if (reply_used < records_reply_cap) {
        outbox.replies[reply_used++] = (RecordsReply){kind, first, second, third};
    }
}

static uint32_t is_current(SdkNode node) {
    return current != 0 && current->node == node;
}

uint32_t sdk_child_count(SdkNode node) {
    return is_current(node) ? current->child_count : 0;
}

SdkNode sdk_child(SdkNode node, uint32_t index) {
    return is_current(node) && index < current->child_count ? tail[current->child_first + 2 * index] : node_none;
}

SdkSize sdk_child_size(SdkNode child) {
    for (uint32_t i = 0; current != 0 && i < current->child_count; i++) {
        if (tail[current->child_first + 2 * i] == child) {
            return tail[current->child_first + 2 * i + 1];
        }
    }
    return 0;
}

void sdk_place(SdkNode child, SdkPoint point, SdkSize size) {
    reply(reply_place, child, point, size);
}

int32_t sdk_number(SdkNode node, uint32_t slot) {
    return is_current(node) && slot < sdk_number_slots ? current->numbers[slot] : 0;
}

uint32_t sdk_data_count(SdkNode node) {
    return is_current(node) ? current->data_count : 0;
}

int32_t sdk_data_value(SdkNode node, uint32_t index) {
    return is_current(node) && index < current->data_count ? (int32_t)tail[current->data_first + index] : 0;
}

SdkSize sdk_text_size(SdkNode node, uint32_t slot, uint32_t style) {
    if (!is_current(node) || slot >= sdk_text_slots || style >= sdk_style_count) {
        return 0;
    }
    return current->text_sizes[slot * sdk_style_count + style];
}

void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style) {
    reply(reply_text, node, slot * sdk_style_count + style, point);
}

void sdk_rect(SdkPoint point, SdkSize size, uint32_t box) {
    reply(reply_rect, point, size, box);
}

uint32_t sdk_token(uint32_t token) {
    return token < sdk_token_count ? theme_tokens[token] : 0;
}

void sdk_focus(SdkNode node, SdkPoint point, SdkSize size) {
    reply(reply_focus, node, point, size);
}

void sdk_a11y(SdkNode node, uint32_t role, uint32_t slot) {
    reply(reply_a11y, node, role, slot);
}

static uint32_t entry_valid(const RecordsEntry *entry) {
    return entry->child_count <= tail_words / 2 && entry->child_first <= tail_words - 2 * entry->child_count &&
           entry->data_count <= tail_words && entry->data_first <= tail_words - entry->data_count;
}

static void hello(void) {
    for (uint32_t token = 0; token < sdk_token_count && token < tail_words; token++) {
        theme_tokens[token] = tail[token];
    }
    reply(reply_describe, SHIM_PACKAGE()->abi_hash, SHIM_PACKAGE()->catalog_hash, SHIM_PACKAGE()->component_count);
}

static void run_entry(uint32_t kind, const RecordsEntry *entry) {
    const SdkPackage *package = SHIM_PACKAGE();
    if (!entry_valid(entry) || entry->type >= package->component_count) {
        return;
    }
    current = entry;
    const SdkComponent *component = &package->components[entry->type];
    if (kind == records_measure) {
        reply(reply_size, entry->node, component->measure(entry->node), 0);
    } else if (kind == records_paint) {
        component->paint(entry->node, entry->point, entry->size);
    }
    current = 0;
}

static uint32_t open_batch(uint32_t length) {
    uint32_t header = (uint32_t)sizeof inbox.batch;
    if (length < header || length > sizeof inbox || inbox.batch.count > records_entry_cap) {
        return 0;
    }
    uint32_t used = header + inbox.batch.count * (uint32_t)sizeof(RecordsEntry);
    if (used > length || inbox.batch.tail_words > (length - used) / 4) {
        return 0;
    }
    tail = (const uint32_t *)&inbox.entries[inbox.batch.count];
    tail_words = inbox.batch.tail_words;
    return 1;
}

uint32_t pkg_run(uint32_t length) {
    reply_used = 0;
    if (!open_batch(length)) {
        return 0;
    }
    if (inbox.batch.kind == records_hello) {
        hello();
    }
    for (uint32_t i = 0; i < inbox.batch.count; i++) {
        run_entry(inbox.batch.kind, &inbox.entries[i]);
    }
    return reply_used * (uint32_t)sizeof(RecordsReply);
}
