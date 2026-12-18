#ifndef JUI_PACKAGES_RECORDS_H
#define JUI_PACKAGES_RECORDS_H

#include "jui_sdk.h"

enum {
    records_hello = 1,
    records_measure = 2,
    records_paint = 3,
    records_entry_cap = 256,
    records_tail_cap = 2048,
    records_reply_cap = 1024
};

enum {
    reply_describe = 1,
    reply_size = 2,
    reply_place = 3,
    reply_rect = 4,
    reply_text = 5,
    reply_focus = 6,
    reply_a11y = 7
};

typedef struct {
    uint32_t kind;
    uint32_t count;
    uint32_t tail_words;
    uint32_t reserved;
} RecordsBatch;

typedef struct {
    SdkNode node;
    uint32_t type;
    SdkPoint point;
    SdkSize size;
    int32_t numbers[sdk_number_slots];
    SdkSize text_sizes[sdk_text_slots * sdk_style_count];
    uint32_t child_first;
    uint32_t child_count;
    uint32_t data_first;
    uint32_t data_count;
} RecordsEntry;

typedef struct {
    uint32_t kind;
    uint32_t first;
    uint32_t second;
    uint32_t third;
} RecordsReply;

typedef struct {
    RecordsBatch batch;
    RecordsEntry entries[records_entry_cap];
    uint32_t tail[records_tail_cap];
} RecordsRequest;

typedef struct {
    RecordsReply replies[records_reply_cap];
} RecordsAnswer;

#endif
