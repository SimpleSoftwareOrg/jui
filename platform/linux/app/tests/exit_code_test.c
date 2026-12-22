#include "ctest/ctest.h"
#include "platform/linux/app/src/exit_code.h"

static void ignores_codes_after_stop(ctest_t *test) {
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_ok, launch_exit_setup_failed, true), launch_exit_ok);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_ok, launch_exit_check_failed, true), launch_exit_ok);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_ok, launch_exit_bad_args, true), launch_exit_ok);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_ok, launch_exit_connect_failed, true), launch_exit_ok);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_ok, launch_exit_disconnected, true), launch_exit_ok);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_check_failed, launch_exit_bad_args, true), launch_exit_check_failed);
}

static void higher_precedence_wins(ctest_t *test) {
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_ok, launch_exit_check_failed, false), launch_exit_check_failed);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_check_failed, launch_exit_disconnected, false), launch_exit_disconnected);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_check_failed, launch_exit_connect_failed, false), launch_exit_connect_failed);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_disconnected, launch_exit_setup_failed, false), launch_exit_setup_failed);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_setup_failed, launch_exit_bad_args, false), launch_exit_bad_args);
}

static void lower_or_equal_precedence_kept(ctest_t *test) {
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_bad_args, launch_exit_setup_failed, false), launch_exit_bad_args);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_setup_failed, launch_exit_disconnected, false), launch_exit_setup_failed);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_disconnected, launch_exit_check_failed, false), launch_exit_disconnected);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_connect_failed, launch_exit_disconnected, false), launch_exit_connect_failed);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_disconnected, launch_exit_connect_failed, false), launch_exit_disconnected);
    CHECK_EQ_I64(test, exit_code_pick(launch_exit_check_failed, launch_exit_ok, false), launch_exit_check_failed);
}

CTEST_SUITE("linux_app_exit_code",
            {"ignores_codes_after_stop", ignores_codes_after_stop},
            {"higher_precedence_wins", higher_precedence_wins},
            {"lower_or_equal_precedence_kept", lower_or_equal_precedence_kept})
