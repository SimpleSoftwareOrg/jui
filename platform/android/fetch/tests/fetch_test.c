#include <string.h>

#include "ctest/ctest.h"
#include "platform/android/fetch/fetch.h"

static uint8_t scratch[1024];

static const char empty_digest[] = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
static const char abc_digest[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
static const char long_digest[] = "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1";
static const char million_digest[] = "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0";
static const char long_input[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";

static uint32_t parse_text(const char *text, struct fetch_response *response) {
    return fetch_parse((const uint8_t *)text, (uint32_t)strlen(text), response);
}

static void standard_vectors_hash_right(ctest_t *test) {
    uint8_t digest[fetch_digest_bytes];
    fetch_sha256(NULL, 0, digest);
    CHECK(test, fetch_digest_is(digest, empty_digest));
    fetch_sha256((const uint8_t *)"abc", 3, digest);
    CHECK(test, fetch_digest_is(digest, abc_digest));
    fetch_sha256((const uint8_t *)long_input, (uint32_t)strlen(long_input), digest);
    CHECK(test, fetch_digest_is(digest, long_digest));
    CHECK(test, !fetch_digest_is(digest, abc_digest));
}

static void pieces_hash_like_the_whole(ctest_t *test) {
    struct fetch_sha256 hash;
    uint8_t digest[fetch_digest_bytes];
    memset(scratch, 'a', sizeof scratch);
    fetch_sha256_start(&hash);
    for (uint32_t round = 0; round < 1000000 / 1000; round++) {
        fetch_sha256_add(&hash, scratch, 1000);
    }
    fetch_sha256_finish(&hash, digest);
    CHECK(test, fetch_digest_is(digest, million_digest));
    fetch_sha256_start(&hash);
    for (uint32_t index = 0; index < strlen(long_input); index++) {
        fetch_sha256_add(&hash, (const uint8_t *)long_input + index, 1);
    }
    fetch_sha256_finish(&hash, digest);
    CHECK(test, fetch_digest_is(digest, long_digest));
}

struct edge_vector {
    uint32_t length;
    const char *digest;
};

static const struct edge_vector edge_vectors[] = {
    {55, "85528b5baff5639cb8e7daca79d085ac29ac0978e873ed7527158616b2b6c379"},
    {56, "f8ce2f8d6990c639668fe404262f35ed72d8bb145ad6bae786af7284447386df"},
    {63, "9b49777003a4143d8c3f4d3002eb631c6bda8b030a3ccc87f8a21d5f61c89e87"},
    {64, "ee8e658590c9a5e119400a774415a01db104de1ee6e2c29ec69aa73ef46544d2"},
    {65, "2b6c3f7f12b1b12fc5409626dc4e5302d8d37082cbeddea7755eac43aba039c8"},
    {119, "c8bc8a6e9626586bb888ad131d44ed2bd37fc608e902904ade3c566c4208e6ca"},
    {120, "77a2d49d72a11e41678c51f8f0cb67f5cb570f30370c3aeffe266a0d1ee43209"},
};

static void padding_edges_hash_right(ctest_t *test) {
    uint8_t digest[fetch_digest_bytes];
    struct fetch_sha256 hash;
    memset(scratch, 'q', sizeof scratch);
    for (uint32_t index = 0; index < sizeof edge_vectors / sizeof edge_vectors[0]; index++) {
        uint32_t length = edge_vectors[index].length;
        fetch_sha256(scratch, length, digest);
        CHECK(test, fetch_digest_is(digest, edge_vectors[index].digest));
        fetch_sha256_start(&hash);
        fetch_sha256_add(&hash, scratch, length / 3);
        fetch_sha256_add(&hash, scratch + length / 3, length - length / 3);
        fetch_sha256_finish(&hash, digest);
        CHECK(test, fetch_digest_is(digest, edge_vectors[index].digest));
    }
}

static void digest_prefixes_and_bad_hex(ctest_t *test) {
    uint8_t digest[fetch_digest_bytes];
    fetch_sha256((const uint8_t *)"abc", 3, digest);
    CHECK(test, fetch_digest_is(digest, "ba7816bf8f01"));
    CHECK(test, fetch_digest_is(digest, "b"));
    CHECK(test, !fetch_digest_is(digest, ""));
    CHECK(test, !fetch_digest_is(digest, "BA7816BF8F01"));
    CHECK(test, !fetch_digest_is(digest, "ba7816bf8f0x"));
    CHECK(test, !fetch_digest_is(digest, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad0"));
}

static void chunk_names_carry_their_hash(ctest_t *test) {
    uint8_t digest[fetch_digest_bytes];
    fetch_sha256((const uint8_t *)"abc", 3, digest);
    CHECK(test, fetch_name_matches("roboto-regular-latin-ba7816bf8f01.ttf", digest));
    CHECK(test, !fetch_name_matches("roboto-regular-latin-ba7816bf8f02.ttf", digest));
    CHECK(test, !fetch_name_matches("roboto-regular-latin_ba7816bf8f01.ttf", digest));
    CHECK(test, !fetch_name_matches("ba7816bf8f01.ttf", digest));
    CHECK(test, !fetch_name_matches("roboto-ba7816bf8f01", digest));
    CHECK(test, !fetch_name_matches("x.ttf", digest));
}

static void get_requests_are_formatted(ctest_t *test) {
    struct fetch_buffer out = {scratch, sizeof scratch, 0};
    struct fetch_request request = {fetch_get, "10.0.2.2:8040", "/fonts/a-0123456789ab.ttf", NULL, NULL, 0};
    const char expected[] = "GET /fonts/a-0123456789ab.ttf HTTP/1.1\r\nHost: 10.0.2.2:8040\r\nConnection: close\r\n\r\n";
    CHECK(test, fetch_format(&request, &out));
    CHECK_EQ_MEM(test, out.bytes, out.used, (const uint8_t *)expected, strlen(expected));
}

static void post_requests_carry_their_body(ctest_t *test) {
    struct fetch_buffer out = {scratch, sizeof scratch, 0};
    struct fetch_request request = {fetch_post, "host", "/events", "application/json", (const uint8_t *)"{\"a\":1}", 7};
    const char expected[] =
        "POST /events HTTP/1.1\r\nHost: host\r\nConnection: close\r\nContent-Type: application/json\r\nContent-Length: 7\r\n\r\n{\"a\":1}";
    CHECK(test, fetch_format(&request, &out));
    CHECK_EQ_MEM(test, out.bytes, out.used, (const uint8_t *)expected, strlen(expected));
    request.content_type = NULL;
    request.body_length = 0;
    const char bare[] = "POST /events HTTP/1.1\r\nHost: host\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
    CHECK(test, fetch_format(&request, &out));
    CHECK_EQ_MEM(test, out.bytes, out.used, (const uint8_t *)bare, strlen(bare));
}

static void unsafe_or_large_requests_are_refused(ctest_t *test) {
    struct fetch_buffer out = {scratch, sizeof scratch, 0};
    struct fetch_request request = {fetch_get, "host", "/a b", NULL, NULL, 0};
    CHECK(test, !fetch_format(&request, &out));
    request.path = "/a\r\nX: y";
    CHECK(test, !fetch_format(&request, &out));
    request.path = "/a";
    request.host = "";
    CHECK(test, !fetch_format(&request, &out));
    request.host = "host";
    request.method = 2;
    CHECK(test, !fetch_format(&request, &out));
    request.method = fetch_get;
    struct fetch_buffer small = {scratch, 20, 0};
    CHECK(test, !fetch_format(&request, &small));
    CHECK(test, fetch_format(&request, &out));
}

static void sized_responses_parse(ctest_t *test) {
    struct fetch_response response;
    const char text[] = "HTTP/1.1 200 OK\r\nServer: x\r\ncOnTeNt-LeNgTh:  5 \r\n\r\nhelloextra";
    CHECK_EQ_U64(test, parse_text(text, &response), fetch_complete);
    CHECK_EQ_U64(test, response.status, 200);
    CHECK(test, response.sized);
    CHECK_EQ_U64(test, response.body_length, 5);
    CHECK(test, memcmp(text + response.body_offset, "hello", 5) == 0);
    CHECK_EQ_U64(test, parse_text("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n", &response), fetch_complete);
    CHECK_EQ_U64(test, response.status, 404);
    CHECK_EQ_U64(test, response.body_length, 0);
}

static void unsized_responses_take_the_rest(ctest_t *test) {
    struct fetch_response response;
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200\r\n\r\nabc", &response), fetch_complete);
    CHECK(test, !response.sized);
    CHECK_EQ_U64(test, response.body_offset, 16);
    CHECK_EQ_U64(test, response.body_length, 3);
}

static void short_and_broken_responses_are_refused(ctest_t *test) {
    struct fetch_response response;
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nshort", &response), fetch_truncated);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n", &response), fetch_truncated);
    CHECK_EQ_U64(test, parse_text("", &response), fetch_truncated);
    CHECK_EQ_U64(test, parse_text("HTTP/2 200 OK\r\n\r\n", &response), fetch_malformed);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 2x0 OK\r\n\r\n", &response), fetch_malformed);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 2000 OK\r\n\r\n", &response), fetch_malformed);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nno colon\r\n\r\n", &response), fetch_malformed);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nContent-Length: -1\r\n\r\n", &response), fetch_malformed);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nContent-Length: 99999999999\r\n\r\n", &response), fetch_malformed);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab", &response), fetch_malformed);
}

