#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "conformance_cases.h"
#include "json_compare.h"
#include "rut.h"

#define OUTPUT_CAP 524288
#define REASON_CAP 512
#define WATCH_CAP 8
#define WATCH_VALUE_CAP 65536
#define SUITE_CAP 64
#define BASELINE_CAP 2048
#define LINE_CAP 512
#define DATA_SURFACE "data-model"

enum outcome {
    OUTCOME_PASS,
    OUTCOME_FAIL,
    OUTCOME_NOT_IMPLEMENTED,
    OUTCOME_SKIPPED,
    OUTCOME_COUNT
};

struct suite_tally {
    const char *suite;
    unsigned counts[OUTCOME_COUNT];
};

struct category_codes {
    const char *category;
    const char *codes[7];
};

struct baseline {
    char entries[BASELINE_CAP][LINE_CAP];
    unsigned char matched[BASELINE_CAP];
    size_t count;
};

struct watch_state {
    enum rut_status status[WATCH_CAP];
    char values[WATCH_CAP][WATCH_VALUE_CAP];
    int disposed;
};

static const struct category_codes category_table[] = {
    {"ValidationError",
     {"VALIDATION_FAILED", "UNALLOWED_PARENT", "UNALLOWED_CHILD", "INVALID_RESERVED_KEY", "INVALID_FUNCTION_CALL",
      "UNKNOWN_FUNCTION", NULL}},
    {"CatalogError", {"CATALOG_NOT_FOUND", "CATALOG_ERROR", NULL}},
    {"IntegrityError", {"INTEGRITY_ERROR", "RECURSION_LIMIT_EXCEEDED", NULL}},
    {"RecursionError", {"RECURSION_LIMIT_EXCEEDED", NULL}},
    {"DataError", {"DATA_ERROR", NULL}},
    {"ExpressionError", {"EXPRESSION_ERROR", NULL}},
    {"ParseError", {"EXPRESSION_ERROR", "VALIDATION_FAILED", NULL}},
};

static char reason[REASON_CAP];
static char output[OUTPUT_CAP];
static struct watch_state watch_state;
static struct baseline baseline;
static struct baseline previous_baseline;
static struct suite_tally tallies[SUITE_CAP];
static size_t tally_count;

static enum outcome fail_with(const char *format, const char *detail)
{
    snprintf(reason, sizeof reason, format, detail != NULL ? detail : "");
    return OUTCOME_FAIL;
}

static int code_in_category(const char *category, const char *code)
{
    size_t entry;
    size_t index;
    if (category == NULL) {
        return 1;
    }
    for (entry = 0; entry < sizeof category_table / sizeof category_table[0]; entry++) {
        if (strcmp(category_table[entry].category, category) != 0) {
            continue;
        }
        for (index = 0; category_table[entry].codes[index] != NULL; index++) {
            if (strcmp(category_table[entry].codes[index], code) == 0) {
                return 1;
            }
        }
        return 0;
    }
    return 0;
}

static enum outcome match_error(const struct conformance_error *expected, const struct rut_error *actual)
{
    static char detail[REASON_CAP];
    snprintf(detail, sizeof detail, "%s at '%s' on '%s' (%s)", actual->code, actual->path, actual->surface_id,
             actual->message);
    if (!code_in_category(expected->category, actual->code)) {
        return fail_with("error category mismatch: got %s", detail);
    }
    if (expected->code != NULL && strcmp(expected->code, actual->code) != 0) {
        return fail_with("error code mismatch: got %s", detail);
    }
    if (expected->surface_id != NULL && strcmp(expected->surface_id, actual->surface_id) != 0) {
        return fail_with("error surfaceId mismatch: got %s", detail);
    }
    if (expected->path != NULL && strcmp(expected->path, actual->path) != 0) {
        return fail_with("error path mismatch: got %s", detail);
    }
    return OUTCOME_PASS;
}

static int is_null_text(const char *text)
{
    return strcmp(text, "null") == 0;
}

static int values_match(enum rut_status status, const char *actual, const char *expected)
{
    if (status == RUT_ABSENT) {
        return is_null_text(expected);
    }
    return status == RUT_OK && json_equal(json_span_of(actual), json_span_of(expected));
}

static int find_component(struct json_span list, const char *id, struct json_span *component)
{
    struct json_span wanted;
    struct json_span member;
    size_t index;
    char quoted[LINE_CAP];
    snprintf(quoted, sizeof quoted, "\"%s\"", id);
    wanted = json_span_of(quoted);
    for (index = 0; json_item(list, index, component); index++) {
        if (json_member(*component, "id", &member) && json_equal(member, wanted)) {
            return 1;
        }
    }
    return 0;
}

