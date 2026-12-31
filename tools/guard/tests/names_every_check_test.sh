#!/usr/bin/env bash
# tools/guard/tests/names_every_check_test.sh: names_every_check.sh on small trees. Exit 0: every case holds.
set -euo pipefail
export LC_ALL=C

here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/nec_test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT

bin="${NEC_BIN:-$here/names_every_check.sh}"
py_cmd='py''thon3'

base_rows=$'.github\tsealed\ntools/check.sh\tsealed\ntools/count.py\tsealed\ntools/limits.tsv\tlines_open\ntools/play\tsealed\n'
cases=0

fail() {
  echo "names_every_check_test: FAIL: $1" >&2
  exit 1
}

put_file() {
  local root="$1" rel="$2" content="$3"
  mkdir -p "$root/$(dirname "$rel")"
  if [[ "$content" == '-> '* ]]; then
    ln -s "${content#-> }" "$root/$rel"
  else
    printf '%s' "$content" > "$root/$rel"
  fi
}

make_base_tree() {
  local root="$1"
  git init -q "$root"
  put_file "$root" '.github/workflows/ci.yml' $'run: |\n  tools/check.sh "$RUNNER_TEMP/out"\n'
  put_file "$root" '.github/factory/check.sh' $'"$root/tools/play/run.mjs"\n'
  put_file "$root" 'tools/check.sh' "$py_cmd tools/count.py limits.tsv"$'\n'
  put_file "$root" 'tools/count.py' ''
  put_file "$root" 'tools/limits.tsv' $'a\t1\n'
  put_file "$root" 'tools/play/run.mjs' "import { play } from './play.mjs';"$'\n'
  put_file "$root" 'tools/play/play.mjs' ''
  put_file "$root" 'tools/unused.sh' ''
  put_file "$root" 'docs/words.md' ''
  mkdir -p "$root/tools/guard"
  printf '# a list\n%s' "$base_rows" > "$root/tools/guard/files.tsv"
}