static void chunked_responses_are_refused(ctest_t *test) {
    struct fetch_response response;
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n", &response), fetch_chunked);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\ntransfer-encoding: gzip, Chunked\r\n\r\n", &response), fetch_chunked);
    CHECK_EQ_U64(test, parse_text("HTTP/1.1 200 OK\r\nTransfer-Encoding: gzip\r\n\r\n", &response), fetch_malformed);
}

CTEST_SUITE("fetch", {"standard_vectors_hash_right", standard_vectors_hash_right}, {"pieces_hash_like_the_whole", pieces_hash_like_the_whole},
            {"padding_edges_hash_right", padding_edges_hash_right}, {"digest_prefixes_and_bad_hex", digest_prefixes_and_bad_hex},
            {"chunk_names_carry_their_hash", chunk_names_carry_their_hash}, {"get_requests_are_formatted", get_requests_are_formatted},
            {"post_requests_carry_their_body", post_requests_carry_their_body},
            {"unsafe_or_large_requests_are_refused", unsafe_or_large_requests_are_refused}, {"sized_responses_parse", sized_responses_parse},
            {"unsized_responses_take_the_rest", unsized_responses_take_the_rest},
            {"short_and_broken_responses_are_refused", short_and_broken_responses_are_refused},
            {"chunked_responses_are_refused", chunked_responses_are_refused})
