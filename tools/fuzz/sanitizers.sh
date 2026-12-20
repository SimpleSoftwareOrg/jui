# tools/fuzz/sanitizers.sh SYMBOLIZER WORK, sourced: the sanitizer options of the gate's fuzz runs (gate/rules/fuzz_rule.bzl and
# gate/rules/ctest.bzl), for the nightly campaign and its triage: every report fatal and symbolized, paths relative to the root, leak
# checking on with the one suppression the gate keeps for the runtime's own thread lookup. WORK holds the suppressions file.
mkdir -p "$2"
echo "leak:__sanitizer::GetThreadStackTopAndBottom" > "$2/suppressions"
common="symbolize=1:fast_unwind_on_malloc=0:strip_path_prefix=$(pwd)/"
export ASAN_SYMBOLIZER_PATH="$1" LLVM_SYMBOLIZER_PATH="$1"
export ASAN_OPTIONS="$common:halt_on_error=1:abort_on_error=0:detect_leaks=1:detect_stack_use_after_return=1:detect_stack_use_after_scope=1:detect_odr_violation=2:detect_container_overflow=1:alloc_dealloc_mismatch=1:allocator_may_return_null=0:check_malloc_usable_size=1:handle_segv=2:handle_abort=2:handle_sigill=2:handle_sigbus=2:handle_sigfpe=2:exitcode=1"
export UBSAN_OPTIONS="$common:halt_on_error=1:abort_on_error=0:print_stacktrace=1:exitcode=1"
export LSAN_OPTIONS="$common:use_globals=1:use_stacks=1:use_registers=1:use_tls=1:suppressions=$2/suppressions"