static enum outcome match_properties(struct json_span component, const char *expected_text, const char *id)
{
    struct json_span expected = json_span_of(expected_text);
    struct json_span key;
    struct json_span wanted;
    struct json_span ours;
    char name[LINE_CAP];
    size_t index;
    for (index = 0; json_entry(expected, index, &key, &wanted); index++) {
        json_string_text(key, name, sizeof name);
        if (!json_member(component, name, &ours)) {
            if (json_equal(wanted, json_span_of("null"))) {
                continue;
            }
            snprintf(reason, sizeof reason, "component '%s' lacks property '%s'", id, name);
            return OUTCOME_FAIL;
        }
        if (!json_equal(ours, wanted)) {
            snprintf(reason, sizeof reason, "component '%s' property '%s' mismatch: got %.*s", id, name,
                     (int)(ours.end - ours.start > 200 ? 200 : ours.end - ours.start), ours.start);
            return OUTCOME_FAIL;
        }
    }
    return OUTCOME_PASS;
}

static enum outcome match_components(const struct conformance_surface *surface)
{
    struct json_span list;
    struct json_span component;
    int index;
    if (renderer_under_test.components(surface->id, output, sizeof output) != RUT_OK) {
        return fail_with("cannot list components of surface '%s'", surface->id);
    }
    list = json_span_of(output);
    for (index = 0; index < surface->component_count; index++) {
        const struct conformance_component *expected = &surface->components[index];
        enum outcome outcome;
        if (!find_component(list, expected->id, &component)) {
            return fail_with("component '%s' missing", expected->id);
        }
        outcome = match_properties(component, expected->properties, expected->id);
        if (outcome != OUTCOME_PASS) {
            return outcome;
        }
    }
    if ((size_t)surface->component_count != json_count(list)) {
        snprintf(reason, sizeof reason, "surface '%s' has %zu components, expected %d", surface->id, json_count(list),
                 surface->component_count);
        return OUTCOME_FAIL;
    }
    return OUTCOME_PASS;
}

static enum outcome match_surface(const struct conformance_surface *surface)
{
    struct rut_error error;
    enum rut_status status = renderer_under_test.surface_exists(surface->id);
    int enabled = 0;
    if (surface->exists == 0) {
        return status == RUT_ABSENT ? OUTCOME_PASS : fail_with("surface '%s' should not exist", surface->id);
    }
    if (status != RUT_OK) {
        return fail_with("surface '%s' missing", surface->id);
    }
    if (surface->send_data_model >= 0) {
        renderer_under_test.send_data_model(surface->id, &enabled);
        if (enabled != surface->send_data_model) {
            return fail_with("surface '%s' sendDataModel mismatch", surface->id);
        }
    }
    if (surface->data_model != NULL) {
        status = renderer_under_test.data(surface->id, "/", output, sizeof output, &error);
        if (!values_match(status, output, surface->data_model)) {
            snprintf(reason, sizeof reason, "surface '%s' dataModel mismatch: got %.300s", surface->id,
                     status == RUT_OK ? output : "(absent)");
            return OUTCOME_FAIL;
        }
    }
    if (surface->components != NULL) {
        return match_components(surface);
    }
    return OUTCOME_PASS;
}

static enum outcome run_messages(const struct conformance_step *step, struct rut_error *error, int *failed)
{
    size_t index;
    *failed = 0;
    for (index = 0; index < step->message_count; index++) {
        const char *message = step->messages[index];
        enum rut_status status = renderer_under_test.process(message, strlen(message), error);
        if (status == RUT_NOT_IMPLEMENTED) {
            return OUTCOME_NOT_IMPLEMENTED;
        }
        if (status == RUT_ERROR) {
            *failed = 1;
            return OUTCOME_PASS;
        }
    }
    return OUTCOME_PASS;
}

static enum outcome run_message_step(const struct conformance_step *step)
{
    struct rut_error error;
    int failed;
    size_t index;
    enum outcome outcome = run_messages(step, &error, &failed);
    if (outcome != OUTCOME_PASS) {
        return outcome;
    }
    if (step->error != NULL) {
        return failed ? match_error(step->error, &error) : fail_with("expected an error, none was reported%s", "");
    }
    if (failed) {
        snprintf(reason, sizeof reason, "unexpected error %s at '%s': %s", error.code, error.path, error.message);
        return OUTCOME_FAIL;
    }
    for (index = 0; index < step->surface_count; index++) {
        outcome = match_surface(&step->surfaces[index]);
        if (outcome != OUTCOME_PASS) {
            return outcome;
        }
    }
    return OUTCOME_PASS;
}