run_case() {
  local label="$1" rows="$2" want="$3"
  shift 3
  local root
  root="$(mktemp -d "$work/case.XXXXXX")"
  make_base_tree "$root"
  printf '# a list\n%s' "$rows" > "$root/tools/guard/files.tsv"
  while [ $# -ge 2 ]; do
    put_file "$root" "$1" "$2"
    shift 2
  done
  local rc=0
  "$bin" "$root" > "$work/out" 2> "$work/err" || rc=$?
  [ ! -s "$work/err" ] || fail "$label: unexpected stderr: $(cat "$work/err")"
  local lines=()
  mapfile -t lines < "$work/out"
  local got_count=0
  if [ "$rc" -ne 0 ]; then
    got_count=$(( ${#lines[@]} - 3 ))
  fi
  local got_rc=0
  [ "$got_count" -eq 0 ] || got_rc=1
  [ "$rc" -eq "$got_rc" ] || fail "$label: exit $rc mismatch for $got_count faults"
  local got=""
  local idx
  for ((idx = 0; idx < got_count; idx++)); do
    local first="${lines[$idx]%%:*}"
    [ -z "$got" ] && got="$first" || got="$got,$first"
  done
  [ "$got" = "$want" ] || fail "$label: got '$got', want '$want' (out: $(cat "$work/out"))"
  cases=$((cases + 1))
}

without_row() {
  local drop="$1"
  printf '%s' "$base_rows" | awk -F'\t' -v d="$drop" '$1 != d { print }'
  printf ''
}

# 1. clean list
run_case list_with_every_file "$base_rows" ''

# 2. each row is needed
run_case need_github "$(without_row .github)"$'\n' '.github/factory/check.sh,.github/workflows/ci.yml'
run_case need_check "$(without_row tools/check.sh)"$'\n' 'tools/check.sh'
run_case need_count "$(without_row tools/count.py)"$'\n' 'tools/count.py'
run_case need_limits "$(without_row tools/limits.tsv)"$'\n' 'tools/limits.tsv'
run_case need_play "$(without_row tools/play)"$'\n' 'tools/play/play.mjs,tools/play/run.mjs'

# 3. new call
run_case new_call_script "$base_rows" 'tools/unused.sh' 'tools/check.sh' "$py_cmd tools/count.py"$'\ntools/unused.sh\n'
run_case new_call_ci "$base_rows" 'tools/unused.sh' '.github/ci/new.sh' $'exec "$(dirname "$0")/../../tools/unused.sh"\n'

# 4. comments call nothing
run_case comment_sh "$base_rows" '' 'tools/check.sh' '# tools/unused.sh does more'$'\n'"$py_cmd tools/count.py limits.tsv"$'\n'
run_case comment_js "$base_rows" '' 'tools/play/run.mjs' "import './play.mjs';"$'\n// tools/unused.sh\n * tools/unused.sh\n'

# 5. shell lines that look like comments
run_case sh_case_paren "$base_rows" 'tools/unused.sh' 'tools/check.sh' "$py_cmd tools/count.py"$'\ncase x in\n  *) tools/unused.sh ;;\nesac\n'
run_case sh_double_slash "$base_rows" 'tools/unused.sh' 'tools/check.sh' "$py_cmd tools/count.py"$'\nrun \\\n  // tools/unused.sh\n'

# 6. symlink target
run_case symlink "$base_rows" 'tools/unused.sh' 'tools/check.sh' 'tools/play/link.sh'$'\n'"$py_cmd tools/count.py"$'\n' 'tools/play/link.sh' '-> ../unused.sh'

# 7. what a sealed program loads is sealed
run_case load_js "$base_rows" 'tools/scenario/explore/far.mjs,tools/scenario/explore/look.mjs' \
  'tools/play/run.mjs' "import { look } from '../scenario/explore/look.mjs';"$'\n' \
  'tools/scenario/explore/look.mjs' "import './far.mjs';"$'\n' \
  'tools/scenario/explore/far.mjs' ''
run_case run_js_not_load "$base_rows" '' \
  'tools/play/run.mjs' "run('node', ['tools/scenario/explore/look.mjs']);"$'\n' \
  'tools/scenario/explore/look.mjs' "import './far.mjs';"$'\n' \
  'tools/scenario/explore/far.mjs' ''
run_case load_py_sh "$base_rows" 'tools/sums.py,tools/unused.sh' \
  'tools/count.py' $'import sums\n' 'tools/sums.py' '' \
  'tools/check.sh' "$py_cmd tools/count.py"$'\nsource tools/unused.sh\n'
run_case load_dot "$base_rows" 'tools/scenario/explore/words.sh' \
  'tools/check.sh' "$py_cmd tools/count.py"$'\n. "$here/scenario/explore/words.sh"\n' \
  'tools/scenario/explore/words.sh' ''

# 8. invalid rows in files.tsv
bad_rows=(
  $'tools/unused.sh\tseald\n'
  $'tools/unused.sh sealed\n'
  $'tools/unused.sh\tsealed because\n'
  $'tools/unused.sh\n'
  $'tools/gone.sh\tsealed\n'
  $'tools/unus\tsealed\n'
  $'tools/unused.sh\tsealed numbers=1\n'
  $'tools/unused.sh\tjudge words=1\n'
  $'tools/unused.sh\tnumbers_max except=a\n'
  $'tools/unused.sh\tlines_open numbers=x\n'
  $'tools/unused.sh\ttoml_lists a=b\n'
  $'tools/unused.sh\tsealed \n'
  $'tools/unused.sh\tsealed\r\n'
  $'\r\n'
  $' \n'
  $'tools/unused.sh\t\tsealed\n'
  $'tools//unused.sh\tsealed\n'
)
for bad in "${bad_rows[@]}"; do
  run_case bad_row "${base_rows}${bad}" 'tools/guard/files.tsv'
done
run_case numbers_max_ok "${base_rows}"$'tools/unused.sh\tnumbers_max\n' ''
run_case missing_trailing_nl "${base_rows}"$'tools/unused.sh\tsealed' 'tools/guard/files.tsv'
cur_rows="$(printf '%s' "$base_rows" | wc -l)"
extra=$((256 - cur_rows))
pad=""
for ((idx = 0; idx < extra; idx++)); do pad+=$'tools/unused.sh\tsealed\n'; done
run_case rows_256_ok "${base_rows}${pad}" ''
run_case rows_257_bad "${base_rows}${pad}"$'tools/unused.sh\tsealed\n' 'tools/guard/files.tsv'

# 9. Buck2 magic file names
for magic in tools/play/BUCK.v2 tools/TARGETS core/PACKAGE docs/BUCK_TREE .buckconfig.local .buckconfig.d/more tools/.buckconfig docs/BUCK.d/words; do
  run_case magic_buck "$base_rows" "$magic" "$magic" ''
done
run_case magic_known_ok "$base_rows" '' '.buckconfig' '' '.buckroot' '' 'tools/play/BUCK' '' 'docs/MYBUCK.md' ''

# 10. variable stands for anything
run_case var_glob "$base_rows" 'tools/parts/one.sh,tools/parts/two.sh' \
  'tools/check.sh' $'for part in one two; do "$root/tools/parts/$part.sh"; done\n' \
  'tools/parts/one.sh' '' 'tools/parts/two.sh' ''
deep_rows="$(printf '%s' "$base_rows" | sed 's#^tools/play\t#tools/play/tests\t#')"$'\ntools/play/play.mjs\tsealed\ntools/play/run.mjs\tsealed\n'
run_case var_parent "$deep_rows" 'tools/play/reference/values-a.tsv' \
  'tools/check.sh' "$py_cmd tools/count.py"$'\ntools/play/tests/deep/run.sh a\n' \
  'tools/play/tests/deep/run.sh' $'cat "$tools/reference/values-$1.tsv"\n' \
  'tools/play/reference/values-a.tsv' ''

# 11. built program and BUCK deps
run_case buck_target "$base_rows" 'tools/player/BUCK,tools/player/src/main.c' \
  'tools/check.sh' $'buck2 build //tools/player:player\n' \
  'tools/player/BUCK' '' 'tools/player/src/main.c' '' 'tools/player/tests/main_test.c' ''
run_case buck_deps "$base_rows" 'tools/looks/BUCK,tools/looks/limit.h' \
  'tools/check.sh' $'buck2 build //tools/play:play\n' \
  'tools/play/BUCK' $'deps = ["//tools/looks:looks", "//core:core"]\n' \
  'tools/looks/BUCK' '' 'tools/looks/limit.h' '' 'core/BUCK' '' 'core/src/core.c' ''

# 12. judge among product
run_case judge_in_product "$base_rows" 'platform/linux/build.sh,platform/linux/play.c,platform/linux/tests/golden.c' \
  'tools/check.sh' $'cc platform/linux/src/host.c platform/linux/tests/golden.c platform/linux/play.c platform/linux/build.sh\n' \
  'platform/linux/src/host.c' $'int host(void) {}\n' \
  'platform/linux/tests/golden.c' '' \
  'platform/linux/play.c' $'int main(void) {}\n' \
  'platform/linux/build.sh' ''

# 13. looser row for program is none
run_case looser_lines_open "$(printf '%s' "$base_rows" | sed 's#tools/count.py\tsealed#tools/count.py\tlines_open#')"$'\n' 'tools/count.py'
run_case judge_ok "$(printf '%s' "$base_rows" | sed 's#tools/count.py\tsealed#tools/count.py\tjudge#')"$'\n' ''
run_case shut_ok "$(printf '%s' "$base_rows" | sed 's#tools/count.py\tsealed#tools/count.py\tlines_shut#')"$'\n' ''

# 14. test is for reader, what it calls is not; job calling test needs row
run_case test_calls_unused "$base_rows" 'tools/unused.sh' 'tools/check.sh' "$py_cmd tools/count_test.py"$'\n' 'tools/count_test.py' $'tools/unused.sh\n'
run_case job_calls_test "$base_rows" 'tools/whole_test.sh' '.github/factory/check.sh' $'tools/whole_test.sh\n' 'tools/whole_test.sh' ''

# 15. prefix that begins alike is no folder
run_case prefix_not_folder "$(without_row tools/play)"$'\ntools/pla\tsealed\n' 'tools/play/play.mjs,tools/play/run.mjs' 'tools/pla/file' ''

# 16. product needs no row
run_case product_ok "$base_rows" '' 'tools/check.sh' $'node platform/web/js/main.js scenarios/basic/list.tsv\n' 'platform/web/js/main.js' '' 'scenarios/basic/list.tsv' ''

# 17. extra fault: empty / non-git root fails loudly
bad_root="$work/not_a_repo"
mkdir -p "$bad_root"
if "$bin" "$bad_root" > /dev/null 2>&1; then
  fail 'non_git_root: returned 0'
fi
cases=$((cases + 1))

# 18. extra fault: repeated path call must not trigger basename fallback
run_case repeated_path_no_fallback "$base_rows" '' \
  '.github/workflows/ci.yml' $'tools/check.sh\ntools/check.sh\n' \
  'other/check.sh' ''

# 19. extra fault: missing files.tsv fails loudly
miss_root="$work/miss_tsv"
make_base_tree "$miss_root"
rm -f "$miss_root/tools/guard/files.tsv"
if "$bin" "$miss_root" > /dev/null 2>&1; then
  fail 'missing_files_tsv: returned 0'
fi
cases=$((cases + 1))

# 20. a line of a file that looks like the name of the next file hides nothing
run_case line_like_a_name "$base_rows" 'tools/unused.sh' \
  'tools/check.sh' $'./tools/count.py\n==> tools/count.py <==\ntools/unused.sh' 'tools/count.py' ''

# 21. a load in JavaScript may go over two lines
run_case import_over_two_lines "$base_rows" 'tools/scenario/explore/look.mjs' \
  'tools/play/run.mjs' $'import\n  \'../scenario/explore/look.mjs\';\n' 'tools/scenario/explore/look.mjs' ''
run_case from_over_a_comment "$base_rows" 'tools/scenario/explore/look.mjs' \
  'tools/play/run.mjs' $'export { x } from\n  // the looks\n  \'../scenario/explore/look.mjs\';\n' 'tools/scenario/explore/look.mjs' ''

# 22. more files than one command takes, none with an end of its last line: each keeps its own words
many_root="$work/many"
make_base_tree "$many_root"
mkdir -p "$many_root/tools/play/many" "$many_root/tools/gone"
long_name="$(printf 'n%.0s' $(seq 200))"
: > "$work/many.want"
for ((idx = 1000; idx < 1800; idx++)); do
  printf 'echo\ntools/gone/word%s.sh' "$idx" > "$many_root/tools/play/many/$long_name$idx.sh"
  : > "$many_root/tools/gone/word$idx.sh"
  ((idx % 2)) || { printf 'tools/play/many/%s%s.sh\n' "$long_name" "$idx" >> "$many_root/tools/check.sh"; printf 'tools/gone/word%s.sh\n' "$idx" >> "$work/many.want"; }
done
"$bin" "$many_root" > "$work/out" 2> "$work/err" && fail 'many_files: returned 0'
[ ! -s "$work/err" ] || fail "many_files: unexpected stderr: $(cat "$work/err")"
sed -n 's|^\(tools/gone/[^:]*\):.*|\1|p' "$work/out" | cmp -s - "$work/many.want" || fail 'many_files: a file got the words of another one'
cases=$((cases + 1))

echo "names_every_check_test: ok ($cases cases)"
