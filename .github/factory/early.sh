#!/usr/bin/env bash
# .github/factory/early.sh [COMMIT]: an early look at the gate's structure rules (function too long, too many parameters, casts and the like), only on the
# packages whose C files or BUCK differ from COMMIT (default HEAD), new files included. The first call also builds the gate's programs.
# Left out are declaration-type-mismatch and policy-module-without-facts, which are wrong when some packages are scanned without the others.
# Before that the scenarios that differ from COMMIT: a step that no browser can play, or that one plays otherwise (platform/web/tests/live/early.mjs).
# It decides nothing: .github/ci/gate.sh scans all packages with every rule. Exit 0: no finding; 1: findings; 2: the tools could not run.
set -euo pipefail
cd "$(dirname "$0")/../.."
base="${1:-HEAD}" work="$PWD/buck-out/early"
mkdir -p "$work"
git rev-parse -q --verify "$base^{commit}" > /dev/null || { echo "early: $base is no commit" >&2; exit 2; }
if ! node platform/web/tests/live/early.mjs . "$base"; then
  # what is said of the C files comes after it, and may well be green
  trap 'code=$?; echo "early: RED: the scenarios, see the FAIL lines above"; [ "$code" != 0 ] || exit 1' EXIT
fi
names="$(.github/ci/graded.sh)" || { echo "early: the graded folders cannot be told" >&2; exit 2; }
mapfile -t graded <<< "$names"
packages=()
while IFS= read -r -d '' file; do
  [[ " ${graded[*]} " == *" ${file%%/*} "* ]] || continue
  folder="$(dirname "$file")"
  while [ ! -e "$folder/BUCK" ] && [[ "$folder" == */* ]]; do folder="${folder%/*}"; done
  packages+=("$folder")
done < <(git diff -z --no-renames --name-only "$base" -- '*.c' '*.h' '*/BUCK'; git ls-files -z -o --exclude-standard -- '*.c' '*.h' '*/BUCK')
[ "${#packages[@]}" -gt 0 ] || { echo "early: no package with changed C"; exit 0; }
# a package lies below another one: the upper one is scanned with all below it
mapfile -t packages < <(printf '%s\n' "${packages[@]}" | sort -u | awk '{ for (one in kept) if (index($0, one "/") == 1) next; kept[$0]; print }')
buck2="${BUCK2:-gate/tools/buck2}" programs="$work/programs"
built="$(git -C gate rev-parse HEAD) $("${CC:-cc}" --version | head -n 1)"
if [ "$(cat "$programs.of" 2> /dev/null)" != "$built" ]; then
  (cd gate && CC="${CC:-cc}" JOBS="$(nproc)" native/tools/cc_build.sh release "$programs" > /dev/null) || exit 2
  echo "$built" > "$programs.of"
fi
"$buck2" build --config-file .github/ci/local.buckconfig --console none --target-platforms prelude//platforms:default --show-full-output \
  toolchains//:llvm toolchains//:sysroot > "$work/trees" || exit 2
tree() { awk -v label="toolchains//:$1" '$1 == label { print $2 }' "$work/trees"; }
echo "early: structure of ${packages[*]}"
RIGOR_GATE_DIR="$PWD/gate" RIGOR_PROGRAMS="$programs" RIGOR_CLANG="$(tree llvm)/bin/clang-19" RIGOR_SYSROOT="$(tree sysroot)" \
  tools/report_only/debt.sh --cell jui --policy .github/ci/policy.toml --jobs "$(nproc)" \
  --without declaration-type-mismatch --without policy-module-without-facts "${packages[@]}"
echo "early: no finding in ${packages[*]}"
