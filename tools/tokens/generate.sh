#!/usr/bin/env bash
# tools/tokens/generate.sh MATRIX: writes, next to MATRIX, theme_slots.h (from slots.txt), src/<theme>_<mode>_<density>.c for every entry of the
# matrix (from resolve.sh) and src/registry.c. The output is committed; tools/tokens/tests/tokens_test.sh fails when it is stale.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
matrix="$1"
directory="$(dirname "$matrix")"
mkdir -p "$directory/src"
${AWK:-awk} -f "$here/names.awk" -f "$here/header.awk" "$directory/slots.txt" > "$directory/theme_slots.h"
registry_externs="" registry_rows="" count=0
while IFS=$'\t' read -r theme mode density axes; do
  identifier="${theme}_${mode}_${density}"
  [ "$axes" = "scale=100,contrast=normal,motion=full" ] || identifier="${identifier}_$(tr -c 'a-z0-9\n' '_' <<< "$axes")"
  "$here/resolve.sh" "$matrix" "$theme" "$mode" "$density" "$axes" \
    | ${AWK:-awk} -f "$here/names.awk" -f "$here/mode.awk" -v theme="$theme" -v mode="$mode" -v density="$density" > "$directory/src/$identifier.c"
  registry_externs+="extern const jui_theme_mode jui_theme_$identifier;"$'\n'
  registry_rows+="    &jui_theme_$identifier,"$'\n'
  count=$((count + 1))
done < <(jq -r '.entries[] | [.theme, .mode, .density, (.axes // "scale=100,contrast=normal,motion=full")] | @tsv' "$matrix")
{
  echo '#include "theme/theme.h"'
  echo
  printf '%s\n' "${registry_externs%$'\n'}"
  echo
  echo 'const jui_theme_mode *const jui_theme_registry[] = {'
  printf '%s\n' "${registry_rows%$'\n'}"
  echo '};'
  echo
  echo "const uint32_t jui_theme_registry_count = $count;"
} > "$directory/src/registry.c"
