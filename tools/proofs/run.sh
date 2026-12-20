#!/usr/bin/env bash
# tools/proofs/run.sh [NAME ...]: the bounded CBMC proofs of tools/proofs/proofs.tsv (#78), or the NAMEd ones, JOBS at a time (default:
# one per processor). Each row: name, time budget in seconds, unwind bound, per-loop bounds (--unwindset, "-" for none), more CBMC
# options ("-" for none), sources (globs from the root). A proof passes when CBMC proves every property inside its budget: array bounds, pointers, signed and unsigned
# overflow, pointer arithmetic, division, shifts, conversions, the harness's own claims, and that no loop needs more than its bound
# (--unwinding-assertions), so the claims hold for every input up to the harness's capacities. CBMC is $CBMC (default: cbmc on PATH;
# tools/proofs/cbmc.sh fetches the pinned release). OUT keeps each proof's log (default: buck-out/proofs). SHOW_LOOPS=1 lists the loop
# ids for --unwindset instead. Exit 0: all proved.
set -uo pipefail
self="$(cd "$(dirname "$0")" && pwd)/run.sh"
cd "$(dirname "$0")/../.."
cbmc="${CBMC:-cbmc}" out="${OUT:-buck-out/proofs}"
mkdir -p "$out"
checks=(--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --pointer-overflow-check --div-by-zero-check
  --undefined-shift-check --conversion-check --unwinding-assertions)

prove() {
  local name="$1" budget unwind loops flags sources files bounds extra start code
  IFS=$'\t' read -r _ budget unwind loops flags sources < <(awk -F '\t' -v n="$name" '$1 == n' tools/proofs/proofs.tsv)
  read -r -a files <<< "$(echo $sources)"
  bounds=(--unwind "$unwind")
  [ "$loops" = - ] || bounds+=(--unwindset "$loops")
  if [ "$flags" != - ]; then
    read -r -a extra <<< "$flags"
    bounds+=("${extra[@]}")
  fi
  if [ "${SHOW_LOOPS:-0}" = 1 ]; then "$cbmc" -I . "${files[@]}" --show-loops | grep '^Loop'; return; fi
  start=$SECONDS
  timeout "$budget" "$cbmc" -I . "${files[@]}" "${checks[@]}" "${bounds[@]}" --sat-solver cadical --trace ${VERBOSITY:+--verbosity "$VERBOSITY"} > "$out/$name.log" 2>&1
  code=$?
  if [ "$code" = 0 ]; then
    echo "ok   $name ($((SECONDS - start)) s)"
    return
  fi
  [ "$code" = 124 ] && echo "FAIL $name: over its budget of $budget s" || echo "FAIL $name: exit $code ($((SECONDS - start)) s)"
  grep -E '^\[.*\] .*: FAILURE$|^(ERROR|error):|PARSING ERROR|CONVERSION ERROR' "$out/$name.log" | head -n 40 | sed 's/^/  /'
  grep -c '^Unwinding loop' "$out/$name.log" | sed 's/^/  unwinding steps: /'
  tail -n "${TAIL:-4}" "$out/$name.log" | sed 's/^/  last: /'
  return 1
}

if [ "${1:-}" = --one ]; then
  prove "$2" > "$out/$2.result"
  exit
fi
mapfile -t names < <(cut -f1 tools/proofs/proofs.tsv)
[ "$#" = 0 ] || names=("$@")
if [ "${SHOW_LOOPS:-0}" = 1 ]; then
  for name in "${names[@]}"; do prove "$name"; done
  exit
fi
printf '%s\n' "${names[@]}" | xargs -P "${JOBS:-$(nproc)}" -I {} "$self" --one {}
failed=0
for name in "${names[@]}"; do
  cat "$out/$name.result"
  grep -q '^ok ' "$out/$name.result" || failed=$((failed + 1))
done
echo "proofs: $((${#names[@]} - failed)) of ${#names[@]} proved"
[ "$failed" = 0 ]
