#!/usr/bin/env bash
# tools/buck_checks/tests/check_test.sh: tests tools/buck_checks/check.sh on small made-up trees and Buck2 answers.
set -euo pipefail
export LC_ALL=C

script="$(cd "$(dirname "$0")/.." && pwd)/check.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
passed=0
failed=0
case_num=0

new_tree() {
  case_num=$((case_num + 1))
  tree="$work/case_$case_num"
  mkdir -p "$tree/platform/linux/vulkan/src" "$tree/platform/linux/wayland/open" "$tree/platform/android/vulkan" "$tree/render/src" "$tree/pkg/src" "$tree/tools/headers_named"
  cat > "$tree/platform/linux/build.sh" <<'EOF'
libraries=(
  pkg
)
sources=("$here/wayland/open/"*.c)
EOF
  printf 'sources=("$root/render/src/"*.c)\n' > "$tree/platform/linux/vulkan/build.sh"
  printf 'sources=("$vulkan/src/"*.c)\n' > "$tree/platform/android/vulkan/host.sh"
  : > "$tree/pkg/src/one.c"
  : > "$tree/platform/linux/wayland/open/xkb.c"
  : > "$tree/render/src/ren.c"
  : > "$tree/platform/linux/vulkan/src/vk.c"
  : > "$tree/tools/headers_named/parts.txt"
  cat > "$tree/bq.json" <<'EOF'
[
  {"name": "pkg", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//pkg", "srcs": ["jui//pkg/src/one.c"]},
  {"name": "wayland", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//platform/linux/wayland", "srcs": ["jui//platform/linux/wayland/src/wl.c"]},
  {"name": "xkb", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//platform/linux/wayland", "srcs": ["jui//platform/linux/wayland/open/xkb.c"]},
  {"name": "render", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//render", "srcs": ["jui//render/src/ren.c"]}
]
EOF
}

expect_run() {
  local label="$1" want_rc="$2" want_line="$3"
  shift 3
  local got_rc=0 out
  out="$("$@" 2>&1)" || got_rc=$?
  if [ "$got_rc" -eq "$want_rc" ] && grep -qF -- "$want_line" <<< "$out"; then
    echo "ok   $label"
    passed=$((passed + 1))
  else
    echo "FAIL $label (exit $got_rc, wanted $want_rc and: $want_line)"
    printf '     %s\n' "$out"
    failed=$((failed + 1))
  fi
}

expect_absent() {
  local label="$1" bad_line="$2"
  shift 2
  local out
  out="$("$@" 2>&1)" || true
  if grep -qF -- "$bad_line" <<< "$out"; then
    echo "FAIL $label (unexpected: $bad_line)"
    printf '     %s\n' "$out"
    failed=$((failed + 1))
  else
    echo "ok   $label"
    passed=$((passed + 1))
  fi
}

new_tree
expect_run "clean tree passes" 0 "headers_named: ok (0 known gaps, 0 headers checked)" "$script" --json "$tree/bq.json" "$tree"
expect_run "clean tree globs ok" 0 "build_globs: ok" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/pkg/named.h"
: > "$tree/pkg/orphan.h"
jq '. + [{"name": "pkg_csrc", "buck.type": "csrc", "buck.package": "jui//pkg", "headers": ["jui//pkg/named.h"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "a header nobody names is found" 1 $'pkg/orphan.h\tpkg' "$script" --json "$tree/next.json" "$tree"
expect_run "unlisted header line" 1 "unlisted: pkg/orphan.h" "$script" --json "$tree/next.json" "$tree"
expect_absent "named header is not reported" "pkg/named.h" "$script" --json "$tree/next.json" "$tree"

new_tree
mkdir -p "$tree/brandnew" "$tree/prototypes" "$tree/spikes"
: > "$tree/brandnew/widget.h"
: > "$tree/prototypes/ignored.h"
: > "$tree/spikes/ignored.h"
expect_run "a folder nobody listed is looked at" 1 "unlisted: brandnew/widget.h" "$script" --json "$tree/bq.json" "$tree"
expect_absent "prototypes folder is skipped" "prototypes/ignored.h" "$script" --json "$tree/bq.json" "$tree"
expect_absent "spikes folder is skipped" "spikes/ignored.h" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/pkg/fixed.h"
printf 'pkg/fixed.h\n' > "$tree/tools/headers_named/parts.txt"
jq '. + [{"name": "pkg_csrc", "buck.type": "csrc", "buck.package": "jui//pkg", "headers": ["fixed.h"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "a repaired gap must leave the list" 1 "repaired: pkg/fixed.h (parts.txt)" "$script" --json "$tree/next.json" "$tree"
: > "$tree/tools/headers_named/parts.txt"
expect_run "removing repaired gap passes" 0 "headers_named: ok (0 known gaps, 1 headers checked)" "$script" --json "$tree/next.json" "$tree"

new_tree
: > "$tree/pkg/named.h"
: > "$tree/pkg/left_out.h"
jq '. + [{"name": "pkg_csrc", "buck.type": "csrc", "buck.package": "jui//pkg", "headers": ["jui//pkg/named.h"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "a header a glob excludes is found" 1 "unlisted: pkg/left_out.h" "$script" --json "$tree/next.json" "$tree"

new_tree
: > "$tree/pkg/gap.h"
printf 'pkg/gap.h\n' > "$tree/tools/headers_named/parts.txt"
printf 'pkg/gap.h\n' > "$tree/tools/headers_named/engine.txt"
expect_run "a header in two lists fails" 1 "duplicate: pkg/gap.h (parts.txt, engine.txt)" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/pkg/gap.h"
printf '# comment\n\npkg/gap.h\npkg/gap.h\n' > "$tree/tools/headers_named/parts.txt"
expect_run "a header twice in one list fails" 1 "duplicate: pkg/gap.h (parts.txt, parts.txt)" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/pkg/gap.h"
printf 'pkg/gap.h\n' > "$tree/tools/headers_named/new.txt"
expect_run "known gap in new.txt passes" 0 "headers_named: ok (1 known gaps, 1 headers checked)" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/top.h"
: > "$tree/loose.h"
jq '. + [{"name": "root", "buck.type": "csrc", "buck.package": "jui//", "headers": ["jui//top.h"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "root package header is owned by dot" 1 $'loose.h\t.' "$script" --json "$tree/next.json" "$tree"

new_tree
: > "$tree/pkg/src/extra.c"
expect_run "extra source in library folder" 1 "platform/linux/build.sh compiles pkg/src/extra.c, which no target of //pkg builds beside //pkg:pkg:" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/render/src/extra.c"
expect_run "extra source in root glob folder" 1 "platform/linux/vulkan/build.sh compiles render/src/extra.c, which no target of //render builds beside //render:render:" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/platform/linux/wayland/open/extra.c"
expect_run "extra source in here open folder" 1 "platform/linux/build.sh compiles platform/linux/wayland/open/extra.c, which no target of //platform/linux/wayland builds beside //platform/linux/wayland:wayland:" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/platform/linux/vulkan/src/extra.c"
jq '. + [{"name": "vulkan", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//platform/linux/vulkan", "srcs": ["jui//platform/linux/vulkan/src/vk.c"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "extra source in vulkan glob folder" 1 "platform/android/vulkan/host.sh compiles platform/linux/vulkan/src/extra.c, which no target of //platform/linux/vulkan builds beside //platform/linux/vulkan:vulkan:" "$script" --json "$tree/next.json" "$tree"

new_tree
: > "$tree/pkg/src/extra.c"
printf '# not in the target: pkg/src/extra.c\n' >> "$tree/platform/linux/build.sh"
expect_run "excepted source passes" 0 "build_globs: ok" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/pkg/src/alt.c"
jq '. + [{"name": "alt", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//pkg", "srcs": ["jui//pkg/src/one.c", "jui//pkg/src/alt.c"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "variant sharing a source is flagged" 1 "platform/linux/build.sh compiles pkg/src/alt.c" "$script" --json "$tree/next.json" "$tree"

new_tree
: > "$tree/pkg/src/side.c"
jq '. + [{"name": "side", "buck.type": "c_library", "buck.package": "jui//pkg", "srcs": ["src/side.c"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "disjoint sibling with relative src passes" 0 "build_globs: ok" "$script" --json "$tree/next.json" "$tree"

new_tree
: > "$tree/platform/linux/vulkan/src/extra.c"
jq '. + [{"name": "other", "buck.type": "prelude//rules.bzl:cxx_library", "buck.package": "jui//platform/linux/vulkan", "srcs": ["jui//platform/linux/vulkan/src/vk.c"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "package without self target is skipped" 0 "build_globs: ok" "$script" --json "$tree/next.json" "$tree"

new_tree
printf 'echo nothing\n' > "$tree/platform/android/vulkan/host.sh"
expect_run "script with no folder glob fails" 1 "platform/android/vulkan/host.sh: no folder found that it compiles by *.c; this check reads it in another form" "$script" --json "$tree/bq.json" "$tree"

new_tree
: > "$tree/pkg/fixed.h"
: > "$tree/pkg/gap.h"
: > "$tree/pkg/new_gap.h"
: > "$tree/pkg/src/extra.c"
printf 'pkg/gap.h\npkg/fixed.h\n' > "$tree/tools/headers_named/parts.txt"
printf 'pkg/gap.h\n' > "$tree/tools/headers_named/engine.txt"
jq '. + [{"name": "pkg_csrc", "buck.type": "csrc", "buck.package": "jui//pkg", "headers": ["jui//pkg/fixed.h"]}]' "$tree/bq.json" > "$tree/next.json"
expect_run "combined header counts" 1 "headers_named: fail (1 unlisted, 1 repaired, 1 duplicate, 2 unnamed of 3 headers)" "$script" --json "$tree/next.json" "$tree"
expect_run "combined run also reports globs" 1 "platform/linux/build.sh compiles pkg/src/extra.c" "$script" --json "$tree/next.json" "$tree"

new_tree
expect_run "missing json file fails" 1 "json file not found" "$script" --json "$tree/nope.json" "$tree"
: > "$tree/empty.json"
expect_run "empty json file fails" 1 "empty or targetless buck2 answer" "$script" --json "$tree/empty.json" "$tree"
printf '[]\n' > "$tree/arr.json"
expect_run "empty array json fails" 1 "not one whole answer" "$script" --json "$tree/arr.json" "$tree"
printf '{}\n' > "$tree/obj.json"
expect_run "object json fails" 1 "not one whole answer" "$script" --json "$tree/obj.json" "$tree"
printf '[{}]\n' > "$tree/notgt.json"
expect_run "array without targets fails" 1 "not one whole answer" "$script" --json "$tree/notgt.json" "$tree"
printf '{bad\n' > "$tree/bad.json"
expect_run "invalid json fails" 1 "not one whole answer" "$script" --json "$tree/bad.json" "$tree"

new_tree
cat > "$tree/fake_buck2" <<'EOF'
#!/usr/bin/env bash
printf '%s\n' "$*" >> "$LOG"
if [ "${MODE:-ok}" = "fail" ]; then cat "$ANSWER"; exit 1; fi
if [ "${MODE:-ok}" = "empty" ]; then exit 0; fi
cat "$ANSWER"
EOF
chmod +x "$tree/fake_buck2"
expect_run "buck2 failure fails even with json" 1 "buck2 targets failed" env BUCK2="$tree/fake_buck2" LOG="$tree/fail.log" ANSWER="$tree/bq.json" MODE=fail "$script" "$tree"
expect_run "buck2 empty output fails" 1 "empty or targetless buck2 answer" env BUCK2="$tree/fake_buck2" LOG="$tree/empty.log" ANSWER="$tree/bq.json" MODE=empty "$script" "$tree"
expect_run "buck2 success runs both checks" 0 "build_globs: ok" env BUCK2="$tree/fake_buck2" LOG="$tree/ok.log" ANSWER="$tree/bq.json" MODE=ok "$script" "$tree"
if [ "$(wc -l < "$tree/ok.log" | tr -d ' ')" -eq 1 ] && grep -qF "targets --config-file .github/ci/local.buckconfig //... --json --output-attribute ^(name|srcs|headers|buck.type|buck.package)\$" "$tree/ok.log"; then
  echo "ok   buck2 called once with expected arguments"
  passed=$((passed + 1))
else
  echo "FAIL buck2 called once with expected arguments"
  cat "$tree/ok.log"
  failed=$((failed + 1))
fi

new_tree
cat "$tree/bq.json" "$tree/bq.json" > "$tree/two.json"
expect_run "two answers fail" 1 "not one whole answer" "$script" --json "$tree/two.json" "$tree"
printf ' \n\n' > "$tree/blank.json"
expect_run "an answer of blanks fails" 1 "not one whole answer" "$script" --json "$tree/blank.json" "$tree"
sed '2s/"buck.type": "[^"]*", //' "$tree/bq.json" > "$tree/half.json"
expect_run "a target without its type fails" 1 "not one whole answer" "$script" --json "$tree/half.json" "$tree"
sed '2s#jui//pkg"#gate//pkg"#' "$tree/bq.json" > "$tree/other.json"
expect_run "a target of another cell fails" 1 "not one whole answer" "$script" --json "$tree/other.json" "$tree"
: > "$tree/pkg/named.h"
sed '2s#"srcs"#"headers": ["gate//pkg/named.h"], "srcs"#' "$tree/bq.json" > "$tree/cell.json"
expect_run "a header of another cell names none of ours" 1 "unlisted: pkg/named.h" "$script" --json "$tree/cell.json" "$tree"
sed '2s#"srcs"#"headers": ["src/../named.h"], "srcs"#' "$tree/bq.json" > "$tree/dots.json"
expect_run "a header with dots in its path is found" 0 "headers_named: ok (0 known gaps, 1 headers checked)" "$script" --json "$tree/dots.json" "$tree"
rm "$tree/platform/android/vulkan/host.sh"
expect_run "a missing build script fails" 1 "platform/android/vulkan/host.sh: missing" "$script" --json "$tree/dots.json" "$tree"

echo "check_test: $passed passed, $failed failed"
[ "$failed" -eq 0 ]
