#include <string.h>

#include "ctest/ctest.h"
#include "platform/linux/launch/launch.h"

static LaunchOptions options;

static void defaults_upload_nowhere(ctest_t *test) {
    char *argv[] = {"jui-linux"};
    CHECK(test, launch_parse(&options, 1, argv));
    CHECK_EQ_STR(test, options.stream_url, "http://127.0.0.1:8040/gallery.jsonl");
    CHECK_EQ_STR(test, options.action_url, "http://127.0.0.1:8040/gallery/actions");
    CHECK(test, options.upload == NULL);
    CHECK_EQ_U64(test, options.theme, launch_theme_ant);
    CHECK_EQ_U64(test, options.mode, launch_mode_light);
    CHECK_EQ_U64(test, options.frame_limit, 0u);
    CHECK(test, !options.connect_used);
    CHECK(test, !options.exit_on_disconnect);
}

static void all_existing_options_parse(ctest_t *test) {
    char *argv[] = {
        "jui-linux", "--agent", "http://127.0.0.1:9000/till.jsonl", "--actions", "http://127.0.0.1:9000/till/actions",
        "--fonts", "/usr/share/fonts", "--theme", "material", "--dark", "--frames", "12", "--shot", "out.ppm",
        "--script", "missing.script", "--timing", "time.json"
    };
    CHECK(test, launch_parse(&options, (int)(sizeof argv / sizeof argv[0]), argv));
    CHECK_EQ_STR(test, options.stream_url, "http://127.0.0.1:9000/till.jsonl");
    CHECK_EQ_STR(test, options.action_url, "http://127.0.0.1:9000/till/actions");
    CHECK(test, options.upload == NULL);
    CHECK_EQ_STR(test, options.fonts, "/usr/share/fonts");
    CHECK_EQ_U64(test, options.theme, launch_theme_material);
    CHECK_EQ_U64(test, options.mode, launch_mode_dark);
    CHECK_EQ_U64(test, options.frame_limit, 12u);
    CHECK_EQ_STR(test, options.shot, "out.ppm");
    CHECK_EQ_STR(test, options.script, "missing.script");
    CHECK_EQ_STR(test, options.timing, "time.json");
}

static void replay_upload_none_and_explicit(ctest_t *test) {
    char *none_argv[] = {"jui-linux", "--replay-upload", "none"};
    CHECK(test, launch_parse(&options, 3, none_argv));
    CHECK(test, options.upload == NULL);

    char *explicit_argv[] = {"jui-linux", "--replay-upload", "http://127.0.0.1:9000/up"};
    CHECK(test, launch_parse(&options, 3, explicit_argv));
    CHECK(test, options.upload != NULL);
    CHECK_EQ_STR(test, options.upload, "http://127.0.0.1:9000/up");

    char *other_actions[] = {"jui-linux", "--actions", "http://127.0.0.1:9000/post"};
    CHECK(test, launch_parse(&options, 3, other_actions));
    CHECK(test, options.upload == NULL);
}

static void connect_unix_alone(ctest_t *test) {
    char *argv[] = {"jui-linux", "--connect", "unix:/run/x.sock"};
    CHECK(test, launch_parse(&options, 3, argv));
    CHECK(test, options.connect_used);
    CHECK_EQ_STR(test, options.stream_url, "unix:/run/x.sock");
    CHECK(test, options.action_url == NULL);
    CHECK(test, options.upload == NULL);
}

static void connect_keeps_explicit_upload(ctest_t *test) {
    char *explicit_argv[] = {"jui-linux", "--connect", "unix:/run/x.sock", "--replay-upload", "http://127.0.0.1:9000/replay"};
    CHECK(test, launch_parse(&options, 5, explicit_argv));
    CHECK(test, options.action_url == NULL);
    CHECK(test, options.upload != NULL);
    CHECK_EQ_STR(test, options.upload, "http://127.0.0.1:9000/replay");

    char *upload_first[] = {"jui-linux", "--replay-upload", "http://127.0.0.1:9000/replay", "--connect", "unix:/run/x.sock"};
    CHECK(test, launch_parse(&options, 5, upload_first));
    CHECK_EQ_STR(test, options.upload, "http://127.0.0.1:9000/replay");

    char *none_argv[] = {"jui-linux", "--connect", "unix:/run/x.sock", "--replay-upload", "none"};
    CHECK(test, launch_parse(&options, 5, none_argv));
    CHECK(test, options.upload == NULL);
}

