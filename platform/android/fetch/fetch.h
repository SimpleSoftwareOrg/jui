#ifndef JUI_PLATFORM_ANDROID_FETCH_H
#define JUI_PLATFORM_ANDROID_FETCH_H

#include <stdbool.h>
#include <stdint.h>

enum fetch_limits { fetch_digest_bytes = 32, fetch_state_words = 8, fetch_block_bytes = 64, fetch_suffix_digits = 12, fetch_hex_digits = 64 };

enum fetch_method { fetch_get = 0, fetch_post = 1 };

enum fetch_verdict { fetch_complete = 0, fetch_truncated = 1, fetch_malformed = 2, fetch_chunked = 3 };

struct fetch_request {
    uint32_t method;
    const char *host;
    const char *path;
    const char *content_type;
    const uint8_t *body;
    uint32_t body_length;
};

struct fetch_buffer {
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t used;
};

struct fetch_response {
    uint32_t status;
    uint32_t body_offset;
    uint32_t body_length;
    bool sized;
};

struct fetch_sha256 {
    uint32_t state[fetch_state_words];
    uint8_t block[fetch_block_bytes];
    uint64_t total;
    uint32_t filled;
};

bool fetch_format(const struct fetch_request *request, struct fetch_buffer *out);
uint32_t fetch_parse(const uint8_t *bytes, uint32_t length, struct fetch_response *response);

void fetch_sha256_start(struct fetch_sha256 *hash);
void fetch_sha256_add(struct fetch_sha256 *hash, const uint8_t *bytes, uint32_t length);
void fetch_sha256_finish(struct fetch_sha256 *hash, uint8_t *digest);
void fetch_sha256(const uint8_t *bytes, uint32_t length, uint8_t *digest);

bool fetch_digest_is(const uint8_t *digest, const char *hex);
bool fetch_name_matches(const char *name, const uint8_t *digest);

#endif
