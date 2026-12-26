#!/usr/bin/env bash
# tools/tokens/resolve.sh MATRIX THEME MODE DENSITY [AXES]: resolves one theme mode of the matrix (theme/matrix.json) and prints its slots, one per line
# (kind, name, values; see common.awk). AXES are the further axes of the matrix: text scale in percent, contrast (normal or high) and motion (full or
# reduced), as "scale=100,contrast=normal,motion=full" (the default). Mode, density and the axes must be values the matrix declares. Reads the DTCG
# 2025.10 files the matrix names for the theme, its mode and its density, and runs the theme's algorithm named in them.
# PORTED=1 skips the WCAG adjustments that follow the port (ant.awk accessible(), docs/theme.md), so the output can be compared with Ant's own.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
matrix="$1" theme="$2" mode="$3" density="$4" axes="${5:-scale=100,contrast=normal,motion=full}"
refuse() { echo "resolve: $*" >&2; exit 2; }
declared() { jq -e --arg axis "$1" --arg value "$2" '.axes[$axis] | map(tostring) | index($value) != null' "$matrix" > /dev/null; }
declared modes "$mode" || refuse "mode $mode is not in $matrix"
declared densities "$density" || refuse "density $density is not in $matrix"
IFS=, read -ra pairs <<< "$axes"
for pair in "${pairs[@]}"; do
  case "${pair%%=*}" in
    scale) declared scales "${pair#*=}" || refuse "scale ${pair#*=} is not in $matrix" ;;
    contrast) declared contrasts "${pair#*=}" || refuse "contrast ${pair#*=} is not in $matrix" ;;
    motion) declared motions "${pair#*=}" || refuse "motion ${pair#*=} is not in $matrix" ;;
    *) refuse "unknown axis ${pair%%=*}" ;;
  esac
done
mapfile -t files < <(jq -r --arg theme "$theme" --arg mode "$mode" --arg density "$density" \
  '.themes[] | select(.theme == $theme) | (.modes[$mode] // empty)[], (.densities[$density] // empty)[]' "$matrix")
[ "${#files[@]}" -gt 0 ] || refuse "no entry $theme/$mode/$density in $matrix"
paths=()
for file in "${files[@]}"; do paths+=("$(dirname "$matrix")/tokens/$file.tokens.json"); done
algorithm="$(jq -rs 'map(.["$extensions"]["org.jui"].algorithm // empty) | last // empty' "${paths[@]}")"
script="$here/$theme.awk"
if [ -z "$algorithm" ] || [ ! -f "$script" ]; then echo "resolve: no algorithm for $theme/$mode" >&2; exit 2; fi
extra=()
if [ "$theme" = work ]; then extra=(-f "$here/ant.awk"); fi
flat="$(jq -rs -f "$here/flatten.jq" "${paths[@]}")" || refuse "the token files do not resolve"
printf '%s\n' "$flat" \
  | ${AWK:-awk} -f "$here/hct.awk" -f "$here/common.awk" "${extra[@]}" -f "$script" -v algorithm="$algorithm" -v density="$density" -v axes="$axes" \
      -v slots="$(dirname "$matrix")/slots.txt" -v dump="${DUMP:-}" -v ported="${PORTED:-}"
