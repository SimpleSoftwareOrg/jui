#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"

static uint32_t lookup(const char *pointer, uint32_t *node) {
    *node = 0;
    if (runner.data_surface == RECORDS_NONE) {
        return model_absent;
    }
    return model_data(&runner.model, runner.data_surface, vtree_cstring(pointer != NULL ? pointer : ""), node);
}

static void snapshot(const ConformanceCase *test_case) {
    for (uint32_t i = 0; i < test_case->watch_count; i++) {
        uint32_t node = 0;
        runner.watch_present[i] = lookup(test_case->watch[i], &node) == model_found;
        runner.watch_copy[i] = vtree_copy(&runner.model.tree, node);
    }
}

static void forget(const ConformanceCase *test_case) {
    for (uint32_t i = 0; i < test_case->watch_count; i++) {
        vtree_release(&runner.model.tree, runner.watch_copy[i]);
        runner.watch_copy[i] = 0;
    }
}

static bool changed(const ConformanceCase *test_case, uint32_t index) {
    uint32_t node = 0;
    bool present = lookup(test_case->watch[index], &node) == model_found;
    if (runner.disposed) {
        return false;
    }
    return present != runner.watch_present[index] || !vtree_equal(&runner.model.tree, node, runner.watch_copy[index]);
}

static uint32_t listed(const char *const *list, int32_t count, const char *text) {
    uint32_t found = 0;
    for (int32_t i = 0; i < count; i++) {
        found += strcmp(list[i], text) == 0 ? 1 : 0;
    }
    return found;
}

static int32_t collect_fired(const ConformanceCase *test_case, const char **fired) {
    int32_t fired_count = 0;
    for (uint32_t i = 0; i < test_case->watch_count; i++) {
        if (changed(test_case, i)) {
            fired[fired_count] = test_case->watch[i];
            fired_count++;
        }
    }
    forget(test_case);
    return fired_count;
}

static uint32_t match_notified(const ConformanceCase *test_case, const ConformanceDataStep *step) {
    const char *fired[runner_watch_cap];
    int32_t fired_count = collect_fired(test_case, fired);
    if (step->notified_count < 0) {
        return outcome_pass;
    }
    if (fired_count != step->notified_count) {
        return runner_fail("a different number of observers fired", "");
    }
    for (int32_t i = 0; i < fired_count; i++) {
        if (listed(fired, fired_count, fired[i]) != listed(step->notified, step->notified_count, fired[i])) {
            return runner_fail("observer fired unexpectedly on ", fired[i]);
        }
    }
    return outcome_pass;
}

static uint32_t match_values(const ConformanceDataStep *step) {
    for (int32_t i = 0; i < step->value_count; i++) {
        uint32_t node = 0;
        lookup(step->value_paths[i], &node);
        if (!runner_values_match(node, step->values[i])) {
            return runner_fail("watched value mismatch at ", step->value_paths[i]);
        }
    }
    return outcome_pass;
}

static bool has_type(uint32_t node, uint32_t type) {
    uint32_t kind = node == 0 ? vtree_null : runner.model.tree.kind[node];
    return type == data_type_any || kind == (type == data_type_list ? vtree_array : vtree_object);
}

static uint32_t judge_get(const ConformanceDataStep *step, uint32_t status, uint32_t node) {
    bool absent = status == model_absent || runner.model.tree.kind[node] == vtree_null;
    if (step->expect_absent && !absent) {
        return runner_fail("get should be absent: ", step->path);
    }
    if (step->expect != NULL && !runner_values_match(status == model_found ? node : 0, step->expect)) {
        return runner_fail("get mismatch at ", step->path);
    }
    return has_type(status == model_found ? node : 0, step->expect_type) ? outcome_pass : runner_fail("get has the wrong type at ", step->path);
}

static uint32_t run_get(const ConformanceDataStep *step) {
    uint32_t node = 0;
    uint32_t status = lookup(step->path, &node);
    if (step->error != NULL) {
        return status == model_forbidden ? runner_match_data_error(step->error, step->path) : runner_fail("get should fail: ", step->path);
    }
    if (status == model_forbidden) {
        return runner_fail("get failed: ", step->path);
    }
    return judge_get(step, status, node);
}

static uint32_t run_write(const ConformanceCase *test_case, const ConformanceDataStep *step) {
    snapshot(test_case);
    bool failed = runner_feed(step->message);
    if (step->error != NULL) {
        forget(test_case);
        return failed ? runner_match_error(step->error) : runner_fail("write should fail: ", step->path);
    }
    if (failed) {
        forget(test_case);
        return runner_fail_node("write failed: ", runner.error.code);
    }
    uint32_t outcome = match_notified(test_case, step);
    return outcome == outcome_pass ? match_values(step) : outcome;
}

static uint32_t run_step(const ConformanceCase *test_case, const ConformanceDataStep *step) {
    if (step->action == data_op_get) {
        return run_get(step);
    }
    if (step->action == data_op_set || step->action == data_op_delete) {
        return run_write(test_case, step);
    }
    runner.disposed = runner.disposed || step->action == data_op_dispose;
    snapshot(test_case);
    return match_notified(test_case, step);
}

uint32_t runner_data_case(const ConformanceCase *test_case) {
    if (test_case->watch_count > runner_watch_cap) {
        return outcome_not_implemented;
    }
    runner_open(test_case);
    runner.disposed = false;
    if (runner_feed(test_case->initial)) {
        return runner_fail_node("initial data model refused: ", runner.error.code);
    }
    runner.data_surface = model_surface(&runner.model, vtree_cstring("data-model"));
    uint32_t outcome = outcome_pass;
    for (uint32_t i = 0; outcome == outcome_pass && i < test_case->step_count; i++) {
        outcome = run_step(test_case, &test_case->data_steps[i]);
    }
    return outcome;
}
