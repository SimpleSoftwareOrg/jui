#include <stdio.h>
#include <string.h>

#include "conformance/tests/runner/runner.h"

enum {
    baseline_cap = 2048,
    line_bytes = 512,
    suite_cap = 64,
    exit_usage = 2
};

typedef struct {
    char entries[baseline_cap][line_bytes];
    bool matched[baseline_cap];
    uint32_t count;
} Baseline;

typedef struct {
    const char *suite;
    uint32_t counts[outcome_count];
} Tally;

typedef struct {
    Baseline current;
    Baseline previous;
    Tally tallies[suite_cap];
    uint32_t tally_count;
    uint32_t verbose;
    FILE *written;
    ConformanceVerdict verdict;
    char key[line_bytes];
} Session;

static Session session;

static bool load(const char *path, Baseline *target) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return false;
    }
    while (target->count < baseline_cap && fgets(target->entries[target->count], line_bytes, file) != NULL) {
        char *entry = target->entries[target->count];
        entry[strcspn(entry, "\r\n")] = 0;
        target->count += entry[0] != 0 && entry[0] != '#' ? 1 : 0;
    }
    fclose(file);
    return true;
}

static uint32_t find(const Baseline *source, const char *key) {
    for (uint32_t i = 0; i < source->count; i++) {
        if (strcmp(source->entries[i], key) == 0) {
            return i;
        }
    }
    return baseline_cap;
}

static Tally *tally_for(const char *suite) {
    for (uint32_t i = 0; i < session.tally_count; i++) {
        if (strcmp(session.tallies[i].suite, suite) == 0) {
            return &session.tallies[i];
        }
    }
    if (session.tally_count == suite_cap) {
        return &session.tallies[suite_cap - 1];
    }
    session.tallies[session.tally_count].suite = suite;
    session.tally_count++;
    return &session.tallies[session.tally_count - 1];
}

static void report(const char *label) {
    printf("%s %s: %s\n", label, session.key, session.verdict.text);
}

static void show(bool failed) {
    bool shown = failed || (session.verbose > 1 && session.verdict.outcome == outcome_not_implemented);
    if (session.written != NULL && failed) {
        fprintf(session.written, "%s\n", session.key);
    }
    if (session.verbose > 0 && shown) {
        report(failed ? "  FAIL" : "  NOT IMPLEMENTED");
    }
}

static uint32_t judge(const ConformanceCase *test_case) {
    snprintf(session.key, sizeof session.key, "%s/%s", test_case->suite, test_case->name);
    uint32_t known = find(&session.current, session.key);
    bool failed = session.verdict.outcome == outcome_fail;
    if (known < baseline_cap) {
        session.current.matched[known] = true;
    }
    show(failed);
    if (failed && known == baseline_cap) {
        report("NEW FAILURE (not in baseline)");
        return 1;
    }
    if (!failed && known < baseline_cap) {
        printf("NO LONGER FAILING, remove from baseline: %s\n", session.key);
        return 1;
    }
    return 0;
}

static uint32_t leftovers(void) {
    uint32_t problems = 0;
    const Baseline *current = &session.current;
    for (uint32_t i = 0; i < current->count; i++) {
        if (!current->matched[i]) {
            printf("BASELINE ENTRY MATCHES NO CASE, remove it: %s\n", current->entries[i]);
            problems++;
        }
        if (session.previous.count > 0 && find(&session.previous, current->entries[i]) == baseline_cap) {
            printf("BASELINE GREW (entry not in the previous baseline): %s\n", current->entries[i]);
            problems++;
        }
    }
    return problems;
}

static void print_row(const char *suite, const uint32_t *counts) {
    printf("| %s | %u | %u | %u | %u |\n", suite, counts[outcome_pass], counts[outcome_fail], counts[outcome_not_implemented],
           counts[outcome_skipped]);
}

static void print_tallies(void) {
    uint32_t totals[outcome_count] = {0, 0, 0, 0};
    printf("| suite | pass | fail (baseline) | not implemented | other (protocol version, not applicable) |\n|---|---|---|---|---|\n");
    for (uint32_t i = 0; i < session.tally_count; i++) {
        print_row(session.tallies[i].suite, session.tallies[i].counts);
        for (uint32_t outcome = 0; outcome < outcome_count; outcome++) {
            totals[outcome] += session.tallies[i].counts[outcome];
        }
    }
    print_row("**total**", totals);
}

static const char *option(int32_t argc, char **argv, const char *name) {
    for (int32_t i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], name) == 0) {
            return argv[i + 1];
        }
    }
    return NULL;
}

static uint32_t verbosity(int32_t argc, char **argv) {
    uint32_t level = 0;
    for (int32_t i = 1; i < argc; i++) {
        level += strcmp(argv[i], "--verbose") == 0 ? 1 : 0;
    }
    return level;
}

static bool load_named(int32_t argc, char **argv, const char *name, Baseline *target) {
    const char *path = option(argc, argv, name);
    if (path != NULL && !load(path, target)) {
        fprintf(stderr, "cannot read the baseline %s\n", path);
        return false;
    }
    return true;
}

static uint32_t run_all(const ConformanceCase *cases, uint32_t count) {
    uint32_t problems = 0;
    for (uint32_t i = 0; i < count; i++) {
        runner_run(&cases[i], &session.verdict);
        tally_for(cases[i].suite)->counts[session.verdict.outcome]++;
        problems += judge(&cases[i]);
    }
    return problems;
}

static int32_t verdict(uint32_t problems) {
    if (session.written == NULL && problems > 0) {
        printf("baseline check FAILED: %u problem(s)\n", problems);
        return 1;
    }
    printf("baseline check passed\n");
    return 0;
}

int32_t runner_main(int32_t argc, char **argv, const ConformanceCase *cases, uint32_t count) {
    const char *write_path = option(argc, argv, "--write-baseline");
    if (!load_named(argc, argv, "--baseline", &session.current) || !load_named(argc, argv, "--previous-baseline", &session.previous)) {
        return exit_usage;
    }
    session.verbose = verbosity(argc, argv);
    session.written = write_path != NULL ? fopen(write_path, "w") : NULL;
    uint32_t problems = run_all(cases, count);
    if (session.written != NULL) {
        fclose(session.written);
    }
    print_tallies();
    return verdict(problems + leftovers());
}