static enum outcome open_session(const struct conformance_case *test_case)
{
    struct rut_session session;
    session.strict = test_case->strict;
    session.catalogs = test_case->catalogs;
    session.catalog_count = test_case->catalog_count;
    if (renderer_under_test.open(&session) != RUT_OK) {
        snprintf(reason, sizeof reason, "renderer cannot open a session with %zu catalogs", session.catalog_count);
        return OUTCOME_NOT_IMPLEMENTED;
    }
    return OUTCOME_PASS;
}

static enum outcome run_message_case(const struct conformance_case *test_case)
{
    size_t index;
    enum outcome outcome = open_session(test_case);
    for (index = 0; outcome == OUTCOME_PASS && index < test_case->step_count; index++) {
        outcome = run_message_step(&test_case->steps[index]);
    }
    return outcome;
}

static void snapshot_watch(const struct conformance_case *test_case)
{
    struct rut_error error;
    size_t index;
    for (index = 0; index < test_case->watch_count && index < WATCH_CAP; index++) {
        watch_state.status[index] = renderer_under_test.data(DATA_SURFACE, test_case->watch[index],
                                                             watch_state.values[index], WATCH_VALUE_CAP, &error);
    }
}

static int watch_changed(const struct conformance_case *test_case, size_t index)
{
    struct rut_error error;
    enum rut_status status;
    if (watch_state.disposed) {
        return 0;
    }
    status = renderer_under_test.data(DATA_SURFACE, test_case->watch[index], output, sizeof output, &error);
    if (status != watch_state.status[index]) {
        return 1;
    }
    return status == RUT_OK && !json_equal(json_span_of(output), json_span_of(watch_state.values[index]));
}

static int count_text(const char *const *list, size_t count, const char *text)
{
    size_t index;
    int found = 0;
    for (index = 0; index < count; index++) {
        found += strcmp(list[index], text) == 0;
    }
    return found;
}

static enum outcome match_notified(const struct conformance_case *test_case, const struct conformance_data_step *step)
{
    const char *fired[WATCH_CAP];
    size_t fired_count = 0;
    size_t index;
    for (index = 0; index < test_case->watch_count && index < WATCH_CAP; index++) {
        if (watch_changed(test_case, index)) {
            fired[fired_count++] = test_case->watch[index];
        }
    }
    if (step->notified_count < 0) {
        return OUTCOME_PASS;
    }
    if ((size_t)step->notified_count != fired_count) {
        snprintf(reason, sizeof reason, "%zu observers fired, expected %d", fired_count, step->notified_count);
        return OUTCOME_FAIL;
    }
    for (index = 0; index < fired_count; index++) {
        if (count_text(fired, fired_count, fired[index]) !=
            count_text(step->notified, (size_t)step->notified_count, fired[index])) {
            return fail_with("observer on '%s' fired unexpectedly", fired[index]);
        }
    }
    return OUTCOME_PASS;
}

static enum outcome match_values(const struct conformance_data_step *step)
{
    struct rut_error error;
    int index;
    for (index = 0; index < step->value_count; index++) {
        enum rut_status status = renderer_under_test.data(DATA_SURFACE, step->values->paths[index], output,
                                                          sizeof output, &error);
        if (!values_match(status, output, step->values->values[index])) {
            return fail_with("watched value at '%s' mismatch", step->values->paths[index]);
        }
    }
    return OUTCOME_PASS;
}

static enum outcome run_get(const struct conformance_data_step *step)
{
    struct rut_error error;
    enum rut_status status = renderer_under_test.data(DATA_SURFACE, step->path, output, sizeof output, &error);
    if (step->error != NULL) {
        return status == RUT_ERROR ? match_error(step->error, &error)
                                   : fail_with("get '%s' should fail", step->path);
    }
    if (status == RUT_ERROR) {
        snprintf(reason, sizeof reason, "get '%s' failed: %s", step->path, error.message);
        return OUTCOME_FAIL;
    }
    if (step->expect_absent && !(status == RUT_ABSENT || is_null_text(output))) {
        return fail_with("get '%s' should be absent", step->path);
    }
    if (step->expect != NULL && !values_match(status, output, step->expect)) {
        snprintf(reason, sizeof reason, "get '%s' mismatch: got %.300s", step->path,
                 status == RUT_OK ? output : "(absent)");
        return OUTCOME_FAIL;
    }
    if (step->expect_type != NULL) {
        char kind = strcmp(step->expect_type, "list") == 0 ? '[' : '{';
        if (status != RUT_OK || !json_is_kind(json_span_of(output), kind)) {
            return fail_with("get has the wrong type, expected %s", step->expect_type);
        }
    }
    return OUTCOME_PASS;
}

