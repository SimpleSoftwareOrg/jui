#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "rt/conv.h"

enum { caller_bits = catalog_function_renderer | catalog_function_agent };

static const char *text_at(const ProtocolCatalog *catalog, uint32_t offset) {
    return catalog->strings + offset;
}

static bool has_type(const ProtocolCatalog *catalog, const char *name) {
    for (uint32_t i = 0; i < catalog->type_count; i++) {
        if (strcmp(text_at(catalog, catalog->types[i].name), name) == 0) {
            return true;
        }
    }
    return false;
}

static const CatalogFunction *find_function(const ProtocolCatalog *catalog, const char *name) {
    for (uint32_t i = 0; i < catalog->function_count; i++) {
        if (strcmp(text_at(catalog, catalog->functions[i].name), name) == 0) {
            return &catalog->functions[i];
        }
    }
    return NULL;
}

static uint32_t check_components(const ProtocolCatalog *catalog, const ConformanceCatalogCheck *check) {
    if (check->component_count < 0) {
        return outcome_pass;
    }
    if ((uint32_t)check->component_count != catalog->type_count) {
        return runner_fail("the loaded catalog has another number of components", "");
    }
    for (int32_t i = 0; i < check->component_count; i++) {
        if (!has_type(catalog, check->components[i])) {
            return runner_fail("the loaded catalog lacks the component ", check->components[i]);
        }
    }
    return outcome_pass;
}

static bool function_matches(const CatalogFunction *found, const ConformanceFunction *wanted) {
    bool returns = wanted->returns < 0 || found->returns == (uint32_t)wanted->returns;
    return returns && (wanted->callers < 0 || (found->flags & caller_bits) == (uint32_t)wanted->callers);
}

static uint32_t check_functions(const ProtocolCatalog *catalog, const ConformanceCatalogCheck *check) {
    if (check->function_count < 0) {
        return outcome_pass;
    }
    if ((uint32_t)check->function_count != catalog->function_count) {
        return runner_fail("the loaded catalog has another number of functions", "");
    }
    for (int32_t i = 0; i < check->function_count; i++) {
        const CatalogFunction *found = find_function(catalog, check->functions[i].name);
        if (found == NULL || !function_matches(found, &check->functions[i])) {
            return runner_fail("the loaded catalog does not declare as expected the function ", check->functions[i].name);
        }
    }
    return outcome_pass;
}

static bool same_properties(const ProtocolCatalog *left, const ProtocolCatalog *right, uint32_t first, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        const CatalogProperty *mine = &left->properties[first + i];
        const CatalogProperty *theirs = &right->properties[first + i];
        bool same = mine->kind == theirs->kind && mine->flags == theirs->flags && mine->count == theirs->count;
        if (!same || strcmp(text_at(left, mine->name), text_at(right, theirs->name)) != 0) {
            return false;
        }
    }
    return true;
}

static bool same_types(const ProtocolCatalog *left, const ProtocolCatalog *right) {
    for (uint32_t i = 0; i < left->type_count; i++) {
        const CatalogType *mine = &left->types[i];
        const CatalogType *theirs = &right->types[i];
        bool same = mine->flags == theirs->flags && mine->first == theirs->first && mine->count == theirs->count;
        if (!same || strcmp(text_at(left, mine->name), text_at(right, theirs->name)) != 0) {
            return false;
        }
        if (!same_properties(left, right, mine->first, mine->count)) {
            return false;
        }
    }
    return true;
}

static bool same_functions(const ProtocolCatalog *left, const ProtocolCatalog *right) {
    for (uint32_t i = 0; i < left->function_count; i++) {
        const CatalogFunction *mine = &left->functions[i];
        const CatalogFunction *theirs = &right->functions[i];
        bool same = mine->returns == theirs->returns && mine->flags == theirs->flags && mine->count == theirs->count;
        if (!same || strcmp(text_at(left, mine->name), text_at(right, theirs->name)) != 0) {
            return false;
        }
    }
    return true;
}

