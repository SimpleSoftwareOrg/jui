#!/usr/bin/env bash
# tools/tokens/resolve.sh MATRIX THEME MODE DENSITY: resolves one theme mode of the matrix (theme/matrix.json) and prints its slots, one per line
# (kind, name, values; see ant.awk). Reads the DTCG 2025.10 files the matrix names, runs the theme's algorithm named in them.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
matrix="$1" theme="$2" mode="$3" density="$4"
mapfile -t files < <(jq -r --arg theme "$theme" --arg mode "$mode" --arg density "$density" \
  '.entries[] | select(.theme == $theme and .mode == $mode and .density == $density) | .files[]' "$matrix")
if [ "${#files[@]}" -eq 0 ]; then echo "resolve: no entry $theme/$mode/$density in $matrix" >&2; exit 2; fi
paths=()
for file in "${files[@]}"; do paths+=("$(dirname "$matrix")/tokens/$file.tokens.json"); done
algorithm="$(jq -rs 'map(.["$extensions"]["org.jui"].algorithm // empty) | last // empty' "${paths[@]}")"
script="$here/$theme.awk"
if [ -z "$algorithm" ] || [ ! -f "$script" ]; then echo "resolve: no algorithm for $theme/$mode" >&2; exit 2; fi
jq -rs -f "$here/flatten.jq" "${paths[@]}" | ${AWK:-awk} -f "$script" -v algorithm="$algorithm" -v density="$density" -v slots="$(dirname "$matrix")/slots.txt"
