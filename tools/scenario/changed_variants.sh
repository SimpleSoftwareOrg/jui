#!/usr/bin/env bash
# tools/scenario/changed_variants.sh RANGE...: every relation of variants.sh, so also deviceScale, theme and coalescing, which otherwise
# run only at night, on the scenario files that `git diff RANGE` adds or changes. All relations together also report an excuse in such a
# file that nothing needs any more. When the range changes how typed text is handled (`typing` below), coalescing is played on every
# scenario with a `type` or an `ime` line too (#1859). RUNNER, OUT as in variants.sh. Neither: says so and exits 0.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
typing=(platform/web/js/text_input.js core/frame/src/{edit_input,editor,number,typed}.c)
for path in "${typing[@]}"; do
  [ -f "$path" ] || { echo "changed_variants: $path is gone: name the file that handles typed text now" >&2; exit 2; }
done
unset RELATIONS
out="${OUT:-$root/buck-out/variants_changed}"
code=0
files=()
list="$(git diff --name-only --diff-filter=AMR "$@" -- 'scenarios/*.jsonl')"
if [ -n "$list" ]; then
  mapfile -t files <<< "$list"
  OUT="$out" tools/scenario/variants.sh "${files[@]}" || code=$?
else
  echo "changed_variants: judged 0, no scenario added or changed"
fi
changed="$(git diff --name-only "$@" -- "${typing[@]}")"
[ -n "$changed" ] || exit "$code"
mapfile -t typed < <(grep -rlE --include='*.jsonl' '\{"(type|ime)": ' scenarios | sort | { [ "${#files[@]}" = 0 ] && cat || grep -vxF -f <(printf '%s\n' "${files[@]}"); })
echo "changed_variants: ${changed//$'\n'/, } changed, so coalescing on ${#typed[@]} more scenarios that type"
[ "${#typed[@]}" = 0 ] || OUT="$out/typing" RELATIONS=coalescing tools/scenario/variants.sh "${typed[@]}" || code=$?
exit "$code"