static void connect_conflicts_and_bad_scheme(ctest_t *test) {
    char *with_agent[] = {"jui-linux", "--connect", "unix:/run/x.sock", "--agent", "http://127.0.0.1:8040/a.jsonl"};
    CHECK(test, !launch_parse(&options, 5, with_agent));

    char *agent_first[] = {"jui-linux", "--agent", "http://127.0.0.1:8040/a.jsonl", "--connect", "unix:/run/x.sock"};
    CHECK(test, !launch_parse(&options, 5, agent_first));

    char *with_actions[] = {"jui-linux", "--connect", "unix:/run/x.sock", "--actions", "http://127.0.0.1:8040/actions"};
    CHECK(test, !launch_parse(&options, 5, with_actions));

    char *bad_scheme[] = {"jui-linux", "--connect", "http://127.0.0.1:8040/a.jsonl"};
    CHECK(test, !launch_parse(&options, 3, bad_scheme));
}

static void exit_on_disconnect_flag_and_errors(ctest_t *test) {
    char *flag_argv[] = {"jui-linux", "--connect", "unix:/run/x.sock", "--exit-on-disconnect"};
    CHECK(test, launch_parse(&options, 4, flag_argv));
    CHECK(test, options.exit_on_disconnect);

    char *unknown_argv[] = {"jui-linux", "--bogus", "value"};
    CHECK(test, !launch_parse(&options, 3, unknown_argv));

    char *missing_value[] = {"jui-linux", "--agent"};
    CHECK(test, !launch_parse(&options, 2, missing_value));

    char *missing_connect[] = {"jui-linux", "--connect"};
    CHECK(test, !launch_parse(&options, 2, missing_connect));
}

static void watch_disabled_never_stops(ctest_t *test) {
    char *argv[] = {"jui-linux"};
    CHECK(test, launch_parse(&options, 1, argv));

    TransportStatus failed = {.state = transport_state_waiting, .failures = 3, .sessions = 0};
    CHECK(test, !launch_watch(&options, &failed).stop);

    TransportStatus dropped = {.state = transport_state_waiting, .failures = 1, .sessions = 1};
    CHECK(test, !launch_watch(&options, &dropped).stop);

    TransportStatus ended = {.state = transport_state_ended, .failures = 0, .sessions = 1};
    CHECK(test, !launch_watch(&options, &ended).stop);
}

static void watch_exit_codes(ctest_t *test) {
    char *argv[] = {"jui-linux", "--exit-on-disconnect"};
    CHECK(test, launch_parse(&options, 2, argv));

    TransportStatus initial = {.state = transport_state_connecting, .failures = 0, .sessions = 0};
    CHECK(test, !launch_watch(&options, &initial).stop);

    TransportStatus opened = {.state = transport_state_open, .failures = 0, .sessions = 1};
    CHECK(test, !launch_watch(&options, &opened).stop);

    TransportStatus refused = {.state = transport_state_waiting, .failures = 1, .sessions = 0};
    LaunchWatch watch_refused = launch_watch(&options, &refused);
    CHECK(test, watch_refused.stop);
    CHECK_EQ_I64(test, watch_refused.code, launch_exit_connect_failed);

    TransportStatus waiting = {.state = transport_state_waiting, .failures = 0, .sessions = 1};
    LaunchWatch watch_waiting = launch_watch(&options, &waiting);
    CHECK(test, watch_waiting.stop);
    CHECK_EQ_I64(test, watch_waiting.code, launch_exit_disconnected);

    TransportStatus reconnecting = {.state = transport_state_connecting, .failures = 0, .sessions = 2};
    LaunchWatch watch_reconnecting = launch_watch(&options, &reconnecting);
    CHECK(test, watch_reconnecting.stop);
    CHECK_EQ_I64(test, watch_reconnecting.code, launch_exit_disconnected);

    TransportStatus ended = {.state = transport_state_ended, .failures = 0, .sessions = 1};
    LaunchWatch watch_ended = launch_watch(&options, &ended);
    CHECK(test, watch_ended.stop);
    CHECK_EQ_I64(test, watch_ended.code, launch_exit_ok);
}

