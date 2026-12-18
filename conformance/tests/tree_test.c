#include <string.h>

#include "conformance/tests/tree/tree.h"
#include "ctest/ctest.h"

static VTree tree;

static uint32_t parse(const char *text) {
    return vtree_parse(&tree, (const uint8_t *)text, (uint32_t)strlen(text));
}

static bool same(const char *left, const char *right) {
    return vtree_equal(&tree, parse(left), parse(right));
}

static void objects_ignore_order_and_nulls(ctest_t *test) {
    vtree_open(&tree);
    CHECK(test, same("{\"a\":1,\"b\":[true,\"x\"]}", "{\"b\":[true,\"x\"],\"a\":1.0}"));
    CHECK(test, same("{\"a\":1,\"z\":null}", "{\"a\":1}"));
    CHECK(test, same("{\"a\":{\"b\":null}}", "{\"a\":{}}"));
    CHECK(test, !same("{\"a\":1}", "{\"a\":2}"));
    CHECK(test, !same("{\"a\":1}", "{\"a\":1,\"b\":false}"));
    CHECK(test, !tree.failed);
}

static void arrays_keep_order_and_length(ctest_t *test) {
    vtree_open(&tree);
    CHECK(test, !same("[1,2]", "[2,1]"));
    CHECK(test, !same("[1]", "[1,null]"));
    CHECK(test, same("\"a\\u00e9\\n\"", "\"a\xc3\xa9\\n\""));
    CHECK(test, same("null", "null"));
    CHECK(test, vtree_equal(&tree, 0, parse("null")));
    CHECK(test, !vtree_equal(&tree, 0, parse("{}")));
    CHECK(test, !tree.failed);
}

static void numbers_parse(ctest_t *test) {
    CHECK(test, vtree_parse_number(vtree_cstring("1e3")) == 1000.0);
    CHECK(test, vtree_parse_number(vtree_cstring("-0.5")) == -0.5);
    CHECK(test, vtree_parse_number(vtree_cstring("3.14")) == 3.14);
    CHECK(test, vtree_parse_number(vtree_cstring("2.5E-2")) == 0.025);
    CHECK(test, vtree_parse_number(vtree_cstring("0")) == 0.0);
}

static void broken_text_is_refused(ctest_t *test) {
    vtree_open(&tree);
    CHECK_EQ_U64(test, parse("{\"a\":"), 0);
    CHECK_EQ_U64(test, parse("[1,,2]"), 0);
    CHECK(test, !tree.failed);
    CHECK(test, parse("{\"a\":[1,{\"b\":2}]}") != 0);
}

static void copies_release_and_reuse(ctest_t *test) {
    vtree_open(&tree);
    uint32_t root = parse("{\"a\":[1,{\"b\":\"c\"}],\"d\":{}}");
    uint32_t copy = vtree_copy(&tree, root);
    CHECK(test, vtree_equal(&tree, root, copy));
    uint32_t used = tree.high_water;
    vtree_release(&tree, copy);
    uint32_t again = vtree_copy(&tree, root);
    CHECK_EQ_U64(test, tree.high_water, used);
    CHECK(test, vtree_equal(&tree, root, again));
}

static void members_and_items(ctest_t *test) {
    vtree_open(&tree);
    uint32_t root = parse("{\"a\":[10,20,30],\"b\":\"x\"}");
    uint32_t list = vtree_member(&tree, root, vtree_cstring("a"));
    CHECK(test, tree.number[vtree_item(&tree, list, 2)] == 30.0);
    CHECK_EQ_U64(test, vtree_item(&tree, list, 3), 0);
    uint32_t value = vtree_add_number(&tree, 5.0);
    vtree_set_key(&tree, value, vtree_cstring("b"));
    vtree_put(&tree, root, value);
    CHECK(test, same("{\"a\":[10,20,30],\"b\":5}", "{\"b\":5,\"a\":[10,20,30]}"));
    CHECK(test, vtree_equal(&tree, root, parse("{\"a\":[10,20,30],\"b\":5}")));
    vtree_release(&tree, vtree_item(&tree, list, 1));
    CHECK(test, vtree_equal(&tree, root, parse("{\"a\":[10,30],\"b\":5}")));
}

CTEST_SUITE("conformance_tree",
            {"objects_ignore_order_and_nulls", objects_ignore_order_and_nulls},
            {"arrays_keep_order_and_length", arrays_keep_order_and_length},
            {"numbers_parse", numbers_parse},
            {"broken_text_is_refused", broken_text_is_refused},
            {"copies_release_and_reuse", copies_release_and_reuse},
            {"members_and_items", members_and_items})
