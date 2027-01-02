#!/usr/bin/env bash
# tools/modules/layers.sh [TARGETS [LIST]]: no library or program of the product uses a folder that LIST (layers.tsv) does not allow for its own. TARGETS
# is the answer of Buck2's uquery with buck.type, srcs, deps and exported_deps of the C targets; without it the script asks Buck2. Tests, and targets whose
# sources are all below a tests/ folder, are left out. A row that no target needs any more is red, too, so the list says what is true.
# Exit 0: every use is allowed; 1: some are not, one per line; 2: the check could not run.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
list="$(realpath -e -- "${2:-$here/layers.tsv}")" || exit 2
targets="${1:-}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
if [ -z "$targets" ]; then
  targets="$work/targets.json"
  cd "$here/../.."
  GIT_DIR=/nonexistent-for-buck2-identity "${BUCK2:-gate/tools/buck2}" uquery --config-file .github/ci/local.buckconfig --json \
    --output-attribute '^(buck.type|srcs|deps|exported_deps)$' 'kind("^(cxx_library|cxx_binary|cxx_test)$", //...)' > "$targets" 2> "$work/err" ||
    { tail -n 20 "$work/err" >&2; echo "layers: Buck2 did not name the targets" >&2; exit 2; }
fi
jq -r --rawfile list "$list" '
  def folder: sub("^[^/]*//"; "") | sub(":.*"; "") | split("/") | if .[0] == "platform" or .[0] == "tools" then .[0:2] | join("/") else .[0] end;
  def of_tests: .value."buck.type" == "cxx_test" or (.key | test("/tests[/:]")) or (.value.srcs // [] | length > 0 and all(.[]; test("(^|/)tests/")));
  ($list | split("\n") | map(select(test("^(#|$)") | not) | split("\t"))) as $rows
  | (reduce $rows[] as $row ({}; .[$row[0]] = ($row[1] // "" | split(" ") | map(select(. != ""))))) as $may
  | [to_entries[] | select(of_tests | not) | .key as $from | (.key | folder) as $at | (if $may[$from] then $from else $at end) as $row
      | .value.deps // [], .value.exported_deps // [] | .[] | strings | select(startswith("jui//")) | {$from, $row, to: ., folder: folder} | select(.folder != $at)] as $uses
  | (reduce $uses[] as $use ({}; .[$use.row + "\t" + $use.folder] = true)) as $needed
  | [($rows[] | select(length != 2) | "layers.tsv: not a folder, a tab and folders: \(.[0])"),
     ($rows | group_by(.[0])[] | select(length > 1) | "layers.tsv: there twice: \(.[0][0])"),
     ($uses[] | . as $use | select(($may[.row] // [] | index($use.folder)) == null)
       | "\(.from) uses \(.to): layers.tsv does not allow \(.row) to use \(.folder)"),
     ($may | to_entries[] | .key as $row | .value[] | select($needed[$row + "\t" + .] | not) | "layers.tsv: \($row) does not use \(.) any more: take it out")]
  | if length == 0 then "layers: \($uses | length) uses between folders, each allowed" else .[], "layers: \(length) red" end' "$targets" > "$work/said" ||
  { echo "layers: the answer of Buck2 cannot be read" >&2; exit 2; }
cat "$work/said"
if tail -n 1 "$work/said" | grep -q ' red$'; then exit 1; fi