static enum outcome run_write(const struct conformance_case *test_case, const struct conformance_data_step *step)
{
    struct rut_error error;
    enum rut_status status;
    enum outcome outcome;
    snapshot_watch(test_case);
    status = renderer_under_test.process(step->message, strlen(step->message), &error);
    if (step->error != NULL) {
        return status == RUT_ERROR ? match_error(step->error, &error)
                                   : fail_with("write to '%s' should fail", step->path);
    }
    if (status == RUT_ERROR) {
        snprintf(reason, sizeof reason, "write to '%s' failed: %s %s", step->path, error.code, error.message);
        return OUTCOME_FAIL;
    }
    outcome = match_notified(test_case, step);
    return outcome == OUTCOME_PASS ? match_values(step) : outcome;
}

static enum outcome run_data_step(const struct conformance_case *test_case, const struct conformance_data_step *step)
{
    if (strcmp(step->op, "get") == 0) {
        return run_get(step);
    }
    if (strcmp(step->op, "set") == 0 || strcmp(step->op, "delete") == 0) {
        return run_write(test_case, step);
    }
    if (strcmp(step->op, "dispose") == 0) {
        watch_state.disposed = 1;
    }
    snapshot_watch(test_case);
    return match_notified(test_case, step);
}

static enum outcome run_data_case(const struct conformance_case *test_case)
{
    struct rut_error error;
    size_t index;
    enum outcome outcome = open_session(test_case);
    if (test_case->watch_count > WATCH_CAP) {
        return OUTCOME_NOT_IMPLEMENTED;
    }
    watch_state.disposed = 0;
    if (outcome == OUTCOME_PASS &&
        renderer_under_test.process(test_case->initial, strlen(test_case->initial), &error) != RUT_OK) {
        snprintf(reason, sizeof reason, "initial data model refused: %s %s", error.code, error.message);
        return OUTCOME_FAIL;
    }
    for (index = 0; outcome == OUTCOME_PASS && index < test_case->step_count; index++) {
        outcome = run_data_step(test_case, &test_case->data_steps[index]);
    }
    return outcome;
}

static enum outcome run_case(const struct conformance_case *test_case)
{
    reason[0] = '\0';
    if (test_case->status == CASE_SKIPPED) {
        snprintf(reason, sizeof reason, "%s", test_case->reason);
        return OUTCOME_SKIPPED;
    }
    if (test_case->status == CASE_NOT_IMPLEMENTED) {
        snprintf(reason, sizeof reason, "%s", test_case->reason);
        return OUTCOME_NOT_IMPLEMENTED;
    }
    if (strcmp(test_case->action, "data_model") == 0) {
        return run_data_case(test_case);
    }
    return run_message_case(test_case);
}

static struct suite_tally *tally_for(const char *suite)
{
    size_t index;
    for (index = 0; index < tally_count; index++) {
        if (strcmp(tallies[index].suite, suite) == 0) {
            return &tallies[index];
        }
    }
    if (tally_count == SUITE_CAP) {
        return &tallies[SUITE_CAP - 1];
    }
    tallies[tally_count].suite = suite;
    return &tallies[tally_count++];
}

static int load_baseline(const char *path, struct baseline *target)
{
    FILE *file = fopen(path, "r");
    char line[LINE_CAP];
    if (file == NULL) {
        return 0;
    }
    while (fgets(line, sizeof line, file) != NULL && target->count < BASELINE_CAP) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        snprintf(target->entries[target->count++], LINE_CAP, "%s", line);
    }
    fclose(file);
    return 1;
}

static long baseline_index(const struct baseline *source, const char *key)
{
    size_t index;
    for (index = 0; index < source->count; index++) {
        if (strcmp(source->entries[index], key) == 0) {
            return (long)index;
        }
    }
    return -1;
}

