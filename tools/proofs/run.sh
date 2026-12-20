#!/usr/bin/env bash
# tools/proofs/run.sh [NAME ...]: the bounded CBMC proofs of tools/proofs/proofs.tsv (#78), or the NAMEd ones. Each row: name, time
# budget in seconds, unwind bound, per-loop bounds (--unwindset, "-" for none), sources (globs from the root). A proof passes when CBMC
# proves every property inside its budget: array bounds, pointers, signed and unsigned overflow, pointer arithmetic, division, shifts,
# conversions, the harness's own claims, and that no loop needs more than its bound (--unwinding-assertions), so the claims hold for
# every input up to the harness's capacities. CBMC is $CBMC (default: cbmc on PATH; tools/proofs/cbmc.sh fetches the pinned release).
# OUT keeps each proof's log (default: buck-out/proofs). SHOW_LOOPS=1 lists the loop ids for --unwindset instead. Exit 0: all proved.
set -uo pipefail
cd "$(dirname "$0")/../.."
cbmc="${CBMC:-cbmc}" out="${OUT:-buck-out/proofs}"
mkdir -p "$out"
checks=(--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check --pointer-overflow-check --div-by-zero-check
  --undefined-shift-check --conversion-check --unwinding-assertions)
failed=0 count=0
while IFS=$'\t' read -r name budget unwind loops sources; do
  [ "$#" = 0 ] || [[ " $* " == *" $name "* ]] || continue
  read -r -a files <<< "$(echo $sources)"
  bounds=(--unwind "$unwind")
  [ "$loops" = - ] || bounds+=(--unwindset "$loops")
  if [ "${SHOW_LOOPS:-0}" = 1 ]; then "$cbmc" -I . "${files[@]}" --show-loops; continue; fi
  start=$SECONDS count=$((count + 1))
  timeout "$budget" "$cbmc" -I . "${files[@]}" "${checks[@]}" "${bounds[@]}" --sat-solver cadical --trace > "$out/$name.log" 2>&1
  code=$?
  if [ "$code" = 0 ]; then
    echo "ok   $name ($((SECONDS - start)) s)"
  else
    failed=$((failed + 1))
    [ "$code" = 124 ] && echo "FAIL $name: over its budget of $budget s" || echo "FAIL $name: exit $code ($((SECONDS - start)) s)"
    grep -E '^\[.*\] .*: FAILURE$|^\*\* [0-9]+ of [0-9]+ failed|^(ERROR|error):|PARSING ERROR|CONVERSION ERROR' "$out/$name.log" | head -n 40 | sed 's/^/  /'
  fi
done < tools/proofs/proofs.tsv
echo "proofs: $((count - failed)) of $count proved"
[ "$failed" = 0 ]