static void exit_code_table(ctest_t *test) {
    LaunchOutcome clean = {0};
    CHECK_EQ_I64(test, launch_exit_code(&clean), launch_exit_ok);
    LaunchOutcome clean_end = {.watch = {true, launch_exit_ok}};
    CHECK_EQ_I64(test, launch_exit_code(&clean_end), launch_exit_ok);
    LaunchOutcome bad_args = {.bad_arguments = true};
    CHECK_EQ_I64(test, launch_exit_code(&bad_args), launch_exit_bad_args);
    LaunchOutcome url_refused = {.url_refused = true};
    CHECK_EQ_I64(test, launch_exit_code(&url_refused), launch_exit_bad_args);
    LaunchOutcome setup_failed = {.setup_failed = true};
    CHECK_EQ_I64(test, launch_exit_code(&setup_failed), launch_exit_setup_failed);
    LaunchOutcome connect_failed = {.watch = {true, launch_exit_connect_failed}};
    CHECK_EQ_I64(test, launch_exit_code(&connect_failed), launch_exit_connect_failed);
    LaunchOutcome disconnected = {.watch = {true, launch_exit_disconnected}};
    CHECK_EQ_I64(test, launch_exit_code(&disconnected), launch_exit_disconnected);
}

static void exit_code_check_failures(ctest_t *test) {
    LaunchOutcome short_run = {.short_run = true};
    CHECK_EQ_I64(test, launch_exit_code(&short_run), launch_exit_check_failed);
    LaunchOutcome script_failed = {.script_failed = true};
    CHECK_EQ_I64(test, launch_exit_code(&script_failed), launch_exit_check_failed);
    LaunchOutcome script_incomplete = {.script_incomplete = true};
    CHECK_EQ_I64(test, launch_exit_code(&script_incomplete), launch_exit_check_failed);
    LaunchOutcome missing_glyphs = {.missing_glyphs = 1};
    CHECK_EQ_I64(test, launch_exit_code(&missing_glyphs), launch_exit_check_failed);
    LaunchOutcome validation = {.validation_messages = 2};
    CHECK_EQ_I64(test, launch_exit_code(&validation), launch_exit_check_failed);
    LaunchOutcome timing = {.timing_failed = true};
    CHECK_EQ_I64(test, launch_exit_code(&timing), launch_exit_check_failed);
    LaunchOutcome upload = {.upload_failed = true};
    CHECK_EQ_I64(test, launch_exit_code(&upload), launch_exit_check_failed);
}

static void exit_code_precedence(ctest_t *test) {
    LaunchOutcome args_beats_all = {
        .bad_arguments = true, .setup_failed = true, .watch = {true, launch_exit_connect_failed}, .short_run = true
    };
    CHECK_EQ_I64(test, launch_exit_code(&args_beats_all), launch_exit_bad_args);

    LaunchOutcome url_beats_setup = {.url_refused = true, .setup_failed = true, .watch = {true, launch_exit_disconnected}};
    CHECK_EQ_I64(test, launch_exit_code(&url_beats_setup), launch_exit_bad_args);

    LaunchOutcome setup_beats_watch = {.setup_failed = true, .watch = {true, launch_exit_connect_failed}, .upload_failed = true};
    CHECK_EQ_I64(test, launch_exit_code(&setup_beats_watch), launch_exit_setup_failed);

    LaunchOutcome watch_beats_check = {
        .watch = {true, launch_exit_disconnected}, .short_run = true, .script_incomplete = true, .validation_messages = 1
    };
    CHECK_EQ_I64(test, launch_exit_code(&watch_beats_check), launch_exit_disconnected);

    LaunchOutcome connect_beats_check = {.watch = {true, launch_exit_connect_failed}, .script_failed = true};
    CHECK_EQ_I64(test, launch_exit_code(&connect_beats_check), launch_exit_connect_failed);
}

static bool titled(char *title) {
    char *argv[] = {"jui-linux", "--title", title};
    return launch_parse(&options, 3, argv) && options.title == title;
}

