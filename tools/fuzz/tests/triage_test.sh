#!/usr/bin/env bash
# tools/fuzz/tests/triage_test.sh: triage.sh and ledger.sh without a fuzzer. A stand-in binary prints a canned sanitizer report (UBSan,
# ASan, LeakSanitizer, libFuzzer timeout) and minimises any input to "MIN"; a stand-in gh records its calls. Checks the signature (kind
# plus the first frame whose file is in the repository), minimising only crashes and leaks, the body's Base64 reproducer, filing once
# per title and night with the lane label, a comment on an open issue of the same title, and the ledger's clean hours. Exit 0: all hold.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
cd "$here/../../.."
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin"
cat > "$work/fake_fuzzer" << 'EOF'
#!/usr/bin/env bash
for arg in "$@"; do
  case "$arg" in -exact_artifact_path=*) printf MIN > "${arg#*=}" ;; esac
done
cat "$FAKE_REPORT" >&2
exit 1
EOF
cat > "$work/bin/gh" << 'EOF'
#!/usr/bin/env bash
echo "$*" >> "$FAKE_GH_LOG"
[ "$1 $2" != "issue list" ] || echo "$FAKE_LIST"
EOF
chmod +x "$work/fake_fuzzer" "$work/bin/gh"
frames() {
  echo "    #0 0x5600 in $1 tools/fuzz/triage.sh:4:7"
  echo "    #1 0x5601 in fuzzer::Fuzzer::ExecuteCallback(unsigned char const*, unsigned long) /src/FuzzerLoop.cpp:614:13"
  echo "    #2 0x7a00 in __libc_start_call_main csu/../sysdeps/nptl/libc_start_call_main.h:59:16"
  echo "    #3 0x5602 in _start (/tmp/x_fuzz__bin+0x97d24)"
}
report() {
  { echo "INFO: Seed: 1"; echo "Running: $work/input"; echo "$2"; frames "$3"; } > "$work/$1.txt"
}
report ubsan "tools/fuzz/triage.sh:4:7: runtime error: index 104 out of bounds for type 'int[4]'" pick
report asan "==1==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x6020 at pc 0x5600" grow
report leak "==1==ERROR: LeakSanitizer: detected memory leaks" keep
report timeout "==1== ERROR: libFuzzer: timeout after 25 seconds" spin
triage() {
  local kind="$1" fixture="$2"
  printf 'input-%s' "$kind" > "$work/$kind-0123abcd"
  FAKE_REPORT="$work/$fixture.txt" tools/fuzz/triage.sh "$work/fake_fuzzer" "$work/$kind-0123abcd" "//protocol:x_fuzz" "$work/$kind" > /dev/null
  cat "$work/$kind/0123abcd.title"
}
failed=0
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; failed=1; fi; }
check "UBSan: message with numbers as N, first frame in the repository" \
  '[ "$(triage crash ubsan)" = "fuzz: x_fuzz: index N out of bounds for type '"'"'int[N]'"'"' in pick" ]'
check "ASan: the error kind" '[ "$(triage crash asan)" = "fuzz: x_fuzz: heap-buffer-overflow in grow" ]'
check "LeakSanitizer: memory leak" '[ "$(triage leak leak)" = "fuzz: x_fuzz: memory leak in keep" ]'
check "libFuzzer timeout" '[ "$(triage timeout timeout)" = "fuzz: x_fuzz: timeout in spin" ]'
check "a crash is minimised" '[ "$(cat "$work/crash/0123abcd.input")" = MIN ]'
check "a timeout is not minimised" '[ "$(cat "$work/timeout/0123abcd.input")" = input-timeout ]'
check "the body carries the reproducer as Base64" 'grep -qx "$(printf MIN | base64)" "$work/crash/0123abcd.md"'
check "the body starts its report at the error" '! grep -q "INFO: Seed" "$work/leak/0123abcd.md"'
check "the body has no runner path of its own" '! grep -q "$work" "$work/timeout/0123abcd.md"'
export PATH="$work/bin:$PATH" FAKE_GH_LOG="$work/gh.log" FILE_ISSUES=1 FAKE_LIST="[]"
triage crash asan > /dev/null
triage crash asan > /dev/null
check "a new title is filed once a night, with the lane label" \
  '[ "$(grep -c "issue create" "$work/gh.log")" = 1 ] && grep -q -- "--label protocol" "$work/gh.log"'
FAKE_LIST='[{"number": 7, "title": "fuzz: x_fuzz: timeout in spin"}]' triage timeout timeout > /dev/null
check "an open issue of the same title gets a comment" 'grep -q "issue comment 7" "$work/gh.log"'
printf '2026-12-20\ta\t900\t4\t100\t9\t0\n2026-12-21\tb\t900\t4\t100\t9\t1\n2026-12-22\tc\t900\t4\t50\t9\t0\n' > "$work/ledger.tsv"
check "ledger: clean hours restart after a finding" \
  'tools/fuzz/ledger.sh "$work/ledger.tsv" | grep -q "3 nights, 3.00 h fuzzed, 1.00 h and 50 runs clean since the last finding, goal 24 h: not yet"'
exit "$failed"