static int check_case(const struct conformance_case *test_case, enum outcome outcome, int verbose, FILE *written)
{
    char key[LINE_CAP];
    long known;
    snprintf(key, sizeof key, "%s/%s", test_case->suite, test_case->name);
    known = baseline_index(&baseline, key);
    if (known >= 0) {
        baseline.matched[known] = 1;
    }
    if (written != NULL && outcome == OUTCOME_FAIL) {
        fprintf(written, "%s\n", key);
    }
    if (verbose && (outcome == OUTCOME_FAIL || (verbose > 1 && outcome == OUTCOME_NOT_IMPLEMENTED))) {
        printf("  %s %s: %s\n", outcome == OUTCOME_FAIL ? "FAIL" : "NOT IMPLEMENTED", key, reason);
    }
    if (outcome == OUTCOME_FAIL && known < 0) {
        printf("NEW FAILURE (not in baseline) %s: %s\n", key, reason);
        return 1;
    }
    if (outcome != OUTCOME_FAIL && known >= 0) {
        printf("NO LONGER FAILING, remove from baseline: %s\n", key);
        return 1;
    }
    return 0;
}

static int check_baseline_leftovers(void)
{
    size_t index;
    int problems = 0;
    for (index = 0; index < baseline.count; index++) {
        if (!baseline.matched[index]) {
            printf("BASELINE ENTRY MATCHES NO CASE, remove it: %s\n", baseline.entries[index]);
            problems++;
        }
        if (previous_baseline.count > 0 && baseline_index(&previous_baseline, baseline.entries[index]) < 0) {
            printf("BASELINE GREW (entry not in the previous baseline): %s\n", baseline.entries[index]);
            problems++;
        }
    }
    return problems;
}

static void print_tallies(void)
{
    unsigned totals[OUTCOME_COUNT] = {0, 0, 0, 0};
    size_t index;
    int outcome;
    printf("| suite | pass | fail | not implemented | other protocol version |\n|---|---|---|---|---|\n");
    for (index = 0; index < tally_count; index++) {
        printf("| %s | %u | %u | %u | %u |\n", tallies[index].suite, tallies[index].counts[OUTCOME_PASS],
               tallies[index].counts[OUTCOME_FAIL], tallies[index].counts[OUTCOME_NOT_IMPLEMENTED],
               tallies[index].counts[OUTCOME_SKIPPED]);
        for (outcome = 0; outcome < OUTCOME_COUNT; outcome++) {
            totals[outcome] += tallies[index].counts[outcome];
        }
    }
    printf("| total | %u | %u | %u | %u |\n", totals[OUTCOME_PASS], totals[OUTCOME_FAIL],
           totals[OUTCOME_NOT_IMPLEMENTED], totals[OUTCOME_SKIPPED]);
}

static const char *option_value(int argc, char **argv, const char *name)
{
    int index;
    for (index = 1; index + 1 < argc; index++) {
        if (strcmp(argv[index], name) == 0) {
            return argv[index + 1];
        }
    }
    return NULL;
}

static int verbosity(int argc, char **argv)
{
    int index;
    int level = 0;
    for (index = 1; index < argc; index++) {
        level += strcmp(argv[index], "--verbose") == 0;
    }
    return level;
}

int main(int argc, char **argv)
{
    const char *baseline_path = option_value(argc, argv, "--baseline");
    const char *previous_path = option_value(argc, argv, "--previous-baseline");
    const char *write_path = option_value(argc, argv, "--write-baseline");
    FILE *written = write_path != NULL ? fopen(write_path, "w") : NULL;
    int verbose = verbosity(argc, argv);
    int problems = 0;
    size_t index;
    if (baseline_path != NULL && !load_baseline(baseline_path, &baseline)) {
        fprintf(stderr, "cannot read baseline %s\n", baseline_path);
        return 2;
    }
    if (previous_path != NULL && !load_baseline(previous_path, &previous_baseline)) {
        fprintf(stderr, "cannot read previous baseline %s\n", previous_path);
        return 2;
    }
    printf("renderer under test: %s\n", renderer_under_test.name);
    for (index = 0; index < conformance_case_count; index++) {
        const struct conformance_case *test_case = &conformance_cases[index];
        enum outcome outcome = run_case(test_case);
        tally_for(test_case->suite)->counts[outcome]++;
        problems += check_case(test_case, outcome, verbose, written);
    }
    if (written != NULL) {
        fclose(written);
    }
    print_tallies();
    problems += check_baseline_leftovers();
    if (written == NULL && problems > 0) {
        printf("baseline check FAILED: %d problem(s)\n", problems);
        return 1;
    }
    printf("baseline check passed\n");
    return 0;
}