static void a_title_is_taken_as_it_is(ctest_t *test) {
    char *none[] = {"jui-linux"};
    CHECK(test, launch_parse(&options, 1, none) && options.title == NULL);
    CHECK(test, titled("Factory"));
    CHECK(test, titled("K\xC3\xBC" "che \xE2\x80\x94 \xF0\x9F\x8D\xBA"));
    char *open_end[] = {"jui-linux", "--title"};
    CHECK(test, !launch_parse(&options, 2, open_end));
}

static void a_title_has_a_length(ctest_t *test) {
    CHECK(test, titled("12345678901234567890123456789012"));
    CHECK(test, !titled("123456789012345678901234567890123"));
    CHECK(test, titled("123456789012345678901234567890\xC3\xBC"));
    CHECK(test, !titled(""));
}

static void a_title_has_no_control_characters(ctest_t *test) {
    CHECK(test, !titled("Fac\ntory"));
    CHECK(test, !titled("Fac\033[1mtory"));
    CHECK(test, !titled("Factory\177"));
    CHECK(test, !titled("Factory\xC2\x9B"));
    CHECK(test, titled("Factory\xC2\xA0" "1"));
}

static void a_title_is_utf8(ctest_t *test) {
    CHECK(test, !titled("Fac\xFFtory"));
    CHECK(test, !titled("Factory\xE2\x80"));
    CHECK(test, !titled("\x80"));
    CHECK(test, !titled("\xC0\xAF"));
    CHECK(test, !titled("\xE0\x80\xAF"));
    CHECK(test, !titled("\xED\xA0\x80"));
    CHECK(test, !titled("\xF4\x90\x80\x80"));
}

static void work_theme_parses(ctest_t *test) {
    char *argv[] = {"jui-linux", "--theme", "work", "--dark"};
    CHECK(test, launch_parse(&options, 4, argv));
    CHECK_EQ_U64(test, options.theme, launch_theme_work);
    CHECK_EQ_U64(test, options.mode, launch_mode_dark);
    char *bad[] = {"jui-linux", "--theme", "unknown"};
    CHECK(test, !launch_parse(&options, 3, bad));
}

static void usage_lists_every_option(ctest_t *test) {
    CHECK(test, strstr(launch_usage, "--agent") != NULL);
    CHECK(test, strstr(launch_usage, "--actions") != NULL);
    CHECK(test, strstr(launch_usage, "--connect unix:PATH") != NULL);
    CHECK(test, strstr(launch_usage, "--exit-on-disconnect") != NULL);
    CHECK(test, strstr(launch_usage, "--fonts") != NULL);
    CHECK(test, strstr(launch_usage, "--theme ant|material|work") != NULL);
    CHECK(test, strstr(launch_usage, "--dark") != NULL);
    CHECK(test, strstr(launch_usage, "--frames") != NULL);
    CHECK(test, strstr(launch_usage, "--shot") != NULL);
    CHECK(test, strstr(launch_usage, "--script") != NULL);
    CHECK(test, strstr(launch_usage, "--replay-upload") != NULL);
    CHECK(test, strstr(launch_usage, "--timing") != NULL);
    CHECK(test, strstr(launch_usage, "--title TEXT") != NULL);
}

CTEST_SUITE("linux_launch",
            {"defaults_upload_nowhere", defaults_upload_nowhere},
            {"all_existing_options_parse", all_existing_options_parse},
            {"replay_upload_none_and_explicit", replay_upload_none_and_explicit},
            {"connect_unix_alone", connect_unix_alone},
            {"connect_keeps_explicit_upload", connect_keeps_explicit_upload},
            {"connect_conflicts_and_bad_scheme", connect_conflicts_and_bad_scheme},
            {"exit_on_disconnect_flag_and_errors", exit_on_disconnect_flag_and_errors},
            {"watch_disabled_never_stops", watch_disabled_never_stops},
            {"watch_exit_codes", watch_exit_codes},
            {"exit_code_table", exit_code_table},
            {"exit_code_check_failures", exit_code_check_failures},
            {"exit_code_precedence", exit_code_precedence},
            {"a_title_is_taken_as_it_is", a_title_is_taken_as_it_is},
            {"a_title_has_a_length", a_title_has_a_length},
            {"a_title_has_no_control_characters", a_title_has_no_control_characters},
            {"a_title_is_utf8", a_title_is_utf8},
            {"work_theme_parses", work_theme_parses},
            {"usage_lists_every_option", usage_lists_every_option})