static bool matches_builtin(const ProtocolCatalog *catalog) {
    const ProtocolCatalog *builtin = &protocol_catalog_basic;
    bool heads = strcmp(catalog->catalog_id, builtin->catalog_id) == 0 && strcmp(catalog->version, builtin->version) == 0;
    heads = heads && catalog->hash == builtin->hash && catalog->flags == builtin->flags;
    heads = heads && catalog->type_count == builtin->type_count && catalog->function_count == builtin->function_count;
    return heads && same_types(catalog, builtin) && same_functions(catalog, builtin);
}

static uint32_t check_identity(const ProtocolCatalog *catalog, const ConformanceCatalogCheck *check) {
    if (check->catalog_id != NULL && strcmp(check->catalog_id, catalog->catalog_id) != 0) {
        return runner_fail("the loaded catalog has another catalogId: ", catalog->catalog_id);
    }
    if (check->version != NULL && strcmp(check->version, catalog->version) != 0) {
        return runner_fail("the loaded catalog has another protocol version: ", catalog->version);
    }
    if (check->builtin && !matches_builtin(catalog)) {
        return runner_fail("the loaded catalog does not match the built-in basic catalog", "");
    }
    return check->contained == 0 ? runner_fail("the catalog is not self-contained", "") : outcome_pass;
}

static const char *type_metadata(const ProtocolCatalog *catalog, const char *name) {
    for (uint32_t i = 0; i < catalog->type_count; i++) {
        uint32_t offset = catalog->type_metadata == NULL ? 0 : catalog->type_metadata[i];
        if (strcmp(text_at(catalog, catalog->types[i].name), name) == 0) {
            return offset == 0 ? NULL : text_at(catalog, offset - 1);
        }
    }
    return NULL;
}

static bool same_json(const char *actual, const char *wanted) {
    if (actual == NULL || wanted == NULL) {
        return actual == wanted;
    }
    VTree *tree = &runner.model.tree;
    uint32_t left = vtree_parse(tree, (const uint8_t *)actual, conv_at_most_u32(strlen(actual)));
    uint32_t right = vtree_parse(tree, (const uint8_t *)wanted, conv_at_most_u32(strlen(wanted)));
    bool same = left != 0 && right != 0 && vtree_equal(tree, left, right);
    vtree_release(tree, left);
    vtree_release(tree, right);
    return same;
}

static uint32_t check_metadata(const ProtocolCatalog *catalog, const ConformanceCatalogCheck *check) {
    for (int32_t i = 0; i < check->metadata_count; i++) {
        if (!same_json(type_metadata(catalog, check->metadata_names[i]), check->metadata_values[i])) {
            return runner_fail("the loaded catalog has other metadata on ", check->metadata_names[i]);
        }
    }
    return outcome_pass;
}

static uint32_t check_refusal(const ConformanceCatalogCheck *check) {
    if (check->refused && check->refusal == NULL) {
        return runner_fail("the catalog loaded, a refusal was expected", "");
    }
    if (!check->refused && check->refusal != NULL) {
        return runner_fail("the catalog was refused: ", check->refusal);
    }
    if (check->refused && check->message != NULL && strstr(check->refusal, check->message) == NULL) {
        return runner_fail("the catalog was refused for another reason: ", check->refusal);
    }
    return outcome_pass;
}

static uint32_t check_loaded(const ConformanceCase *test_case) {
    const ConformanceCatalogCheck *check = test_case->catalog;
    if (test_case->catalog_count == 0) {
        return runner_fail("no table for the loaded catalog", "");
    }
    const ProtocolCatalog *catalog = test_case->catalogs[0];
    uint32_t outcome = check_identity(catalog, check);
    outcome = outcome == outcome_pass ? check_components(catalog, check) : outcome;
    outcome = outcome == outcome_pass ? check_functions(catalog, check) : outcome;
    outcome = outcome == outcome_pass ? check_metadata(catalog, check) : outcome;
    return outcome == outcome_pass && test_case->step_count > 0 ? runner_message_case(test_case) : outcome;
}

uint32_t runner_catalog_case(const ConformanceCase *test_case) {
    const ConformanceCatalogCheck *check = test_case->catalog;
    uint32_t outcome = check_refusal(check);
    if (outcome != outcome_pass || check->refused) {
        return outcome;
    }
    return check_loaded(test_case);
}
